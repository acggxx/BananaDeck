// BananaDeck — custom theme registry & JSON loader implementation.
#include "theme.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

#include "json.h"

namespace bd {
namespace theme {

namespace {

std::vector<ThemeDef> gThemes;
bool gInited = false;

ThemeColors makePinkColors() {
  ThemeColors c;
  c.bg = rgb(0xF3CEC9); c.bg_top = c.bg; c.bg_bot = c.bg;
  c.surface = rgb(0xFFF7F4); c.surface2 = rgb(0xF8E3DE); c.surface3 = rgb(0xEAC7C1);
  c.accent = rgb(0xA5413D); c.accent_soft = rgb(0xF1D0CB);
  c.text = rgb(0x3A2223); c.text_dim = rgb(0x6B4443); c.text_faint = rgb(0x805755);
  c.line = rgb(0xD9A6A0); c.border = rgb(0x4A2B2C); c.shadow = rgb(0xB8847E);
  c.ok = rgb(0x1F7E62); c.blue = rgb(0x3F58B5); c.warn = rgb(0x8A5316); c.err = rgb(0xB83E3E);
  c.qq = rgb(0x2CA9F7); c.wechat = rgb(0x2DCE6A); c.discord = rgb(0x5865F2); c.on_accent = rgb(0xFFF9F7);
  return c;
}

ThemeColors makeBlueColors() {
  ThemeColors c;
  c.bg = rgb(0x080B1A); c.bg_top = c.bg; c.bg_bot = c.bg;
  c.surface = rgb(0x121931); c.surface2 = rgb(0x1A2346); c.surface3 = rgb(0x26325E);
  c.accent = rgb(0x6E86FF); c.accent_soft = rgb(0x1E2A57);
  c.text = rgb(0xF4F6FF); c.text_dim = rgb(0xC0CBEA); c.text_faint = rgb(0x98A6CC);
  c.line = rgb(0x33406F); c.border = rgb(0x4A5B9E); c.shadow = rgb(0x04060F);
  c.ok = rgb(0x4ECBA1); c.blue = rgb(0x7F97F5); c.warn = rgb(0xEFB25E); c.err = rgb(0xF27080);
  c.qq = rgb(0x2CA9F7); c.wechat = rgb(0x2DCE6A); c.discord = rgb(0x5865F2); c.on_accent = rgb(0xFFFFFF);
  return c;
}

ThemeColors makeBlackColors() {
  ThemeColors c;
  c.bg = rgb(0x07050D); c.bg_top = c.bg; c.bg_bot = c.bg;
  c.surface = rgb(0x0F0B19); c.surface2 = rgb(0x171026); c.surface3 = rgb(0x221736);
  c.accent = rgb(0xB6FF3A); c.accent_soft = rgb(0x14260C);
  c.text = rgb(0xF4A81B); c.text_dim = rgb(0xDB9A1B); c.text_faint = rgb(0xB57E17);
  c.line = rgb(0x2B1B48); c.border = rgb(0x7B3FD8); c.shadow = rgb(0x150B26);
  c.ok = rgb(0xB6FF3A); c.blue = rgb(0x9C7CFF); c.warn = rgb(0xFF9F1C); c.err = rgb(0xFF5A1F);
  c.qq = rgb(0x2CA9F7); c.wechat = rgb(0x2DCE6A); c.discord = rgb(0x5865F2); c.on_accent = rgb(0x07050D);
  return c;
}

bool parseHexColor(const std::string& s, Color& out) {
  std::string h = s;
  if (!h.empty() && h[0] == '#') h = h.substr(1);
  if (h.size() != 6 && h.size() != 8) return false;
  for (char ch : h) {
    if (!std::isxdigit(static_cast<unsigned char>(ch))) return false;
  }
  unsigned long val = std::strtoul(h.c_str(), nullptr, 16);
  if (h.size() == 6) {
    out = Color{uint8_t((val >> 16) & 0xFF), uint8_t((val >> 8) & 0xFF), uint8_t(val & 0xFF), 255};
  } else {
    out = Color{uint8_t((val >> 24) & 0xFF), uint8_t((val >> 16) & 0xFF), uint8_t((val >> 8) & 0xFF),
                uint8_t(val & 0xFF)};
  }
  return true;
}

bool isValidId(const std::string& id) {
  // Must match tools/validate_theme.py: ^[a-z0-9][a-z0-9_-]{0,47}$
  if (id.empty() || id.size() > 48) return false;
  auto ok = [](unsigned char u) {
    return (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9') || u == '-' || u == '_';
  };
  if (!((id[0] >= 'a' && id[0] <= 'z') || (id[0] >= '0' && id[0] <= '9'))) return false;
  for (unsigned char u : id) {
    if (!ok(u)) return false;
  }
  return true;
}

std::string readFileText(const std::string& path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return "";
  const std::streamoff len = in.tellg();
  constexpr std::streamoff kMaxThemeJsonBytes = 256 * 1024;
  if (len <= 0 || len > kMaxThemeJsonBytes) return "";
  in.seekg(0, std::ios::beg);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

bool pathIsDir(const std::string& p) {
#ifdef _WIN32
  DWORD attr = GetFileAttributesA(p.c_str());
  return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
  struct stat st {};
  return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

bool pathExists(const std::string& p) {
#ifdef _WIN32
  return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
  struct stat st {};
  return stat(p.c_str(), &st) == 0;
#endif
}

std::string joinPath(const std::string& base, const std::string& rel) {
  if (rel.empty()) return "";
  if (rel[0] == '/' || (rel.size() > 1 && rel[1] == ':')) return rel;
  if (base.empty()) return rel;
  if (base.back() == '/' || base.back() == '\\') return base + rel;
  return base + "/" + rel;
}

std::string parentDir(const std::string& p) {
  size_t pos = p.find_last_of("/\\");
  if (pos == std::string::npos) return ".";
  return p.substr(0, pos);
}

std::string baseName(const std::string& p) {
  size_t pos = p.find_last_of("/\\");
  return (pos == std::string::npos) ? p : p.substr(pos + 1);
}

// Resolves a theme-relative asset path. Absolute paths, drive letters and any
// ".." segment are rejected so a theme can only reference files in its own pack.
std::string safeAssetPath(const std::string& baseDir, const std::string& rel) {
  if (rel.empty() || rel[0] == '/' || rel[0] == '\\') return "";
  if (rel.size() > 1 && rel[1] == ':') return "";
  size_t start = 0;
  while (start <= rel.size()) {
    const size_t pos = rel.find_first_of("/\\", start);
    const std::string part =
        rel.substr(start, pos == std::string::npos ? std::string::npos : pos - start);
    if (part == "..") return "";
    if (pos == std::string::npos) break;
    start = pos + 1;
  }
  return joinPath(baseDir, rel);
}

std::string stemName(const std::string& p) {
  size_t slash = p.find_last_of("/\\");
  std::string name = (slash == std::string::npos) ? p : p.substr(slash + 1);
  size_t dot = name.find_last_of('.');
  if (dot != std::string::npos) name = name.substr(0, dot);
  return name;
}

bool parseThemeJson(const std::string& jsonPath, const std::string& baseDir, ThemeDef& out) {
  std::string text = readFileText(jsonPath);
  if (text.empty()) return false;
  JVal root;
  JsonParser parser(text);
  if (!parser.parse(root) || root.type != JVal::OBJ) return false;

  if (const JVal* sc = root.get("schema")) {
    if (sc->type != JVal::NUM || sc->num != 1.0) return false;
  }

  // The id must be declared explicitly and match the pack name: `<id>/theme.json`
  // for folders and `<id>.json` for single-file themes. This also keeps stray
  // files such as registry.json from being parsed as themes.
  const bool dirTheme =
      (jsonPath == joinPath(baseDir, "theme.json"));
  const std::string expectedId = dirTheme ? baseName(baseDir) : stemName(jsonPath);
  if (!root.has("id") || root.strOf("id", "").empty()) return false;
  const std::string id = root.strOf("id", "");
  if (!isValidId(id) || id != expectedId) return false;

  // Inherit from base built-in theme
  std::string base = root.strOf("base", "pink");
  ThemeDef def;
  if (base == "blue") def.colors = makeBlueColors();
  else if (base == "black") def.colors = makeBlackColors();
  else def.colors = makePinkColors();

  def.id = id;
  def.version = root.strOf("version", "1.0.0");
  def.author = root.strOf("author", "");
  def.description = root.strOf("description", "");
  def.builtin = false;

  // Name: string or { "zh": ..., "en": ... }
  if (const JVal* nm = root.get("name")) {
    if (nm->type == JVal::STR) {
      def.nameZh = nm->str;
      def.nameEn = nm->str;
    } else if (nm->type == JVal::OBJ) {
      def.nameZh = nm->strOf("zh", id);
      def.nameEn = nm->strOf("en", def.nameZh);
    }
  }
  if (def.nameZh.empty()) def.nameZh = id;
  if (def.nameEn.empty()) def.nameEn = def.nameZh;

  // Optional picker preview. A theme can override the file name; missing
  // previews fall back to a generated color mock in the picker.
  {
    const std::string rel = root.strOf("preview", "preview.png");
    const std::string candidate = safeAssetPath(baseDir, rel);
    if (!candidate.empty() && pathExists(candidate)) def.previewPath = candidate;
  }

  // Colors
  if (const JVal* cols = root.get("colors"); cols && cols->type == JVal::OBJ) {
    bool colorsOk = true;
    auto loadCol = [&](const char* key, Color& dst) {
      std::string s = cols->strOf(key, "");
      if (!s.empty() && !parseHexColor(s, dst)) colorsOk = false;
    };
    loadCol("bg", def.colors.bg);
    def.colors.bg_top = def.colors.bg;
    def.colors.bg_bot = def.colors.bg;
    loadCol("bg_top", def.colors.bg_top);
    loadCol("bg_bot", def.colors.bg_bot);
    loadCol("surface", def.colors.surface);
    loadCol("surface2", def.colors.surface2);
    loadCol("surface3", def.colors.surface3);
    loadCol("accent", def.colors.accent);
    loadCol("accent_soft", def.colors.accent_soft);
    loadCol("text", def.colors.text);
    loadCol("text_dim", def.colors.text_dim);
    loadCol("text_faint", def.colors.text_faint);
    loadCol("line", def.colors.line);
    loadCol("border", def.colors.border);
    loadCol("shadow", def.colors.shadow);
    loadCol("ok", def.colors.ok);
    loadCol("blue", def.colors.blue);
    loadCol("warn", def.colors.warn);
    loadCol("err", def.colors.err);
    loadCol("qq", def.colors.qq);
    loadCol("wechat", def.colors.wechat);
    loadCol("discord", def.colors.discord);
    loadCol("on_accent", def.colors.on_accent);
    if (!colorsOk) return false;
  }

  // Style
  if (const JVal* st = root.get("style"); st && st->type == JVal::OBJ) {
    if (st->has("radius")) def.style.radius = std::clamp(int(st->numOf("radius", 0)), 0, 24);
    if (st->has("border_width")) def.style.borderWidth = std::clamp(int(st->numOf("border_width", 2)), 0, 6);
    if (st->has("shadow_offset")) def.style.shadowOffset = std::clamp(int(st->numOf("shadow_offset", 4)), 0, 12);
    if (const JVal* se = st->get("shadow_enabled"); se && se->type == JVal::BOOL) def.style.shadowEnabled = se->b;
    if (st->has("accent_bar_height"))
      def.style.accentBarHeight = std::clamp(int(st->numOf("accent_bar_height", 5)), 0, 12);
  }

  // Background
  if (const JVal* bg = root.get("background"); bg && bg->type == JVal::OBJ) {
    std::string t = bg->strOf("type", "solid");
    if (t == "solid" || t == "gradient" || t == "image") def.bg.type = t;
    std::string topImg = bg->strOf("top", "");
    std::string botImg = bg->strOf("bottom", "");
    if (!topImg.empty()) {
      def.bg.topImage = safeAssetPath(baseDir, topImg);
      if (def.bg.topImage.empty()) return false;
    }
    if (!botImg.empty()) {
      def.bg.bottomImage = safeAssetPath(baseDir, botImg);
      if (def.bg.bottomImage.empty()) return false;
    }
    if (bg->has("dim")) def.bg.dim = clampf(float(bg->numOf("dim", 0.0)), 0.0f, 0.9f);
  }

  // Fonts
  if (const JVal* fn = root.get("fonts"); fn && fn->type == JVal::OBJ) {
    std::string lat = fn->strOf("latin", "");
    std::string cjk = fn->strOf("cjk", "");
    if (!lat.empty()) {
      def.fonts.latin = safeAssetPath(baseDir, lat);
      if (def.fonts.latin.empty()) return false;
    }
    if (!cjk.empty()) {
      def.fonts.cjk = safeAssetPath(baseDir, cjk);
      if (def.fonts.cjk.empty()) return false;
    }
  }

  // Layout
  if (const JVal* lay = root.get("layout"); lay && lay->type == JVal::OBJ) {
    if (const JVal* top = lay->get("top"); top && top->type == JVal::OBJ) {
      std::string p = top->strOf("preset", "split");
      if (p == "split" || p == "clock_center") def.layout.topPreset = p;
      if (const JVal* ws = top->get("widgets"); ws && ws->type == JVal::OBJ) {
        auto vis = [&](const char* k, bool& dst) {
          if (const JVal* w = ws->get(k); w && w->type == JVal::OBJ) {
            if (const JVal* v = w->get("visible"); v && v->type == JVal::BOOL) dst = v->b;
          }
        };
        vis("clock", def.layout.topShowClock);
        vis("status", def.layout.topShowStatus);
        vis("messages", def.layout.topShowMessages);
      }
    }
    if (const JVal* bot = lay->get("bottom"); bot && bot->type == JVal::OBJ) {
      std::string p = bot->strOf("preset", "default");
      if (p == "default" || p == "no_gpu") def.layout.bottomPreset = p;
      if (const JVal* arr = bot->get("widgets"); arr && arr->type == JVal::ARR) {
        for (const JVal& item : arr->arr) {
          if (item.type != JVal::OBJ) continue;
          WidgetSpec ws;
          ws.type = item.strOf("type", "");
          if (ws.type.empty()) continue;
          ws.style = item.strOf("style", "");
          if (const JVal* v = item.get("visible"); v && v->type == JVal::BOOL) ws.visible = v->b;
          ws.x = std::clamp(int(item.numOf("x", 0)), 0, 1024);
          ws.y = std::clamp(int(item.numOf("y", 0)), 0, 768);
          ws.w = std::clamp(int(item.numOf("w", 0)), 0, 1024);
          ws.h = std::clamp(int(item.numOf("h", 0)), 0, 768);
          def.layout.bottomWidgets.push_back(ws);
        }
      }
    }
  }

  out = std::move(def);
  return true;
}

int findById(const std::string& id) {
  for (size_t i = 0; i < gThemes.size(); ++i) {
    if (gThemes[i].id == id) return int(i);
  }
  return -1;
}

}  // namespace

void initBuiltins() {
  if (gInited) return;
  gInited = true;
  gThemes.clear();

  ThemeDef pink;
  pink.id = "pink"; pink.nameZh = "粉色"; pink.nameEn = "Pink";
  pink.builtin = true; pink.colors = makePinkColors();
  gThemes.push_back(pink);

  ThemeDef blue;
  blue.id = "blue"; blue.nameZh = "蓝色"; blue.nameEn = "Blue";
  blue.builtin = true; blue.colors = makeBlueColors();
  gThemes.push_back(blue);

  ThemeDef black;
  black.id = "black"; black.nameZh = "黑色"; black.nameEn = "Black";
  black.builtin = true; black.colors = makeBlackColors();
  gThemes.push_back(black);
}

bool loadThemeFromPath(const std::string& path, std::string* outId) {
  initBuiltins();
  std::string jsonPath = path;
  std::string baseDir = parentDir(path);
  if (pathIsDir(path)) {
    jsonPath = joinPath(path, "theme.json");
    baseDir = path;
  }
  if (!pathExists(jsonPath)) return false;
  ThemeDef def;
  if (!parseThemeJson(jsonPath, baseDir, def)) return false;
  int existing = findById(def.id);
  if (existing >= 0) {
    if (!gThemes[size_t(existing)].builtin) {
      gThemes[size_t(existing)] = def;
    }
    if (outId) *outId = def.id;
    return true;
  }
  gThemes.push_back(def);
  if (outId) *outId = def.id;
  return true;
}

int loadThemesFromDir(const std::string& dir) {
  initBuiltins();
  if (!pathIsDir(dir)) return 0;

  std::vector<std::string> entries;
#ifdef _WIN32
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
  if (h != INVALID_HANDLE_VALUE) {
    do {
      std::string name = fd.cFileName;
      if (name == "." || name == ".." || (!name.empty() && name[0] == '_')) continue;
      entries.push_back(name);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
  }
#else
  DIR* d = opendir(dir.c_str());
  if (d) {
    while (struct dirent* e = readdir(d)) {
      std::string name = e->d_name;
      if (name == "." || name == ".." || (!name.empty() && name[0] == '_')) continue;
      entries.push_back(name);
    }
    closedir(d);
  }
#endif

  std::sort(entries.begin(), entries.end());
  int loaded = 0;
  for (const auto& name : entries) {
    std::string full = joinPath(dir, name);
    if (pathIsDir(full)) {
      std::string tj = joinPath(full, "theme.json");
      if (pathExists(tj)) {
        ThemeDef def;
        if (parseThemeJson(tj, full, def) && findById(def.id) < 0) {
          gThemes.push_back(std::move(def));
          ++loaded;
        }
      }
    } else if (name.size() > 5 && name.substr(name.size() - 5) == ".json" &&
               name != "registry.json") {
      ThemeDef def;
      if (parseThemeJson(full, dir, def) && findById(def.id) < 0) {
        gThemes.push_back(std::move(def));
        ++loaded;
      }
    }
  }
  return loaded;
}

const std::vector<ThemeDef>& all() {
  initBuiltins();
  return gThemes;
}

int count() {
  initBuiltins();
  return int(gThemes.size());
}

const ThemeDef& currentDef() {
  initBuiltins();
  int idx = (current >= 0 && current < int(gThemes.size())) ? current : 0;
  return gThemes[size_t(idx)];
}

int themeFromName(const std::string& name) {
  initBuiltins();
  for (size_t i = 0; i < gThemes.size(); ++i) {
    if (gThemes[i].id == name || gThemes[i].nameZh == name || gThemes[i].nameEn == name) {
      return int(i);
    }
  }
  return 0;
}

void applyTheme(int id) {
  initBuiltins();
  int n = int(gThemes.size());
  if (n <= 0) return;
  id = ((id % n) + n) % n;
  current = id;

  const ThemeDef& d = gThemes[size_t(id)];
  BG = d.colors.bg;
  BG_TOP = d.colors.bg_top;
  BG_BOT = d.colors.bg_bot;
  SURFACE = d.colors.surface;
  SURFACE2 = d.colors.surface2;
  SURFACE3 = d.colors.surface3;
  ACCENT = d.colors.accent;
  ACCENT_SOFT = d.colors.accent_soft;
  TEXT = d.colors.text;
  TEXT_DIM = d.colors.text_dim;
  TEXT_FAINT = d.colors.text_faint;
  LINE = d.colors.line;
  BORDER = d.colors.border;
  SHADOW = d.colors.shadow;
  OK = d.colors.ok;
  BLUE = d.colors.blue;
  WARN = d.colors.warn;
  ERR = d.colors.err;
  QQ = d.colors.qq;
  WECHAT = d.colors.wechat;
  DISCORD = d.colors.discord;
  ON_ACCENT = d.colors.on_accent;

  STYLE = d.style;
  BG_CFG = d.bg;
  FONTS = d.fonts;
  LAYOUT = d.layout;
}

int nextTheme() {
  applyTheme(current + 1);
  return current;
}

const char* currentName() {
  return currentDef().id.c_str();
}

const char* currentLabel() {
  const ThemeDef& d = currentDef();
  return isEn() ? d.nameEn.c_str() : d.nameZh.c_str();
}

}  // namespace theme
}  // namespace bd
