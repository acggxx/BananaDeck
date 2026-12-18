// BananaDeck — dual-screen UI drawing (BananaOS flat pixel-grid theme).
//
// Layout contract: 1024 x 768 per panel, 40px side margins (content 40..984),
// 2px borders, 4px hard shadows, square corners everywhere. Columns are 304px
// wide with 16px gutters (304*3 + 16*2 = 944).
//
// Typography: tuned for the small RG DS / RG DS Plus panels — nothing below
// 20px, body copy 22-24px, card titles 30-38px. All copy is bilingual and
// follows the system language (see i18n.h).
#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "qrcode.h"

namespace bd {

namespace {

constexpr int TOP_H = 768;
constexpr int BY = 768;
constexpr int MARGIN = 40;
constexpr int RIGHT = 984;
constexpr float PI = 3.14159265358979323846f;

constexpr const char* kReleasesUrl = "https://github.com/acggxx/BananaDeck/releases/";

enum IconKind {
  ICON_CHIP = 0, ICON_MEM, ICON_GPU, ICON_NET, ICON_SYS,
  ICON_CHAT, ICON_MONITOR, ICON_WIFI, ICON_CLOCK, ICON_SHIELD
};

int pctInt(bool has, double pct) {
  if (!has) return 0;
  int v = int(std::lround(pct));
  return std::clamp(v, 0, 100);
}

std::string tempText(bool has, double t) {
  if (!has) return "--°C";
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%d°C", int(std::lround(t)));
  return buf;
}

// Pick the pixel Latin face for pure-ASCII strings, CJK face otherwise.
int faceFor(const std::string& s) {
  for (unsigned char ch : s) {
    if (ch >= 0x80) return FONT_CJK;
  }
  return FONT_LATIN;
}

std::string timeAgo(double ts, double epochNow) {
  if (ts < 1e9) return T("刚刚", "just now");
  double d = epochNow - ts;
  if (d < 0) d = 0;
  if (d < 60) return T("刚刚", "just now");
  if (d < 3600) {
    int m = int(d / 60);
    if (isEn()) return std::to_string(m) + (m == 1 ? " min ago" : " min ago");
    return std::to_string(m) + " 分钟前";
  }
  int h = int(d / 3600);
  if (isEn()) return std::to_string(h) + (h == 1 ? " hr ago" : " hrs ago");
  return std::to_string(h) + " 小时前";
}

std::string notifyAppName(const std::string& app) {
  if (app == "qq") return "QQ";
  if (app == "wechat") return isEn() ? "WeChat" : "微信";
  if (app == "discord") return "Discord";
  return T("通知", "Notify");
}

Color notifyAppColor(const std::string& app) {
  if (app == "qq") return theme::QQ;
  if (app == "wechat") return theme::WECHAT;
  if (app == "discord") return theme::DISCORD;
  return theme::BLUE;
}

std::string notifyBadgeGlyph(const std::string& app) {
  if (app == "qq") return "Q";
  if (app == "wechat") return isEn() ? "W" : "微";
  if (app == "discord") return "D";
  return isEn() ? "N" : "通";
}

// Theme-aware panel: respects theme::STYLE (radius, borderWidth, shadowOffset, shadowEnabled).
void hardBox(Canvas& c, int x, int y, int w, int h, Color fill, Color border,
             bool shadow = true, int sh = 4) {
  const int r = theme::STYLE.radius;
  const int bw = theme::STYLE.borderWidth;
  int effSh = (shadow && theme::STYLE.shadowEnabled)
                  ? (sh >= 4 ? theme::STYLE.shadowOffset : std::max(0, theme::STYLE.shadowOffset - 1))
                  : 0;
  if (r <= 0) {
    if (effSh > 0) c.fillRect(x + effSh, y + effSh, w, h, theme::SHADOW);
    if (bw > 0) {
      c.fillRect(x, y, w, h, border);
      c.fillRect(x + bw, y + bw, w - bw * 2, h - bw * 2, fill);
    } else {
      c.fillRect(x, y, w, h, fill);
    }
  } else {
    if (effSh > 0) c.roundRect(x + effSh, y + effSh, w, h, r, theme::SHADOW);
    c.roundRectBorder(x, y, w, h, r, bw, border, fill);
  }
}

void insetBox(Canvas& c, int x, int y, int w, int h, Color fill, Color border) {
  const int r = std::min(theme::STYLE.radius / 2, 6);
  const int bw = theme::STYLE.borderWidth;
  if (r <= 0) {
    if (bw > 0) {
      c.fillRect(x, y, w, h, border);
      c.fillRect(x + bw, y + bw, w - bw * 2, h - bw * 2, fill);
    } else {
      c.fillRect(x, y, w, h, fill);
    }
  } else {
    c.roundRectBorder(x, y, w, h, r, bw, border, fill);
  }
}

void drawAccentBar(Canvas& c, int x, int y, int w, Color col) {
  int ah = theme::STYLE.accentBarHeight;
  if (ah <= 0) return;
  int bw = theme::STYLE.borderWidth;
  int inset = bw + std::min(theme::STYLE.radius / 2, 8);
  if (w > inset * 2) c.fillRect(x + inset, y + bw, w - inset * 2, ah, col);
}

int textCenter(Canvas& c, int face, int size, int x, int y, int w, int h, Color col,
               const std::string& s) {
  int tw = c.textWidth(face, size, s);
  int lh = c.fontLineHeight(face, size);
  c.text(face, size, x + (w - tw) / 2, y + (h - lh) / 2, col, s);
  return tw;
}

int drawTagW(Canvas& c, const std::string& s, int size) {
  return c.textWidth(faceFor(s), size, s) + 24;
}

constexpr int HINT_KEY_SIZE = 20;
constexpr int HINT_DESC_SIZE = 20;
constexpr int HINT_H = 32;

int keyHintWidth(Canvas& c, const std::string& key, const std::string& desc) {
  int kw = c.textWidth(FONT_LATIN, HINT_KEY_SIZE, key);
  int bw = std::max(34, kw + 16);
  return bw + 8 + c.textWidth(faceFor(desc), HINT_DESC_SIZE, desc);
}

int drawKeyHint(Canvas& c, int x, int cy, const std::string& key, const std::string& desc,
                Color keyCol, Color descCol) {
  int kw = c.textWidth(FONT_LATIN, HINT_KEY_SIZE, key);
  int bw = std::max(34, kw + 16);
  int by = cy - HINT_H / 2;
  hardBox(c, x, by, bw, HINT_H, theme::SURFACE, theme::BORDER, true, 2);
  textCenter(c, FONT_LATIN, HINT_KEY_SIZE, x + 2, by + 2, bw - 4, HINT_H - 4, keyCol, key);
  int dx = x + bw + 8;
  int dface = faceFor(desc);
  int lh = c.fontLineHeight(dface, HINT_DESC_SIZE);
  c.text(dface, HINT_DESC_SIZE, dx, cy - lh / 2, descCol, desc);
  return bw + 8 + c.textWidth(dface, HINT_DESC_SIZE, desc);
}

void drawSectionLabel(Canvas& c, int x, int y, const std::string& s, int size = 24) {
  int lh = c.fontLineHeight(faceFor(s), size);
  int bh = 24;
  c.fillRect(x, y + (lh - bh) / 2, 6, bh, theme::ACCENT);
  c.text(faceFor(s), size, x + 16, y, theme::TEXT_DIM, s);
}

// ---- QR download card (connection & settings page) -------------------------
void drawQrCard(Canvas& c, int x, int y, int w, int h) {
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  c.fillRect(x + 2, y + 2, w - 4, 5, theme::ACCENT);

  static QrCode qr;
  static bool qrOk = qrEncodeText(kReleasesUrl, qr);

  const std::string title = T("扫码下载电脑端", "Get BananaDeck PC");
  const int tface = faceFor(title);
  const int tsize = isEn() ? 26 : 28;
  const int titleH = 44;

  int maxByH = h - 24 - titleH - 12 - 12 - 50 - 12;
  int avail = std::min(w - 48, std::max(80, maxByH));
  int scale = std::max(4, avail / 41);
  int qrPx = 41 * scale;  // modules + 4-module quiet zone on each side
  int panel = qrPx + 12;
  int totalH = titleH + 12 + panel + 14 + 50;
  int ty = y + std::max(12, (h - totalH) / 2);

  int tw = c.textWidth(tface, tsize, title);
  c.text(tface, tsize, x + (w - tw) / 2, ty, theme::TEXT, title);

  int px = x + (w - panel) / 2;
  int py = ty + titleH + 12;
  c.fillRect(px, py, panel, panel, rgb(0xFFFFFF));
  if (qrOk) {
    int ox = px + 6 + 4 * scale;
    int oy = py + 6 + 4 * scale;
    Color dk = rgb(0x0A0A10);
    for (int my = 0; my < qr.size; ++my) {
      for (int mx = 0; mx < qr.size; ++mx) {
        if (qr.at(mx, my)) c.fillRect(ox + mx * scale, oy + my * scale, scale, scale, dk);
      }
    }
  }
  // thin frame around the white panel
  c.fillRect(px - 2, py - 2, panel + 4, 2, theme::BORDER);
  c.fillRect(px - 2, py + panel, panel + 4, 2, theme::BORDER);
  c.fillRect(px - 2, py - 2, 2, panel + 4, theme::BORDER);
  c.fillRect(px + panel, py - 2, 2, panel + 4, theme::BORDER);

  const char* l1 = "github.com/acggxx/";
  const char* l2 = "BananaDeck/releases/";
  int usz = 20;
  while (usz > 14 && std::max(c.textWidth(FONT_LATIN, usz, l1), c.textWidth(FONT_LATIN, usz, l2)) > w - 32)
    --usz;
  int uy = py + panel + 14;
  c.text(FONT_LATIN, usz, x + (w - c.textWidth(FONT_LATIN, usz, l1)) / 2, uy, theme::TEXT_DIM, l1);
  c.text(FONT_LATIN, usz, x + (w - c.textWidth(FONT_LATIN, usz, l2)) / 2, uy + 25, theme::TEXT_DIM, l2);
}

}  // namespace

void App::drawIcon(Canvas& c, int kind, int cx, int cy, Color col) {
  switch (kind) {
    case ICON_CHIP: {
      insetBox(c, cx - 12, cy - 12, 24, 24, theme::SURFACE2, col);
      c.fillRect(cx - 4, cy - 4, 8, 8, col);
      for (int i = -1; i <= 1; ++i) {
        c.fillRect(cx - 16, cy + i * 6 - 1, 4, 2, col);
        c.fillRect(cx + 12, cy + i * 6 - 1, 4, 2, col);
        c.fillRect(cx + i * 6 - 1, cy - 16, 2, 4, col);
        c.fillRect(cx + i * 6 - 1, cy + 12, 2, 4, col);
      }
      break;
    }
    case ICON_MEM: {
      insetBox(c, cx - 16, cy - 8, 32, 16, theme::SURFACE2, col);
      for (int i = -1; i <= 1; ++i) {
        c.fillRect(cx + i * 9 - 3, cy - 4, 6, 8, col);
        c.fillRect(cx + i * 9 - 1, cy + 8, 2, 4, col);
      }
      break;
    }
    case ICON_GPU: {
      insetBox(c, cx - 16, cy - 10, 32, 20, theme::SURFACE2, col);
      c.ring(cx, cy - 1, 5, 2, col);
      c.fillRect(cx - 2, cy - 3, 4, 4, col);
      c.fillRect(cx - 12, cy + 10, 2, 4, col);
      c.fillRect(cx - 4, cy + 10, 2, 4, col);
      break;
    }
    case ICON_NET: {
      for (int i = 0; i < 3; ++i) {
        float r = 6.0f + i * 5.0f;
        c.arc(cx, cy + 11, r, 2.4f, -PI * 0.25f, PI * 0.25f, col);
      }
      c.fillRect(cx - 2, cy + 6, 4, 4, col);
      break;
    }
    case ICON_SYS: {
      insetBox(c, cx - 15, cy - 12, 30, 20, theme::SURFACE2, col);
      c.fillRect(cx - 8, cy + 8, 16, 2, col);
      c.fillRect(cx - 1, cy + 10, 2, 4, col);
      c.fillRect(cx - 7, cy + 14, 14, 2, col);
      break;
    }
    case ICON_CHAT: {
      c.fillRect(cx - 15, cy - 12, 24, 17, col);
      c.fillRect(cx - 10, cy + 5, 5, 4, col);
      c.fillRect(cx - 6, cy - 3, 22, 16, col);
      c.fillRect(cx + 11, cy + 13, 5, 4, col);
      c.fillRect(cx - 10, cy - 8, 14, 2, theme::SURFACE2);
      c.fillRect(cx, cy + 2, 14, 2, theme::SURFACE2);
      break;
    }
    case ICON_CLOCK: {
      c.ring(cx, cy, 10, 3, col);
      c.fillRect(cx - 1, cy - 6, 2, 6, col);
      c.fillRect(cx, cy - 1, 5, 2, col);
      break;
    }
    case ICON_MONITOR: {
      c.fillRect(cx - 17, cy - 12, 34, 22, col);
      c.fillRect(cx - 15, cy - 10, 30, 18, theme::SURFACE2);
      c.fillRect(cx - 2, cy + 10, 4, 5, col);
      c.fillRect(cx - 12, cy + 15, 24, 2, col);
      break;
    }
    case ICON_WIFI: {
      for (int i = 0; i < 3; ++i)
        c.arc(cx, cy + 10, 6.0f + i * 6.0f, 2.6f, -PI * 0.25f, PI * 0.25f, col);
      c.fillRect(cx - 2, cy + 7, 4, 4, col);
      break;
    }
    case ICON_SHIELD: {
      insetBox(c, cx - 12, cy - 14, 24, 28, theme::SURFACE2, col);
      c.line(float(cx - 6), float(cy), float(cx - 1), float(cy + 5), 2.4f, col);
      c.line(float(cx - 1), float(cy + 5), float(cx + 7), float(cy - 5), 2.4f, col);
      break;
    }
    default:
      break;
  }
}

App::App() { now_ = 0; }

void App::addHistory(double down, double up, double cpu, double mem, double gpu) {
  auto push = [](std::deque<double>& q, double v) {
    q.push_back(v);
    while (q.size() > 60) q.pop_front();
  };
  push(downHist, down);
  push(upHist, up);
  push(cpuHist, cpu);
  push(memHist, mem);
  push(gpuHist, gpu);
}

void App::ingest(const State& st, double now) {
  addHistory(st.net_down, st.net_up, st.cpu_pct, st.mem_pct, st.gpu_pct);
  if (st.last_notify_id > 0 && st.last_notify_id != lastSeenNotify) {
    lastSeenNotify = st.last_notify_id;
    flashUntil = now + 4.0;
  }
  if (!st.notifies.empty()) {
    lastNotifyApp = st.notifies.front().app;
    lastNotifyTitle = st.notifies.front().title;
  }
}

void App::drawSpark(Canvas& c, int x, int y, int w, int h, const std::deque<double>& hist,
                    Color color) {
  int n = int(hist.size());
  if (n < 2) return;
  double mx = 1.0;
  for (double v : hist) mx = std::max(mx, v);
  auto pt = [&](int i) {
    int px = x + int(std::lround(double(i) * double(w - 1) / double(n - 1)));
    int py = y + h - int(std::lround(std::clamp(hist[i] / mx, 0.0, 1.0) * double(h - 2)));
    return std::pair<int, int>(px, py);
  };
  Color fill = withAlpha(color, 24);
  for (int i = 0; i < n - 1; ++i) {
    auto [x0, y0] = pt(i);
    auto [x1, y1] = pt(i + 1);
    for (int px = x0; px <= x1; ++px) {
      float t = (x1 > x0) ? float(px - x0) / float(x1 - x0) : 0.0f;
      int py = int(std::lround(y0 + (y1 - y0) * t));
      for (int yy = py; yy < y + h; ++yy) c.blend(px, yy, fill, float(fill.a) / 255.0f);
    }
  }
  for (int i = 0; i < n - 1; ++i) {
    auto [x0, y0] = pt(i);
    auto [x1, y1] = pt(i + 1);
    c.line(float(x0), float(y0), float(x1), float(y1), 2.4f, color);
  }
}

void App::drawCardHeader(Canvas& c, int x, int y, int w, int kind, const std::string& title,
                         const std::string& sub, Color accent, const std::string& chip,
                         bool chipOk) {
  insetBox(c, x + 14, y + 14, 44, 44, theme::SURFACE2, theme::BORDER);
  drawIcon(c, kind, x + 36, y + 36, accent);

  int chipW = 0;
  if (!chip.empty()) {
    chipW = drawTagW(c, chip, 20);
    int cx = x + w - 14 - chipW;
    hardBox(c, cx, y + 20, chipW, 32, theme::SURFACE2, theme::BORDER, false, 0);
    textCenter(c, faceFor(chip), 20, cx + 2, y + 22, chipW - 4, 28,
               chipOk ? theme::TEXT_DIM : theme::TEXT_FAINT, chip);
  }

  int tf = faceFor(title);
  c.text(tf, 32, x + 68, y + 10, theme::TEXT, title);

  if (!sub.empty()) {
    int maxW = (chipW > 0 ? (x + w - 14 - chipW - 10) : (x + w - 18)) - (x + 68);
    int sf = faceFor(sub);
    int ssz = 20;
    while (ssz > 16 && c.textWidth(sf, ssz, sub) > maxW) --ssz;
    c.textEllipsis(sf, ssz, x + 68, y + 48, std::max(40, maxW), theme::TEXT_FAINT, sub, 0);
  }
}

void App::drawGaugeCard(Canvas& c, int x, int y, int w, int h, int kind, const std::string& title,
                        const std::string& sub, Color accent, bool hasPct, double pct,
                        const std::string& chip, bool chipOk,
                        const std::vector<std::pair<std::string, std::string>>& rows) {
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  drawAccentBar(c, x, y, w, accent);
  drawCardHeader(c, x, y, w, kind, title, sub, accent, chip, chipOk);

  int cx = x + 74, cy = y + 184, r = 48;
  c.ring(cx, cy, float(r), 12, theme::SURFACE3);
  if (hasPct) {
    float sweep = float(std::clamp(pct, 0.0, 100.0) / 100.0) * 2.0f * PI;
    if (sweep > 0.01f) c.arc(cx, cy, float(r), 12, 0.0f, sweep, accent);
  }

  std::string num = hasPct ? std::to_string(pctInt(true, pct)) : "--";
  int nsize = num.size() >= 3 ? 32 : 40;
  int nw = c.textWidth(FONT_LATIN, nsize, num);
  int uw = c.textWidth(FONT_LATIN, 20, "%");
  int totalW = nw + (hasPct ? uw + 2 : 0);
  int nx = cx - totalW / 2;
  int lh = c.fontLineHeight(FONT_LATIN, nsize);
  int ny = cy - lh / 2 - 2;
  c.text(FONT_LATIN, nsize, nx, ny, theme::TEXT, num);
  if (hasPct) {
    int ph = c.fontLineHeight(FONT_LATIN, 20);
    c.text(FONT_LATIN, 20, nx + nw + 2, ny + lh - ph - 4, theme::TEXT_DIM, "%");
  }
  const std::string cap = T("当前占用", "usage");
  int cf = faceFor(cap);
  int capW = c.textWidth(cf, 20, cap);
  c.text(cf, 20, cx - capW / 2, y + 246, theme::TEXT_FAINT, cap);

  int colX = x + 148;
  int colW = w - 148 - 12;
  for (size_t i = 0; i < rows.size() && i < 3; ++i) {
    int ry = y + 96 + int(i) * 64;
    int lf = faceFor(rows[i].first);
    int lsz = 20;
    while (lsz > 16 && c.textWidth(lf, lsz, rows[i].first) > colW) --lsz;
    c.text(lf, lsz, colX, ry, theme::TEXT_FAINT, rows[i].first);
    int vf = faceFor(rows[i].second);
    int vsize = 26;
    while (vsize > 18 && c.textWidth(vf, vsize, rows[i].second) > colW) --vsize;
    c.textEllipsis(vf, vsize, colX, ry + 23, colW, theme::TEXT, rows[i].second, 0);
  }
}

void App::drawBarCard(Canvas& c, int x, int y, int w, int h, int kind, const std::string& title,
                      const std::string& sub, Color accent, bool hasPct, double pct,
                      const std::string& chip, bool chipOk,
                      const std::vector<std::pair<std::string, std::string>>& rows) {
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  drawAccentBar(c, x, y, w, accent);
  drawCardHeader(c, x, y, w, kind, title, sub, accent, chip, chipOk);

  std::string num = hasPct ? (std::to_string(pctInt(true, pct)) + "%") : "--%";
  c.text(FONT_LATIN, 48, x + 20, y + 86, theme::TEXT, num);

  int bx = x + 20, by = y + 148, bw = w - 40, bh = 18;
  int br = std::min(theme::STYLE.radius / 2, 8);
  if (br > 0) {
    c.roundRect(bx, by, bw, bh, br, theme::SURFACE3);
    if (hasPct) {
      int fw = int(std::lround(double(bw) * std::clamp(pct, 0.0, 100.0) / 100.0));
      if (fw > 4) c.roundRect(bx, by, fw, bh, br, accent);
    }
  } else {
    c.fillRect(bx, by, bw, bh, theme::SURFACE3);
    if (hasPct) {
      int fw = int(std::lround(double(bw) * std::clamp(pct, 0.0, 100.0) / 100.0));
      if (fw > 0) c.fillRect(bx, by, fw, bh, accent);
    }
  }

  int n = std::min(int(rows.size()), 3);
  if (n > 0) {
    int colW = (w - 40) / n;
    int ry = y + 188;
    for (int i = 0; i < n; ++i) {
      int cx = x + 20 + i * colW;
      int lf = faceFor(rows[size_t(i)].first);
      c.textEllipsis(lf, 20, cx, ry, colW - 8, theme::TEXT_FAINT, rows[size_t(i)].first, 0);
      int vf = faceFor(rows[size_t(i)].second);
      int vsize = 24;
      while (vsize > 16 && c.textWidth(vf, vsize, rows[size_t(i)].second) > colW - 8) --vsize;
      c.textEllipsis(vf, vsize, cx, ry + 26, colW - 8, theme::TEXT, rows[size_t(i)].second, 0);
    }
  }
}

void App::drawTop(Canvas& c, const State& st, const DateTime& dt, double now, double epochNow) {
  // ---- header: brand lockup + connection/battery tags ----------------------
  {
    const std::string brand = "BananaDeck";
    int textW = c.textWidth(FONT_LATIN, 32, brand);
    int bw = 54 + textW + 18;
    int bx = MARGIN, by = 22, bh = 54;
    // Tinted fill (not a full accent slab): the brand stays clear without a
    // bright block glowing in the corner of the small screen.
    hardBox(c, bx, by, bw, bh, theme::SURFACE2, theme::BORDER, true, 3);
    drawIcon(c, ICON_CLOCK, bx + 27, by + 27, theme::ACCENT);
    int blh = c.fontLineHeight(FONT_LATIN, 32);
    c.text(FONT_LATIN, 32, bx + 54, by + (bh - blh) / 2, theme::ACCENT, brand);

    const int chH = 52, chY = 23;
    int battX = RIGHT, battW = 0;
    if (st.has_batt) {
      bool charging = st.batt_charging && !st.batt_full;
      bool full = st.batt_full;
      bool low = !charging && !full && st.batt_pct <= 15;
      Color bc = (charging || full) ? theme::OK : (low ? theme::ERR : theme::TEXT_DIM);
      Color tc = (charging || full || low) ? bc : theme::TEXT;
      std::string pct = std::to_string(st.batt_pct) + "%";
      std::string suffix = full ? T("已充满", "Full") : (charging ? T("充电中", "Charging") : "");
      int tw = c.textWidth(FONT_LATIN, 24, pct);
      int sw = suffix.empty() ? 0 : c.textWidth(faceFor(suffix), 20, suffix) + 8;
      battW = 10 + 30 + 8 + tw + sw + 14;
      battX = RIGHT - battW;
      hardBox(c, battX, chY, battW, chH, theme::SURFACE, theme::BORDER, true, 3);
      int ix = battX + 10, iy = chY + 16;
      c.fillRect(ix, iy, 30, 16, bc);
      c.fillRect(ix + 2, iy + 2, 26, 12, theme::SURFACE);
      c.fillRect(ix + 30, iy + 4, 4, 8, bc);
      int fillW = st.batt_pct > 0
                      ? std::max(2, int(std::lround(24.0 * std::clamp(st.batt_pct, 0, 100) / 100.0)))
                      : 0;
      if (fillW > 0) c.fillRect(ix + 3, iy + 3, fillW, 10, bc);
      int tx = ix + 30 + 8;
      int lh24 = c.fontLineHeight(FONT_LATIN, 24);
      int ty = chY + (chH - lh24) / 2;
      c.text(FONT_LATIN, 24, tx, ty, tc, pct);
      if (!suffix.empty()) {
        int sf = faceFor(suffix);
        int lh20 = c.fontLineHeight(sf, 20);
        c.text(sf, 20, tx + tw + 8, chY + (chH - lh20) / 2, bc, suffix);
      }
    }

    bool conn = st.connected;
    bool denied = !conn && st.denied;
    std::string label;
    Color dot;
    if (conn) {
      label = T("已连接 · ", "Connected · ") + (st.pc_name.empty() ? std::string("PC") : st.pc_name);
      dot = theme::OK;
    } else if (denied) {
      label = T("需要配对码", "Pairing code needed");
      dot = theme::ERR;
    } else {
      label = T("正在寻找电脑…", "Looking for PC…");
      dot = theme::WARN;
    }
    int lf = faceFor(label);
    int tw = c.textWidth(lf, 22, label);
    int cw = 12 + 12 + 10 + tw + 14;
    int cx = (st.has_batt ? battX - 10 : RIGHT) - cw;
    hardBox(c, cx, chY, cw, chH, theme::SURFACE, theme::BORDER, true, 3);
    float pulse = 0.65f + 0.35f * float(0.5 + 0.5 * std::sin(now * 4.0));
    Color dc = dot;
    if (!conn) dc.a = uint8_t(255 * pulse);
    c.fillRect(cx + 12, chY + 20, 12, 12, dc);
    int llh = c.fontLineHeight(lf, 22);
    c.text(lf, 22, cx + 34, chY + (chH - llh) / 2, theme::TEXT, label);

    // Subtitle only when it fits between the brand lockup and the chips.
    std::string sub = T("BANANAOS · 电脑副屏", "BANANAOS · PC COMPANION");
    int sx = bx + bw + 16;
    int avail = cx - 14 - sx;
    int sface = faceFor(sub);
    int ssz = 20;
    while (ssz > 16 && c.textWidth(sface, ssz, sub) > avail) --ssz;
    if (avail > 60) {
      int slh = c.fontLineHeight(sface, ssz);
      c.textEllipsis(sface, ssz, sx, by + (bh - slh) / 2, avail, theme::TEXT_DIM, sub, 0);
    }
  }

  c.fillRect(MARGIN, 90, RIGHT - MARGIN, 2, theme::LINE);

  // ---- clock_center top layout preset --------------------------------------
  if (theme::LAYOUT.topPreset == "clock_center") {
    char hm[16], ss[8];
    std::snprintf(hm, sizeof(hm), "%02d:%02d", dt.hour, dt.min);
    std::snprintf(ss, sizeof(ss), "%02d", dt.sec);
    int size = 240;
    int tw = c.textWidth(FONT_LATIN, size, hm);
    int sw = c.textWidth(FONT_LATIN, 64, ss);
    int totalW = tw + 18 + sw;
    int tx = (1024 - totalW) / 2;
    int ty = 158;
    if (theme::LAYOUT.topShowClock) {
      c.text(FONT_LATIN, size, tx, ty, theme::TEXT, hm);
      c.text(FONT_LATIN, 64, tx + tw + 18, ty + 160, theme::ACCENT, ss);
      std::string date = dateText(dt);
      int df = faceFor(date);
      int dw = c.textWidth(df, 44, date);
      c.text(df, 44, (1024 - dw) / 2, 430, theme::TEXT_DIM, date);
    }
    if (theme::LAYOUT.topShowMessages && !st.notifies.empty()) {
      const Notify& n = st.notifies.front();
      int bx = 112, by = 524, bw = 800, bh = 148;
      Color ac = notifyAppColor(n.app);
      bool flash = now < flashUntil;
      hardBox(c, bx, by, bw, bh, theme::SURFACE, flash ? theme::ACCENT : theme::BORDER, true, 4);
      drawAccentBar(c, bx, by, bw, ac);
      int ax = bx + 20, ay = by + 24, asz = 48;
      insetBox(c, ax, ay, asz, asz, ac, theme::BORDER);
      std::string glyph = notifyBadgeGlyph(n.app);
      textCenter(c, faceFor(glyph), 26, ax + 2, ay + 2, asz - 4, asz - 4, rgb(0xFFFFFF), glyph);
      std::string hdr = notifyAppName(n.app) + " · " + n.title;
      c.textEllipsis(faceFor(hdr), 28, ax + asz + 16, by + 26, bw - asz - 150, theme::TEXT, hdr, 0);
      std::string ago = timeAgo(n.ts, epochNow);
      int aw = c.textWidth(faceFor(ago), 20, ago);
      c.text(faceFor(ago), 20, bx + bw - 20 - aw, by + 32, theme::TEXT_FAINT, ago);
      if (!n.body.empty()) {
        c.paragraph(faceFor(n.body), 24, ax + asz + 16, by + 76, bw - asz - 52, 30, theme::TEXT_DIM, n.body, 2);
      }
      int hw = keyHintWidth(c, "Y", T("清除消息", "Clear"));
      drawKeyHint(c, RIGHT - hw, 720, "Y", T("清除消息", "Clear"), theme::TEXT, theme::TEXT_DIM);
    } else if (theme::LAYOUT.topShowStatus) {
      int bx = 192, by = 548, bw = 640, bh = 88;
      hardBox(c, bx, by, bw, bh, theme::SURFACE, theme::BORDER, true, 4);
      drawAccentBar(c, bx, by, bw, st.connected ? theme::OK : theme::ACCENT);
      std::string msg = st.connected
                            ? (T("已连接 · ", "Connected · ") +
                               (st.pc_name.empty() ? std::string("PC") : st.pc_name) + " · " + fmtUptime(st.uptime))
                            : T("正在寻找电脑… 按 A 查看连接说明", "Looking for PC… Press A for help");
      textCenter(c, faceFor(msg), 24, bx + 16, by + 8, bw - 32, bh - 12, theme::TEXT_DIM, msg);
    }
    return;
  }

  // ---- left column: clock + status panel -----------------------------------
  drawSectionLabel(c, MARGIN, 108, T("本地时间", "Local time"), 24);
  {
    char hm[16], ss[8];
    std::snprintf(hm, sizeof(hm), "%02d:%02d", dt.hour, dt.min);
    std::snprintf(ss, sizeof(ss), "%02d", dt.sec);
    int size = 206;
    while (size > 140 && c.textWidth(FONT_LATIN, size, hm) > 548) size -= 4;
    int tw = c.textWidth(FONT_LATIN, size, hm);
    int tx = 38, ty = 144;
    c.text(FONT_LATIN, size, tx, ty, theme::TEXT, hm);
    c.text(FONT_LATIN, 54, tx + tw + 14, ty + 140, theme::ACCENT, ss);

    std::string date = dateText(dt);
    int df = faceFor(date);
    c.text(df, 42, 42, 396, theme::TEXT, date);
  }
  {
    int px = MARGIN, py = 468, pw = 560, ph = 162;
    hardBox(c, px, py, pw, ph, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(px + 2, py + 2, pw - 4, 5, st.connected ? theme::OK : theme::ACCENT);
    Color dot = theme::WARN;
    std::string l1, l2, l3;
    if (st.connected) {
      dot = theme::OK;
      l1 = T("已连接 · ", "Connected · ") +
           (st.pc_name.empty() ? (st.sys_host.empty() ? std::string("PC") : st.sys_host) : st.pc_name);
      l2 = T("电脑已运行 ", "PC up ") + fmtUptime(st.uptime) + T(" · 状态每秒刷新", " · refreshing every second");
      l3 = T("按 A 查看连接与设置", "Press A for connection & settings");
    } else if (st.denied) {
      dot = theme::ERR;
      l1 = T("配对码不正确", "Wrong pairing code");
      l2 = T("请在掌机 token.txt 中填写电脑端配对码后重启", "Put the PC's pairing code in token.txt, then restart");
      l3 = T("按 A 查看连接说明", "Press A for connection help");
    } else {
      l1 = T("正在寻找电脑…", "Looking for your PC…");
      l2 = T("请确认电脑端 BananaDeck 已启动并在同一 Wi-Fi", "Make sure BananaDeck PC runs on the same Wi-Fi");
      l3 = T("按 A 查看连接说明", "Press A for connection help");
    }
    c.fillRect(px + 20, py + 30, 14, 14, dot);
    int f1 = faceFor(l1);
    int lh1 = c.fontLineHeight(f1, 27);
    c.textEllipsis(f1, 27, px + 46, py + 18 + (26 - lh1) / 2, pw - 70, theme::TEXT, l1, 0);
    int f2 = faceFor(l2);
    c.textEllipsis(f2, 22, px + 22, py + 66, pw - 44, theme::TEXT_DIM, l2, 0);
    int f3 = faceFor(l3);
    c.textEllipsis(f3, 20, px + 22, py + 116, pw - 44, theme::TEXT_FAINT, l3, 0);
  }

  // ---- right column: notifications -----------------------------------------
  const int LX = 620, LW = 364;
  {
    std::string title = T("消息", "Messages");
    drawSectionLabel(c, LX, 104, title, 34);
    int count = int(st.notifies.size());
    if (count > 0) {
      std::string lbl = "QQ " + std::to_string(st.unread_qq) + " · " +
                        T("微信 ", "WeChat ") + std::to_string(st.unread_wechat) + " · Discord " +
                        std::to_string(st.unread_discord);
      int lf = faceFor(lbl);
      c.textEllipsis(lf, 20, LX + 16, 150, LW - 8, theme::ACCENT, lbl, 0);
    } else {
      int lf = faceFor(title);
      (void)lf;
      c.text(FONT_CJK, 20, LX + 16, 150, theme::TEXT_FAINT, T("暂无新消息", "No new messages"));
    }
  }

  int count = int(st.notifies.size());
  const int cardStartY = 182;
  if (count == 0) {
    int cx = LX, cy = cardStartY, cw = LW, ch = 284;
    hardBox(c, cx, cy, cw, ch, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(cx + 2, cy + 2, cw - 4, 5, theme::LINE);
    drawIcon(c, ICON_CHAT, cx + cw / 2, cy + 52, theme::TEXT_FAINT);
    std::string t1 = T("暂无新消息", "No new messages");
    textCenter(c, faceFor(t1), 28, cx + 12, cy + 86, cw - 24, 38, theme::TEXT, t1);
    std::string t2 = T("QQ / 微信 / Discord 消息会出现在这里", "QQ / WeChat / Discord messages show up here");
    textCenter(c, faceFor(t2), 22, cx + 12, cy + 138, cw - 24, 30, theme::TEXT_DIM, t2);
    std::string t3 = T("电脑端开启通知权限即可同步", "Allow notifications on the PC to sync");
    textCenter(c, faceFor(t3), 20, cx + 12, cy + 182, cw - 24, 28, theme::TEXT_FAINT, t3);
    drawKeyHint(c, RIGHT - keyHintWidth(c, "Y", T("清除消息", "Clear")), 720, "Y",
                T("清除消息", "Clear"), theme::TEXT, theme::TEXT_DIM);
  } else {
    const int cardH = 162, cardGap = 8;
    int shown = std::min(3, count);
    for (int i = 0; i < shown; ++i) {
      const Notify& n = st.notifies[size_t(i)];
      int cy = cardStartY + i * (cardH + cardGap);
      bool newest = (i == 0);
      bool flash = newest && now < flashUntil;
      Color ac = notifyAppColor(n.app);
      Color border = newest ? (flash ? theme::ACCENT : theme::BORDER) : theme::BORDER;
      Color fill = newest ? theme::SURFACE2 : theme::SURFACE;
      hardBox(c, LX, cy, LW, cardH, fill, border, true, 4);
      c.fillRect(LX + 2, cy + 2, LW - 4, 5, ac);

      // square app badge
      int ax = LX + 14, ay = cy + 14, asz = 46;
      insetBox(c, ax, ay, asz, asz, ac, theme::BORDER);
      std::string glyph = notifyBadgeGlyph(n.app);
      textCenter(c, faceFor(glyph), 26, ax + 2, ay + 2, asz - 4, asz - 4, rgb(0xFFFFFF), glyph);

      std::string name = notifyAppName(n.app);
      int nf = faceFor(name);
      int nameLh = c.fontLineHeight(nf, 24);
      c.text(nf, 24, ax + asz + 12, ay + (asz - nameLh) / 2, theme::TEXT, name);
      std::string ago = timeAgo(n.ts, epochNow);
      int af = faceFor(ago);
      int aw = c.textWidth(af, 18, ago);
      int agoLh = c.fontLineHeight(af, 18);
      c.text(af, 18, LX + LW - 14 - aw, ay + (asz - agoLh) / 2, theme::TEXT_FAINT, ago);

      std::string title = n.title;
      c.textEllipsis(faceFor(title), 28, LX + 14, cy + 62, LW - 28, theme::TEXT, title, 0);
      if (!n.body.empty()) {
        int bf = faceFor(n.body);
        c.paragraph(bf, 22, LX + 14, cy + 98, LW - 28, 28, theme::TEXT_DIM, n.body, 2);
      }
    }
    int hw = keyHintWidth(c, "Y", T("清除消息", "Clear"));
    drawKeyHint(c, RIGHT - hw, 720, "Y", T("清除消息", "Clear"), theme::TEXT, theme::TEXT_DIM);
  }
}

void App::drawCpuWidget(Canvas& c, const State& st, int x, int y, int w, int h,
                        const std::string& style) {
  std::vector<std::pair<std::string, std::string>> rows;
  rows.push_back({T("温度", "Temp"), tempText(st.has_cpu_temp, st.cpu_temp)});
  if (st.has_cpu_freq) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f GHz", st.cpu_freq);
    rows.push_back({T("频率", "Clock"), buf});
  } else {
    rows.push_back({T("频率", "Clock"), "--"});
  }
  rows.push_back({T("核心", "Cores"),
                  st.cores.empty() ? std::string("--")
                                   : (std::to_string(st.cores.size()) + T(" 核", " cores"))});
  std::string chip = tempText(st.has_cpu_temp, st.cpu_temp);
  bool chipOk = !(st.has_cpu_temp && st.cpu_temp >= 80.0);
  if (style == "bar")
    drawBarCard(c, x, y, w, h, ICON_CHIP, "CPU", T("处理器", "Processor"), theme::ACCENT,
                st.has_cpu_pct, st.cpu_pct, chip, chipOk, rows);
  else
    drawGaugeCard(c, x, y, w, h, ICON_CHIP, "CPU", T("处理器", "Processor"), theme::ACCENT,
                  st.has_cpu_pct, st.cpu_pct, chip, chipOk, rows);
}

void App::drawMemWidget(Canvas& c, const State& st, int x, int y, int w, int h,
                        const std::string& style) {
  std::vector<std::pair<std::string, std::string>> rows;
  if (st.has_mem) {
    rows.push_back({T("已用", "Used"), fmtBytes(st.mem_used)});
    rows.push_back({T("可用", "Free"), fmtBytes(st.mem_total > st.mem_used ? st.mem_total - st.mem_used : 0)});
    rows.push_back({T("总量", "Total"), fmtBytes(st.mem_total)});
  } else {
    rows.push_back({T("已用", "Used"), "--"});
    rows.push_back({T("可用", "Free"), "--"});
    rows.push_back({T("总量", "Total"), "--"});
  }
  std::string chip = st.has_mem ? fmtBytes(st.mem_total) : "--";
  if (style == "bar")
    drawBarCard(c, x, y, w, h, ICON_MEM, T("内存", "RAM"), "RAM", theme::BLUE,
                st.has_mem, st.mem_pct, chip, st.has_mem, rows);
  else
    drawGaugeCard(c, x, y, w, h, ICON_MEM, T("内存", "RAM"), "RAM", theme::BLUE,
                  st.has_mem, st.mem_pct, chip, st.has_mem, rows);
}

void App::drawGpuWidget(Canvas& c, const State& st, int x, int y, int w, int h,
                        const std::string& style) {
  std::vector<std::pair<std::string, std::string>> rows;
  rows.push_back({T("温度", "Temp"), tempText(st.has_gpu_temp, st.gpu_temp)});
  rows.push_back({T("显存", "VRAM"), st.has_gpu_mem ? fmtBytes(st.gpu_used) : "--"});
  rows.push_back({T("总量", "Total"), st.gpu_total ? fmtBytes(st.gpu_total) : "--"});
  std::string chip = tempText(st.has_gpu_temp, st.gpu_temp);
  bool chipOk = !(st.has_gpu_temp && st.gpu_temp >= 83.0);
  std::string sub = st.gpu_name.empty() ? T("显卡", "Graphics") : st.gpu_name;
  const std::string pre = "NVIDIA GeForce ";
  if (sub.rfind(pre, 0) == 0) sub = sub.substr(pre.size());
  if (style == "bar")
    drawBarCard(c, x, y, w, h, ICON_GPU, "GPU", sub, theme::OK,
                st.has_gpu_pct, st.gpu_pct, chip, chipOk, rows);
  else
    drawGaugeCard(c, x, y, w, h, ICON_GPU, "GPU", sub, theme::OK,
                  st.has_gpu_pct, st.gpu_pct, chip, chipOk, rows);
}

void App::drawNetWidget(Canvas& c, const State& st, int x, int y, int w, int h) {
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  drawAccentBar(c, x, y, w, theme::BLUE);
  drawCardHeader(c, x, y, w, ICON_NET, T("网络", "Network"), T("实时流量", "Live traffic"),
                 theme::BLUE, T("60 秒", "60 sec"), true);
  int lx = x + 22;
  c.fillRect(lx, y + 100, 14, 14, theme::BLUE);
  std::string d = T("下载", "Down");
  c.text(faceFor(d), 20, lx + 22, y + 92, theme::TEXT_FAINT, d);
  std::string dv = st.has_net ? fmtSpeed(st.net_down) : "--";
  int halfW = std::max(100, (w - 44) / 2 - 8);
  int dsz = 34;
  while (dsz > 22 && c.textWidth(FONT_LATIN, dsz, dv) > halfW) --dsz;
  c.text(FONT_LATIN, dsz, lx, y + 120, theme::TEXT, dv);

  int ux = x + w / 2 + 12;
  c.fillRect(ux, y + 100, 14, 14, theme::WARN);
  std::string u = T("上传", "Up");
  c.text(faceFor(u), 20, ux + 22, y + 92, theme::TEXT_FAINT, u);
  std::string uv = st.has_net ? fmtSpeed(st.net_up) : "--";
  int usz = 34;
  while (usz > 22 && c.textWidth(FONT_LATIN, usz, uv) > halfW) --usz;
  c.text(FONT_LATIN, usz, ux, y + 120, theme::TEXT, uv);

  c.fillRect(lx, y + h - 58, w - 44, 1, theme::LINE);
  drawSpark(c, lx, y + h - 50, w - 44, 42, downHist, theme::BLUE);
  drawSpark(c, lx, y + h - 50, w - 44, 42, upHist, theme::WARN);
}

void App::drawSysWidget(Canvas& c, const State& st, int x, int y, int w, int h) {
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  drawAccentBar(c, x, y, w, theme::ACCENT);
  std::string chip = st.sys_os.empty() ? "--" : st.sys_os;
  drawCardHeader(c, x, y, w, ICON_SYS, T("系统", "System"), T("电脑环境", "PC environment"),
                 theme::ACCENT, chip, true);
  auto row = [&](int idx, const std::string& label, const std::string& value, bool ellipsis) {
    int yy = y + 80 + idx * 41;
    int lf = faceFor(label);
    int lsz = 20;
    while (lsz > 16 && c.textWidth(lf, lsz, label) > 106) --lsz;
    c.text(lf, lsz, x + 16, yy + 2, theme::TEXT_FAINT, label);
    if (ellipsis)
      c.textEllipsis(faceFor(value), 24, x + 132, yy, std::max(40, w - 132 - 14), theme::TEXT, value, 0);
    else
      c.text(faceFor(value), 24, x + 132, yy, theme::TEXT, value);
  };
  row(0, T("当前前台", "Foreground"), st.sys_fg.empty() ? "--" : st.sys_fg, true);
  row(1, T("运行时间", "Uptime"), st.uptime ? fmtUptime(st.uptime) : "--", false);
  row(2, T("操作系统", "System"), st.sys_os.empty() ? "--" : st.sys_os, true);
  std::string batt = "--";
  if (st.has_batt) {
    batt = std::to_string(st.batt_pct) + "% · " +
           (st.batt_full ? T("已充满", "Full") : (st.batt_charging ? T("充电中", "Charging") : T("放电中", "On battery")));
  }
  row(3, T("掌机电量", "Battery"), batt, false);
}

void App::drawOverview(Canvas& c, const State& st, double epochNow) {
  (void)epochNow;
  auto drawList = [&](const std::vector<WidgetSpec>& list) {
    for (const auto& ws : list) {
      if (!ws.visible || ws.w <= 0 || ws.h <= 0) continue;
      int wy = BY + ws.y;
      if (ws.type == "cpu") drawCpuWidget(c, st, ws.x, wy, ws.w, ws.h, ws.style);
      else if (ws.type == "mem") drawMemWidget(c, st, ws.x, wy, ws.w, ws.h, ws.style);
      else if (ws.type == "gpu") drawGpuWidget(c, st, ws.x, wy, ws.w, ws.h, ws.style);
      else if (ws.type == "net") drawNetWidget(c, st, ws.x, wy, ws.w, ws.h);
      else if (ws.type == "sys") drawSysWidget(c, st, ws.x, wy, ws.w, ws.h);
    }
  };

  if (!theme::LAYOUT.bottomWidgets.empty()) {
    drawList(theme::LAYOUT.bottomWidgets);
    return;
  }

  if (theme::LAYOUT.bottomPreset == "no_gpu") {
    std::vector<WidgetSpec> noGpu = {
        {"cpu", "gauge", true, 40,  98,  464, 312},
        {"mem", "gauge", true, 520, 98,  464, 312},
        {"net", "spark", true, 40,  422, 464, 252},
        {"sys", "list",  true, 520, 422, 464, 252},
    };
    drawList(noGpu);
    return;
  }

  // Default 3+2 pixel-grid layout
  drawCpuWidget(c, st, 40,  BY + 98,  304, 312, "gauge");
  drawMemWidget(c, st, 360, BY + 98,  304, 312, "gauge");
  drawGpuWidget(c, st, 680, BY + 98,  304, 312, "gauge");
  drawNetWidget(c, st, 40,  BY + 422, 464, 252);
  drawSysWidget(c, st, 520, BY + 422, 464, 252);
}

void App::drawRadar(Canvas& c, int cx, int cy, double now, Color accent) {
  for (int i = 0; i < 3; ++i) {
    float phase = float(std::fmod(now * 0.55 + i * 0.33, 1.0));
    float r = 38.0f + phase * 68.0f;
    int alpha = int((1.0f - phase) * 110.0f);
    c.ring(cx, cy, r, 2, withAlpha(accent, alpha));
  }
  insetBox(c, cx - 40, cy - 40, 80, 80, theme::SURFACE2, theme::BORDER);
  drawIcon(c, ICON_MONITOR, cx, cy - 2, accent);
}

void App::drawFooter(Canvas& c, const State& st) {
  (void)st;
  const int y = BY + 688, h = 56;
  struct Tab { const char* label; int x, w; };
  const Tab tabs[2] = {
      {T("概览", "Overview"), 40, 120},
      {T("连接", "Connect"), 170, 120},
  };
  for (int i = 0; i < 2; ++i) {
    bool active = page == i;
    // Active tab: tinted fill + accent border and underline instead of a solid
    // accent slab; reads as selected without glaring on the small panel.
    if (active) {
      hardBox(c, tabs[i].x, y, tabs[i].w, h, theme::SURFACE2, theme::ACCENT, true, 3);
      c.fillRect(tabs[i].x + 2, y + h - 9, tabs[i].w - 4, 4, theme::ACCENT);
    } else {
      hardBox(c, tabs[i].x, y, tabs[i].w, h, theme::SURFACE, theme::BORDER, true, 3);
    }
    std::string lbl = tabs[i].label;
    textCenter(c, faceFor(lbl), 24, tabs[i].x + 2, y + 2, tabs[i].w - 4, h - 4,
               active ? theme::ACCENT : theme::TEXT_DIM, lbl);
  }
  // theme chip (tap or SELECT to cycle pink -> blue -> black)
  int tx = 302, tw = 116;
  hardBox(c, tx, y, tw, h, theme::SURFACE, theme::BORDER, true, 3);
  c.fillRect(tx + 12, y + 19, 18, 18, theme::ACCENT);
  c.fillRect(tx + 12, y + 19, 18, 2, theme::BORDER);
  c.fillRect(tx + 12, y + 35, 18, 2, theme::BORDER);
  c.fillRect(tx + 12, y + 19, 2, 18, theme::BORDER);
  c.fillRect(tx + 28, y + 19, 2, 18, theme::BORDER);
  std::string themeLbl = theme::currentLabel();
  c.textEllipsis(faceFor(themeLbl), 24, tx + 38, y + (h - c.fontLineHeight(faceFor(themeLbl), 24)) / 2,
                 tw - 46, theme::TEXT, themeLbl, 0);

  // key hints, right-aligned to 984
  struct Hint { const char* key; const char* desc; };
  const Hint hints[5] = {
      {"A", T("切页", "Page")},
      {"Y", T("清消息", "Clear")},
      {"X", T("重搜", "Scan")},
      {"SELECT", T("主题", "Theme")},
      {"START", T("退出", "Exit")},
  };
  const int gap = 8;
  int total = 0;
  for (const auto& hnt : hints) total += keyHintWidth(c, hnt.key, hnt.desc);
  total += gap * 4;
  int hx = RIGHT - total;
  int cy = y + h / 2;
  for (const auto& hnt : hints) {
    int w = drawKeyHint(c, hx, cy, hnt.key, hnt.desc, theme::TEXT, theme::TEXT_DIM);
    hx += w + gap;
  }
}

void App::drawConnection(Canvas& c, const State& st, double now, double epochNow) {
  (void)epochNow;
  if (!st.connected) {
    int x = 40, y = BY + 98, w = 572, h = 566;
    hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(x + 2, y + 2, w - 4, 5, st.denied ? theme::ERR : theme::ACCENT);

    std::string title = st.denied ? T("需要配对码", "Pairing code needed") : T("正在寻找电脑…", "Looking for your PC…");
    c.text(faceFor(title), 38, x + 24, y + 22, theme::TEXT, title);
    std::string sub = st.denied
                          ? T("请在掌机 token.txt 写入配对码，然后重启应用。",
                              "Write the pairing code into token.txt on the handheld, then restart the app.")
                          : T("请确认电脑端 BananaDeck 正在运行，并且掌机与电脑连接在同一个 Wi-Fi。",
                              "Make sure BananaDeck PC is running and both devices are on the same Wi-Fi.");
    c.paragraph(faceFor(sub), 22, x + 24, y + 84, w - 48, 30, theme::TEXT_DIM, sub, 2);

    // discovered list or hint
    const int dy = y + 172;
    const int rowW = w - 48;
    if (!st.beacons.empty()) {
      int shown = std::min(2, int(st.beacons.size()));
      for (int i = 0; i < shown; ++i) {
        const Beacon& b = st.beacons[size_t(i)];
        int by = dy + i * 58;
        hardBox(c, x + 24, by, rowW, 50, theme::SURFACE2, theme::BORDER, true, 3);
        c.fillRect(x + 38, by + 19, 12, 12, theme::WARN);
        c.text(FONT_LATIN, 24, x + 60, by + 12, theme::TEXT, b.name);
        std::string addr = b.ip + ":" + std::to_string(b.port);
        int aw = c.textWidth(FONT_LATIN, 20, addr);
        c.text(FONT_LATIN, 20, x + 24 + rowW - 14 - aw, by + 15, theme::TEXT_FAINT, addr);
      }
    } else {
      hardBox(c, x + 24, dy, rowW, 50, theme::SURFACE2, theme::BORDER, true, 3);
      c.fillRect(x + 38, dy + 19, 12, 12, withAlpha(theme::TEXT_FAINT, 130));
      std::string hint = T("尚未发现电脑，正在广播搜索…", "No PC found yet, broadcasting…");
      c.text(faceFor(hint), 22, x + 60, dy + 12, theme::TEXT_DIM, hint);
    }

    // steps
    std::string steps[3] = {
        T("电脑上双击 BananaDeck-PC.bat", "Double-click BananaDeck-PC.bat on the PC"),
        T("允许通知访问（QQ / 微信 / Discord）", "Allow notifications (QQ / WeChat / Discord)"),
        T("保持电脑端运行，掌机会自动连接", "Keep the PC agent running — it connects automatically"),
    };
    int sy = y + 308;
    for (int i = 0; i < 3; ++i) {
      int yy = sy + i * 62;
      insetBox(c, x + 24, yy, 34, 34, theme::SURFACE2, theme::BORDER);
      textCenter(c, FONT_LATIN, 20, x + 26, yy + 2, 30, 30, theme::ACCENT, std::to_string(i + 1));
      int sf = faceFor(steps[i]);
      int sz = 22;
      while (sz > 18 && c.textWidth(sf, sz, steps[i]) > rowW - 50) --sz;
      int lh = c.fontLineHeight(sf, sz);
      c.textEllipsis(sf, sz, x + 72, yy + (34 - lh) / 2, rowW - 50, theme::TEXT_DIM, steps[i], 0);
    }

    // small footnote
    c.text(FONT_LATIN, 20, x + 24, y + h - 70, theme::TEXT_FAINT, "UDP 47820 · TCP 47821");

    // QR download card
    drawQrCard(c, 632, y, 352, h);
    return;
  }

  // connected info card
  int x = 40, y = BY + 98, w = 944, h = 196;
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  c.fillRect(x + 2, y + 2, w - 4, 5, theme::OK);
  insetBox(c, x + 24, y + 30, 96, 96, theme::SURFACE2, theme::BORDER);
  drawIcon(c, ICON_MONITOR, x + 72, y + 78, theme::ACCENT);

  std::string pcName = st.pc_name.empty() ? "PC" : st.pc_name;
  c.textEllipsis(FONT_LATIN, 40, x + 140, y + 18, w - 180, theme::TEXT, pcName, 0);
  int badgeX = x + 140, badgeY = y + 76;
  std::string connLbl = T("已连接", "Connected");
  int bw = drawTagW(c, connLbl, 22);
  hardBox(c, badgeX, badgeY, bw, 38, theme::SURFACE2, theme::BORDER, false, 0);
  c.fillRect(badgeX + 10, badgeY + 13, 12, 12, theme::OK);
  int lh = c.fontLineHeight(faceFor(connLbl), 22);
  c.text(faceFor(connLbl), 22, badgeX + 30, badgeY + (38 - lh) / 2, theme::TEXT, connLbl);
  std::string addr = st.pc_ip + " : " + std::to_string(st.pc_port);
  int alh = c.fontLineHeight(FONT_LATIN, 24);
  c.text(FONT_LATIN, 24, badgeX + bw + 16, badgeY + (38 - alh) / 2, theme::TEXT_DIM, addr);

  std::string line1 = T("协议 v1 · 每秒刷新 · 自动发现", "Protocol v1 · 1s refresh · auto discovery");
  c.text(faceFor(line1), 20, x + 140, y + 130, theme::TEXT_FAINT, line1);
  std::string line2 = T("电脑端 ", "PC agent ") +
                      (st.pc_ver.empty() ? std::string("BananaDeck PC") : ("BananaDeck PC " + st.pc_ver)) +
                      T(" · 修改设置后重启电脑端即可生效", " · restart the PC agent after changing settings");
  c.textEllipsis(faceFor(line2), 20, x + 140, y + 158, w - 180, theme::TEXT_FAINT, line2, 0);

  // feature cards (2) + QR card on the same 3-column grid
  int fy = BY + 308, fh = 360;
  struct Feat { int icon; const char* title; const char* desc; Color accent; };
  Feat feats[2] = {
      {ICON_WIFI, T("自动发现", "Auto discovery"),
       T("同一 Wi-Fi 下通过 UDP 47820 广播发现，无需手动填写 IP。",
         "Finds the PC via UDP 47820 on the same Wi-Fi — no manual IP needed."),
       theme::BLUE},
      {ICON_CHAT, T("消息镜像", "Message mirror"),
       T("Windows 通知中的 QQ / 微信 / Discord 消息实时同步到上屏。",
         "Mirrors QQ, WeChat & Discord notifications from Windows to the top screen."),
       theme::ACCENT},
  };
  int fw = 304;
  for (int i = 0; i < 2; ++i) {
    int fx = 40 + i * 320;
    hardBox(c, fx, fy, fw, fh, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(fx + 2, fy + 2, fw - 4, 5, feats[i].accent);
    insetBox(c, fx + 18, fy + 22, 56, 56, theme::SURFACE2, theme::BORDER);
    drawIcon(c, feats[i].icon, fx + 46, fy + 50, feats[i].accent);
    std::string title = feats[i].title;
    c.text(faceFor(title), 30, fx + 18, fy + 94, theme::TEXT, title);
    std::string desc = feats[i].desc;
    c.paragraph(faceFor(desc), 22, fx + 18, fy + 144, fw - 36, 32, theme::TEXT_DIM, desc, 6);
  }
  drawQrCard(c, 680, fy, 304, fh);
}

void App::drawBottom(Canvas& c, const State& st, double now, double epochNow) {
  // header
  int titleX = 58;
  if (page == 0) {
    std::string title = T("电脑状态", "PC Status");
    c.fillRect(40, BY + 24, 6, 38, theme::ACCENT);
    c.text(faceFor(title), 38, titleX, BY + 18, theme::TEXT, title);
    int tw = c.textWidth(faceFor(title), 38, title);
    std::string host = st.connected
                           ? (st.pc_name.empty() ? (st.sys_host.empty() ? "PC" : st.sys_host) : st.pc_name)
                           : T("未连接", "Offline");
    std::string hl = host;
    int hw = 14 + 12 + 10 + c.textWidth(FONT_LATIN, 20, hl) + 14;
    int hx = titleX + tw + 18;
    hardBox(c, hx, BY + 26, hw, 40, theme::SURFACE2, theme::BORDER, true, 2);
    c.fillRect(hx + 14, BY + 40, 12, 12, st.connected ? theme::OK : theme::TEXT_FAINT);
    int hlh = c.fontLineHeight(FONT_LATIN, 20);
    c.text(FONT_LATIN, 20, hx + 36, BY + 26 + (40 - hlh) / 2, st.connected ? theme::TEXT : theme::TEXT_FAINT, hl);

    std::string right = st.connected ? T("实时同步中 · 1 秒", "Live sync · 1s") : T("等待连接", "Waiting for PC");
    int rf = faceFor(right);
    int rw = c.textWidth(rf, 22, right);
    int rlh = c.fontLineHeight(rf, 22);
    c.fillRect(RIGHT - rw - 16, BY + 40, 12, 12, st.connected ? theme::OK : theme::WARN);
    c.text(rf, 22, RIGHT - rw, BY + 24 + (38 - rlh) / 2, theme::TEXT_DIM, right);
  } else {
    std::string title = T("连接与设置", "Connection & Settings");
    c.fillRect(40, BY + 24, 6, 38, theme::ACCENT);
    c.text(faceFor(title), 38, titleX, BY + 18, theme::TEXT, title);
    std::string right = st.connected ? T("已连接", "Connected") : T("未连接", "Offline");
    int rf = faceFor(right);
    int rw = c.textWidth(rf, 22, right);
    int rlh = c.fontLineHeight(rf, 22);
    c.fillRect(RIGHT - rw - 16, BY + 40, 12, 12, st.connected ? theme::OK : theme::WARN);
    c.text(rf, 22, RIGHT - rw, BY + 24 + (38 - rlh) / 2, theme::TEXT_DIM, right);
  }
  c.fillRect(MARGIN, BY + 82, RIGHT - MARGIN, 2, theme::LINE);

  if (page == 0)
    drawOverview(c, st, epochNow);
  else
    drawConnection(c, st, now, epochNow);

  drawFooter(c, st);
}

void App::paintBackground(Canvas& c) {
  c.clear(theme::BG);
  if (theme::BG_CFG.type == "gradient") {
    c.gradientV(0, 0, 1024, 768, theme::BG_TOP, theme::BG_BOT);
    c.gradientV(0, 768, 1024, 768, theme::BG_TOP, theme::BG_BOT);
  } else if (theme::BG_CFG.type == "image") {
    const std::string& topImg = theme::BG_CFG.topImage;
    const std::string& botImg = theme::BG_CFG.bottomImage.empty() ? topImg : theme::BG_CFG.bottomImage;
    if (!topImg.empty()) c.drawImageCover(0, 0, 1024, 768, topImg, theme::BG_CFG.dim);
    if (!botImg.empty()) c.drawImageCover(0, 768, 1024, 768, botImg, theme::BG_CFG.dim);
  }
}

void App::showBrightness(int level, double now) {
  brightLevel_ = std::clamp(level, 0, 1000);
  brightUntil_ = now + 1.4;
}

void App::drawBrightnessOsd(Canvas& c, double now) {
  if (now >= brightUntil_) return;
  const int w = 392, h = 92, x = (1024 - w) / 2, y = BY + 338;
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  c.fillRect(x + 2, y + 2, w - 4, 5, theme::ACCENT);

  std::string label = T("亮度", "Brightness");
  int lf = faceFor(label);
  int lsz = isEn() ? 24 : 26;
  int lh = c.fontLineHeight(lf, lsz);
  c.text(lf, lsz, x + 20, y + (h - lh) / 2 + 2, theme::TEXT, label);
  int lw = c.textWidth(lf, lsz, label);

  std::string pct = std::to_string((brightLevel_ + 5) / 10) + "%";
  int psz = 26;
  int pw = c.textWidth(FONT_LATIN, psz, pct);
  int bx = x + 20 + lw + 14;
  int bw = std::max(60, x + w - 20 - pw - 14 - bx);
  int bh = 16, by = y + (h + 5 - bh) / 2;
  c.fillRect(bx, by, bw, bh, theme::SURFACE3);
  int fillW = int(std::lround(double(bw) * double(std::max(0, brightLevel_)) / 1000.0));
  if (fillW > 0) c.fillRect(bx, by, fillW, bh, theme::ACCENT);
  c.fillRect(bx, by, bw, 2, theme::BORDER);
  c.fillRect(bx, by + bh - 2, bw, 2, theme::BORDER);
  c.fillRect(bx, by, 2, bh, theme::BORDER);
  c.fillRect(bx + bw - 2, by, 2, bh, theme::BORDER);

  int plh = c.fontLineHeight(FONT_LATIN, psz);
  c.text(FONT_LATIN, psz, x + w - 20 - pw, y + (h - plh) / 2 + 2, theme::TEXT, pct);
}

void App::draw(Canvas& c, const State& st, const DateTime& dt, double now, double epochNow) {
  if (bgCache_.size() != c.pixels().size()) {
    paintBackground(c);
    bgCache_ = c.pixels();
  } else {
    std::memcpy(c.pixels().data(), bgCache_.data(), bgCache_.size() * sizeof(uint32_t));
  }
  drawTop(c, st, dt, now, epochNow);
  drawBottom(c, st, now, epochNow);
  drawBrightnessOsd(c, now);
}

}  // namespace bd
