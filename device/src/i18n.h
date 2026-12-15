// BananaDeck — tiny bilingual helper (Chinese / English).
//
// The UI language follows the system default:
//   * BANANADECK_LANG=zh|en overrides everything (also used by the host renderer)
//   * BananaOS: `language = ...` in /data/banana/settings.conf
//   * LANG / LC_ALL / LC_MESSAGES environment variables
//   * fallback: Chinese (the original UI language)
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <string>

namespace bd {

enum LangId { LANG_ZH = 0, LANG_EN = 1 };

inline int g_lang = LANG_ZH;

inline bool isEn() { return g_lang == LANG_EN; }
inline void setLang(int id) { g_lang = id == LANG_EN ? LANG_EN : LANG_ZH; }
inline const char* langName() { return g_lang == LANG_EN ? "en" : "zh"; }

// Pick the localized string: T("中文", "English").
inline const char* T(const char* zh, const char* en) { return g_lang == LANG_EN ? en : zh; }

inline std::string lowerAscii(std::string s) {
  for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

inline std::string trimAscii(std::string s) {
  size_t a = s.find_first_not_of(" \t\r\n\"'");
  if (a == std::string::npos) return "";
  size_t b = s.find_last_not_of(" \t\r\n\"'");
  return s.substr(a, b - a + 1);
}

// "zh-cn", "zh_CN.UTF-8", "chinese" -> LANG_ZH; "en-us", "English" -> LANG_EN;
// anything unknown -> -1.
inline int langFromCode(const std::string& raw) {
  std::string c = lowerAscii(trimAscii(raw));
  if (c.empty() || c == "auto") return -1;
  if (c.rfind("zh", 0) == 0 || c.find("chinese") != std::string::npos ||
      c.find("中文") != std::string::npos || c.find("简体") != std::string::npos)
    return LANG_ZH;
  if (c.rfind("en", 0) == 0 || c.find("english") != std::string::npos) return LANG_EN;
  return -1;
}

// Reads `language = xx-yy` from a BananaOS settings.conf-like file.
inline int detectLangSettingsFile(const std::string& path) {
  std::ifstream f(path);
  if (!f) return -1;
  std::string line;
  while (std::getline(f, line)) {
    std::string t = trimAscii(line);
    if (t.empty() || t[0] == '#') continue;
    size_t eq = t.find('=');
    if (eq == std::string::npos) continue;
    if (trimAscii(t.substr(0, eq)) != "language") continue;
    int id = langFromCode(t.substr(eq + 1));
    if (id >= 0) return id;
  }
  return -1;
}

// Reads the first recognizable language from the environment.
inline int detectLangEnv() {
  const char* vars[] = {"BANANADECK_LANG", "LC_ALL", "LC_MESSAGES", "LANG", "LANGUAGE"};
  for (const char* name : vars) {
    const char* v = std::getenv(name);
    if (!v || !*v) continue;
    int id = langFromCode(v);
    if (id >= 0) return id;
  }
  return -1;
}

}  // namespace bd
