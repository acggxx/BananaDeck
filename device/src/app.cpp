// BananaDeck — dual-screen UI drawing (BananaOS flat pixel-grid theme).
//
// Layout contract: 1024 x 768 per panel, 40px side margins (content 40..984),
// 2px borders, 4px hard shadows, square corners everywhere. Columns are 304px
// wide with 16px gutters (304*3 + 16*2 = 944).
#include "app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace bd {

namespace {

constexpr int TOP_H = 768;
constexpr int BY = 768;
constexpr int MARGIN = 40;
constexpr int RIGHT = 984;
constexpr float PI = 3.14159265358979323846f;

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

std::string timeAgo(double ts, double epochNow) {
  if (ts < 1e9) return "刚刚";
  double d = epochNow - ts;
  if (d < 0) d = 0;
  if (d < 60) return "刚刚";
  if (d < 3600) return std::to_string(int(d / 60)) + " 分钟前";
  return std::to_string(int(d / 3600)) + " 小时前";
}

std::string notifyAppName(const std::string& app) {
  if (app == "qq") return "QQ";
  if (app == "wechat") return "微信";
  return "通知";
}

Color notifyAppColor(const std::string& app) {
  if (app == "qq") return theme::QQ;
  if (app == "wechat") return theme::WECHAT;
  return theme::BLUE;
}

// Square panel: hard offset shadow, 2px border, flat fill. No rounded corners.
void hardBox(Canvas& c, int x, int y, int w, int h, Color fill, Color border,
             bool shadow = true, int sh = 4) {
  if (shadow) c.fillRect(x + sh, y + sh, w, h, theme::SHADOW);
  c.fillRect(x, y, w, h, border);
  c.fillRect(x + 2, y + 2, w - 4, h - 4, fill);
}

void insetBox(Canvas& c, int x, int y, int w, int h, Color fill, Color border) {
  c.fillRect(x, y, w, h, border);
  c.fillRect(x + 2, y + 2, w - 4, h - 4, fill);
}

int textCenter(Canvas& c, int face, int size, int x, int y, int w, int h, Color col,
               const std::string& s) {
  int tw = c.textWidth(face, size, s);
  int lh = c.fontLineHeight(face, size);
  c.text(face, size, x + (w - tw) / 2, y + (h - lh) / 2, col, s);
  return tw;
}

int drawTagW(Canvas& c, const std::string& s, int size) {
  return c.textWidth(FONT_CJK, size, s) + 22;
}

int keyHintWidth(Canvas& c, const std::string& key, const std::string& desc) {
  int kw = c.textWidth(FONT_LATIN, 15, key);
  int bw = std::max(28, kw + 14);
  return bw + 6 + c.textWidth(FONT_CJK, 16, desc);
}

int drawKeyHint(Canvas& c, int x, int cy, const std::string& key, const std::string& desc,
                Color keyCol, Color descCol) {
  int kw = c.textWidth(FONT_LATIN, 15, key);
  int bw = std::max(28, kw + 14);
  int bh = 26, by = cy - bh / 2;
  hardBox(c, x, by, bw, bh, theme::SURFACE, theme::BORDER, true, 2);
  textCenter(c, FONT_LATIN, 15, x + 2, by + 2, bw - 4, bh - 4, keyCol, key);
  int dx = x + bw + 6;
  int lh = c.fontLineHeight(FONT_CJK, 16);
  c.text(FONT_CJK, 16, dx, cy - lh / 2, descCol, desc);
  return bw + 6 + c.textWidth(FONT_CJK, 16, desc);
}

void drawSectionLabel(Canvas& c, int x, int y, const std::string& s, int size = 20) {
  int lh = c.fontLineHeight(FONT_CJK, size);
  int bh = 22;
  c.fillRect(x, y + (lh - bh) / 2, 6, bh, theme::ACCENT);
  c.text(FONT_CJK, size, x + 14, y, theme::TEXT_DIM, s);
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
  insetBox(c, x + 14, y + 16, 42, 42, theme::SURFACE2, theme::BORDER);
  drawIcon(c, kind, x + 35, y + 37, accent);
  c.text(FONT_LATIN, 28, x + 68, y + 9, theme::TEXT, title);

  int chipW = 0;
  if (!chip.empty()) {
    chipW = drawTagW(c, chip, 16);
    int cx = x + w - 14 - chipW;
    hardBox(c, cx, y + 19, chipW, 30, theme::SURFACE2, theme::BORDER, false, 0);
    textCenter(c, FONT_CJK, 16, cx + 2, y + 21, chipW - 4, 26,
               chipOk ? theme::TEXT_DIM : theme::TEXT_FAINT, chip);
  }
  if (!sub.empty()) {
    int maxW = (chipW > 0 ? (x + w - 14 - chipW - 10) : (x + w - 22)) - (x + 69);
    c.textEllipsis(FONT_CJK, 16, x + 69, y + 45, std::max(40, maxW), theme::TEXT_FAINT, sub, 0);
  }
}

void App::drawGaugeCard(Canvas& c, int x, int y, int w, int h, int kind, const std::string& title,
                        const std::string& sub, Color accent, bool hasPct, double pct,
                        const std::string& chip, bool chipOk,
                        const std::vector<std::pair<std::string, std::string>>& rows) {
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  c.fillRect(x + 2, y + 2, w - 4, 5, accent);
  drawCardHeader(c, x, y, w, kind, title, sub, accent, chip, chipOk);

  int cx = x + 84, cy = y + 170, r = 52;
  c.ring(cx, cy, float(r), 12, theme::SURFACE3);
  if (hasPct) {
    float sweep = float(std::clamp(pct, 0.0, 100.0) / 100.0) * 2.0f * PI;
    if (sweep > 0.01f) c.arc(cx, cy, float(r), 12, 0.0f, sweep, accent);
  }

  std::string num = hasPct ? std::to_string(pctInt(true, pct)) : "--";
  int nsize = num.size() >= 3 ? 36 : 42;
  int nw = c.textWidth(FONT_LATIN, nsize, num);
  int uw = c.textWidth(FONT_LATIN, 18, "%");
  int totalW = nw + (hasPct ? uw + 2 : 0);
  int nx = cx - totalW / 2;
  int lh = c.fontLineHeight(FONT_LATIN, nsize);
  int ny = cy - lh / 2;
  c.text(FONT_LATIN, nsize, nx, ny, theme::TEXT, num);
  if (hasPct) {
    int ph = c.fontLineHeight(FONT_LATIN, 18);
    c.text(FONT_LATIN, 18, nx + nw + 2, ny + lh - ph - 3, theme::TEXT_DIM, "%");
  }
  int capW = c.textWidth(FONT_CJK, 16, "当前占用");
  c.text(FONT_CJK, 16, cx - capW / 2, y + 238, theme::TEXT_FAINT, "当前占用");

  int colX = x + 172;
  int colW = w - 172 - 14;
  for (size_t i = 0; i < rows.size() && i < 3; ++i) {
    int ry = y + 108 + int(i) * 54;
    c.text(FONT_CJK, 17, colX, ry, theme::TEXT_FAINT, rows[i].first);
    int vsize = 24;
    while (vsize > 18 && c.textWidth(FONT_LATIN, vsize, rows[i].second) > colW) vsize -= 1;
    c.textEllipsis(FONT_LATIN, vsize, colX, ry + 22, colW, theme::TEXT, rows[i].second, 0);
  }
}

void App::drawTop(Canvas& c, const State& st, const DateTime& dt, double now, double epochNow) {
  // ---- header: brand lockup + connection/battery tags ----------------------
  {
    const std::string brand = "BananaDeck";
    int textW = c.textWidth(FONT_LATIN, 26, brand);
    int bw = 48 + textW + 16;
    int bx = MARGIN, by = 24, bh = 46;
    hardBox(c, bx, by, bw, bh, theme::ACCENT, theme::BORDER, true, 3);
    drawIcon(c, ICON_CLOCK, bx + 24, by + 23, theme::ON_ACCENT);
    int blh = c.fontLineHeight(FONT_LATIN, 26);
    c.text(FONT_LATIN, 26, bx + 48, by + (bh - blh) / 2, theme::ON_ACCENT, brand);

    int subX = bx + bw + 16;
    int slh = c.fontLineHeight(FONT_CJK, 17);
    c.text(FONT_CJK, 17, subX, by + (bh - slh) / 2, theme::TEXT_DIM, "BANANAOS · 电脑副屏");

    const int chH = 40, chY = 27;
    int battX = RIGHT, battW = 0;
    if (st.has_batt) {
      bool charging = st.batt_charging && !st.batt_full;
      bool full = st.batt_full;
      bool low = !charging && !full && st.batt_pct <= 15;
      Color bc = (charging || full) ? theme::OK : (low ? theme::ERR : theme::TEXT_DIM);
      Color tc = (charging || full || low) ? bc : theme::TEXT;
      std::string pct = std::to_string(st.batt_pct) + "%";
      std::string suffix = full ? "已充满" : (charging ? "充电中" : "");
      int tw = c.textWidth(FONT_LATIN, 20, pct);
      int sw = suffix.empty() ? 0 : c.textWidth(FONT_CJK, 16, suffix) + 6;
      battW = 10 + 26 + 8 + tw + sw + 12;
      battX = RIGHT - battW;
      hardBox(c, battX, chY, battW, chH, theme::SURFACE, theme::BORDER, true, 3);
      int ix = battX + 10, iy = chY + 12;
      c.fillRect(ix, iy, 26, 14, bc);
      c.fillRect(ix + 2, iy + 2, 22, 10, theme::SURFACE);
      c.fillRect(ix + 26, iy + 4, 3, 6, bc);
      int fillW = st.batt_pct > 0
                      ? std::max(2, int(std::lround(20.0 * std::clamp(st.batt_pct, 0, 100) / 100.0)))
                      : 0;
      if (fillW > 0) c.fillRect(ix + 3, iy + 3, fillW, 8, bc);
      int tx = ix + 26 + 8;
      int lh20 = c.fontLineHeight(FONT_LATIN, 20);
      int ty = chY + (chH - lh20) / 2;
      c.text(FONT_LATIN, 20, tx, ty, tc, pct);
      if (!suffix.empty()) {
        int lh16 = c.fontLineHeight(FONT_CJK, 16);
        c.text(FONT_CJK, 16, tx + tw + 6, chY + (chH - lh16) / 2, bc, suffix);
      }
    }

    bool conn = st.connected;
    bool denied = !conn && st.denied;
    std::string label;
    Color dot;
    if (conn) {
      label = "已连接 · " + (st.pc_name.empty() ? std::string("PC") : st.pc_name);
      dot = theme::OK;
    } else if (denied) {
      label = "需要配对码";
      dot = theme::ERR;
    } else {
      label = "正在寻找电脑…";
      dot = theme::WARN;
    }
    int tw = c.textWidth(FONT_CJK, 19, label);
    int cw = 12 + 10 + 8 + tw + 14;
    int cx = (st.has_batt ? battX - 12 : RIGHT) - cw;
    hardBox(c, cx, chY, cw, chH, theme::SURFACE, theme::BORDER, true, 3);
    float pulse = 0.65f + 0.35f * float(0.5 + 0.5 * std::sin(now * 4.0));
    Color dc = dot;
    if (!conn) dc.a = uint8_t(255 * pulse);
    c.fillRect(cx + 12, chY + 15, 10, 10, dc);
    int llh = c.fontLineHeight(FONT_CJK, 19);
    c.text(FONT_CJK, 19, cx + 30, chY + (chH - llh) / 2, theme::TEXT, label);
  }

  c.fillRect(MARGIN, 88, RIGHT - MARGIN, 2, theme::LINE);

  // ---- left column: clock + status panel -----------------------------------
  drawSectionLabel(c, MARGIN, 112, "本地时间", 20);
  {
    char hm[16], ss[8];
    std::snprintf(hm, sizeof(hm), "%02d:%02d", dt.hour, dt.min);
    std::snprintf(ss, sizeof(ss), "%02d", dt.sec);
    int size = 200;
    while (size > 140 && c.textWidth(FONT_LATIN, size, hm) > 540) size -= 4;
    int tw = c.textWidth(FONT_LATIN, size, hm);
    int tx = 40, ty = 150;
    c.text(FONT_LATIN, size, tx, ty, theme::TEXT, hm);
    c.text(FONT_LATIN, 48, tx + tw + 14, ty + 138, theme::ACCENT, ss);

    char dateBuf[128];
    std::snprintf(dateBuf, sizeof(dateBuf), "%d月%d日 %s", dt.month, dt.day, weekdayCN(dt.wday));
    c.text(FONT_CJK, 36, 44, 392, theme::TEXT, dateBuf);
  }
  {
    int px = MARGIN, py = 466, pw = 560, ph = 148;
    hardBox(c, px, py, pw, ph, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(px + 2, py + 2, pw - 4, 5, st.connected ? theme::OK : theme::ACCENT);
    Color dot = theme::WARN;
    std::string l1, l2, l3;
    if (st.connected) {
      dot = theme::OK;
      l1 = "已连接 · " + (st.pc_name.empty() ? (st.sys_host.empty() ? std::string("PC") : st.sys_host) : st.pc_name);
      l2 = "电脑已运行 " + fmtUptime(st.uptime) + " · 状态每秒刷新";
      l3 = "按 A 查看连接与设置";
    } else if (st.denied) {
      dot = theme::ERR;
      l1 = "配对码不正确";
      l2 = "请在掌机 token.txt 中填写电脑端配对码后重启";
      l3 = "按 A 查看连接说明";
    } else {
      l1 = "正在寻找电脑…";
      l2 = "请确认电脑端 BananaDeck 已启动并在同一 Wi-Fi";
      l3 = "按 A 查看连接说明";
    }
    c.fillRect(px + 24, py + 28, 12, 12, dot);
    int lh = c.fontLineHeight(FONT_CJK, 22);
    c.text(FONT_CJK, 22, px + 46, py + 18 + (24 - lh) / 2, theme::TEXT, l1);
    c.textEllipsis(FONT_CJK, 18, px + 24, py + 58, pw - 48, theme::TEXT_DIM, l2, 0);
    c.textEllipsis(FONT_CJK, 16, px + 24, py + 108, pw - 48, theme::TEXT_FAINT, l3, 0);
  }

  // ---- right column: notifications -----------------------------------------
  const int LX = 620, LW = 364;
  {
    drawSectionLabel(c, LX, 106, "消息", 30);
    int titleW = c.textWidth(FONT_CJK, 30, "消息");
    int count = int(st.notifies.size());
    if (count > 0) {
      std::string lbl = "QQ " + std::to_string(st.unread_qq) + " · 微信 " + std::to_string(st.unread_wechat);
      int bw = drawTagW(c, lbl, 18);
      hardBox(c, LX + 16 + titleW + 12, 114, bw, 30, theme::ACCENT_SOFT, theme::BORDER, false, 0);
      textCenter(c, FONT_CJK, 18, LX + 16 + titleW + 14, 116, bw - 4, 26, theme::ACCENT, lbl);
    } else {
      int lh = c.fontLineHeight(FONT_CJK, 18);
      c.text(FONT_CJK, 18, LX + 16 + titleW + 12, 114 + (30 - lh) / 2, theme::TEXT_FAINT, "暂无新消息");
    }
  }

  int count = int(st.notifies.size());
  if (count == 0) {
    int cx = LX, cy = 154, cw = LW, ch = 286;
    hardBox(c, cx, cy, cw, ch, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(cx + 2, cy + 2, cw - 4, 5, theme::LINE);
    drawIcon(c, ICON_CHAT, cx + cw / 2, cy + 68, theme::TEXT_FAINT);
    textCenter(c, FONT_CJK, 24, cx + 12, cy + 104, cw - 24, 34, theme::TEXT, "暂无新消息");
    textCenter(c, FONT_CJK, 18, cx + 12, cy + 148, cw - 24, 26, theme::TEXT_DIM,
               "QQ / 微信消息会出现在这里");
    textCenter(c, FONT_CJK, 17, cx + 12, cy + 184, cw - 24, 26, theme::TEXT_FAINT,
               "电脑端开启通知权限即可同步");
    textCenter(c, FONT_CJK, 17, cx + 12, cy + 232, cw - 24, 26, theme::TEXT_FAINT,
               "按 Y 清除此页消息");
  } else {
    const int cardY = 154, cardH = 170, cardGap = 8;
    int shown = std::min(3, count);
    for (int i = 0; i < shown; ++i) {
      const Notify& n = st.notifies[size_t(i)];
      int cy = cardY + i * (cardH + cardGap);
      bool newest = (i == 0);
      bool flash = newest && now < flashUntil;
      Color ac = notifyAppColor(n.app);
      Color border = newest ? (flash ? theme::ACCENT : theme::BORDER) : theme::BORDER;
      Color fill = newest ? theme::SURFACE2 : theme::SURFACE;
      hardBox(c, LX, cy, LW, cardH, fill, border, true, 4);
      c.fillRect(LX + 2, cy + 2, LW - 4, 5, ac);

      // square app badge
      int ax = LX + 16, ay = cy + 18, asz = 44;
      insetBox(c, ax, ay, asz, asz, ac, theme::BORDER);
      Color badgeInk = rgb(0xFFFFFF);
      if (n.app == "qq") {
        textCenter(c, FONT_LATIN, 26, ax + 2, ay + 2, asz - 4, asz - 4, badgeInk, "Q");
      } else if (n.app == "wechat") {
        textCenter(c, FONT_CJK, 20, ax + 2, ay + 2, asz - 4, asz - 4, badgeInk, "微");
      } else {
        textCenter(c, FONT_CJK, 20, ax + 2, ay + 2, asz - 4, asz - 4, badgeInk, "通");
      }

      int nameLh = c.fontLineHeight(FONT_CJK, 22);
      c.text(FONT_CJK, 22, ax + asz + 12, ay + (asz - nameLh) / 2, theme::TEXT, notifyAppName(n.app));
      std::string ago = timeAgo(n.ts, epochNow);
      int aw = c.textWidth(FONT_CJK, 16, ago);
      int agoLh = c.fontLineHeight(FONT_CJK, 16);
      c.text(FONT_CJK, 16, LX + LW - 16 - aw, ay + (asz - agoLh) / 2, theme::TEXT_FAINT, ago);

      c.textEllipsis(FONT_CJK, 28, LX + 16, cy + 72, LW - 32, theme::TEXT, n.title, 0);
      if (!n.body.empty())
        c.paragraph(FONT_CJK, 20, LX + 16, cy + 110, LW - 32, 26, theme::TEXT_DIM, n.body, 2);
    }
    int hw = keyHintWidth(c, "Y", "清除消息");
    drawKeyHint(c, RIGHT - hw, 704, "Y", "清除消息", theme::TEXT, theme::TEXT_DIM);
  }
}

void App::drawOverview(Canvas& c, const State& st, double epochNow) {
  const int top = BY + 100;
  const int cw = 304, ch = 292;
  const int xs[3] = {40, 360, 680};
  (void)epochNow;

  // CPU
  {
    std::vector<std::pair<std::string, std::string>> rows;
    rows.push_back({"温度", tempText(st.has_cpu_temp, st.cpu_temp)});
    if (st.has_cpu_freq) {
      char buf[32];
      std::snprintf(buf, sizeof(buf), "%.2f GHz", st.cpu_freq);
      rows.push_back({"频率", buf});
    } else {
      rows.push_back({"频率", "--"});
    }
    rows.push_back({"核心", st.cores.empty() ? "--" : (std::to_string(st.cores.size()) + " 核")});
    std::string chip = tempText(st.has_cpu_temp, st.cpu_temp);
    bool chipOk = !(st.has_cpu_temp && st.cpu_temp >= 80.0);
    drawGaugeCard(c, xs[0], top, cw, ch, ICON_CHIP, "CPU", "处理器", theme::ACCENT,
                  st.has_cpu_pct, st.cpu_pct, chip, chipOk, rows);
  }
  // Memory
  {
    std::vector<std::pair<std::string, std::string>> rows;
    if (st.has_mem) {
      rows.push_back({"已用", fmtBytes(st.mem_used)});
      rows.push_back({"可用", fmtBytes(st.mem_total > st.mem_used ? st.mem_total - st.mem_used : 0)});
      rows.push_back({"总量", fmtBytes(st.mem_total)});
    } else {
      rows.push_back({"已用", "--"});
      rows.push_back({"可用", "--"});
      rows.push_back({"总量", "--"});
    }
    std::string chip = st.has_mem ? fmtBytes(st.mem_total) : "--";
    drawGaugeCard(c, xs[1], top, cw, ch, ICON_MEM, "内存", "RAM", theme::BLUE,
                  st.has_mem, st.mem_pct, chip, st.has_mem, rows);
  }
  // GPU
  {
    std::vector<std::pair<std::string, std::string>> rows;
    rows.push_back({"温度", tempText(st.has_gpu_temp, st.gpu_temp)});
    rows.push_back({"显存", st.has_gpu_mem ? fmtBytes(st.gpu_used) : "--"});
    rows.push_back({"总量", st.gpu_total ? fmtBytes(st.gpu_total) : "--"});
    std::string chip = tempText(st.has_gpu_temp, st.gpu_temp);
    bool chipOk = !(st.has_gpu_temp && st.gpu_temp >= 83.0);
    std::string sub = st.gpu_name.empty() ? "显卡" : st.gpu_name;
    const std::string pre = "NVIDIA GeForce ";
    if (sub.rfind(pre, 0) == 0) sub = sub.substr(pre.size());
    drawGaugeCard(c, xs[2], top, cw, ch, ICON_GPU, "GPU", sub, theme::OK,
                  st.has_gpu_pct, st.gpu_pct, chip, chipOk, rows);
  }

  // row 2: network + system (464 + 16 + 464 = 944)
  const int ry = BY + 408, rh = 244;
  // Network card
  {
    int x = 40, w = 464;
    hardBox(c, x, ry, w, rh, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(x + 2, ry + 2, w - 4, 5, theme::BLUE);
    drawCardHeader(c, x, ry, w, ICON_NET, "网络", "实时流量", theme::BLUE, "60 秒", true);
    int lx = x + 24;
    c.fillRect(lx, ry + 88, 12, 12, theme::BLUE);
    c.text(FONT_CJK, 17, lx + 18, ry + 82, theme::TEXT_FAINT, "下载");
    c.text(FONT_LATIN, 30, lx, ry + 106, theme::TEXT, st.has_net ? fmtSpeed(st.net_down) : "--");

    int ux = x + 236;
    c.fillRect(ux, ry + 88, 12, 12, theme::WARN);
    c.text(FONT_CJK, 17, ux + 18, ry + 82, theme::TEXT_FAINT, "上传");
    c.text(FONT_LATIN, 30, ux, ry + 106, theme::TEXT, st.has_net ? fmtSpeed(st.net_up) : "--");

    c.fillRect(lx, ry + 212, w - 48, 1, theme::LINE);
    drawSpark(c, lx, ry + 164, w - 48, 46, downHist, theme::BLUE);
    drawSpark(c, lx, ry + 164, w - 48, 46, upHist, theme::WARN);
  }
  // System card
  {
    int x = 520, w = 464;
    hardBox(c, x, ry, w, rh, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(x + 2, ry + 2, w - 4, 5, theme::ACCENT);
    std::string chip = "QQ " + std::to_string(st.unread_qq) + " · 微信 " + std::to_string(st.unread_wechat);
    drawCardHeader(c, x, ry, w, ICON_SYS, "系统", "电脑环境", theme::ACCENT, chip, true);
    auto row = [&](int idx, const std::string& label, const std::string& value, bool ellipsis) {
      int yy = ry + 86 + idx * 36;
      c.text(FONT_CJK, 17, x + 16, yy + 2, theme::TEXT_FAINT, label);
      if (ellipsis)
        c.textEllipsis(FONT_CJK, 19, x + 112, yy, w - 112 - 16, theme::TEXT, value, 0);
      else
        c.text(FONT_CJK, 19, x + 112, yy, theme::TEXT, value);
    };
    row(0, "当前前台", st.sys_fg.empty() ? "--" : st.sys_fg, true);
    row(1, "运行时间", st.uptime ? fmtUptime(st.uptime) : "--", false);
    row(2, "操作系统", st.sys_os.empty() ? "--" : st.sys_os, true);
    std::string batt = "--";
    if (st.has_batt) {
      batt = std::to_string(st.batt_pct) + "% · " +
             (st.batt_full ? "已充满" : (st.batt_charging ? "充电中" : "放电中"));
    }
    row(3, "掌机电量", batt, false);
  }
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
  int y = BY + 690, h = 44;
  const char* tabs[2] = {"概览", "连接"};
  for (int i = 0; i < 2; ++i) {
    int x = 40 + i * 100;
    bool active = page == i;
    hardBox(c, x, y, 92, h, active ? theme::ACCENT : theme::SURFACE, theme::BORDER, true, 3);
    textCenter(c, FONT_CJK, 20, x + 2, y + 2, 88, h - 4,
               active ? theme::ON_ACCENT : theme::TEXT_DIM, tabs[i]);
  }
  // theme chip (tap or SELECT to cycle pink -> blue -> black)
  int tx = 246, tw = 144;
  hardBox(c, tx, y, tw, h, theme::SURFACE, theme::BORDER, true, 3);
  c.fillRect(tx + 12, y + 15, 14, 14, theme::ACCENT);
  c.fillRect(tx + 12, y + 15, 14, 2, theme::BORDER);
  c.fillRect(tx + 12, y + 27, 14, 2, theme::BORDER);
  c.fillRect(tx + 12, y + 15, 2, 14, theme::BORDER);
  c.fillRect(tx + 24, y + 15, 2, 14, theme::BORDER);
  std::string themeLbl = std::string("主题 · ") + theme::currentLabel();
  c.textEllipsis(FONT_CJK, 16, tx + 34, y + 11, tw - 44, theme::TEXT_DIM, themeLbl, 0);

  // key hints, right-aligned to 984
  struct Hint { const char* key; const char* desc; };
  const Hint hints[5] = {{"A", "切页"}, {"Y", "清消息"}, {"X", "重搜"}, {"SELECT", "主题"}, {"START", "退出"}};
  const int gap = 14;
  int total = 0;
  for (const auto& hnt : hints) {
    total += keyHintWidth(c, hnt.key, hnt.desc);
  }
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
    int x = 40, y = BY + 100, w = 944, h = 500;
    hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(x + 2, y + 2, w - 4, 5, st.denied ? theme::ERR : theme::ACCENT);

    // radar inside a square frame
    insetBox(c, x + 28, y + 84, 240, 240, theme::SURFACE2, theme::LINE);
    drawRadar(c, x + 148, y + 204, now, st.denied ? theme::ERR : theme::ACCENT);

    int tx = x + 300;
    c.text(FONT_CJK, 36, tx, y + 40, theme::TEXT, st.denied ? "需要配对码" : "正在寻找电脑…");
    std::string sub = st.denied
                          ? "电脑端设置了配对码。请在掌机 /data/BananaDeck/token.txt 写入配对码后重启应用。"
                          : "请确认电脑端 BananaDeck 正在运行，并且掌机与电脑连接在同一个 Wi-Fi。";
    c.paragraph(FONT_CJK, 19, tx, y + 100, w - 340, 29, theme::TEXT_DIM, sub, 2);

    // discovered list or hint
    int dy = y + 184;
    int rowW = w - 340;
    if (!st.beacons.empty()) {
      int shown = std::min(2, int(st.beacons.size()));
      for (int i = 0; i < shown; ++i) {
        const Beacon& b = st.beacons[size_t(i)];
        int by = dy + i * 54;
        hardBox(c, tx, by, rowW, 46, theme::SURFACE2, theme::BORDER, true, 3);
        c.fillRect(tx + 14, by + 18, 10, 10, theme::WARN);
        c.text(FONT_LATIN, 20, tx + 34, by + 11, theme::TEXT, b.name);
        std::string addr = b.ip + ":" + std::to_string(b.port);
        int aw = c.textWidth(FONT_LATIN, 17, addr);
        c.text(FONT_LATIN, 17, tx + rowW - 14 - aw, by + 13, theme::TEXT_FAINT, addr);
      }
    } else {
      hardBox(c, tx, dy, rowW, 46, theme::SURFACE2, theme::BORDER, true, 3);
      c.fillRect(tx + 14, dy + 18, 10, 10, withAlpha(theme::TEXT_FAINT, 130));
      c.text(FONT_CJK, 18, tx + 34, dy + 12, theme::TEXT_DIM, "尚未发现电脑，正在广播搜索…");
    }

    // steps
    const char* steps[3] = {
        "电脑上解压并双击 BananaDeck-PC.bat",
        "首次运行请允许通知访问与专用网络（QQ / 微信）",
        "保持电脑端运行，掌机会自动连接",
    };
    int sy = y + 320;
    for (int i = 0; i < 3; ++i) {
      int yy = sy + i * 54;
      insetBox(c, tx, yy, 28, 28, theme::SURFACE2, theme::BORDER);
      textCenter(c, FONT_LATIN, 16, tx + 2, yy + 2, 24, 24, theme::ACCENT, std::to_string(i + 1));
      int lh = c.fontLineHeight(FONT_CJK, 19);
      c.textEllipsis(FONT_CJK, 19, tx + 40, yy + (28 - lh) / 2, rowW - 40, theme::TEXT_DIM, steps[i], 0);
    }
    return;
  }

  // connected info card
  int x = 40, y = BY + 100, w = 944, h = 232;
  hardBox(c, x, y, w, h, theme::SURFACE, theme::BORDER, true, 4);
  c.fillRect(x + 2, y + 2, w - 4, 5, theme::OK);
  insetBox(c, x + 28, y + 40, 92, 92, theme::SURFACE2, theme::BORDER);
  drawIcon(c, ICON_MONITOR, x + 74, y + 84, theme::ACCENT);

  c.textEllipsis(FONT_LATIN, 34, x + 144, y + 24, w - 180, theme::TEXT,
                 st.pc_name.empty() ? "PC" : st.pc_name, 0);
  int badgeX = x + 144, badgeY = y + 86;
  std::string connLbl = "已连接";
  int bw = drawTagW(c, connLbl, 18);
  hardBox(c, badgeX, badgeY, bw, 34, theme::SURFACE2, theme::BORDER, false, 0);
  c.fillRect(badgeX + 10, badgeY + 12, 10, 10, theme::OK);
  int lh = c.fontLineHeight(FONT_CJK, 18);
  c.text(FONT_CJK, 18, badgeX + 28, badgeY + (34 - lh) / 2, theme::TEXT, connLbl);
  std::string addr = st.pc_ip + " : " + std::to_string(st.pc_port);
  int alh = c.fontLineHeight(FONT_LATIN, 21);
  c.text(FONT_LATIN, 21, badgeX + bw + 16, badgeY + (34 - alh) / 2, theme::TEXT_DIM, addr);

  c.text(FONT_CJK, 17, x + 144, y + 138, theme::TEXT_FAINT, "协议 v1 · 每秒刷新 · 自动发现");
  c.textEllipsis(FONT_CJK, 17, x + 144, y + 172, w - 180, theme::TEXT_FAINT,
                 "电脑端 " + (st.pc_ver.empty() ? std::string("BananaDeck PC") : ("BananaDeck PC " + st.pc_ver)) +
                     "  ·  修改设置后重启电脑端即可生效",
                 0);

  // feature cards (same 3-column grid as overview)
  int fy = BY + 348, fh = 252;
  struct Feat { int icon; const char* title; const char* desc; Color accent; };
  Feat feats[3] = {
      {ICON_WIFI, "自动发现", "同一 Wi-Fi 下通过 UDP 47820 广播发现，无需手动填写 IP。", theme::BLUE},
      {ICON_CHAT, "消息镜像", "Windows 通知中心的 QQ / 微信消息实时同步到上屏。", theme::ACCENT},
      {ICON_SHIELD, "本地直连", "局域网 TCP 47821，点对点传输，数据不经过外网。", theme::OK},
  };
  int fw = 304;
  for (int i = 0; i < 3; ++i) {
    int fx = 40 + i * 320;
    hardBox(c, fx, fy, fw, fh, theme::SURFACE, theme::BORDER, true, 4);
    c.fillRect(fx + 2, fy + 2, fw - 4, 5, feats[i].accent);
    insetBox(c, fx + 18, fy + 22, 46, 46, theme::SURFACE2, theme::BORDER);
    drawIcon(c, feats[i].icon, fx + 41, fy + 45, feats[i].accent);
    c.text(FONT_CJK, 24, fx + 18, fy + 84, theme::TEXT, feats[i].title);
    c.paragraph(FONT_CJK, 18, fx + 18, fy + 126, fw - 36, 27, theme::TEXT_DIM, feats[i].desc, 3);
  }
}

void App::drawBottom(Canvas& c, const State& st, double now, double epochNow) {
  // header
  int titleX = 58;
  if (page == 0) {
    c.fillRect(40, BY + 26, 6, 34, theme::ACCENT);
    c.text(FONT_CJK, 34, titleX, BY + 20, theme::TEXT, "电脑状态");
    int tw = c.textWidth(FONT_CJK, 34, "电脑状态");
    std::string host = st.connected ? (st.pc_name.empty() ? (st.sys_host.empty() ? "PC" : st.sys_host) : st.pc_name) : "未连接";
    int hw = 12 + 10 + 8 + c.textWidth(FONT_LATIN, 18, host) + 12;
    int hx = titleX + tw + 18;
    hardBox(c, hx, BY + 26, hw, 36, theme::SURFACE2, theme::BORDER, true, 2);
    c.fillRect(hx + 12, BY + 39, 10, 10, st.connected ? theme::OK : theme::TEXT_FAINT);
    int hlh = c.fontLineHeight(FONT_LATIN, 18);
    c.text(FONT_LATIN, 18, hx + 30, BY + 26 + (36 - hlh) / 2,
           st.connected ? theme::TEXT : theme::TEXT_FAINT, host);

    std::string right = st.connected ? "实时同步中 · 1 秒" : "等待连接";
    int rw = c.textWidth(FONT_CJK, 18, right);
    int rlh = c.fontLineHeight(FONT_CJK, 18);
    c.fillRect(RIGHT - rw - 14, BY + 39, 10, 10, st.connected ? theme::OK : theme::WARN);
    c.text(FONT_CJK, 18, RIGHT - rw, BY + 26 + (36 - rlh) / 2, theme::TEXT_DIM, right);
  } else {
    c.fillRect(40, BY + 26, 6, 34, theme::ACCENT);
    c.text(FONT_CJK, 34, titleX, BY + 20, theme::TEXT, "连接与设置");
    std::string right = st.connected ? "已连接" : "未连接";
    int rw = c.textWidth(FONT_CJK, 18, right);
    int rlh = c.fontLineHeight(FONT_CJK, 18);
    c.fillRect(RIGHT - rw - 14, BY + 39, 10, 10, st.connected ? theme::OK : theme::WARN);
    c.text(FONT_CJK, 18, RIGHT - rw, BY + 26 + (36 - rlh) / 2, theme::TEXT_DIM, right);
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
}

}  // namespace bd
