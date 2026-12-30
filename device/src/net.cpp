// BananaDeck — LAN client implementation (Linux).
#include "net.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "json.h"

namespace bd {

namespace {
constexpr int DISCO_PORT = 47820;

bool setNonBlock(int fd) {
  int fl = fcntl(fd, F_GETFL, 0);
  if (fl < 0) return false;
  return fcntl(fd, F_SETFL, fl | O_NONBLOCK) == 0;
}

std::string trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

std::string readFileTrim(const char* path) {
  FILE* f = std::fopen(path, "r");
  if (!f) return "";
  char buf[512] = {0};
  if (fgets(buf, sizeof(buf), f)) {
  }
  std::fclose(f);
  return trim(buf);
}

double numOr(const JVal& obj, const char* key, double def) {
  const JVal* v = obj.get(key);
  return (v && v->type == JVal::NUM) ? v->num : def;
}

bool numExists(const JVal& obj, const char* key, double& out) {
  const JVal* v = obj.get(key);
  if (!v || v->type != JVal::NUM) return false;
  out = v->num;
  return true;
}

std::string strOr(const JVal& obj, const char* key, const std::string& def = "") {
  const JVal* v = obj.get(key);
  return (v && v->type == JVal::STR) ? v->str : def;
}

void applyState(const JVal& j, State& st, bool& gotNewNotify) {
  if (const JVal* cpu = j.get("cpu"); cpu && cpu->type == JVal::OBJ) {
    double v;
    if (numExists(*cpu, "pct", v)) { st.cpu_pct = v; st.has_cpu_pct = true; }
    if (numExists(*cpu, "temp", v)) { st.cpu_temp = v; st.has_cpu_temp = true; }
    if (numExists(*cpu, "freq", v)) { st.cpu_freq = v; st.has_cpu_freq = true; }
    st.cores.clear();
    if (const JVal* arr = cpu->get("cores"); arr && arr->type == JVal::ARR) {
      for (const auto& e : arr->arr)
        if (e.type == JVal::NUM) st.cores.push_back(e.num);
    }
    std::string nm = strOr(*cpu, "name");
    if (!nm.empty()) st.cpu_name = nm;
  }
  if (const JVal* mem = j.get("mem"); mem && mem->type == JVal::OBJ) {
    double v;
    if (numExists(*mem, "pct", v)) { st.mem_pct = v; st.has_mem = true; }
    if (numExists(*mem, "used", v)) st.mem_used = uint64_t(std::max(0.0, v));
    if (numExists(*mem, "total", v)) st.mem_total = uint64_t(std::max(0.0, v));
  }
  if (const JVal* gpu = j.get("gpu"); gpu && gpu->type == JVal::OBJ) {
    std::string nm = strOr(*gpu, "name");
    if (!nm.empty()) st.gpu_name = nm;
    double v;
    if (numExists(*gpu, "pct", v)) { st.gpu_pct = v; st.has_gpu_pct = true; }
    if (numExists(*gpu, "temp", v)) { st.gpu_temp = v; st.has_gpu_temp = true; }
    if (numExists(*gpu, "mem_pct", v)) { st.gpu_mem_pct = v; st.has_gpu_mem = true; }
    if (numExists(*gpu, "used", v)) st.gpu_used = uint64_t(std::max(0.0, v));
    if (numExists(*gpu, "total", v)) st.gpu_total = uint64_t(std::max(0.0, v));
  }
  if (const JVal* net = j.get("net"); net && net->type == JVal::OBJ) {
    st.net_down = std::max(0.0, numOr(*net, "down", st.net_down));
    st.net_up = std::max(0.0, numOr(*net, "up", st.net_up));
    st.has_net = true;
  }
  if (const JVal* sys = j.get("sys"); sys && sys->type == JVal::OBJ) {
    st.sys_host = strOr(*sys, "host", st.sys_host);
    st.sys_os = strOr(*sys, "os", st.sys_os);
    st.sys_fg = strOr(*sys, "fg", st.sys_fg);
    st.uptime = uint64_t(std::max(0.0, numOr(*sys, "uptime", double(st.uptime))));
  }
  if (const JVal* apps = j.get("apps"); apps && apps->type == JVal::OBJ) {
    st.unread_qq = int(numOr(*apps, "qq", st.unread_qq));
    st.unread_discord = int(numOr(*apps, "discord", st.unread_discord));
  }
  if (const JVal* arr = j.get("notifies"); arr && arr->type == JVal::ARR) {
    std::vector<Notify> list;
    for (const auto& e : arr->arr) {
      if (e.type != JVal::OBJ) continue;
      Notify n;
      n.id = int(numOr(e, "id", 0));
      n.app = strOr(e, "app", "other");
      if (n.app == "wechat") continue;  // WeChat mirroring removed
      n.title = strOr(e, "title", "");
      n.body = strOr(e, "body", "");
      n.ts = numOr(e, "ts", 0);
      list.push_back(n);
    }
    std::reverse(list.begin(), list.end());
    if (!list.empty() && (st.notifies.empty() || list.front().id != st.notifies.front().id)) {
      st.last_notify_id = list.front().id;
    }
    st.notifies = list;
  }
  st.last_state_time = nowSeconds();
  (void)gotNewNotify;
}

void applyNotify(const JVal& j, State& st) {
  Notify n;
  n.id = int(numOr(j, "id", 0));
  n.app = strOr(j, "app", "other");
  if (n.app == "wechat") return;  // WeChat mirroring removed
  n.title = strOr(j, "title", "");
  n.body = strOr(j, "body", "");
  n.ts = numOr(j, "ts", 0);
  auto it = std::remove_if(st.notifies.begin(), st.notifies.end(),
                           [&](const Notify& x) { return x.id == n.id; });
  st.notifies.erase(it, st.notifies.end());
  st.notifies.insert(st.notifies.begin(), n);
  if (st.notifies.size() > 12) st.notifies.resize(12);
  st.last_notify_id = n.id;
  if (n.app == "qq") st.unread_qq++;
  else if (n.app == "discord") st.unread_discord++;
}

std::string ipOfSockaddr(const struct sockaddr_in& a) {
  char buf[64] = {0};
  inet_ntop(AF_INET, &a.sin_addr, buf, sizeof(buf));
  return std::string(buf);
}

std::vector<std::string> broadcastAddrs() {
  std::vector<std::string> out;
  out.push_back("255.255.255.255");
  struct ifaddrs* ifs = nullptr;
  if (getifaddrs(&ifs) == 0) {
    for (struct ifaddrs* p = ifs; p; p = p->ifa_next) {
      if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
      if (!(p->ifa_flags & IFF_UP) || !(p->ifa_flags & IFF_BROADCAST)) continue;
      if (p->ifa_broadaddr && p->ifa_broadaddr->sa_family == AF_INET) {
        const auto* b = reinterpret_cast<const struct sockaddr_in*>(p->ifa_broadaddr);
        std::string s = ipOfSockaddr(*b);
        if (!s.empty() && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
      }
    }
    freeifaddrs(ifs);
  }
  return out;
}

}  // namespace

struct NetClient::Impl {
  Shared& shared;
  std::string token;
  std::string manualHost;
  std::thread th;
  std::atomic<bool> stop{false};
  std::atomic<bool> rediscover{false};
  std::mutex txMu;
  std::vector<std::string> txQueue;

  Impl(Shared& s, std::string tok, std::string host)
      : shared(s), token(std::move(tok)), manualHost(std::move(host)) {}

  void queue(const std::string& line) {
    std::lock_guard<std::mutex> lk(txMu);
    txQueue.push_back(line);
  }

  void flushTx(int fd) {
    std::vector<std::string> q;
    {
      std::lock_guard<std::mutex> lk(txMu);
      q.swap(txQueue);
    }
    for (const auto& l : q) {
      size_t off = 0;
      while (off < l.size()) {
        ssize_t n = ::send(fd, l.data() + off, l.size() - off, MSG_NOSIGNAL);
        if (n <= 0) return;
        off += size_t(n);
      }
    }
  }

  void log(const char* msg) {
    std::fprintf(stderr, "[bananadeck] %s\n", msg);
    std::fflush(stderr);
  }

  void run() {
    int udp = socket(AF_INET, SOCK_DGRAM, 0);
    if (udp >= 0) {
      int one = 1;
      setsockopt(udp, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
      setsockopt(udp, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one));
      struct sockaddr_in ba{};
      ba.sin_family = AF_INET;
      ba.sin_addr.s_addr = htonl(INADDR_ANY);
      ba.sin_port = htons(DISCO_PORT);
      if (bind(udp, reinterpret_cast<struct sockaddr*>(&ba), sizeof(ba)) < 0) {
        log("udp bind 47820 failed");
        close(udp);
        udp = -1;
      } else {
        setNonBlock(udp);
      }
    }
    auto targets = broadcastAddrs();
    double nextWho = 0.0;
    double nextConnect = 0.0;
    double nextPing = 0.0;
    int tcp = -1;
    bool welcomed = false;
    double connectTime = 0.0;
    std::string lineBuf;
    std::string peerIp;
    int peerPort = 0;
    std::string curKind;  // "exe" | "cfm" | "bfm"
    int localTryIdx = 0;
    int exeFailCount = 0;
    double lastPreemptCheck = 0.0;
    double lastExeDropSeen = -1.0;  // ignore stale beacons from before the last exe TCP drop

    auto maxBeaconSeen = [&]() {
      std::lock_guard<std::mutex> lk(shared.mu);
      double m = lastExeDropSeen;
      for (const auto& b : shared.state.beacons) {
        if (b.seenAt > m) m = b.seenAt;
      }
      return m;
    };

    auto envPort = [](const char* key, int defPort) {
      const char* v = std::getenv(key);
      int p = v ? std::atoi(v) : 0;
      return (p > 0 && p < 65536) ? p : defPort;
    };
    const int cfmPort = envPort("BANANADECK_CFM_PORT", 8081);
    const int bfmPort = envPort("BANANADECK_BFM_PORT", 8080);
    bool fallbackOn = true;
    if (const char* fb = std::getenv("BANANADECK_FALLBACK")) {
      std::string s(fb);
      if (s == "0" || s == "false" || s == "off") fallbackOn = false;
    }

    auto closeReset = [&](double now, double backoff, bool clearNtf) {
      if (tcp >= 0) close(tcp);
      tcp = -1;
      welcomed = false;
      nextConnect = now + backoff;
      std::lock_guard<std::mutex> lk(shared.mu);
      State& st = shared.state;
      st.connected = false;
      st.source_kind.clear();
      if (clearNtf) {
        st.notifies.clear();
        st.unread_qq = st.unread_discord = 0;
      }
    };

    while (!stop.load()) {
      double now = nowSeconds();
      // ---- UDP discovery ----
      if (udp >= 0) {
        if (rediscover.exchange(false)) {
          targets = broadcastAddrs();
          nextWho = 0.0;
          lastExeDropSeen = -1.0;
          {
            std::lock_guard<std::mutex> lk(shared.mu);
            shared.state.beacons.clear();
          }
          if (tcp >= 0 && (curKind == "cfm" || curKind == "bfm")) {
            log("rediscover requested: dropping local fallback to re-search PC exe");
            closeReset(now, 0.1, false);
            continue;
          }
        }
        if (now >= nextWho) {
          nextWho = now + 2.0;
          const char* who = "{\"q\":\"bananadeck.who\",\"proto\":1}";
          struct sockaddr_in dst{};
          dst.sin_family = AF_INET;
          dst.sin_port = htons(DISCO_PORT);
          for (const auto& t : targets) {
            if (inet_pton(AF_INET, t.c_str(), &dst.sin_addr) == 1) {
              ::sendto(udp, who, std::strlen(who), 0, reinterpret_cast<struct sockaddr*>(&dst), sizeof(dst));
            }
          }
        }
        for (int i = 0; i < 8; ++i) {
          char buf[1024];
          struct sockaddr_in from{};
          socklen_t fl = sizeof(from);
          ssize_t n = ::recvfrom(udp, buf, sizeof(buf) - 1, 0, reinterpret_cast<struct sockaddr*>(&from), &fl);
          if (n <= 0) break;
          buf[n] = 0;
          JVal j;
          if (!parseJson(buf, j) || j.type != JVal::OBJ) continue;
          if (strOr(j, "app") != "bananadeck") continue;
          Beacon b;
          b.name = strOr(j, "name", "PC");
          b.ip = strOr(j, "ip", ipOfSockaddr(from));
          b.port = int(numOr(j, "port", 47821));
          b.seenAt = now;
          if (b.ip.empty()) b.ip = ipOfSockaddr(from);
          // Only real PC agent (exe) beacons take part in exe-priority arbitration.
          if (b.ip == "127.0.0.1") continue;
          std::lock_guard<std::mutex> lk(shared.mu);
          auto it = std::find_if(shared.state.beacons.begin(), shared.state.beacons.end(),
                                 [&](const Beacon& x) { return x.ip == b.ip && x.port == b.port; });
          if (it != shared.state.beacons.end()) {
            it->name = b.name;
            it->seenAt = now;
          } else {
            shared.state.beacons.push_back(b);
          }
        }
        // expire old beacons
        {
          std::lock_guard<std::mutex> lk(shared.mu);
          auto& v = shared.state.beacons;
          v.erase(std::remove_if(v.begin(), v.end(), [&](const Beacon& b) { return now - b.seenAt > 15.0; }), v.end());
        }
      }

      // ---- exe-priority hot switch: while using CFM/BFM local fallback, ----
      // ---- switch back to PC exe within ~2s once an exe beacon appears.  ----
      if (tcp >= 0 && welcomed && (curKind == "cfm" || curKind == "bfm") && fallbackOn) {
        if (rediscover.load() || now - lastPreemptCheck >= 1.5) {
          lastPreemptCheck = now;
          bool exeFound = false;
          {
            std::lock_guard<std::mutex> lk(shared.mu);
            for (const auto& b : shared.state.beacons) {
              if (!b.ip.empty() && b.ip != "127.0.0.1" && now - b.seenAt <= 8.0 && b.seenAt > lastExeDropSeen) {
                exeFound = true;
                break;
              }
            }
          }
          if (exeFound) {
            log("PC exe beacon online: switching from local CFM/BFM fallback to PC exe");
            closeReset(now, 0.2, false);
            continue;
          }
        }
      }
      if (rediscover.load() && tcp >= 0 && (curKind == "cfm" || curKind == "bfm")) {
        rediscover.store(false);
        closeReset(now, 0.1, false);
        continue;
      }

      // ---- connect / reconnect (priority: manual host > PC exe > CFM > BFM) ----
      if (tcp < 0 && now >= nextConnect) {
        nextConnect = now + 1.0;
        std::string host;
        int port = 47821;
        std::string targetKind;
        int mport = 47821;
        bool mIsLocal = false;
        if (!manualHost.empty()) {
          mport = 47821;
          std::string mh = manualHost;
          size_t colon = mh.find(':');
          if (colon != std::string::npos) {
            mport = std::atoi(mh.substr(colon + 1).c_str());
            mh = mh.substr(0, colon);
          }
          mIsLocal = (mh == "127.0.0.1") && (mport == cfmPort || mport == bfmPort);
        }

        Beacon pick;
        bool haveExe = false;
        {
          std::lock_guard<std::mutex> lk(shared.mu);
          double best = -1;
          for (const auto& b : shared.state.beacons) {
            if (b.ip == "127.0.0.1") continue;
            if (now - b.seenAt <= 8.0 && b.seenAt > lastExeDropSeen && b.seenAt > best) {
              best = b.seenAt;
              pick = b;
              haveExe = true;
            }
          }
        }

        if (!manualHost.empty() && (!mIsLocal || !fallbackOn)) {
          host = manualHost.substr(0, manualHost.find(':'));
          port = mport;
          targetKind = mIsLocal ? (port == cfmPort ? "cfm" : "bfm") : "exe";
          // If manual host keeps failing, occasionally fall back to local CFM/BFM too.
          if (fallbackOn && !mIsLocal && (localTryIdx % 6 == 5)) {
            targetKind = (localTryIdx % 12 == 5) ? "cfm" : "bfm";
            host = "127.0.0.1";
            port = (targetKind == "cfm") ? cfmPort : bfmPort;
          }
        } else if (haveExe) {
          host = pick.ip;
          port = pick.port > 0 ? pick.port : 47821;
          targetKind = "exe";
          // If exe broadcasts reach us but its TCP port is blocked (e.g. firewall),
          // fail over to local CFM/BFM after 2 misses and retry exe on every 3rd try.
          if (fallbackOn && exeFailCount >= 2 && (localTryIdx % 3 != 0)) {
            targetKind = (localTryIdx % 2 == 0) ? "cfm" : "bfm";
            host = "127.0.0.1";
            port = (targetKind == "cfm") ? cfmPort : bfmPort;
          }
        } else if (fallbackOn) {
          targetKind = (localTryIdx % 2 == 0) ? "cfm" : "bfm";
          host = "127.0.0.1";
          port = (targetKind == "cfm") ? cfmPort : bfmPort;
        } else {
          nextConnect = now + 2.0;
          continue;
        }
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) continue;
        setNonBlock(fd);
        struct sockaddr_in sa{};
        sa.sin_family = AF_INET;
        sa.sin_port = htons(uint16_t(port));
        if (inet_pton(AF_INET, host.c_str(), &sa.sin_addr) != 1) {
          struct addrinfo hints{}, *res = nullptr;
          hints.ai_family = AF_INET;
          hints.ai_socktype = SOCK_STREAM;
          if (getaddrinfo(host.c_str(), nullptr, &hints, &res) == 0 && res) {
            sa.sin_addr = reinterpret_cast<struct sockaddr_in*>(res->ai_addr)->sin_addr;
            freeaddrinfo(res);
          } else {
            close(fd);
            if (host != "127.0.0.1") exeFailCount++; else localTryIdx++;
            nextConnect = now + 0.5;
            continue;
          }
        }
        int r = ::connect(fd, reinterpret_cast<struct sockaddr*>(&sa), sizeof(sa));
        if (r < 0 && errno != EINPROGRESS) {
          close(fd);
          if (host != "127.0.0.1") exeFailCount++; else localTryIdx++;
          nextConnect = now + 0.5;
          continue;
        }
        struct pollfd pf{fd, POLLOUT, 0};
        if (poll(&pf, 1, 1200) <= 0) {
          close(fd);
          if (host != "127.0.0.1") exeFailCount++; else localTryIdx++;
          nextConnect = now + 0.5;
          continue;
        }
        int err = 0;
        socklen_t el = sizeof(err);
        getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el);
        if (err != 0) {
          close(fd);
          if (host != "127.0.0.1") exeFailCount++; else localTryIdx++;
          nextConnect = now + 0.5;
          continue;
        }
        tcp = fd;
        welcomed = false;
        curKind = targetKind;
        exeFailCount = 0;
        connectTime = now;
        nextPing = now + 4.0;
        lineBuf.clear();
        peerIp = host;
        peerPort = port;
        std::string hello = "{\"t\":\"hello\",\"proto\":1,\"device\":\"RG DS Plus\",\"token\":\"" + token + "\"}\n";
        ::send(tcp, hello.data(), hello.size(), MSG_NOSIGNAL);
      }

      // ---- TCP receive ----
      if (tcp >= 0) {
        struct pollfd pf{tcp, POLLIN, 0};
        int pr = poll(&pf, 1, 60);
        if (pr > 0) {
          char buf[4096];
          for (;;) {
            ssize_t n = ::recv(tcp, buf, sizeof(buf), 0);
            if (n > 0) {
              lineBuf.append(buf, size_t(n));
              if (lineBuf.size() > 256 * 1024) lineBuf.clear();
              size_t pos;
              while ((pos = lineBuf.find('\n')) != std::string::npos) {
                std::string line = lineBuf.substr(0, pos);
                lineBuf.erase(0, pos + 1);
                if (line.empty()) continue;
                JVal j;
                if (!parseJson(line, j) || j.type != JVal::OBJ) continue;
                std::string t = strOr(j, "t");
                if (t == "welcome") {
                  welcomed = true;
                  std::lock_guard<std::mutex> lk(shared.mu);
                  State& st = shared.state;
                  st.connected = true;
                  st.denied = false;
                  st.source_kind = curKind.empty() ? "exe" : curKind;
                  if (curKind == "cfm" || curKind == "bfm") localTryIdx = 0;
                  st.pc_name = strOr(j, "name", "PC");
                  st.pc_ver = strOr(j, "ver", "");
                  st.pc_ip = peerIp;
                  st.pc_port = peerPort;
                } else if (t == "denied") {
                  {
                    std::lock_guard<std::mutex> lk(shared.mu);
                    shared.state.connected = false;
                    shared.state.source_kind.clear();
                    shared.state.denied = true;
                    shared.state.pc_ip = peerIp;
                  }
                  close(tcp);
                  tcp = -1;
                  localTryIdx++;
                  nextConnect = now + (curKind == "exe" ? 4.0 : 1.0);
                  break;
                } else if (t == "state") {
                  std::lock_guard<std::mutex> lk(shared.mu);
                  State& st = shared.state;
                  if (welcomed) st.connected = true;
                  if (st.source_kind.empty()) st.source_kind = curKind.empty() ? "exe" : curKind;
                  st.pc_ip = peerIp;
                  st.pc_port = peerPort;
                  if (st.pc_name.empty()) {
                    const JVal* sys = j.get("sys");
                    st.pc_name = (sys && sys->type == JVal::OBJ) ? strOr(*sys, "host", "PC") : "PC";
                  }
                  bool dummy = false;
                  applyState(j, st, dummy);
                } else if (t == "notify") {
                  std::lock_guard<std::mutex> lk(shared.mu);
                  applyNotify(j, shared.state);
                } else if (t == "pong") {
                  // keep-alive reply
                }
              }
            } else if (n == 0) {
              close(tcp);
              tcp = -1;
              break;
            } else {
              if (errno == EAGAIN || errno == EWOULDBLOCK) break;
              close(tcp);
              tcp = -1;
              break;
            }
          }
        }
        if (tcp >= 0 && !welcomed && now - connectTime > 3.0) {
          close(tcp);
          tcp = -1;
        }
        if (tcp >= 0) {
          flushTx(tcp);
          if (now >= nextPing) {
            nextPing = now + 5.0;
            std::string ping = "{\"t\":\"ping\",\"ts\":" + std::to_string(now) + "}\n";
            ::send(tcp, ping.data(), ping.size(), MSG_NOSIGNAL);
          }
          if (pf.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            close(tcp);
            tcp = -1;
          }
        }
        if (tcp < 0) {
          if (curKind == "exe") {
            lastExeDropSeen = maxBeaconSeen();
            log("exe session dropped; falling back to local CFM/BFM until fresh exe beacon");
          } else if (curKind == "cfm" || curKind == "bfm") {
            localTryIdx++;
          }
          curKind.clear();
          std::lock_guard<std::mutex> lk(shared.mu);
          State& st = shared.state;
          st.connected = false;
          st.source_kind.clear();
          st.notifies.clear();
          st.unread_qq = st.unread_discord = 0;
          nextConnect = now + 0.6;
        }
      }
    }
    if (tcp >= 0) close(tcp);
    if (udp >= 0) close(udp);
  }
};

NetClient::NetClient(Shared& shared, std::string token, std::string manualHost)
    : impl_(new Impl(shared, std::move(token), std::move(manualHost))) {}

NetClient::~NetClient() {
  stop();
  delete impl_;
}

void NetClient::start() { impl_->th = std::thread([this] { impl_->run(); }); }

void NetClient::stop() {
  impl_->stop.store(true);
  if (impl_->th.joinable()) impl_->th.join();
}

void NetClient::requestRediscover() { impl_->rediscover.store(true); }

void NetClient::sendClearNotify() {
  impl_->queue("{\"t\":\"cmd\",\"op\":\"clear_notify\"}\n");
}

void NetClient::sendDemoNotify() {
  impl_->queue("{\"t\":\"cmd\",\"op\":\"demo_notify\",\"app\":\"qq\",\"title\":\"测试消息\",\"body\":\"来自电脑的测试通知\"}\n");
}

}  // namespace bd
