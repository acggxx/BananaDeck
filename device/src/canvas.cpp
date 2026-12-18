// BananaDeck — software canvas implementation.
#include "canvas.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <cstdio>
#include <cstring>
#include <fstream>
#include <utility>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"

namespace bd {

namespace {
// Exact floor(n / 255) for n <= 65534 (all packed 8-bit blend terms fit).
inline uint32_t div255Fast(uint32_t n) {
  uint32_t t = n + 1;
  return (t + (t >> 8)) >> 8;
}

// Full-coverage alpha blend of one horizontal span. Kept branch-free per pixel so
// the compiler can vectorize it; this is ~9x faster than per-pixel blend() on ARM.
inline void blendSpanAlpha(uint32_t* row, int x0, int x1, Color c) {
  if (x0 >= x1) return;
  const uint32_t a = c.a, ia = 255u - a;
  const uint32_t sr = uint32_t(c.r) * a, sg = uint32_t(c.g) * a, sb = uint32_t(c.b) * a;
  for (int x = x0; x < x1; ++x) {
    const uint32_t d = row[x];
    const uint32_t r = div255Fast(sr + ((d >> 16) & 0xFF) * ia + 127);
    const uint32_t g = div255Fast(sg + ((d >> 8) & 0xFF) * ia + 127);
    const uint32_t b = div255Fast(sb + (d & 0xFF) * ia + 127);
    row[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
  }
}
}  // namespace

Canvas::Canvas(int w, int h) : w_(w), h_(h), px_(size_t(w) * size_t(h), 0xFF0B0B0E) {}

bool Canvas::loadFonts(const std::string& dir) {
  defaultFontDir_ = dir;
  std::string lat = dir + "/PixelifySans-Medium.ttf";
  std::string cjk = dir + "/fusion-pixel-12px-proportional-zh_hans.ttf";
  {
    std::ifstream test(cjk, std::ios::binary);
    if (!test) cjk = dir + "/wqy-microhei.ttc";
  }
  bool a = loadFace(faces_[FONT_LATIN], lat, 0);
  bool b = loadFace(faces_[FONT_CJK], cjk, 0);
  if (a) loadedLatinPath_ = lat;
  if (b) loadedCjkPath_ = cjk;
  return a && b;
}

void Canvas::applyThemeFonts(const std::string& customLatin, const std::string& customCjk) {
  std::string defaultLat = defaultFontDir_ + "/PixelifySans-Medium.ttf";
  std::string defaultCjk = defaultFontDir_ + "/fusion-pixel-12px-proportional-zh_hans.ttf";
  {
    std::ifstream test(defaultCjk, std::ios::binary);
    if (!test) defaultCjk = defaultFontDir_ + "/wqy-microhei.ttc";
  }
  std::string targetLat = customLatin.empty() ? defaultLat : customLatin;
  std::string targetCjk = customCjk.empty() ? defaultCjk : customCjk;

  if (targetLat != loadedLatinPath_) {
    if (loadFace(faces_[FONT_LATIN], targetLat, 0)) {
      loadedLatinPath_ = targetLat;
    } else if (targetLat != defaultLat && loadFace(faces_[FONT_LATIN], defaultLat, 0)) {
      loadedLatinPath_ = defaultLat;
    }
  }
  if (targetCjk != loadedCjkPath_) {
    if (loadFace(faces_[FONT_CJK], targetCjk, 0)) {
      loadedCjkPath_ = targetCjk;
    } else if (targetCjk != defaultCjk && loadFace(faces_[FONT_CJK], defaultCjk, 0)) {
      loadedCjkPath_ = defaultCjk;
    }
  }
}

bool Canvas::drawImageCover(int x, int y, int w, int h, const std::string& path, float dim) {
  if (path.empty() || w <= 0 || h <= 0) return false;

  // Decode + cover-resample once per (path, size). Backgrounds and picker
  // previews are redrawn every frame; blitting a pre-scaled buffer keeps the
  // per-frame cost to a straight row copy.
  const std::string key = path + "#" + std::to_string(w) + "x" + std::to_string(h);
  auto it = imageCache_.find(key);
  if (it == imageCache_.end()) {
    constexpr std::streamoff kMaxImageBytes = 16 * 1024 * 1024;
    constexpr long long kMaxImagePixels = 16LL * 1024 * 1024;  // 4096 x 4096
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamoff len = in.tellg();
    if (len <= 0 || len > kMaxImageBytes) return false;
    in.seekg(0, std::ios::beg);
    std::vector<unsigned char> file(static_cast<size_t>(len));
    if (!in.read(reinterpret_cast<char*>(file.data()), len)) return false;

    int iw = 0, ih = 0, ch = 0;
    if (!stbi_info_from_memory(file.data(), int(file.size()), &iw, &ih, &ch)) return false;
    if (iw <= 0 || ih <= 0 || (long long)iw * (long long)ih > kMaxImagePixels) return false;
    unsigned char* img = stbi_load_from_memory(file.data(), int(file.size()), &iw, &ih, &ch, 4);
    if (!img || iw <= 0 || ih <= 0) {
      if (img) stbi_image_free(img);
      return false;
    }

    const float scale = std::max(float(w) / float(iw), float(h) / float(ih));
    const float srcW = float(w) / scale;
    const float srcH = float(h) / scale;
    const float srcX0 = (float(iw) - srcW) * 0.5f;
    const float srcY0 = (float(ih) - srcH) * 0.5f;

    Image scaled;
    scaled.w = w;
    scaled.h = h;
    scaled.rgba.resize(size_t(w) * size_t(h) * 4);
    for (int yy = 0; yy < h; ++yy) {
      const float sy = srcY0 + (float(yy) + 0.5f) / scale - 0.5f;
      const int y0 = std::clamp(int(std::floor(sy)), 0, ih - 1);
      const int y1 = std::min(y0 + 1, ih - 1);
      const float fy = clampf(sy - float(y0), 0.0f, 1.0f);
      for (int xx = 0; xx < w; ++xx) {
        const float sx = srcX0 + (float(xx) + 0.5f) / scale - 0.5f;
        const int x0 = std::clamp(int(std::floor(sx)), 0, iw - 1);
        const int x1 = std::min(x0 + 1, iw - 1);
        const float fx = clampf(sx - float(x0), 0.0f, 1.0f);
        const unsigned char* p00 = img + (size_t(y0) * size_t(iw) + size_t(x0)) * 4;
        const unsigned char* p10 = img + (size_t(y0) * size_t(iw) + size_t(x1)) * 4;
        const unsigned char* p01 = img + (size_t(y1) * size_t(iw) + size_t(x0)) * 4;
        const unsigned char* p11 = img + (size_t(y1) * size_t(iw) + size_t(x1)) * 4;
        unsigned char* out = scaled.rgba.data() + (size_t(yy) * size_t(w) + size_t(xx)) * 4;
        for (int c = 0; c < 3; ++c) {
          const float top = p00[c] + (p10[c] - p00[c]) * fx;
          const float bot = p01[c] + (p11[c] - p01[c]) * fx;
          out[c] = uint8_t(std::clamp(int(std::lround(top + (bot - top) * fy)), 0, 255));
        }
        out[3] = 255;
      }
    }
    stbi_image_free(img);
    it = imageCache_.emplace(key, std::move(scaled)).first;
  }

  const Image& image = it->second;
  const float keep = 1.0f - clampf(dim, 0.0f, 0.95f);
  const unsigned char* rgba = image.rgba.data();
  const int cy0 = std::max(0, y), cy1 = std::min(h_, y + h);
  const int cx0 = std::max(0, x), cx1 = std::min(w_, x + w);
  for (int yy = cy0; yy < cy1; ++yy) {
    const unsigned char* srcRow = rgba + size_t(yy - y) * size_t(w) * 4;
    uint32_t* dstRow = px_.data() + size_t(yy) * size_t(w_);
    for (int xx = cx0; xx < cx1; ++xx) {
      const unsigned char* p = srcRow + size_t(xx - x) * 4;
      const uint32_t r = uint32_t(p[0] * keep), g = uint32_t(p[1] * keep), b = uint32_t(p[2] * keep);
      dstRow[xx] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
  }
  return true;
}

void Canvas::buildStb(Face& f) {
  f.stbuf.assign(sizeof(stbtt_fontinfo), 0);
  f.ok = false;
}

bool Canvas::loadFace(Face& f, const std::string& path, int index) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  in.seekg(0, std::ios::end);
  std::streamoff len = in.tellg();
  constexpr std::streamoff kMaxFontBytes = 32 * 1024 * 1024;
  if (len <= 0 || len > kMaxFontBytes) return false;
  in.seekg(0, std::ios::beg);
  f.data.resize(size_t(len));
  if (!in.read(reinterpret_cast<char*>(f.data.data()), len)) return false;
  while (!f.data.empty() && f.data.size() % 4) f.data.push_back(0);
  buildStb(f);
  f.glyphs.clear();
  int off = stbtt_GetFontOffsetForIndex(f.data.data(), index);
  if (off < 0) return false;
  if (!stbtt_InitFont(f.info(), f.data.data(), off)) return false;
  stbtt_GetFontVMetrics(f.info(), &f.ascent, &f.descent, &f.lineGap);
  f.ok = true;
  return true;
}

void Canvas::blend(int x, int y, Color c, float cov) {
  if (unsigned(x) >= unsigned(w_) || unsigned(y) >= unsigned(h_)) return;
  int a = int(cov * float(c.a) + 0.5f);
  if (a <= 0) return;
  if (a > 255) a = 255;
  uint32_t& d = px_[size_t(y) * size_t(w_) + size_t(x)];
  if (a >= 255) {
    d = 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
    return;
  }
  uint32_t dr = (d >> 16) & 0xFF, dg = (d >> 8) & 0xFF, db = d & 0xFF;
  uint32_t ia = 255u - uint32_t(a);
  uint32_t r = div255Fast(uint32_t(c.r) * uint32_t(a) + dr * ia + 127);
  uint32_t g = div255Fast(uint32_t(c.g) * uint32_t(a) + dg * ia + 127);
  uint32_t b = div255Fast(uint32_t(c.b) * uint32_t(a) + db * ia + 127);
  d = 0xFF000000u | (r << 16) | (g << 8) | b;
}

void Canvas::clear(Color c) {
  uint32_t v = 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
  std::fill(px_.begin(), px_.end(), v);
}

void Canvas::fillSpan(int x0, int x1, int y, Color c, float cov) {
  if (y < 0 || y >= h_) return;
  x0 = std::max(0, x0);
  x1 = std::min(w_, x1);
  for (int x = x0; x < x1; ++x) blend(x, y, c, cov);
}

void Canvas::fillRect(int x, int y, int w, int h, Color c) {
  int x1 = x + w, y1 = y + h;
  int cx0 = std::max(0, x), cx1 = std::min(w_, x1);
  int cy0 = std::max(0, y), cy1 = std::min(h_, y1);
  if (cx0 >= cx1 || cy0 >= cy1) return;
  if (c.a >= 255) {
    uint32_t v = 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
    for (int yy = cy0; yy < cy1; ++yy) {
      uint32_t* row = px_.data() + size_t(yy) * size_t(w_);
      std::fill(row + cx0, row + cx1, v);
    }
    return;
  }
  for (int yy = cy0; yy < cy1; ++yy) {
    uint32_t* row = px_.data() + size_t(yy) * size_t(w_);
    blendSpanAlpha(row, cx0, cx1, c);
  }
}

void Canvas::gradientV(int x, int y, int w, int h, Color top, Color bottom) {
  int x0 = std::max(0, x), x1 = std::min(w_, x + w);
  int y0 = std::max(0, y), y1 = std::min(h_, y + h);
  if (x0 >= x1 || y0 >= y1) return;
  if (h <= 1) h = 2;
  for (int yy = y0; yy < y1; ++yy) {
    float t = float(yy - y) / float(h - 1);
    Color c = mix(top, bottom, t);
    uint32_t v = 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
    uint32_t* row = px_.data() + size_t(yy) * size_t(w_);
    std::fill(row + x0, row + x1, v);
  }
}

void Canvas::gradientH(int x, int y, int w, int h, Color left, Color right) {
  int x0 = std::max(0, x), x1 = std::min(w_, x + w);
  int y0 = std::max(0, y), y1 = std::min(h_, y + h);
  if (x0 >= x1 || y0 >= y1) return;
  if (w <= 1) w = 2;
  for (int yy = y0; yy < y1; ++yy)
    for (int xx = x0; xx < x1; ++xx) {
      float t = float(xx - x) / float(w - 1);
      blend(xx, yy, mix(left, right, t), 1.0f);
    }
}

void Canvas::roundRect(int x, int y, int w, int h, int r, Color c) {
  if (w <= 0 || h <= 0) return;
  r = std::max(0, std::min(r, std::min(w, h) / 2));
  const int py0 = std::max(0, y), py1 = std::min(h_, y + h);
  if (py0 >= py1) return;
  const float fr = float(r), fr2 = fr * fr;
  const bool opaque = c.a >= 255;
  const uint32_t packed = 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
  for (int yy = py0; yy < py1; ++yy) {
    float inset = 0.0f;
    if (r > 0) {
      if (yy < y + r) {
        const float dy = float(y + r) - (float(yy) + 0.5f);
        if (dy > 0.0f && dy < fr) {
          const float sq = fr2 - dy * dy;
          inset = fr - std::sqrt(sq > 0.0f ? sq : 0.0f);
        }
      } else if (yy >= y + h - r) {
        const float dy = (float(yy) + 0.5f) - float(y + h - r);
        if (dy > 0.0f && dy < fr) {
          const float sq = fr2 - dy * dy;
          inset = fr - std::sqrt(sq > 0.0f ? sq : 0.0f);
        }
      }
    }
    const float xl = float(x) + inset, xr = float(x + w) - inset;
    if (xr <= xl) continue;

    // Pixels whose whole coverage is inside [xl, xr]: integer xx with
    // xx >= xl and xx <= xr - 1.
    const int fullL = int(std::ceil(xl));
    const int fullR = int(std::floor(xr - 1.0f));
    if (fullL <= fullR) {
      const int a0 = std::max(0, fullL);
      const int a1 = std::min(w_, fullR + 1);
      if (a1 > a0) {
        if (opaque) {
          uint32_t* row = px_.data() + size_t(yy) * size_t(w_);
          std::fill(row + a0, row + a1, packed);
        } else {
          uint32_t* row = px_.data() + size_t(yy) * size_t(w_);
          blendSpanAlpha(row, a0, a1, c);
        }
      }
      // At most one anti-aliased pixel on each side.
      const int l0 = std::max(0, fullL - 1);
      const int l1 = std::min(w_, fullL);
      for (int xx = l0; xx < l1; ++xx) {
        const float px = float(xx) + 0.5f;
        const float cov = clampf(0.5f + std::min(px - xl, xr - px), 0.0f, 1.0f);
        if (cov > 0.0f) blend(xx, yy, c, cov);
      }
      const int r0 = std::max(0, fullR + 1);
      const int r1 = std::min(w_, fullR + 2);
      for (int xx = r0; xx < r1; ++xx) {
        const float px = float(xx) + 0.5f;
        const float cov = clampf(0.5f + std::min(px - xl, xr - px), 0.0f, 1.0f);
        if (cov > 0.0f) blend(xx, yy, c, cov);
      }
    } else {
      // Thin slice: no full-coverage pixel, blend the few edge pixels.
      const int xx0 = std::max(0, int(std::floor(xl - 0.5f)));
      const int xx1 = std::min(w_, int(std::ceil(xr + 0.5f)));
      for (int xx = xx0; xx < xx1; ++xx) {
        const float px = float(xx) + 0.5f;
        const float cov = clampf(0.5f + std::min(px - xl, xr - px), 0.0f, 1.0f);
        if (cov > 0.0f) blend(xx, yy, c, cov);
      }
    }
  }
}

void Canvas::roundRectBorder(int x, int y, int w, int h, int r, int thick, Color border, Color fill) {
  if (thick <= 0) {
    roundRect(x, y, w, h, r, fill);
    return;
  }
  roundRect(x, y, w, h, r, border);
  roundRect(x + thick, y + thick, w - thick * 2, h - thick * 2, std::max(0, r - thick), fill);
}

void Canvas::circle(int cx, int cy, float r, Color c) {
  int x0 = std::max(0, int(std::floor(cx - r - 1))), x1 = std::min(w_, int(std::ceil(cx + r + 1)));
  int y0 = std::max(0, int(std::floor(cy - r - 1))), y1 = std::min(h_, int(std::ceil(cy + r + 1)));
  for (int yy = y0; yy < y1; ++yy) {
    float dy = float(yy) + 0.5f - float(cy);
    for (int xx = x0; xx < x1; ++xx) {
      float dx = float(xx) + 0.5f - float(cx);
      float d = std::sqrt(dx * dx + dy * dy) - r;
      float cov = clampf(0.5f - d, 0.0f, 1.0f);
      if (cov > 0.0f) blend(xx, yy, c, cov);
    }
  }
}

void Canvas::ring(int cx, int cy, float r, int thick, Color c) {
  arc(cx, cy, r, thick, 0.0f, float(M_PI * 2.0), c);
}

void Canvas::arc(int cx, int cy, float r, float thick, float a0, float a1, Color c) {
  float sweep = a1 - a0;
  if (sweep <= 0.0f) return;
  if (sweep > float(M_PI * 2.0)) sweep = float(M_PI * 2.0);
  bool full = sweep >= float(M_PI * 2.0) - 0.001f;
  int x0 = std::max(0, int(std::floor(cx - r - thick - 2))), x1 = std::min(w_, int(std::ceil(cx + r + thick + 2)));
  int y0 = std::max(0, int(std::floor(cy - r - thick - 2))), y1 = std::min(h_, int(std::ceil(cy + r + thick + 2)));
  float halfT = thick * 0.5f;
  for (int yy = y0; yy < y1; ++yy) {
    float dy = float(yy) + 0.5f - float(cy);
    for (int xx = x0; xx < x1; ++xx) {
      float dx = float(xx) + 0.5f - float(cx);
      float dist = std::sqrt(dx * dx + dy * dy);
      float cov = clampf(0.5f + halfT - std::fabs(dist - r), 0.0f, 1.0f);
      if (cov <= 0.0f) continue;
      if (!full) {
        float ang = std::atan2(dy, dx) + float(M_PI * 0.5);  // 0 at top, clockwise
        float delta = std::fmod(ang - a0, float(M_PI * 2.0));
        if (delta < 0.0f) delta += float(M_PI * 2.0);
        if (delta > sweep) {
          // round caps at either end
          float cs = std::cos(a0 - float(M_PI * 0.5)), sn = std::sin(a0 - float(M_PI * 0.5));
          float ex = cx + cs * r, ey = cy + sn * r;
          float ce = std::cos(a1 - float(M_PI * 0.5)), se = std::sin(a1 - float(M_PI * 0.5));
          float fx = cx + ce * r, fy = cy + se * r;
          float d1 = std::sqrt((float(xx) + 0.5f - ex) * (float(xx) + 0.5f - ex) +
                               (float(yy) + 0.5f - ey) * (float(yy) + 0.5f - ey)) - halfT;
          float d2 = std::sqrt((float(xx) + 0.5f - fx) * (float(xx) + 0.5f - fx) +
                               (float(yy) + 0.5f - fy) * (float(yy) + 0.5f - fy)) - halfT;
          float cc = clampf(0.5f - std::min(d1, d2), 0.0f, 1.0f);
          if (cc > 0.0f) blend(xx, yy, c, cc);
          continue;
        }
      }
      blend(xx, yy, c, cov);
    }
  }
}

void Canvas::line(float x0, float y0, float x1, float y1, float thick, Color c) {
  float minx = std::min(x0, x1) - thick - 2, maxx = std::max(x0, x1) + thick + 2;
  float miny = std::min(y0, y1) - thick - 2, maxy = std::max(y0, y1) + thick + 2;
  int bx0 = std::max(0, int(std::floor(minx))), bx1 = std::min(w_, int(std::ceil(maxx)));
  int by0 = std::max(0, int(std::floor(miny))), by1 = std::min(h_, int(std::ceil(maxy)));
  float dx = x1 - x0, dy = y1 - y0;
  float len2 = dx * dx + dy * dy;
  float halfT = thick * 0.5f;
  for (int yy = by0; yy < by1; ++yy) {
    for (int xx = bx0; xx < bx1; ++xx) {
      float px = float(xx) + 0.5f - x0, py = float(yy) + 0.5f - y0;
      float t = len2 > 1e-6f ? clampf((px * dx + py * dy) / len2, 0.0f, 1.0f) : 0.0f;
      float qx = px - t * dx, qy = py - t * dy;
      float d = std::sqrt(qx * qx + qy * qy) - halfT;
      float cov = clampf(0.5f - d, 0.0f, 1.0f);
      if (cov > 0.0f) blend(xx, yy, c, cov);
    }
  }
}

void Canvas::glow(int cx, int cy, float radius, Color c, int peakAlpha) {
  if (radius <= 1.0f || peakAlpha <= 0) return;
  int x0 = std::max(0, int(cx - radius)), x1 = std::min(w_, int(cx + radius));
  int y0 = std::max(0, int(cy - radius)), y1 = std::min(h_, int(cy + radius));
  Color cc = c;
  for (int yy = y0; yy < y1; ++yy) {
    float dy = (float(yy) + 0.5f - float(cy)) / radius;
    for (int xx = x0; xx < x1; ++xx) {
      float dx = (float(xx) + 0.5f - float(cx)) / radius;
      float d = std::sqrt(dx * dx + dy * dy);
      if (d >= 1.0f) continue;
      float a = (1.0f - d);
      a = a * a * float(peakAlpha) / 255.0f;
      cc.a = 255;
      blend(xx, yy, cc, a);
    }
  }
}

// --------------------------------------------------------------------------- text

int Canvas::chooseFace(int face, uint32_t cp) {
  Face& want = faces_[face];
  if (want.ok && stbtt_FindGlyphIndex(want.info(), int(cp)) != 0) return face;
  int other = face == FONT_LATIN ? FONT_CJK : FONT_LATIN;
  Face& alt = faces_[other];
  if (alt.ok && stbtt_FindGlyphIndex(alt.info(), int(cp)) != 0) return other;
  return -1;
}

const Canvas::Glyph* Canvas::getGlyph(int face, uint32_t cp, int size) {
  Face& f = faces_[face];
  if (!f.ok) return nullptr;
  uint64_t key = (uint64_t(size) << 32) | uint64_t(cp);
  auto it = f.glyphs.find(key);
  if (it != f.glyphs.end()) return &it->second;
  float scale = stbtt_ScaleForPixelHeight(f.info(), float(size));
  int gi = stbtt_FindGlyphIndex(f.info(), int(cp));
  int advW = 0, lsb = 0;
  stbtt_GetGlyphHMetrics(f.info(), gi, &advW, &lsb);
  Glyph g;
  g.adv = float(advW) * scale;
  int w = 0, h = 0, xoff = 0, yoff = 0;
  unsigned char* bmp = stbtt_GetCodepointBitmap(f.info(), 0, scale, int(cp), &w, &h, &xoff, &yoff);
  if (bmp && w > 0 && h > 0) {
    g.w = w;
    g.h = h;
    g.xoff = xoff;
    g.yoff = yoff;
    g.a.assign(bmp, bmp + size_t(w) * size_t(h));
  }
  if (bmp) std::free(bmp);
  auto res = f.glyphs.emplace(key, std::move(g));
  return &res.first->second;
}

int Canvas::fontLineHeight(int face, int size) {
  Face& f = faces_[face];
  if (!f.ok) return size + 4;
  float s = stbtt_ScaleForPixelHeight(f.info(), float(size));
  return int(std::ceil((f.ascent - f.descent + f.lineGap) * s));
}

int Canvas::textWidth(int face, int size, const std::string& s) {
  float width = 0;
  auto cps = utf8Decode(s);
  int primary = face;
  Face& pf = faces_[primary];
  if (!pf.ok) return 0;
  float pscale = stbtt_ScaleForPixelHeight(pf.info(), float(size));
  for (uint32_t cp : cps) {
    if (cp == '\n') continue;
    int used = chooseFace(primary, cp);
    if (used < 0) continue;
    const Glyph* g = getGlyph(used, cp, size);
    if (!g) continue;
    if (used == primary) {
      width += g->adv;
    } else {
      // same pixel size; recompute advance with primary scale-like size
      width += g->adv;
    }
  }
  (void)pscale;
  return int(std::lround(width));
}

void Canvas::drawRun(int primary, int size, int& x, int baseline, Color c, uint32_t cp) {
  int used = chooseFace(primary, cp);
  if (used < 0) return;
  const Glyph* g = getGlyph(used, cp, size);
  if (!g) return;
  int gx = x + g->xoff;
  int gy = baseline + g->yoff;
  for (int yy = 0; yy < g->h; ++yy) {
    for (int xx = 0; xx < g->w; ++xx) {
      uint8_t a = g->a[size_t(yy) * size_t(g->w) + size_t(xx)];
      if (a) blend(gx + xx, gy + yy, c, float(a) / 255.0f);
    }
  }
  x += int(std::lround(g->adv));
}

int Canvas::text(int face, int size, int x, int y, Color c, const std::string& s) {
  Face& f = faces_[face];
  if (!f.ok) return 0;
  float scale = stbtt_ScaleForPixelHeight(f.info(), float(size));
  int baseline = y + int(std::lround(float(f.ascent) * scale));
  int cur = x;
  int start = x;
  for (uint32_t cp : utf8Decode(s)) {
    if (cp == '\n') continue;
    drawRun(face, size, cur, baseline, c, cp);
  }
  return cur - start;
}

int Canvas::textEllipsis(int face, int size, int x, int y, int maxW, Color c, const std::string& s,
                        int align) {
  std::string out = s;
  int w = textWidth(face, size, out);
  if (maxW > 0 && w > maxW) {
    auto cps = utf8Decode(s);
    std::string ell = "…";
    int ellW = textWidth(face, size, ell);
    std::string cur;
    int curW = 0;
    for (uint32_t cp : cps) {
      std::string ch = utf8Encode(cp);
      int cw = textWidth(face, size, ch);
      if (curW + cw + ellW > maxW) break;
      cur += ch;
      curW += cw;
    }
    out = cur + ell;
    w = textWidth(face, size, out);
  }
  int drawX = x;
  if (align == 1) drawX = x + (maxW > 0 ? (maxW - w) / 2 : -w / 2);
  else if (align == 2) drawX = x + (maxW > 0 ? maxW - w : -w);
  text(face, size, drawX, y, c, out);
  return w;
}

std::vector<std::string> Canvas::wrapText(int face, int size, int maxW, const std::string& s,
                                          int maxLines) {
  auto cps = utf8Decode(s);
  auto isNoStart = [](uint32_t cp) {
    switch (cp) {
      case 0xFF0C: case 0x3002: case 0x3001: case 0xFF1B: case 0xFF1A:
      case 0xFF01: case 0xFF1F: case 0x002C: case 0x002E: case 0x003B:
      case 0x003A: case 0x0021: case 0x003F: case 0xFF09: case 0x3009:
      case 0x300B: case 0x300D: case 0x300F: case 0x201D: case 0x2019:
      case 0x2026: case 0x00B7:
        return true;
      default:
        return false;
    }
  };
  auto isWordChar = [](uint32_t c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
           c == '_' || c == '-' || c == '/' || c == '.' || c == '+' || c == '#';
  };
  auto widthOf = [&](uint32_t cp) { return textWidth(face, size, utf8Encode(cp)); };
  auto toStr = [](const std::vector<uint32_t>& v) {
    std::string r;
    for (uint32_t c : v) r += utf8Encode(c);
    return r;
  };
  std::vector<std::vector<uint32_t>> lines;
  std::vector<uint32_t> cur;
  int curW = 0;
  auto trimLast = [&]() {
    if (lines.empty()) return;
    std::vector<uint32_t>& last = lines.back();
    const int ellW = textWidth(face, size, "…");
    int w = 0;
    for (uint32_t c : last) w += widthOf(c);
    while (!last.empty() && w + ellW > maxW) {
      w -= widthOf(last.back());
      last.pop_back();
    }
    lines.back() = last;
  };
  auto finishTruncated = [&]() {
    trimLast();
    std::vector<std::string> out;
    for (size_t i = 0; i < lines.size(); ++i) {
      std::string l = toStr(lines[i]);
      if (i + 1 == lines.size()) l += "…";
      out.push_back(l);
    }
    return out;
  };
  for (size_t i = 0; i < cps.size(); ++i) {
    uint32_t cp = cps[i];
    if (cp == '\n') {
      lines.push_back(cur);
      cur.clear();
      curW = 0;
      if (int(lines.size()) >= maxLines) {
        if (i + 1 < cps.size()) return finishTruncated();
        break;
      }
      continue;
    }
    int cw = widthOf(cp);
    if (!cur.empty() && curW + cw > maxW) {
      if (isNoStart(cp) && cp >= 0x80 && cur.size() >= 2) {
        // Kinsoku: keep closing (CJK) punctuation with the preceding character.
        uint32_t moved = cur.back();
        cur.pop_back();
        lines.push_back(cur);
        cur.clear();
        cur.push_back(moved);
        curW = widthOf(moved);
      } else if (isWordChar(cp)) {
        // Keep ASCII words together: move the trailing partial word to the next line.
        size_t k = cur.size();
        while (k > 0 && isWordChar(cur[size_t(k - 1)])) --k;
        if (k > 0 && k < cur.size()) {
          std::vector<uint32_t> tail(cur.begin() + std::ptrdiff_t(k), cur.end());
          cur.resize(k);
          lines.push_back(cur);
          cur = tail;
          curW = 0;
          for (uint32_t tc : cur) curW += widthOf(tc);
        } else {
          lines.push_back(cur);
          cur.clear();
          curW = 0;
        }
      } else {
        lines.push_back(cur);
        cur.clear();
        curW = 0;
      }
      if (int(lines.size()) >= maxLines) return finishTruncated();
    }
    cur.push_back(cp);
    curW += cw;
  }
  if (!cur.empty() && int(lines.size()) < maxLines) lines.push_back(cur);
  std::vector<std::string> out;
  out.reserve(lines.size());
  for (const auto& l : lines) out.push_back(toStr(l));
  return out;
}

int Canvas::paragraph(int face, int size, int x, int y, int maxW, int lineH, Color c,
                      const std::string& s, int maxLines) {
  auto lines = wrapText(face, size, maxW, s, maxLines);
  int yy = y;
  for (const auto& l : lines) {
    text(face, size, x, yy, c, l);
    yy += lineH;
  }
  return int(lines.size()) * lineH;
}

}  // namespace bd
