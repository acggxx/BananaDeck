// BananaDeck — software RGBA canvas with pixel-grid shapes and TrueType text.
#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "util.h"

struct stbtt_fontinfo;

namespace bd {

enum FontFace { FONT_LATIN = 0, FONT_CJK = 1 };

class Canvas {
 public:
  Canvas(int w, int h);

  int width() const { return w_; }
  int height() const { return h_; }
  const std::vector<uint32_t>& pixels() const { return px_; }
  std::vector<uint32_t>& pixels() { return px_; }

  bool loadFonts(const std::string& dir);
  void applyThemeFonts(const std::string& customLatin, const std::string& customCjk);
  bool drawImageCover(int x, int y, int w, int h, const std::string& path, float dim = 0.0f);

  void clear(Color c);
  void fillRect(int x, int y, int w, int h, Color c);
  void gradientV(int x, int y, int w, int h, Color top, Color bottom);
  void gradientH(int x, int y, int w, int h, Color left, Color right);
  void roundRect(int x, int y, int w, int h, int r, Color c);
  void roundRectBorder(int x, int y, int w, int h, int r, int thick, Color border, Color fill);
  void circle(int cx, int cy, float r, Color c);
  void ring(int cx, int cy, float r, int thick, Color c);
  void arc(int cx, int cy, float r, float thick, float a0, float a1, Color c);
  void line(float x0, float y0, float x1, float y1, float thick, Color c);
  void glow(int cx, int cy, float radius, Color c, int peakAlpha);
  void blend(int x, int y, Color c, float cov);

  int fontLineHeight(int face, int size);
  int textWidth(int face, int size, const std::string& s);
  int text(int face, int size, int x, int y, Color c, const std::string& s);
  int textEllipsis(int face, int size, int x, int y, int maxW, Color c, const std::string& s,
                   int align = 0);
  std::vector<std::string> wrapText(int face, int size, int maxW, const std::string& s, int maxLines);
  int paragraph(int face, int size, int x, int y, int maxW, int lineH, Color c, const std::string& s,
                int maxLines = 2);

 private:
  struct Glyph {
    int w = 0, h = 0, xoff = 0, yoff = 0;
    float adv = 0;
    std::vector<uint8_t> a;
  };
  struct Face {
    std::vector<uint8_t> data;
    std::vector<unsigned char> stbuf;
    bool ok = false;
    int ascent = 0, descent = 0, lineGap = 0;
    std::unordered_map<uint64_t, Glyph> glyphs;
    const stbtt_fontinfo* info() const { return reinterpret_cast<const stbtt_fontinfo*>(stbuf.data()); }
    stbtt_fontinfo* info() { return reinterpret_cast<stbtt_fontinfo*>(stbuf.data()); }
  };
  struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // 4 bytes per pixel
  };

  int w_, h_;
  std::vector<uint32_t> px_;
  Face faces_[2];
  std::string defaultFontDir_;
  std::string loadedLatinPath_;
  std::string loadedCjkPath_;
  std::unordered_map<std::string, Image> imageCache_;

  void fillSpan(int x0, int x1, int y, Color c, float cov);
  bool loadFace(Face& f, const std::string& path, int index);
  const Glyph* getGlyph(int face, uint32_t cp, int size);
  int chooseFace(int face, uint32_t cp);
  void drawRun(int primary, int size, int& x, int baseline, Color c, uint32_t cp);
  void buildStb(Face& f);
};

}  // namespace bd
