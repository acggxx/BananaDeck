// Tiny JSON parser for the newline-delimited protocol (no external deps).
#pragma once

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace bd {

struct JVal {
  enum Type { NUL, BOOL, NUM, STR, ARR, OBJ };
  Type type = NUL;
  bool b = false;
  double num = 0;
  std::string str;
  std::vector<JVal> arr;
  std::vector<std::pair<std::string, JVal>> obj;

  const JVal* get(const char* key) const {
    if (type != OBJ) return nullptr;
    for (const auto& kv : obj)
      if (kv.first == key) return &kv.second;
    return nullptr;
  }
  std::string strOf(const char* key, const std::string& def = "") const {
    const JVal* v = get(key);
    return (v && v->type == STR) ? v->str : def;
  }
  double numOf(const char* key, double def = 0) const {
    const JVal* v = get(key);
    return (v && v->type == NUM) ? v->num : def;
  }
  bool has(const char* key) const { return get(key) != nullptr; }
  bool isNull(const char* key) const {
    const JVal* v = get(key);
    return !v || v->type == NUL;
  }
};

class JsonParser {
 public:
  explicit JsonParser(const std::string& s) : s_(s) {}

  bool parse(JVal& out) {
    skip();
    if (!value(out, 0)) return false;
    skip();
    return pos_ == s_.size();
  }

 private:
  const std::string& s_;
  size_t pos_ = 0;

  void skip() {
    while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\r' || s_[pos_] == '\n'))
      ++pos_;
  }

  bool value(JVal& out, int depth) {
    if (depth > 12) return false;
    skip();
    if (pos_ >= s_.size()) return false;
    char c = s_[pos_];
    if (c == '{') return object(out, depth);
    if (c == '[') return array(out, depth);
    if (c == '"') {
      out.type = JVal::STR;
      return string(out.str);
    }
    if (c == 't' && s_.compare(pos_, 4, "true") == 0) {
      pos_ += 4;
      out.type = JVal::BOOL;
      out.b = true;
      return true;
    }
    if (c == 'f' && s_.compare(pos_, 5, "false") == 0) {
      pos_ += 5;
      out.type = JVal::BOOL;
      out.b = false;
      return true;
    }
    if (c == 'n' && s_.compare(pos_, 4, "null") == 0) {
      pos_ += 4;
      out.type = JVal::NUL;
      return true;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
      const char* begin = s_.c_str() + pos_;
      char* end = nullptr;
      double v = std::strtod(begin, &end);
      if (end == begin) return false;
      pos_ = size_t(end - s_.c_str());
      out.type = JVal::NUM;
      out.num = v;
      return true;
    }
    return false;
  }

  bool string(std::string& out) {
    if (pos_ >= s_.size() || s_[pos_] != '"') return false;
    ++pos_;
    out.clear();
    while (pos_ < s_.size()) {
      unsigned char c = (unsigned char)s_[pos_++];
      if (c == '"') return true;
      if (c == '\\') {
        if (pos_ >= s_.size()) return false;
        char e = s_[pos_++];
        switch (e) {
          case '"': out.push_back('"'); break;
          case '\\': out.push_back('\\'); break;
          case '/': out.push_back('/'); break;
          case 'b': out.push_back('\b'); break;
          case 'f': out.push_back('\f'); break;
          case 'n': out.push_back('\n'); break;
          case 'r': out.push_back('\r'); break;
          case 't': out.push_back('\t'); break;
          case 'u': {
            if (pos_ + 4 > s_.size()) return false;
            unsigned cp = 0;
            for (int i = 0; i < 4; ++i) {
              char h = s_[pos_++];
              cp <<= 4;
              if (h >= '0' && h <= '9') cp |= unsigned(h - '0');
              else if (h >= 'a' && h <= 'f') cp |= unsigned(h - 'a' + 10);
              else if (h >= 'A' && h <= 'F') cp |= unsigned(h - 'A' + 10);
              else return false;
            }
            if (cp >= 0xD800 && cp <= 0xDBFF && pos_ + 6 <= s_.size() &&
                s_[pos_] == '\\' && s_[pos_ + 1] == 'u') {
              unsigned lo = 0;
              size_t save = pos_;
              pos_ += 2;
              bool ok = true;
              for (int i = 0; i < 4; ++i) {
                char h = s_[pos_++];
                lo <<= 4;
                if (h >= '0' && h <= '9') lo |= unsigned(h - '0');
                else if (h >= 'a' && h <= 'f') lo |= unsigned(h - 'a' + 10);
                else if (h >= 'A' && h <= 'F') lo |= unsigned(h - 'A' + 10);
                else { ok = false; break; }
              }
              if (ok && lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
              } else {
                pos_ = save;
              }
            }
            // UTF-8 encode
            if (cp < 0x80) out.push_back(char(cp));
            else if (cp < 0x800) {
              out.push_back(char(0xC0 | (cp >> 6)));
              out.push_back(char(0x80 | (cp & 0x3F)));
            } else if (cp < 0x10000) {
              out.push_back(char(0xE0 | (cp >> 12)));
              out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
              out.push_back(char(0x80 | (cp & 0x3F)));
            } else {
              out.push_back(char(0xF0 | (cp >> 18)));
              out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
              out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
              out.push_back(char(0x80 | (cp & 0x3F)));
            }
            break;
          }
          default: out.push_back(e); break;
        }
      } else {
        out.push_back(char(c));
      }
    }
    return false;
  }

  bool array(JVal& out, int depth) {
    ++pos_;
    out.type = JVal::ARR;
    skip();
    if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
    while (pos_ < s_.size()) {
      JVal v;
      if (!value(v, depth + 1)) return false;
      out.arr.push_back(std::move(v));
      skip();
      if (pos_ >= s_.size()) return false;
      if (s_[pos_] == ',') { ++pos_; continue; }
      if (s_[pos_] == ']') { ++pos_; return true; }
      return false;
    }
    return false;
  }

  bool object(JVal& out, int depth) {
    ++pos_;
    out.type = JVal::OBJ;
    skip();
    if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
    while (pos_ < s_.size()) {
      skip();
      std::string key;
      if (!string(key)) return false;
      skip();
      if (pos_ >= s_.size() || s_[pos_] != ':') return false;
      ++pos_;
      JVal v;
      if (!value(v, depth + 1)) return false;
      out.obj.emplace_back(std::move(key), std::move(v));
      skip();
      if (pos_ >= s_.size()) return false;
      if (s_[pos_] == ',') { ++pos_; continue; }
      if (s_[pos_] == '}') { ++pos_; return true; }
      return false;
    }
    return false;
  }
};

inline bool parseJson(const std::string& text, JVal& out) {
  JsonParser p(text);
  return p.parse(out);
}

}  // namespace bd
