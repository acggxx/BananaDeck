#include "ui_kit.h"

#include <algorithm>
#include <cmath>

#include "theme.h"

namespace bd {
namespace ui {
namespace {

constexpr float kPi = 3.14159265358979323846f;

int styleRadius(int w, int h) {
  const int lim = std::max(0, std::min(w, h) / 2);
  return std::clamp(theme::STYLE.radius, 0, lim);
}

int styleBorder(int w, int h) {
  const int lim = std::max(0, std::min(w, h) / 2);
  return std::clamp(theme::STYLE.borderWidth, 0, lim);
}

int styleShadow(bool shadow) {
  if (!shadow || !theme::STYLE.shadowEnabled) return 0;
  return std::clamp(theme::STYLE.shadowOffset, 0, 12);
}

// Fills a horizontal band inside a themed card's inner (fill) rounded shape.
// `topBand` anchors the band at the top inner edge, otherwise at the bottom.
void innerBand(Canvas& c, int x, int y, int w, int h, int bw, int radius, bool topBand,
               int bandH, Color color) {
  if (bandH <= 0 || w <= 2 * bw || h <= 2 * bw) return;
  const int innerW = w - 2 * bw;
  const int innerH = h - 2 * bw;
  const int ri = std::max(0, std::min(radius, std::min(innerW, innerH) / 2) - bw);
  const int rows = std::min(bandH, innerH);
  for (int k = 0; k < rows; ++k) {
    const int dy = topBand ? k : (innerH - rows + k);
    int inset = 0;
    if (ri > 0) {
      const float fromEdge = topBand ? (float(dy) + 0.5f) : (float(innerH - 1 - dy) + 0.5f);
      const float centerDist = float(ri) - fromEdge;
      if (centerDist > 0.0f) {
        const float sq = float(ri) * float(ri) - centerDist * centerDist;
        inset = int(std::ceil(float(ri) - std::sqrt(std::max(0.0f, sq))));
      }
    }
    const int rowW = innerW - 2 * inset;
    if (rowW > 0) c.fillRect(x + bw + inset, y + bw + dy, rowW, 1, color);
  }
}

void frame(Canvas& c, float x, float y, float w, float h, float stroke,
           Color border, Color fill) {
  c.fillRect(int(std::lround(x)), int(std::lround(y)),
             int(std::lround(w)), int(std::lround(h)), border);
  float pad = stroke;
  c.fillRect(int(std::lround(x + pad)), int(std::lround(y + pad)),
             std::max(1, int(std::lround(w - 2 * pad))),
             std::max(1, int(std::lround(h - 2 * pad))), fill);
}

// Shorten text with an ellipsis so it fits maxW (UTF-8 / codepoint safe).
std::string fitText(Canvas& c, int size, int maxW, const std::string& s) {
  if (maxW <= 0) return std::string();
  if (c.textWidth(FONT_LATIN, size, s) <= maxW) return s;
  const std::string ell = "…";
  const int ellW = c.textWidth(FONT_LATIN, size, ell);
  std::string out;
  int w = 0;
  for (uint32_t cp : utf8Decode(s)) {
    const std::string ch = utf8Encode(cp);
    const int cw = c.textWidth(FONT_LATIN, size, ch);
    if (w + cw + ellW > maxW) break;
    out += ch;
    w += cw;
  }
  return out + ell;
}

}  // namespace

void surface(Canvas& c, int x, int y, int w, int h, Color fill, Color border,
             bool shadow) {
  const int r = styleRadius(w, h);
  const int bw = styleBorder(w, h);
  const int sh = styleShadow(shadow);
  if (sh > 0) {
    if (r > 0)
      c.roundRect(x + sh, y + sh, w, h, r, theme::SHADOW);
    else
      c.fillRect(x + sh, y + sh, w, h, theme::SHADOW);
  }
  if (r > 0) {
    c.roundRectBorder(x, y, w, h, r, bw, border, fill);
  } else if (bw > 0) {
    c.fillRect(x, y, w, h, border);
    c.fillRect(x + bw, y + bw, w - bw * 2, h - bw * 2, fill);
  } else {
    c.fillRect(x, y, w, h, fill);
  }
}

void topAccent(Canvas& c, int x, int y, int w, Color color) {
  const int ah = std::clamp(theme::STYLE.accentBarHeight, 0, 12);
  if (ah <= 0 || w <= 0) return;
  const int bw = styleBorder(w, 64);
  if (bw > 0 && w <= bw * 2) return;
  const int r = std::clamp(theme::STYLE.radius, 0, w / 2);
  if (r <= 0) {
    c.fillRect(x + bw, y + bw, w - bw * 2, ah, color);
    return;
  }
  innerBand(c, x, y, w, 2 * bw + ah + 2 * r, bw, r, true, ah, color);
}

void divider(Canvas& c, int y) {
  c.fillRect(Margin, y, ContentW, Border, theme::LINE);
}

void icon(Canvas& c, Icon kind, int cx, int cy, int glyph, Color col, Color cut) {
  const float k = float(glyph) / 32.0f;
  const float stroke = std::max(1.0f, 2.0f * k);
  auto x = [&](float v) { return cx + v * k; };
  auto y = [&](float v) { return cy + v * k; };
  auto w = [&](float v) { return std::max(1, int(std::lround(v * k))); };
  auto rect = [&](float rx, float ry, float rw, float rh, Color color) {
    c.fillRect(int(std::lround(x(rx))), int(std::lround(y(ry))),
               w(rw), w(rh), color);
  };
  auto line = [&](float x0, float y0, float x1, float y1) {
    c.line(x(x0), y(y0), x(x1), y(y1), stroke, col);
  };
  auto inset = [&](float rx, float ry, float rw, float rh) {
    frame(c, x(rx), y(ry), rw * k, rh * k, stroke, col, cut);
  };
  auto arc = [&](float ry, float r, float a0, float a1, float th) {
    c.arc(int(std::lround(x(0))), int(std::lround(y(ry))), r * k,
          std::max(1.0f, th * k), a0, a1, col);
  };

  switch (kind) {
    case Icon::Chip:
      inset(-12, -12, 24, 24);
      rect(-4, -4, 8, 8, col);
      for (int i = -1; i <= 1; ++i) {
        rect(-16, i * 6 - 1, 4, 2, col);
        rect(12, i * 6 - 1, 4, 2, col);
        rect(i * 6 - 1, -16, 2, 4, col);
        rect(i * 6 - 1, 12, 2, 4, col);
      }
      break;
    case Icon::Memory:
      inset(-16, -8, 32, 16);
      for (int i = -1; i <= 1; ++i) {
        rect(i * 9 - 3, -4, 6, 8, col);
        rect(i * 9 - 1, 8, 2, 4, col);
      }
      break;
    case Icon::Gpu:
      inset(-16, -10, 32, 20);
      c.ring(int(std::lround(x(0))), int(std::lround(y(-1))), 5 * k,
             std::max(1, int(std::lround(2 * k))), col);
      rect(-2, -3, 4, 4, col);
      rect(-12, 10, 2, 4, col);
      rect(-4, 10, 2, 4, col);
      break;
    case Icon::Network:
      for (int i = 0; i < 3; ++i) arc(11, 6.0f + i * 5.0f, -kPi * .25f, kPi * .25f, 2.4f);
      rect(-2, 6, 4, 4, col);
      break;
    case Icon::System:
      inset(-15, -12, 30, 20);
      rect(-8, 8, 16, 2, col);
      rect(-1, 10, 2, 4, col);
      rect(-7, 14, 14, 2, col);
      break;
    case Icon::Chat:
      rect(-15, -12, 24, 17, col);
      rect(-10, 5, 5, 4, col);
      rect(-6, -3, 22, 16, col);
      rect(11, 13, 5, 4, col);
      rect(-10, -8, 14, 2, cut);
      rect(0, 2, 14, 2, cut);
      break;
    case Icon::Clock:
      c.ring(int(std::lround(x(0))), int(std::lround(y(0))), 10 * k,
             std::max(1, int(std::lround(3 * k))), col);
      rect(-1, -6, 2, 6, col);
      rect(0, -1, 5, 2, col);
      break;
    case Icon::Monitor:
      inset(-16, -12, 32, 22);
      rect(-2, 10, 4, 5, col);
      rect(-12, 15, 24, 2, col);
      break;
    case Icon::Wifi:
      for (int i = 0; i < 3; ++i) arc(10, 6.0f + i * 6.0f, -kPi * .25f, kPi * .25f, 2.6f);
      rect(-2, 7, 4, 4, col);
      break;
    case Icon::Shield:
      inset(-12, -14, 24, 28);
      line(-6, 0, -1, 5);
      line(-1, 5, 7, -5);
      break;
  }
}

void iconTile(Canvas& c, int x, int y, int glyph, Icon kind, Color color) {
  const int tile = glyph + 20;
  surface(c, x, y, tile, tile, theme::SURFACE2, theme::BORDER, false);
  icon(c, kind, x + tile / 2, y + tile / 2, glyph, color);
}

int chipWidth(Canvas& c, const std::string& text, bool dot) {
  return c.textWidth(FONT_LATIN, 20, text) + 12 + (dot ? 18 : 0);
}

int chip(Canvas& c, int x, int y, const std::string& text, Color border,
         Color textColor, bool dot, Color dotColor) {
  constexpr int h = 36;
  const int w = chipWidth(c, text, dot);
  surface(c, x, y, w, h, theme::SURFACE2, border, false);
  int tx = x + 6;
  if (dot) {
    c.fillRect(tx, y + (h - 10) / 2, 10, 10, dotColor);
    tx += 18;
  }
  const int lh = c.fontLineHeight(FONT_LATIN, 20);
  c.text(FONT_LATIN, 20, tx, y + (h - lh) / 2, textColor, text);
  return w;
}

int headerChipWidth(Canvas& c, const std::string& text, bool dot) {
  return 2 + 16 + (dot ? 12 + 12 : 0) + c.textWidth(FONT_LATIN, 20, text) + 16 + 2;
}

int headerChip(Canvas& c, int x, int y, const std::string& text, Color dotColor,
               Color textColor, float dotAlpha) {
  const int w = headerChipWidth(c, text, true);
  surface(c, x, y, w, 60, theme::SURFACE, theme::BORDER, true);
  Color dot = dotColor;
  dot.a = uint8_t(std::lround(std::clamp(float(dotColor.a) * dotAlpha, 0.0f, 255.0f)));
  // fillRect now applies the colour's own alpha directly; pre-compensate so the
  // pulsing chip dot keeps the same effective coverage as the old code path.
  dot.a = uint8_t(int(float(dot.a) / 255.0f * float(dot.a) + 0.5f));
  c.fillRect(x + 18, y + 24, 12, 12, dot);
  const int lh = c.fontLineHeight(FONT_LATIN, 20);
  c.text(FONT_LATIN, 20, x + 42, y + (60 - lh) / 2, textColor, text);
  return w;
}

void button(Canvas& c, int x, int y, const std::string& label, bool selected) {
  surface(c, x, y, ButtonW, ButtonH, selected ? theme::SURFACE2 : theme::SURFACE,
          selected ? theme::ACCENT : theme::BORDER, true);
  if (selected) {
    const int r = styleRadius(ButtonW, ButtonH);
    const int bw = styleBorder(ButtonW, ButtonH);
    if (r > 0)
      innerBand(c, x, y, ButtonW, ButtonH, bw, r, false, 4, theme::ACCENT);
    else
      c.fillRect(x + bw, y + ButtonH - 6, ButtonW - bw * 2, 4, theme::ACCENT);
  }
  textCenter(c, 24, x + 2, y + 2, ButtonW - 4, ButtonH - 4,
             selected ? theme::ACCENT : theme::TEXT, label);
}

int themeButtonWidth(Canvas& c, const std::string& label) {
  const int tw = c.textWidth(FONT_LATIN, 24, label);
  return std::clamp(44 + tw + 14, ButtonW, 200);
}

void themeButton(Canvas& c, int x, int y, const std::string& label) {
  const int w = themeButtonWidth(c, label);
  surface(c, x, y, w, ButtonH, theme::SURFACE, theme::BORDER, true);
  const int r = styleRadius(w, ButtonH);
  if (r > 0) {
    c.roundRectBorder(x + 18, y + 21, 18, 18, std::min(r, 8), 2, theme::BORDER, theme::ACCENT);
  } else {
    c.fillRect(x + 18, y + 21, 18, 18, theme::ACCENT);
    c.fillRect(x + 18, y + 21, 18, 2, theme::BORDER);
    c.fillRect(x + 18, y + 37, 18, 2, theme::BORDER);
    c.fillRect(x + 18, y + 21, 2, 18, theme::BORDER);
    c.fillRect(x + 34, y + 21, 2, 18, theme::BORDER);
  }
  const int lh = c.fontLineHeight(FONT_LATIN, 24);
  c.textEllipsis(FONT_LATIN, 24, x + 44, y + (ButtonH - lh) / 2, w - 44 - 14, theme::TEXT, label,
                 0);
}

int keyHintWidth(Canvas& c, const std::string& key, const std::string& desc) {
  const int bw = std::max(36, c.textWidth(FONT_LATIN, 20, key) + 12);
  return bw + 8 + c.textWidth(FONT_LATIN, 20, desc);
}

int keyHint(Canvas& c, int x, int cy, const std::string& key,
            const std::string& desc, Color keyColor, Color descColor) {
  const int kw = c.textWidth(FONT_LATIN, 20, key);
  const int bw = std::max(36, kw + 12);
  const int by = cy - 16;
  surface(c, x, by, bw, 32, theme::SURFACE, theme::BORDER, true);
  textCenter(c, 20, x + 2, by + 2, bw - 4, 28, keyColor, key);
  const int lh = c.fontLineHeight(FONT_LATIN, 20);
  c.text(FONT_LATIN, 20, x + bw + 8, cy - lh / 2, descColor, desc);
  return bw + 8 + c.textWidth(FONT_LATIN, 20, desc);
}

void sectionHeading(Canvas& c, int x, int y, int w, const std::string& title,
                    const std::string& meta, Color metaColor) {
  c.fillRect(x, y, 4, 32, theme::ACCENT);
  c.textEllipsis(FONT_LATIN, 32, x + 16, y, w - 16, theme::TEXT, title, 0);
  if (!meta.empty())
    c.textEllipsis(FONT_LATIN, 20, x + 16, y + 36, w - 16, metaColor, meta, 0);
}

void pageHeader(Canvas& c, int y, const std::string& title,
                const std::string& hostChip, Color hostDot,
                const std::string& status, Color statusDot) {
  const int tx = Margin + 16;
  c.fillRect(Margin, y + 14, 4, 32, theme::ACCENT);
  const int tw = c.textWidth(FONT_LATIN, 40, title);
  const int lh = c.fontLineHeight(FONT_LATIN, 40);
  c.text(FONT_LATIN, 40, tx, y + (HeaderH - lh) / 2, theme::TEXT, title);
  const int sw = c.textWidth(FONT_LATIN, 20, status);
  const int gx = Right - 20 - sw;
  if (!hostChip.empty()) {
    const int chipX = tx + tw + Space12;
    const int maxChipW = gx - Space12 - chipX;
    constexpr int kChipOverhead = 12 + 18;  // chipWidth: 6+6 padding + dot 10 + 8 gap
    if (maxChipW >= kChipOverhead + 20) {
      const std::string fitted = fitText(c, 20, maxChipW - kChipOverhead, hostChip);
      chip(c, chipX, y + 12, fitted, theme::BORDER, theme::TEXT, true, hostDot);
    }
  }
  c.fillRect(gx, y + 24, 12, 12, statusDot);
  const int slh = c.fontLineHeight(FONT_LATIN, 20);
  c.text(FONT_LATIN, 20, gx + 20, y + (HeaderH - slh) / 2, theme::TEXT_DIM, status);
}

int textCenter(Canvas& c, int size, int x, int y, int w, int h, Color color,
               const std::string& text) {
  const int tw = c.textWidth(FONT_LATIN, size, text);
  const int lh = c.fontLineHeight(FONT_LATIN, size);
  c.text(FONT_LATIN, size, x + (w - tw) / 2, y + (h - lh) / 2, color, text);
  return tw;
}

}  // namespace ui
}  // namespace bd
