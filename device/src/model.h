// BananaDeck — shared state between the network/input threads and the UI.
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace bd {

struct Notify {
  int id = 0;
  std::string app;  // "qq" | "discord" | "other"
  std::string title;
  std::string body;
  double ts = 0.0;
};

struct Beacon {
  std::string name, ip;
  int port = 0;
  double seenAt = 0.0;
};

struct State {
  bool connected = false;
  std::string source_kind;  // "exe" (PC agent), "cfm" (CFM embedded), "bfm" (BFM embedded)
  bool denied = false;
  std::string pc_name, pc_ip, pc_os, pc_ver;
  int pc_port = 0;
  std::string device_ip;

  double cpu_pct = 0.0;
  bool has_cpu_pct = false;
  std::vector<double> cores;
  double cpu_temp = 0.0;
  bool has_cpu_temp = false;
  double cpu_freq = 0.0;
  bool has_cpu_freq = false;
  std::string cpu_name;

  double mem_pct = 0.0;
  uint64_t mem_used = 0, mem_total = 0;
  bool has_mem = false;

  std::string gpu_name;
  double gpu_pct = 0.0;
  bool has_gpu_pct = false;
  double gpu_temp = 0.0;
  bool has_gpu_temp = false;
  double gpu_mem_pct = 0.0;
  bool has_gpu_mem = false;
  uint64_t gpu_used = 0, gpu_total = 0;

  double net_down = 0.0, net_up = 0.0;
  bool has_net = false;

  std::string sys_host, sys_os, sys_fg;
  uint64_t uptime = 0;

  // Handheld battery (read locally from /sys/class/power_supply, not from the PC).
  bool has_batt = false;
  int batt_pct = 0;
  bool batt_charging = false;
  bool batt_full = false;

  std::vector<Notify> notifies;  // newest first
  int unread_qq = 0, unread_discord = 0;
  int last_notify_id = 0;

  std::vector<Beacon> beacons;
  double last_state_time = 0.0;
};

struct Shared {
  std::mutex mu;
  State state;
  // Local history is only touched by the UI thread.
  std::deque<double> downHist;
  std::deque<double> upHist;
  std::deque<double> cpuHist;
  std::deque<double> memHist;
  std::deque<double> gpuHist;

  State snapshot() {
    std::lock_guard<std::mutex> lk(mu);
    return state;
  }
};

inline double nowSeconds() {
#ifdef _WIN32
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
#else
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return double(ts.tv_sec) + double(ts.tv_nsec) / 1e9;
#endif
}

}  // namespace bd
