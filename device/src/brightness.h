// BananaDeck — panel brightness control (BananaOS RG DS Plus / RG DS).
//
// Both screens' backlights move together, on a 0..1000 scale (the same unit
// BananaOS keeps in /data/banana/backlight as "<top> <bottom>"). The sysfs
// backlight nodes carry the actual PWM values; writing the text file as well
// keeps the choice when BananaDeck exits back to the system menu.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace bd {

inline int readIntFile(const std::string& path, int fallback = -1) {
  FILE* f = std::fopen(path.c_str(), "r");
  if (!f) return fallback;
  char buf[64] = {0};
  char* end = nullptr;
  long v = -1;
  if (std::fgets(buf, sizeof(buf), f)) v = std::strtol(buf, &end, 10);
  std::fclose(f);
  if (end == buf) return fallback;
  return int(v);
}

inline bool writeIntFile(const std::string& path, int value) {
  FILE* f = std::fopen(path.c_str(), "w");
  if (!f) return false;
  bool ok = std::fprintf(f, "%d\n", value) > 0;
  ok = (std::fclose(f) == 0) && ok;
  return ok;
}

// Current brightness in 0..1000 (average of the two panel backlights).
inline int readBrightness() {
  long sum = 0;
  int n = 0;
  for (int i = 0; i < 2; ++i) {
    std::string dir = "/sys/class/backlight/backlight" + std::to_string(i);
    int maxv = readIntFile(dir + "/max_brightness", -1);
    int cur = readIntFile(dir + "/brightness", -1);
    if (maxv > 0 && cur >= 0) {
      sum += std::lround(double(std::clamp(cur, 0, maxv)) * 1000.0 / double(maxv));
      ++n;
    }
  }
  if (n > 0) return int(std::clamp(sum / n, 0L, 1000L));
  // Fallback: the value BananaOS saved ("<top> <bottom>" in 0..1000).
  FILE* f = std::fopen("/data/banana/backlight", "r");
  if (f) {
    int top = 0, bottom = 0;
    int got = std::fscanf(f, "%d %d", &top, &bottom);
    std::fclose(f);
    if (got >= 1) return std::clamp(top > 0 ? top : bottom, 0, 1000);
  }
  return 280;
}

// Set both panels (and BananaOS's saved value) to `level` in 0..1000.
inline bool writeBrightness(int level) {
  level = std::clamp(level, 0, 1000);
  bool any = false;
  for (int i = 0; i < 2; ++i) {
    std::string dir = "/sys/class/backlight/backlight" + std::to_string(i);
    int maxv = readIntFile(dir + "/max_brightness", -1);
    if (maxv <= 0) continue;
    int val = std::max(1, int(std::lround(double(level) * double(maxv) / 1000.0)));
    if (writeIntFile(dir + "/brightness", std::min(val, maxv))) any = true;
  }
  FILE* f = std::fopen("/data/banana/backlight", "w");
  if (f) {
    std::fprintf(f, "%d %d\n", level, level);
    std::fclose(f);
  }
  return any;
}

}  // namespace bd
