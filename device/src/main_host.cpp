// BananaDeck — host renderer: draws the dual-screen UI to BMP files for review.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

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

static State mockState() {
  State s;
  s.connected = true;
  s.pc_name = "DESKTOP-7K2M9Q";
  s.pc_ip = "192.168.5.19";
  s.pc_port = 47821;
  s.pc_os = "Windows 11";
  s.pc_ver = "1.0.1";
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

int hostDefaultLang() {
#ifdef _WIN32
  int id = int(GetUserDefaultUILanguage() & 0x3FF);
  return id == 0x04 ? LANG_ZH : LANG_EN;
#else
  return LANG_ZH;
#endif
}

int main(int argc, char** argv) {
  std::string fonts = "device/assets/fonts";
  std::string out = "build/shots";
  std::string themeName = "pink";
  std::string themesDir = "";
  std::string langOpt = "";
  bool picker = false;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--theme-picker") picker = true;
    else if (arg == "--fonts" && i + 1 < argc) fonts = argv[++i];
    else if (arg == "--out" && i + 1 < argc) out = argv[++i];
    else if (arg == "--theme" && i + 1 < argc) themeName = argv[++i];
    else if (arg == "--themes-dir" && i + 1 < argc) themesDir = argv[++i];
    else if (arg == "--lang" && i + 1 < argc) langOpt = argv[++i];
  }
  // Language: --lang > BANANADECK_LANG / LANG env > Windows UI language.
  {
    int l = -1;
    if (!langOpt.empty()) l = langFromCode(langOpt);
    if (l < 0) l = detectLangEnv();
    if (l < 0) l = hostDefaultLang();
    setLang(l);
  }
  std::error_code ec;
  std::filesystem::create_directories(out, ec);
  if (ec) {
    std::fprintf(stderr, "cannot create output directory %s: %s\n", out.c_str(),
                 ec.message().c_str());
    return 2;
  }
  theme::initBuiltins();
  if (!themesDir.empty()) theme::loadThemesFromDir(themesDir);
  std::string loadedId;
  if (theme::loadThemeFromPath(themeName, &loadedId)) {
    theme::applyTheme(theme::themeFromName(loadedId));
  } else {
    theme::applyTheme(theme::themeFromName(themeName));
  }
  Canvas c(1024, 1536);
  if (!c.loadFonts(fonts)) {
    std::fprintf(stderr, "failed to load fonts from %s\n", fonts.c_str());
    return 2;
  }
  c.applyThemeFonts(theme::FONTS.latin, theme::FONTS.cjk);
  App app;
  double epochNow = 1797325000.0;
  double now = nowSeconds();
  // seed a pleasant 60-sample network history
  for (int i = 0; i < 59; ++i) {
    double t = double(i) / 59.0;
    double down = (0.55 + 0.35 * std::sin(t * 6.0) + 0.18 * std::sin(t * 15.0 + 1.0) + 0.1 * std::sin(t * 30.0)) * 1024 * 1024;
    double up = (0.03 + 0.02 * std::sin(t * 8.0 + 2.0) + 0.01 * std::sin(t * 21.0)) * 1024 * 1024;
    if (down < 20000) down = 20000;
    if (up < 3000) up = 3000;
    app.addHistory(down, up, 30, 45, 20);
  }
  State st = mockState();
  app.addHistory(st.net_down, st.net_up, st.cpu_pct, st.mem_pct, st.gpu_pct);
  app.ingest(st, now);
  app.page = 0;
  DateTime dt;
  dt.year = 2026; dt.month = 12; dt.day = 15; dt.wday = 2; dt.hour = 21; dt.min = 36; dt.sec = 32;
  bool wroteOk = true;
  auto save = [&](const char* name, int y0, int hh) {
    const std::string path = out + "/" + name;
    if (!writeBmp(path, c.pixels().data(), 1024, hh, y0)) {
      std::fprintf(stderr, "failed to write %s\n", path.c_str());
      wroteOk = false;
    }
  };

  app.draw(c, st, dt, now, epochNow);
  save("top.bmp", 0, 768);
  save("bottom.bmp", 768, 768);
  save("preview.bmp", 0, 1536);

  // connection page while connected
  {
    App appc = app;
    appc.page = 1;
    appc.draw(c, st, dt, now, epochNow);
    save("settings.bmp", 768, 768);
  }

  // connection page while searching
  {
    State s2;
    s2.connected = false;
    s2.beacons = {{"DESKTOP-7K2M9Q", "192.168.5.19", 47821, 0}};
    App app2 = app;
    app2.page = 1;
    app2.draw(c, s2, dt, now, epochNow);
    save("connect.bmp", 768, 768);
    save("top-offline.bmp", 0, 768);
  }

  // Theme picker overlay with theme names and preview images.
  if (picker) {
    App appp = app;
    appp.openThemePicker();
    appp.draw(c, st, dt, now, epochNow);
    save("theme-picker.bmp", 768, 768);
  }
  if (!wroteOk) return 1;
  std::printf("wrote %s/top.bmp bottom.bmp preview.bmp connect.bmp settings.bmp top-offline.bmp\n", out.c_str());
  return 0;
}
