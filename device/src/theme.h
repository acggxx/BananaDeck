// BananaDeck — custom theme registry & JSON loader (Schema v1).
#pragma once

#include <string>
#include <vector>

#include "util.h"

namespace bd {

struct ThemeColors {
  Color bg = rgb(0xF3CEC9);
  Color bg_top = rgb(0xF3CEC9);
  Color bg_bot = rgb(0xF3CEC9);
  Color surface = rgb(0xFFF7F4);
  Color surface2 = rgb(0xF8E3DE);
  Color surface3 = rgb(0xEAC7C1);
  Color accent = rgb(0xA5413D);
  Color accent_soft = rgb(0xF1D0CB);
  Color text = rgb(0x3A2223);
  Color text_dim = rgb(0x6B4443);
  Color text_faint = rgb(0x805755);
  Color line = rgb(0xD9A6A0);
  Color border = rgb(0x4A2B2C);
  Color shadow = rgb(0xB8847E);
  Color ok = rgb(0x1F7E62);
  Color blue = rgb(0x3F58B5);
  Color warn = rgb(0x8A5316);
  Color err = rgb(0xB83E3E);
  Color qq = rgb(0x2CA9F7);
  Color wechat = rgb(0x2DCE6A);
  Color discord = rgb(0x5865F2);
  Color on_accent = rgb(0xFFF9F7);
};

struct ThemeStyle {
  int radius = 0;            // 0 = square pixel-grid (built-in look), 1..24 rounded
  int borderWidth = 2;       // 0..6
  int shadowOffset = 2;      // 0..12 (2 matches the built-in 2px pixel shadow)
  bool shadowEnabled = true;
  int accentBarHeight = 4;   // 0..12 (4 matches the built-in card top bar)
};

struct ThemeBackground {
  std::string type = "solid";  // "solid" | "gradient" | "image"
  std::string topImage;        // resolved path for top panel (1024x768)
  std::string bottomImage;     // resolved path for bottom panel (1024x768)
  float dim = 0.0f;            // 0.0..0.9 dark scrim over image
};

struct ThemeFonts {
  std::string latin;  // optional custom Latin TTF path
  std::string cjk;    // optional custom CJK TTF/TTC path
};

struct WidgetSpec {
  std::string type;   // "cpu" | "mem" | "gpu" | "net" | "sys"
  std::string style;  // cpu/mem/gpu: "gauge" (default) | "bar"; net/sys ignore it
  bool visible = true;
  int x = 0, y = 0, w = 0, h = 0;  // relative to the bottom panel (1024x768)
};

struct ThemeLayout {
  std::string topPreset = "split";  // "split" | "clock_center"
  bool topShowClock = true;
  bool topShowStatus = true;
  bool topShowMessages = true;

  std::string bottomPreset = "default";  // "default" | "no_gpu"
  std::vector<WidgetSpec> bottomWidgets; // if non-empty, overrides bottomPreset
};

struct ThemeDef {
  std::string id;
  std::string version = "1.0.0";
  std::string nameZh;
  std::string nameEn;
  std::string author;
  std::string description;
  std::string previewPath;  // optional <theme>/preview.png used by the theme picker
  bool builtin = false;

  ThemeColors colors;
  ThemeStyle style;
  ThemeBackground bg;
  ThemeFonts fonts;
  ThemeLayout layout;
};

namespace theme {

// Active theme style, background, fonts and layout (updated by applyTheme).
inline ThemeStyle STYLE;
inline ThemeBackground BG_CFG;
inline ThemeFonts FONTS;
inline ThemeLayout LAYOUT;

// Register built-in themes (pink, blue, black). Safe to call multiple times.
void initBuiltins();

// Scan a directory (e.g. /data/BananaDeck/themes) for <id>/theme.json and <id>.json.
// Returns number of custom themes loaded.
int loadThemesFromDir(const std::string& dir);

// Load a single theme from a directory (containing theme.json) or a .json file.
// If loaded (or already present), writes its id to outId (if non-null) and returns true.
bool loadThemeFromPath(const std::string& path, std::string* outId = nullptr);

const std::vector<ThemeDef>& all();
const ThemeDef& currentDef();
int count();

int themeFromName(const std::string& name);
void applyTheme(int id);
int nextTheme();
const char* currentName();
const char* currentLabel();

}  // namespace theme
}  // namespace bd
