// BananaDeck — small shared helpers (colors, time, UTF-8, formatting).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "i18n.h"

namespace bd {

struct Color {
  uint8_t r = 255, g = 255, b = 255, a = 255;
};

constexpr Color rgb(uint32_t hex, uint8_t a = 255) {
  return Color{uint8_t((hex >> 16) & 0xFF), uint8_t((hex >> 8) & 0xFF), uint8_t(hex & 0xFF), a};
}

// BananaDeck themes (runtime switchable): pink (BananaOS default), blue, black.
// The colour tokens keep the old `theme::TOKEN` spelling so drawing code is
// shared by every palette; applyTheme() rewrites them in place.
namespace theme {
inline Color BG = rgb(0xF3CEC9);
inline Color BG_TOP = rgb(0xF3CEC9);
inline Color BG_BOT = rgb(0xF3CEC9);
inline Color SURFACE = rgb(0xFFF7F4);
inline Color SURFACE2 = rgb(0xF8E3DE);
inline Color SURFACE3 = rgb(0xEAC7C1);
inline Color ACCENT = rgb(0xA5413D);
inline Color ACCENT_SOFT = rgb(0xF1D0CB);
inline Color TEXT = rgb(0x3A2223);
inline Color TEXT_DIM = rgb(0x6B4443);
inline Color TEXT_FAINT = rgb(0x805755);
inline Color LINE = rgb(0xD9A6A0);
inline Color BORDER = rgb(0x4A2B2C);
inline Color SHADOW = rgb(0xB8847E);
inline Color OK = rgb(0x1F7E62);
inline Color BLUE = rgb(0x3F58B5);
inline Color WARN = rgb(0x8A5316);
inline Color ERR = rgb(0xB83E3E);
inline Color QQ = rgb(0x2CA9F7);
inline Color WECHAT = rgb(0x2DCE6A);
inline Color DISCORD = rgb(0x5865F2);
inline Color ON_ACCENT = rgb(0xFFF9F7);

inline int current = 0;
}  // namespace theme

inline Color withAlpha(Color c, int a) {
  c.a = uint8_t(std::clamp(a, 0, 255));
  return c;
}

inline Color mix(Color a, Color b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return Color{uint8_t(std::lround(a.r + (b.r - a.r) * t)),
               uint8_t(std::lround(a.g + (b.g - a.g) * t)),
               uint8_t(std::lround(a.b + (b.b - a.b) * t)),
               uint8_t(std::lround(a.a + (b.a - a.a) * t))};
}

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Decode UTF-8 into code points (invalid bytes become U+FFFD).
inline std::vector<uint32_t> utf8Decode(const std::string& s) {
  std::vector<uint32_t> out;
  size_t i = 0, n = s.size();
  while (i < n) {
    unsigned char c = (unsigned char)s[i];
    uint32_t cp = 0xFFFD;
    size_t len = 1;
    if (c < 0x80) {
      cp = c;
    } else if ((c & 0xE0) == 0xC0 && i + 1 < n) {
      cp = ((c & 0x1F) << 6) | ((unsigned char)s[i + 1] & 0x3F);
      len = 2;
    } else if ((c & 0xF0) == 0xE0 && i + 2 < n) {
      cp = ((c & 0x0F) << 12) | (((unsigned char)s[i + 1] & 0x3F) << 6) |
           ((unsigned char)s[i + 2] & 0x3F);
      len = 3;
    } else if ((c & 0xF8) == 0xF0 && i + 3 < n) {
      cp = ((c & 0x07) << 18) | (((unsigned char)s[i + 1] & 0x3F) << 12) |
           (((unsigned char)s[i + 2] & 0x3F) << 6) | ((unsigned char)s[i + 3] & 0x3F);
      len = 4;
    }
    out.push_back(cp);
    i += len;
  }
  return out;
}

inline std::string utf8Encode(uint32_t cp) {
  std::string s;
  if (cp < 0x80) {
    s.push_back(char(cp));
  } else if (cp < 0x800) {
    s.push_back(char(0xC0 | (cp >> 6)));
    s.push_back(char(0x80 | (cp & 0x3F)));
  } else if (cp < 0x10000) {
    s.push_back(char(0xE0 | (cp >> 12)));
    s.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
    s.push_back(char(0x80 | (cp & 0x3F)));
  } else {
    s.push_back(char(0xF0 | (cp >> 18)));
    s.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
    s.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
    s.push_back(char(0x80 | (cp & 0x3F)));
  }
  return s;
}

inline std::string fmtFloat(double v, int decimals) {
  char buf[64];
  if (!std::isfinite(v)) return "--";
  std::snprintf(buf, sizeof(buf), "%.*f", decimals, v);
  return std::string(buf);
}

inline std::string fmtBytes(uint64_t bytes) {
  double b = double(bytes);
  char buf[64];
  if (b >= 1024.0 * 1024.0 * 1024.0) {
    std::snprintf(buf, sizeof(buf), "%.1f GB", b / (1024.0 * 1024.0 * 1024.0));
  } else if (b >= 1024.0 * 1024.0) {
    std::snprintf(buf, sizeof(buf), "%.0f MB", b / (1024.0 * 1024.0));
  } else if (b >= 1024.0) {
    std::snprintf(buf, sizeof(buf), "%.0f KB", b / 1024.0);
  } else {
    std::snprintf(buf, sizeof(buf), "%.0f B", b);
  }
  return std::string(buf);
}

inline std::string fmtSpeed(double bps) {
  char buf[64];
  if (bps >= 1024.0 * 1024.0) {
    std::snprintf(buf, sizeof(buf), "%.2f MB/s", bps / (1024.0 * 1024.0));
  } else if (bps >= 1024.0) {
    std::snprintf(buf, sizeof(buf), "%.1f KB/s", bps / 1024.0);
  } else {
    std::snprintf(buf, sizeof(buf), "%.0f B/s", bps);
  }
  return std::string(buf);
}

inline std::string fmtUptime(uint64_t sec) {
  uint64_t d = sec / 86400, h = (sec % 86400) / 3600, m = (sec % 3600) / 60;
  char buf[64];
  if (isEn()) {
    if (d > 0) std::snprintf(buf, sizeof(buf), "%llud %lluh", (unsigned long long)d, (unsigned long long)h);
    else if (h > 0) std::snprintf(buf, sizeof(buf), "%lluh %llum", (unsigned long long)h, (unsigned long long)m);
    else std::snprintf(buf, sizeof(buf), "%llum", (unsigned long long)m);
    return std::string(buf);
  }
  if (d > 0) std::snprintf(buf, sizeof(buf), "%llu 天 %llu 小时", (unsigned long long)d, (unsigned long long)h);
  else if (h > 0) std::snprintf(buf, sizeof(buf), "%llu 小时 %llu 分", (unsigned long long)h, (unsigned long long)m);
  else std::snprintf(buf, sizeof(buf), "%llu 分钟", (unsigned long long)m);
  return std::string(buf);
}

struct DateTime {
  int year = 2026, month = 12, day = 15, wday = 2;
  int hour = 0, min = 0, sec = 0;
};

inline DateTime localNow() {
  DateTime d;
  std::time_t t = std::time(nullptr);
  std::tm tmv{};
#ifdef _WIN32
  localtime_s(&tmv, &t);
#else
  localtime_r(&t, &tmv);
#endif
  d.year = tmv.tm_year + 1900;
  d.month = tmv.tm_mon + 1;
  d.day = tmv.tm_mday;
  d.wday = tmv.tm_wday;
  d.hour = tmv.tm_hour;
  d.min = tmv.tm_min;
  d.sec = tmv.tm_sec;
  return d;
}

inline const char* weekdayCN(int wday) {
  static const char* names[] = {"星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"};
  return names[(wday % 7 + 7) % 7];
}

inline const char* weekdayShortEn(int wday) {
  static const char* names[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  return names[(wday % 7 + 7) % 7];
}

inline const char* monthShortEn(int month) {
  static const char* names[] = {"", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int m = month < 1 ? 1 : (month > 12 ? 12 : month);
  return names[m];
}

inline std::string dateText(const DateTime& dt) {
  char buf[96];
  if (isEn()) {
    std::snprintf(buf, sizeof(buf), "%s, %s %d", weekdayShortEn(dt.wday), monthShortEn(dt.month), dt.day);
  } else {
    std::snprintf(buf, sizeof(buf), "%d月%d日 %s", dt.month, dt.day, weekdayCN(dt.wday));
  }
  return std::string(buf);
}

}  // namespace bd
