// BananaDeck — BananaOS device entry (RG DS Plus: two 1024x768 DSI panels;
// RG DS: two 640x480 DSI panels, same 1024x768 logical layout scaled by drm.cpp).
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "app.h"
#include "brightness.h"
#include "canvas.h"
#include "drm.h"
#include "input.h"
#include "model.h"
#include "net.h"
#include "ui_kit.h"

using namespace bd;

namespace {

std::string readTrim(const std::string& path) {
  FILE* f = std::fopen(path.c_str(), "r");
  if (!f) return "";
  char buf[256] = {0};
  if (!std::fgets(buf, sizeof(buf), f)) buf[0] = 0;
  std::fclose(f);
  std::string s(buf);
  while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
  return s;
}

void logf(const char* fmt, ...) {
  std::fprintf(stderr, "[bananadeck] ");
  va_list ap;
  va_start(ap, fmt);
  std::vfprintf(stderr, fmt, ap);
  va_end(ap);
  std::fprintf(stderr, "\n");
  std::fflush(stderr);
}

std::string exeDir() {
  char buf[4096] = {0};
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) return ".";
  std::string p(buf, size_t(n));
  size_t slash = p.find_last_of('/');
  return slash == std::string::npos ? "." : p.substr(0, slash);
}

bool fileExists(const std::string& p) {
  return access(p.c_str(), R_OK) == 0;
}

struct BatteryInfo {
  bool ok = false;
  int pct = 0;
  bool charging = false;
  bool full = false;
};

// Reads the handheld's own battery from sysfs (/sys/class/power_supply/*/type == "Battery").
BatteryInfo readBattery() {
  BatteryInfo b;
  const char* base = "/sys/class/power_supply";
  DIR* d = opendir(base);
  if (!d) return b;
  while (struct dirent* e = readdir(d)) {
    if (e->d_name[0] == '.') continue;
    std::string dir = std::string(base) + "/" + e->d_name;
    if (readTrim(dir + "/type") != "Battery") continue;
    std::string present = readTrim(dir + "/present");
    if (!present.empty() && present != "1") continue;
    std::string cap = readTrim(dir + "/capacity");
    if (cap.empty()) continue;
    int pct = std::atoi(cap.c_str());
    if (pct < 0 || pct > 100) pct = std::clamp(pct, 0, 100);
    std::string status = readTrim(dir + "/status");
    b.ok = true;
    b.pct = pct;
    b.full = status == "Full";
    b.charging = status == "Charging";
    break;
  }
  closedir(d);
  return b;
}

void saveTheme(const std::string& dataRoot) {
  std::string path = dataRoot + "/theme.txt";
  FILE* f = std::fopen(path.c_str(), "w");
  if (f) {
    std::fprintf(f, "%s\n", theme::currentName());
    std::fclose(f);
  }
}

bool hasFonts(const std::string& dir) {
  return fileExists(dir + "/fusion-pixel-12px-proportional-zh_hans.ttf") || fileExists(dir + "/wqy-microhei.ttc");
}

// QA helper: dump a region of the canvas as a 24-bit BMP (rows top-down).
bool writeBmp(const std::string& path, const uint32_t* px, int w, int y0, int h) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  const int stride = (w * 3 + 3) & ~3;
  const uint32_t dataSize = uint32_t(stride) * uint32_t(h);
  uint8_t hdr[54] = {0};
  hdr[0] = 'B'; hdr[1] = 'M';
  uint32_t fileSize = 54 + dataSize;
  std::memcpy(hdr + 2, &fileSize, 4);
  uint32_t off = 54;
  std::memcpy(hdr + 10, &off, 4);
  uint32_t biSize = 40;
  std::memcpy(hdr + 14, &biSize, 4);
  int32_t bw = w, bh = -h;  // negative height = top-down
  std::memcpy(hdr + 18, &bw, 4);
  std::memcpy(hdr + 22, &bh, 4);
  uint16_t planes = 1, bpp = 24;
  std::memcpy(hdr + 26, &planes, 2);
  std::memcpy(hdr + 28, &bpp, 2);
  std::memcpy(hdr + 34, &dataSize, 4);
  std::fwrite(hdr, 1, 54, f);
  uint8_t* row = static_cast<uint8_t*>(std::malloc(size_t(stride)));
  if (!row) {
    std::fclose(f);
    return false;
  }
  for (int y = 0; y < h; ++y) {
    const uint32_t* src = px + size_t(y0 + y) * size_t(w);
    for (int x = 0; x < w; ++x) {
      uint32_t c = src[x];
      row[x * 3 + 0] = uint8_t(c & 0xFF);
      row[x * 3 + 1] = uint8_t((c >> 8) & 0xFF);
      row[x * 3 + 2] = uint8_t((c >> 16) & 0xFF);
    }
    for (int x = w * 3; x < stride; ++x) row[x] = 0;
    std::fwrite(row, 1, size_t(stride), f);
  }
  std::free(row);
  std::fclose(f);
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  bool probe = false;
  int probeSec = 8;
  std::string dumpDir;
  double dumpEvery = 0.0;
  bool pickerProbe = false;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--probe") probe = true;
    else if (a == "--picker") pickerProbe = true;
    else if (a == "--seconds" && i + 1 < argc) probeSec = std::atoi(argv[++i]);
    else if (a == "--dump" && i + 1 < argc) { dumpDir = argv[++i]; if (dumpEvery <= 0.0) dumpEvery = 2.0; }
    else if (a == "--dump-every" && i + 1 < argc) dumpEvery = std::atof(argv[++i]);
  }
  setvbuf(stdout, nullptr, _IONBF, 0);
  setvbuf(stderr, nullptr, _IONBF, 0);

  std::string root = exeDir();
  std::string fonts = root + "/../assets/fonts";
  if (const char* e = std::getenv("BANANADECK_FONTS")) fonts = e;
  if (!hasFonts(fonts)) {
    // Ports / dev fallback: <project>/device/assets/fonts or ./assets/fonts
    const char* candidates[] = {
        "assets/fonts",
        "../assets/fonts",
        "device/assets/fonts",
    };
    for (const char* c : candidates) {
      if (hasFonts(c)) {
        fonts = c;
        break;
      }
    }
  }

  Canvas canvas(1024, 1536);
  // UI language: BANANADECK_LANG override -> BananaOS settings.conf -> LANG -> Chinese.
  {
    int l = detectLangEnv();
    if (l < 0) l = detectLangSettingsFile("/data/banana/settings.conf");
    if (l < 0) l = LANG_ZH;
    setLang(l);
    logf("lang: %s", langName());
  }
  if (!canvas.loadFonts(fonts)) {
    logf("cannot load fonts in %s", fonts.c_str());
    return 2;
  }
  logf("fonts: %s", fonts.c_str());

  std::string dataRoot = "/data/BananaDeck";
  if (const char* r = std::getenv("BANANADECK_ROOT")) dataRoot = r;
  theme::initBuiltins();
  int customCount = theme::loadThemesFromDir(dataRoot + "/themes");
  if (customCount > 0) logf("loaded %d custom theme(s) from %s/themes", customCount, dataRoot.c_str());
  theme::applyTheme(theme::themeFromName(readTrim(dataRoot + "/theme.txt")));
  canvas.applyThemeFonts(theme::FONTS.latin, theme::FONTS.cjk);
  logf("theme: %s", theme::currentName());

  Display display;
  // In --probe mode display is optional (DRM master belongs to banana-ui when run over SSH).
  if (!probe && !display.init(1024, 768)) {
    logf("display init failed");
    return 1;
  }

  InputDevice input;
  if (!probe && !input.init()) {
    logf("no input devices, continuing read-only");
  }

  Shared shared;
  std::string token;
  if (const char* t = std::getenv("BANANADECK_TOKEN")) token = t;
  else token = readTrim(dataRoot + "/token.txt");
  std::string manualHost;
  if (const char* h = std::getenv("BANANADECK_HOST")) manualHost = h;
  else manualHost = readTrim(dataRoot + "/host.txt");
  logf("token=%s host=%s", token.empty() ? "(none)" : "(set)", manualHost.empty() ? "(auto)" : manualHost.c_str());

  NetClient net(shared, token, manualHost);
  net.start();
  logf("started: proto=1 layout=1024x768x2 (auto-scaled to panel size) mode=%s", probe ? "probe" : "live");

  App app;
  if (pickerProbe) {
    app.openThemePicker();
    logf("theme picker: open (probe)");
  }
  auto applyThemeIndex = [&](int index) {
    const int n = theme::count();
    if (n <= 0) return;
    const int id = ((index % n) + n) % n;
    theme::applyTheme(id);
    canvas.applyThemeFonts(theme::FONTS.latin, theme::FONTS.cjk);
    app.invalidateBackground();
    saveTheme(dataRoot);
    logf("theme: %s", theme::currentName());
  };
  double lastStateTs = -1.0;
  bool running = true;
  double probeEnd = probe ? (nowSeconds() + probeSec) : 0.0;
  int probeFrames = 0;
  double probeDraw = 0.0;
  bool wasConnected = false;
  std::string wasPc;
  int lastNotifies = 0;
  double lastDump = -1e9;
  double lastBattPoll = -1e9;
  double lastThemeFilePoll = -1e9;
  std::string lastThemeFileSeen = readTrim(dataRoot + "/theme.txt");
  int page = 0;
  // Brightness (0..1000): the volume keys adjust it while BananaDeck runs.
  int brightness = readBrightness();
  double brightRepeatUp = 0.0, brightRepeatDown = 0.0;
  while (running) {
    Input in;
    if (!probe) input.poll(in);
    if (probe && nowSeconds() >= probeEnd) break;

    // SELECT / the footer theme button opens a secondary theme picker. While
    // it is open SELECT (or the arrow keys) previews the next theme; A confirms
    // and B cancels.
    if (in.pressed[PAD_SELECT]) {
      if (!app.themePickerOpen) {
        app.openThemePicker();
        logf("theme picker: open");
      } else {
        app.moveThemePicker(1);
      }
    }

    if (app.themePickerOpen) {
      // 2x3 grid: LEFT/RIGHT move within a row, UP/DOWN move a whole row and
      // wrap between pages, matching the on-screen layout.
      if (in.pressed[PAD_LEFT]) app.moveThemePickerGrid(-1, 0);
      if (in.pressed[PAD_RIGHT]) app.moveThemePickerGrid(1, 0);
      if (in.pressed[PAD_UP]) app.moveThemePickerGrid(0, -1);
      if (in.pressed[PAD_DOWN]) app.moveThemePickerGrid(0, 1);
      if (in.pressed[PAD_A]) {
        applyThemeIndex(app.themePickerSelection());
        app.closeThemePicker();
        logf("theme picker: apply");
      } else if (in.pressed[PAD_B]) {
        app.closeThemePicker();
        logf("theme picker: cancel");
      }
      if (in.tap) {
        logf("tap %.0f,%.0f (picker)", in.tapX, in.tapY);
        const int picked = app.themePickerTap(int(in.tapX), int(in.tapY));
        if (picked >= 0) {
          applyThemeIndex(picked);
          logf("theme picker: apply tap -> %d", picked);
        } else {
          logf("theme picker: cancel tap");
        }
        app.closeThemePicker();
      }
    } else {
      if (in.pressed[PAD_B]) {
        if (app.page != 0) {
          app.page = 0;
          logf("key B: back to overview");
        } else {
          logf("key B: exit");
          running = false;
        }
      }
      if (in.pressed[PAD_START] || in.pressed[PAD_QUIT]) {
        logf("key %s: exit", in.pressed[PAD_START] ? "START" : "MODE");
        running = false;
      }
      if (in.pressed[PAD_A] || in.pressed[PAD_L1] || in.pressed[PAD_R1]) {
        app.page = app.page == 0 ? 1 : 0;
        logf("key %s: page -> %d", in.pressed[PAD_A] ? "A" : (in.pressed[PAD_L1] ? "L1" : "R1"), app.page);
      }
      if (in.pressed[PAD_X]) {
        net.requestRediscover();
        logf("key X: rediscover");
      }
      if (in.pressed[PAD_Y]) {
        net.sendClearNotify();
        std::lock_guard<std::mutex> lk(shared.mu);
        shared.state.notifies.clear();
        shared.state.unread_qq = shared.state.unread_discord = 0;
        shared.state.last_notify_id = 0;
        logf("key Y: clear notifications");
      }
      if (in.tap) {
        // Footer controls share the exact same geometry as App::drawFooter.
        logf("tap %.0f,%.0f", in.tapX, in.tapY);
        const int fy = bd::ui::FooterY;
        const int btn0 = bd::ui::Margin;
        const int btn1 = btn0 + bd::ui::ButtonW + bd::ui::ButtonGap;
        const int btn2 = btn1 + bd::ui::ButtonW + bd::ui::ButtonGap;
        if (in.tapY >= fy - 4 && in.tapY <= fy + bd::ui::ButtonH + 8) {
          if (in.tapX >= btn0 && in.tapX <= btn0 + bd::ui::ButtonW) {
            if (app.page != 0) logf("tap: page -> 0");
            app.page = 0;
          } else if (in.tapX >= btn1 && in.tapX <= btn1 + bd::ui::ButtonW) {
            if (app.page != 1) logf("tap: page -> 1");
            app.page = 1;
          } else if (in.tapX >= btn2 &&
                     in.tapX <= btn2 + bd::ui::themeButtonWidth(canvas, theme::currentLabel())) {
            app.openThemePicker();
            logf("theme picker: open (tap)");
          }
        }
      }
    }
    if (app.page != page) {
      page = app.page;
    }

    double now = nowSeconds();
    // Volume keys -> brightness (hold to repeat).
    {
      auto nudge = [&](int delta) {
        int next = std::clamp(brightness + delta, 30, 1000);
        if (next == brightness) return;
        brightness = next;
        writeBrightness(brightness);
        app.showBrightness(brightness, now);
        logf("brightness: %d/1000 (volume keys)", brightness);
      };
      const int step = 50;
      if (in.pressed[PAD_VOLUP]) {
        nudge(step);
        brightRepeatUp = now + 0.45;
      } else if (in.down[PAD_VOLUP] && now >= brightRepeatUp) {
        nudge(step);
        brightRepeatUp = now + 0.12;
      }
      if (in.pressed[PAD_VOLDOWN]) {
        nudge(-step);
        brightRepeatDown = now + 0.45;
      } else if (in.down[PAD_VOLDOWN] && now >= brightRepeatDown) {
        nudge(-step);
        brightRepeatDown = now + 0.12;
      }
    }
    if (now - lastBattPoll >= 1.0) {
      lastBattPoll = now;
      BatteryInfo b = readBattery();
      std::lock_guard<std::mutex> lk(shared.mu);
      shared.state.has_batt = b.ok;
      shared.state.batt_pct = b.pct;
      shared.state.batt_charging = b.charging;
      shared.state.batt_full = b.full;
    }
    if (now - lastThemeFilePoll >= 1.0) {
      lastThemeFilePoll = now;
      if (!app.themePickerOpen) {
        std::string tf = readTrim(dataRoot + "/theme.txt");
        if (!tf.empty() && tf != lastThemeFileSeen) {
          lastThemeFileSeen = tf;
          const auto& allT = theme::all();
          for (size_t i = 0; i < allT.size(); ++i) {
            if (allT[i].id == tf) {
              applyThemeIndex(int(i));
              logf("web theme hot-applied: %s", tf.c_str());
              break;
            }
          }
        } else if (tf != lastThemeFileSeen) {
          lastThemeFileSeen = tf;
        }
      }
    }
    State snap = shared.snapshot();
    if (snap.connected != wasConnected || (snap.connected && snap.pc_name != wasPc)) {
      wasConnected = snap.connected;
      wasPc = snap.pc_name;
      if (snap.connected) logf("pc connected: %s (%s:%d)", snap.pc_name.c_str(), snap.pc_ip.c_str(), snap.pc_port);
      else logf("pc disconnected");
    }
    if (int(snap.notifies.size()) != lastNotifies) {
      if (!snap.notifies.empty() && int(snap.notifies.size()) > lastNotifies) {
        const Notify& n = snap.notifies.front();
        logf("notify [%s] %s | %s", n.app.c_str(), n.title.c_str(), n.body.c_str());
      }
      lastNotifies = int(snap.notifies.size());
    }
    if (snap.last_state_time != lastStateTs) {
      lastStateTs = snap.last_state_time;
      app.ingest(snap, now);
    }
    double epoch = double(std::time(nullptr));
    DateTime dt = localNow();
    double drawT0 = nowSeconds();
    app.draw(canvas, snap, dt, now, epoch);
    if (probe) {
      probeFrames++;
      probeDraw += nowSeconds() - drawT0;
      static double lastPrint = -1.0;
      if (snap.last_state_time != lastPrint) {
        lastPrint = snap.last_state_time;
        std::printf("[probe] conn=%d src=%s pc=%s cpu=%.0f mem=%.0f gpu=%.0f notifies=%zu unread=%d/%d batt=%d\n",
                    snap.connected ? 1 : 0, snap.source_kind.c_str(), snap.pc_name.c_str(), snap.cpu_pct, snap.mem_pct,
                    snap.has_gpu_pct ? snap.gpu_pct : -1.0, snap.notifies.size(), snap.unread_qq,
                    snap.unread_discord, snap.has_batt ? snap.batt_pct : -1);
      }
    } else {
      display.present(canvas.pixels().data(), 1024, 1536);
    }
    if (!dumpDir.empty() && now - lastDump >= dumpEvery) {
      lastDump = now;
      writeBmp(dumpDir + "/top.bmp", canvas.pixels().data(), 1024, 0, 768);
      writeBmp(dumpDir + "/bottom.bmp", canvas.pixels().data(), 1024, 768, 768);
      logf("dumped frame: page=%d conn=%d", app.page, snap.connected ? 1 : 0);
    }

    double spent = nowSeconds() - now;
    if (!probe) {
      double waitS = 0.085 - spent;
      if (waitS > 0.0) usleep(useconds_t(waitS * 1e6));
    } else {
      double waitS = 0.2 - spent;
      if (waitS > 0.0) usleep(useconds_t(waitS * 1e6));
    }
  }

  if (probe) {
    std::printf("[probe] frames=%d avg_draw=%.1fms final conn=%d pc=%s\n", probeFrames,
                probeFrames ? probeDraw * 1000.0 / probeFrames : 0.0,
                shared.snapshot().connected ? 1 : 0, shared.snapshot().pc_name.c_str());
  } else {
    logf("exit clean");
  }
  net.stop();
  display.shutdown();
  return 0;
}
