// BananaDeck — UI review renderer.
//
// Renders the real App drawing code for every reachable screen/state, for
// zh/en and the three current themes. This is a review harness only; it does
// not alter the device/PC builds.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "app.h"
#include "canvas.h"
#include "model.h"

using namespace bd;

static bool writeBmp(const std::string& path, const uint32_t* px, int w, int h, int y0) {
  std::ofstream f(path, std::ios::binary);
  if (!f) return false;
  int rowSize = (w * 3 + 3) & ~3;
  int dataSize = rowSize * h;
  unsigned char hdr[54] = {0};
  hdr[0] = 'B'; hdr[1] = 'M';
  uint32_t fileSize = 54 + dataSize;
  std::memcpy(hdr + 2, &fileSize, 4);
  uint32_t off = 54;
  std::memcpy(hdr + 10, &off, 4);
  uint32_t biSize = 40;
  std::memcpy(hdr + 14, &biSize, 4);
  int32_t iw = w, ih = h;
  std::memcpy(hdr + 18, &iw, 4);
  std::memcpy(hdr + 22, &ih, 4);
  uint16_t planes = 1, bpp = 24;
  std::memcpy(hdr + 26, &planes, 2);
  std::memcpy(hdr + 28, &bpp, 2);
  uint32_t imgSize = dataSize;
  std::memcpy(hdr + 34, &imgSize, 4);
  f.write(reinterpret_cast<char*>(hdr), 54);
  std::vector<unsigned char> row(size_t(rowSize), 0);
  for (int y = h - 1; y >= 0; --y) {
    const uint32_t* src = px + size_t(y0 + y) * size_t(w);
    for (int x = 0; x < w; ++x) {
      uint32_t v = src[x];
      row[size_t(x) * 3 + 0] = uint8_t(v & 0xFF);
      row[size_t(x) * 3 + 1] = uint8_t((v >> 8) & 0xFF);
      row[size_t(x) * 3 + 2] = uint8_t((v >> 16) & 0xFF);
    }
    f.write(reinterpret_cast<char*>(row.data()), rowSize);
  }
  return true;
}

static State connectedState() {
  State s;
  s.connected = true;
  s.pc_name = "DESKTOP-7K2M9Q";
  s.pc_ip = "192.168.5.19";
  s.pc_port = 47821;
  s.pc_os = "Windows 11";
  s.pc_ver = "1.0.0";
  s.cpu_pct = 34.0;
  s.has_cpu_pct = true;
  s.cores = {22, 31, 40, 28, 46, 35, 27, 38, 30, 44, 25, 33};
  s.cpu_temp = 58.0;
  s.has_cpu_temp = true;
  s.cpu_freq = 3.68;
  s.has_cpu_freq = true;
  s.cpu_name = "AMD Ryzen 7 5800X 8-Core";
  s.mem_pct = 46.0;
  s.has_mem = true;
  s.mem_total = 32ull * 1024 * 1024 * 1024;
  s.mem_used = uint64_t(s.mem_total * 0.46);
  s.gpu_name = "NVIDIA GeForce RTX 3060 Ti";
  s.gpu_pct = 23.0;
  s.has_gpu_pct = true;
  s.gpu_temp = 42.0;
  s.has_gpu_temp = true;
  s.gpu_mem_pct = 27.0;
  s.has_gpu_mem = true;
  s.gpu_total = 8ull * 1024 * 1024 * 1024;
  s.gpu_used = uint64_t(s.gpu_total * 0.27);
  s.net_down = 1.25 * 1024 * 1024;
  s.net_up = 68.0 * 1024;
  s.has_net = true;
  s.sys_host = "DESKTOP-7K2M9Q";
  s.sys_os = "Windows 11";
  s.sys_fg = "chrome.exe · 哔哩哔哩 (゜-゜)つロ 干杯~";
  s.uptime = 3 * 3600 + 12 * 60 + 45;
  s.has_batt = true;
  s.batt_pct = 76;
  s.batt_charging = false;
  s.batt_full = false;
  s.unread_qq = 1;
  s.unread_wechat = 2;
  s.unread_discord = 1;
  double base = 1797325000.0;
  s.notifies = {
      {4, "discord", "Rust 开黑群", "Alex：今晚 10 点 Rust wipe，上号吗？", base - 12},
      {3, "wechat", "老婆", "下班顺路带瓶牛奶，家里没了", base - 95},
      {2, "qq", "开黑小队(4)", "阿杰：今晚 9 点来不来？就差你一个了", base - 240},
  };
  s.last_notify_id = 4;
  return s;
}

static State waitingState() {
  State s;
  // The handheld's own battery is local and present in every connection state.
  s.has_batt = true;
  s.batt_pct = 76;
  return s;
}

static State deniedState() {
  State s = waitingState();
  s.denied = true;
  return s;
}

static void seedHistory(App& app) {
  for (int i = 0; i < 59; ++i) {
    double t = double(i) / 59.0;
    double down =
        (0.55 + 0.35 * std::sin(t * 6.0) + 0.18 * std::sin(t * 15.0 + 1.0) +
         0.1 * std::sin(t * 30.0)) *
        1024 * 1024;
    double up =
        (0.03 + 0.02 * std::sin(t * 8.0 + 2.0) + 0.01 * std::sin(t * 21.0)) *
        1024 * 1024;
    if (down < 20000) down = 20000;
    if (up < 3000) up = 3000;
    app.addHistory(down, up, 30, 45, 20);
  }
}

int main(int argc, char** argv) {
  std::string fonts = "device/assets/fonts";
  std::string out = "ui-review/screens";
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--fonts") fonts = argv[++i];
    else if (std::string(argv[i]) == "--out") out = argv[++i];
  }

  Canvas c(1024, 1536);
  if (!c.loadFonts(fonts)) {
    std::fprintf(stderr, "failed to load fonts from %s\n", fonts.c_str());
    return 2;
  }

  const double epochNow = 1797325000.0;
  const double now = 1000.0;  // deterministic animation phase
  DateTime dt;
  dt.year = 2026; dt.month = 12; dt.day = 15; dt.wday = 2;
  dt.hour = 21; dt.min = 36; dt.sec = 32;

  const char* langs[] = {"zh", "en"};
  const char* themes[] = {"pink", "blue", "black"};
  int total = 0;

  for (const char* lang : langs) {
    setLang(std::strcmp(lang, "en") == 0 ? LANG_EN : LANG_ZH);
    for (const char* themeName : themes) {
      theme::applyTheme(theme::themeFromName(themeName));
      std::string dir = out + "/" + lang + "/" + themeName;
      std::error_code ec;
      std::filesystem::create_directories(dir, ec);
      if (ec) {
        std::fprintf(stderr, "cannot create %s: %s\n", dir.c_str(), ec.message().c_str());
        return 3;
      }
      auto savePanel = [&](const std::string& id, int y0, int h) {
        writeBmp(dir + "/" + id + ".bmp", c.pixels().data(), 1024, h, y0);
        ++total;
      };
      auto saveBoth = [&](const std::string& id) {
        writeBmp(dir + "/" + id + ".bmp", c.pixels().data(), 1024, 1536, 0);
        ++total;
      };

      App app;
      seedHistory(app);
      State base = connectedState();
      app.ingest(base, now);
      app.flashUntil = 0.0;  // steady state, not the new-notification flash
      app.page = 0;
      app.draw(c, base, dt, now, epochNow);
      savePanel("top_connected_notifications", 0, 768);
      savePanel("bottom_overview_connected", 768, 768);
      saveBoth("preview_connected");

      // Top, connected, empty inbox.
      State empty = base;
      empty.notifies.clear();
      empty.unread_qq = empty.unread_wechat = empty.unread_discord = 0;
      empty.last_notify_id = 0;
      app.page = 0;
      app.draw(c, empty, dt, now, epochNow);
      savePanel("top_connected_empty", 0, 768);

      // Top, newest notification flash (border accent, lasts 4 s).
      app.flashUntil = now + 2.0;
      app.draw(c, base, dt, now, epochNow);
      savePanel("top_new_notification", 0, 768);
      app.flashUntil = 0.0;

      // Top, searching.
      State waiting = waitingState();
      app.page = 0;
      app.draw(c, waiting, dt, now, epochNow);
      savePanel("top_searching", 0, 768);

      // Top, pairing denied.
      State denied = deniedState();
      app.draw(c, denied, dt, now, epochNow);
      savePanel("top_pairing_required", 0, 768);

      // Overview, initial offline (no metrics yet).
      app.page = 0;
      app.draw(c, waiting, dt, now, epochNow);
      savePanel("bottom_overview_offline", 768, 768);

      // Overview, disconnected after a session (old metrics are still in State).
      State stale = base;
      stale.connected = false;
      stale.notifies.clear();
      stale.unread_qq = stale.unread_wechat = stale.unread_discord = 0;
      app.draw(c, stale, dt, now, epochNow);
      savePanel("bottom_overview_offline_retained", 768, 768);

      // Connection page, connected.
      app.page = 1;
      app.draw(c, base, dt, now, epochNow);
      savePanel("bottom_connect_connected", 768, 768);
      saveBoth("preview_connect_connected");

      // Connection page, saw one PC.
      State searching = waitingState();
      searching.beacons = {{"DESKTOP-7K2M9Q", "192.168.5.19", 47821, now}};
      app.draw(c, searching, dt, now, epochNow);
      savePanel("bottom_connect_searching_beacon", 768, 768);
      saveBoth("preview_connect_searching");

      // Connection page, saw two PCs (list caps at two rows).
      State two = waitingState();
      two.beacons = {{"DESKTOP-7K2M9Q", "192.168.5.19", 47821, now},
                     {"WORKSTATION-01", "192.168.5.42", 47821, now}};
      app.page = 1;
      app.draw(c, two, dt, now, epochNow);
      savePanel("bottom_connect_two_beacons", 768, 768);

      // Connection page, searching, nothing discovered yet.
      app.page = 1;
      app.draw(c, waiting, dt, now, epochNow);
      savePanel("bottom_connect_searching_empty", 768, 768);

      // Connection page, pairing code rejected.
      app.page = 1;
      app.draw(c, denied, dt, now, epochNow);
      savePanel("bottom_connect_pairing_required", 768, 768);

      // Brightness OSD over the connected overview.
      app.page = 0;
      app.showBrightness(600, now);
      app.draw(c, base, dt, now, epochNow);
      savePanel("bottom_brightness_osd", 768, 768);
      app.showBrightness(0, -100.0);
    }
  }

  std::printf("wrote %d review panels to %s\n", total, out.c_str());
  return 0;
}
