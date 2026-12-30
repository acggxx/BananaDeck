// BananaDeck — dual-screen UI drawing (BananaOS flat pixel-grid theme).
//
// Layout contract: 1024 x 768 per panel. Page margin is 40 x 24, the content
// width is 944 and the twelve-column grid is 64 + 16 gutter. Headers, controls
// and all surfaces come from ui_kit.h so the two panels stay on one scale.
//
// Typography: Pixelify Sans for Latin and numbers, with Fusion Pixel as the
// per-glyph CJK fallback. The UI always asks for FONT_LATIN; Canvas handles the
// fallback so a sentence never switches faces just because it contains a dot.
#include "app.h"
#include "ui_kit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "qrcode.h"

namespace bd {

namespace {

constexpr int BY = 768;
constexpr int kTopLeftW = 544;   // top screen: clock column width; messages sit at 600..984
constexpr const char* kReleasesUrl = "https://github.com/acggxx/BananaDeck/releases/";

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
  if (ts < 1e9) return T("刚刚", "just now");
  double d = epochNow - ts;
  if (d < 0) d = 0;
  if (d < 60) return T("刚刚", "just now");
  if (d < 3600) {
    int m = int(d / 60);
    if (isEn()) return std::to_string(m) + (m == 1 ? " min ago" : " mins ago");
    return std::to_string(m) + " 分钟前";
  }
  int h = int(d / 3600);
  if (isEn()) return std::to_string(h) + (h == 1 ? " hr ago" : " hrs ago");
  return std::to_string(h) + " 小时前";
}

std::string notifyAppName(const std::string& app) {
  if (app == "qq") return "QQ";
  if (app == "discord") return "Discord";
  return T("通知", "Notify");
}

Color notifyAppColor(const std::string& app) {
  if (app == "qq") return theme::QQ;
  if (app == "discord") return theme::DISCORD;
  return theme::BLUE;
}

std::string notifyBadgeGlyph(const std::string& app) {
  if (app == "qq") return "Q";
  if (app == "discord") return "D";
  return isEn() ? "N" : "通";
}

// App badge: follows the active theme's corner radius (square for built-ins).
void drawBadge(Canvas& c, int x, int y, int size, Color fill) {
  const int r = (theme::STYLE.radius > 0) ? std::min(std::max(2, theme::STYLE.radius / 2), 8) : 0;
  if (r > 0) {
    c.roundRectBorder(x, y, size, size, r, 2, theme::BORDER, fill);
  } else {
    c.fillRect(x, y, size, size, theme::BORDER);
    c.fillRect(x + 2, y + 2, size - 4, size - 4, fill);
  }
}

std::string hostName(const State& st) {
  if (!st.pc_name.empty()) return st.pc_name;
  if (!st.sys_host.empty()) return st.sys_host;
  return "PC";
}

// C04 — QR download card. The white QR panel is fixed at 204 x 204, with a
// square quiet zone; its height follows the connected-page row it sits in.
void drawQrCard(Canvas& c, int x, int y, int w, int h) {
  ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);
  ui::topAccent(c, x, y, w, theme::BLUE);

  static QrCode qr;
  static bool qrOk = qrEncodeText(kReleasesUrl, qr);

  const int tx = x + ui::Border + ui::Space16;
  const int tw = w - ui::Border * 2 - ui::Space16 * 2;
  const std::string title = T("扫码下载电脑端", "Get BananaDeck PC");
  const int total = 32 + 12 + 204 + 12 + 48;
  const int top = y + 18 + (h - 36 - total) / 2;

  c.textEllipsis(FONT_LATIN, 28, tx, top, tw, theme::TEXT, title, 1);

  const int qx = x + (w - 204) / 2;
  const int qy = top + 32 + 12;
  const Color qrInk = rgb(0x0A0A10);
  c.fillRect(qx, qy, 204, 204, rgb(0xFFFFFF));
  c.fillRect(qx, qy, 204, 2, qrInk);
  c.fillRect(qx, qy + 202, 204, 2, qrInk);
  c.fillRect(qx, qy, 2, 204, qrInk);
  c.fillRect(qx + 202, qy, 2, 204, qrInk);
  if (qrOk) {
    int scale = std::max(1, 200 / (qr.size + 8));
    int totalPx = (qr.size + 8) * scale;
    int ox = qx + 2 + (200 - totalPx) / 2 + 4 * scale;
    int oy = qy + 2 + (200 - totalPx) / 2 + 4 * scale;
    for (int my = 0; my < qr.size; ++my) {
      for (int mx = 0; mx < qr.size; ++mx) {
        if (qr.at(mx, my)) c.fillRect(ox + mx * scale, oy + my * scale, scale, scale, qrInk);
      }
    }
  }

  const int uy = qy + 204 + 12;
  const char* l1 = "github.com/acggxx/";
  const char* l2 = "BananaDeck/releases/";
  c.textEllipsis(FONT_LATIN, 20, tx, uy, tw, theme::TEXT_DIM, l1, 1);
  c.textEllipsis(FONT_LATIN, 20, tx, uy + 24, tw, theme::TEXT_DIM, l2, 1);
}

// C05 inner row: 64 high, 16 padding all round, 12 dot + 8 gap.
void beaconRow(Canvas& c, int x, int y, int w, bool empty, const std::string& name,
               const std::string& addr) {
  ui::surface(c, x, y, w, 64, theme::SURFACE2, theme::BORDER, true);
  const int px = x + 18;
  c.fillRect(px, y + 26, 12, 12, empty ? theme::LINE : theme::WARN);
  const int tx = px + 12 + 8;
  if (empty) {
    const int lh = c.fontLineHeight(FONT_LATIN, 20);
    c.textEllipsis(FONT_LATIN, 20, tx, y + (64 - lh) / 2, w - 36 - 20, theme::TEXT_FAINT,
                   name, 0);
    return;
  }
  const int aw = c.textWidth(FONT_LATIN, 20, addr);
  const int alh = c.fontLineHeight(FONT_LATIN, 20);
  c.text(FONT_LATIN, 20, x + w - 18 - aw, y + (64 - alh) / 2, theme::TEXT_DIM, addr);
  const int nameMax = std::max(20, x + w - 18 - aw - 8 - tx);
  c.textEllipsis(FONT_LATIN, 24, tx, y + (64 - 28) / 2, nameMax, theme::TEXT, name, 0);
}

}  // namespace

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
                    Color color, double scaleMax) {
  const int n = int(hist.size());
  if (n < 2) return;
  const double mx = std::max(1.0, scaleMax);
  auto pt = [&](int i) {
    int px = x + int(std::lround(double(i) * double(w - 1) / double(n - 1)));
    int py = y + h - 2 - int(std::lround(std::clamp(hist[i] / mx, 0.0, 1.0) * double(h - 4)));
    return std::pair<int, int>(px, py);
  };
  c.fillRect(x, y + h - 1, w, 1, theme::LINE);
  for (int i = 0; i < n - 1; ++i) {
    auto [x0, y0] = pt(i);
    auto [x1, y1] = pt(i + 1);
    c.line(float(x0), float(y0), float(x1), float(y1), 2.0f, color);
  }
}

void App::drawRadar(Canvas& c, int cx, int cy, int maxR, double now, Color accent) {
  if (maxR < 30) return;
  for (int i = 0; i < 3; ++i) {
    const float phase = float(std::fmod(now * 0.55 + i / 3.0, 1.0));
    const float r = float(maxR) * (0.35f + 0.65f * phase);
    const int alpha = int((1.0f - phase) * 110.0f);
    c.ring(cx, cy, r, 2, withAlpha(accent, alpha));
  }
  ui::iconTile(c, cx - 26, cy - 26, 32, ui::Icon::Monitor, accent);
}

void App::drawCardHeader(Canvas& c, int x, int y, int w, ui::Icon kind,
                         const std::string& title, const std::string& sub, Color accent,
                         const std::string& chip, bool chipOk) {
  const int ix = x + 18;
  const int iy = y + 18;
  const int tx = ix + 52 + 12;

  const int chipW = chip.empty() ? 0 : ui::chipWidth(c, chip, false);
  const int rightEdge = x + w - 18;
  if (chipW > 0) {
    ui::chip(c, rightEdge - chipW, iy + 8, chip, theme::BORDER,
             chipOk ? theme::TEXT_DIM : theme::TEXT_FAINT);
  }
  const int textMax = std::max(24, (chipW > 0 ? rightEdge - chipW - 12 : rightEdge) - tx);
  ui::iconTile(c, ix, iy, 32, kind, accent);
  c.textEllipsis(FONT_LATIN, 32, tx, iy, textMax, theme::TEXT, title, 0);
  if (!sub.empty())
    c.textEllipsis(FONT_LATIN, 20, tx, iy + 32, textMax, theme::TEXT_FAINT, sub, 0);
}

void App::drawGaugeCard(Canvas& c, int x, int y, int w, int h, ui::Icon kind,
                        const std::string& title, const std::string& sub, Color accent,
                        bool hasPct, double pct, const std::string& chip, bool chipOk,
                        const std::vector<std::pair<std::string, std::string>>& rows) {
  ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);
  ui::topAccent(c, x, y, w, accent);
  drawCardHeader(c, x, y, w, kind, title, sub, accent, chip, chipOk);

  const int bodyTop = y + 82;
  const int bodyBottom = y + h - 18;
  const int rowCount = std::min(3, int(rows.size()));
  const int rowBlockH = rowCount * 52 + std::max(0, rowCount - 1) * 8;
  const int blockH = std::max(rowBlockH, 96 + 4 + 24);
  const int top = bodyTop + (bodyBottom - bodyTop - blockH) / 2;

  const int gx = x + 18;
  const int gc = gx + 48;
  const int gy = top + (blockH - 124) / 2;
  c.ring(gc, gy + 48, 42, 12, theme::SURFACE3);
  if (hasPct) {
    float sweep = float(std::clamp(pct, 0.0, 100.0) / 100.0) * 2.0f * 3.14159265358979323846f;
    if (sweep > 0.01f) c.arc(gc, gy + 48, 42, 12, 0.0f, sweep, accent);
  }

  const std::string num = hasPct ? std::to_string(pctInt(true, pct)) : std::string("--");
  int nsize = 40;
  const std::string pctMark = hasPct ? "%" : "";
  const int pctW = hasPct ? c.textWidth(FONT_LATIN, 20, pctMark) : 0;
  while (nsize > 26 &&
         c.textWidth(FONT_LATIN, nsize, num) + (hasPct ? pctW + 2 : 0) > 78) {
    nsize -= 2;
  }
  const int nw = c.textWidth(FONT_LATIN, nsize, num);
  const int uw = hasPct ? pctW + 2 : 0;
  const int totalW = nw + uw;
  const int nx = gc - totalW / 2;
  const int nlh = c.fontLineHeight(FONT_LATIN, nsize);
  const int ny = gy + 48 - nlh / 2 - 2;
  c.text(FONT_LATIN, nsize, nx, ny, theme::TEXT, num);
  if (hasPct) {
    const int plh = c.fontLineHeight(FONT_LATIN, 20);
    c.text(FONT_LATIN, 20, nx + nw + 2, ny + nlh - plh - 4, theme::TEXT_DIM, pctMark);
  }
  const std::string cap = T("当前占用", "Usage");
  c.textEllipsis(FONT_LATIN, 20, gx, gy + 96 + 4, 96, theme::TEXT_FAINT, cap, 1);

  const int colX = x + 18 + 96 + 16;
  const int colW = x + w - 18 - colX;
  for (int i = 0; i < rowCount; ++i) {
    const int ry = top + i * 60;
    c.textEllipsis(FONT_LATIN, 20, colX, ry, colW, theme::TEXT_FAINT, rows[size_t(i)].first, 0);
    c.textEllipsis(FONT_LATIN, 24, colX, ry + 24, colW, theme::TEXT, rows[size_t(i)].second, 0);
  }
}

void App::drawTop(Canvas& c, const State& st, const DateTime& dt, double now, double epochNow) {
  const bool conn = st.connected;
  const bool denied = !conn && st.denied;
  const std::string statusLabel =
      conn ? T("已连接", "Connected")
           : denied ? T("需要配对码", "Pairing code needed") : T("正在寻找电脑…", "Looking for PC…");
  const Color statusDot = conn ? theme::OK : denied ? theme::ERR : theme::WARN;

  // H02 — pure wordmark + optional muted subline + one status chip + battery.
  const int statusW = ui::headerChipWidth(c, statusLabel, true);
  int battW = 0;
  std::string pct;
  Color meterColor = theme::TEXT;
  Color meterText = theme::TEXT;
  bool hasBatt = st.has_batt;
  if (hasBatt) {
    const bool charging = st.batt_charging && !st.batt_full;
    const bool full = st.batt_full;
    const bool low = !charging && !full && st.batt_pct <= 15;
    meterColor = (charging || full) ? theme::OK : (low ? theme::ERR : theme::TEXT);
    meterText = (charging || full || low) ? meterColor : theme::TEXT;
    pct = std::to_string(st.batt_pct) + "%";
    battW = 2 + 16 + 30 + 8 + c.textWidth(FONT_LATIN, 24, pct) + 16 + 2;
  }
  const int groupW = statusW + (hasBatt ? 8 + battW : 0);
  const int groupX = ui::Right - groupW;
  // Searching / pairing states breathe gently so the screen never looks frozen.
  const float pulse = conn ? 1.0f
                          : (0.65f + 0.35f * (0.5f + 0.5f * std::sin(float(now) * 4.0f)));
  ui::headerChip(c, groupX, ui::HeaderY, statusLabel, statusDot, theme::TEXT, pulse);
  if (hasBatt) {
    const int bx = ui::Right - battW;
    ui::surface(c, bx, ui::HeaderY, battW, 60, theme::SURFACE, theme::BORDER, true);
    const int ix = bx + 18;
    const int iy = ui::HeaderY + 22;
    c.fillRect(ix, iy, 30, 16, meterColor);
    c.fillRect(ix + 2, iy + 2, 26, 12, theme::SURFACE);
    if (st.batt_pct > 0) {
      int fw = std::max(2, int(std::lround(24.0 * std::clamp(st.batt_pct, 0, 100) / 100.0)));
      c.fillRect(ix + 3, iy + 3, fw, 10, meterColor);
    }
    c.fillRect(ix + 30, iy + 4, 4, 8, meterColor);
    const int lh = c.fontLineHeight(FONT_LATIN, 24);
    c.text(FONT_LATIN, 24, ix + 38, ui::HeaderY + (60 - lh) / 2, meterText, pct);
  }

  const std::string brand = "BananaDeck";
  const int bw = c.textWidth(FONT_LATIN, 32, brand);
  ui::textCenter(c, 32, ui::Margin, ui::HeaderY, bw, 60, theme::ACCENT, brand);
  const int sx = ui::Margin + bw + 16;
  const int avail = groupX - 16 - sx;
  if (avail > 60) {
    const std::string sub = T("BANANAOS · 电脑副屏", "BANANAOS · PC COMPANION");
    const int sw = c.textWidth(FONT_LATIN, 20, sub);
    if (sw <= avail) ui::textCenter(c, 20, sx, ui::HeaderY, sw, 60, theme::TEXT_DIM, sub);
  }

  ui::divider(c, ui::RuleY);

  if (theme::LAYOUT.topPreset == "clock_center") {
    drawTopClockCenter(c, st, dt, now, epochNow);
    return;
  }
  const bool showClock = theme::LAYOUT.topShowClock;
  const bool showMessages = theme::LAYOUT.topShowMessages;
  const bool showStatus = theme::LAYOUT.topShowStatus;

  const int LX = ui::Margin, LW = kTopLeftW;
  const int RX = LX + LW + ui::Gutter, RW = ui::Right - RX;
  constexpr int NotifyY = ui::MainY + 76;  // 190
  constexpr int NotifyGap = ui::Space8;
  constexpr int NotifyH = 162;
  constexpr int NotifyBottom = NotifyY + 3 * NotifyH + 2 * NotifyGap;
  if (showClock) {
    ui::sectionHeading(c, LX, ui::MainY, LW, T("本地时间", "Local time"));

    // H03 — clock and date. Seconds are intentionally absent.
    char hm[16];
    std::snprintf(hm, sizeof(hm), "%02d:%02d", dt.hour, dt.min);
    int size = 206;
    while (size > 140 && c.textWidth(FONT_LATIN, size, hm) > LW) size -= 4;
    c.text(FONT_LATIN, size, LX, 190, theme::TEXT, hm);
    const std::string date = dateText(dt);
    c.textEllipsis(FONT_LATIN, 40, LX, 412, LW, theme::TEXT, date, 0);
  }

  if (showStatus) {
    // C01 — connection summary, bottom-aligned with the last notification card.
    {
      const int px = LX, py = NotifyBottom - 150, pw = LW, ph = 150;
      ui::surface(c, px, py, pw, ph, theme::SURFACE, theme::BORDER, true);
      const Color dot = conn ? theme::OK : (denied ? theme::ERR : theme::WARN);
      ui::topAccent(c, px, py, pw, dot);

      std::string l1, l2, l3;
      if (conn) {
        l1 = T("已连接 · ", "Connected · ") + hostName(st);
        l2 = T("电脑已运行 ", "PC up ") + fmtUptime(st.uptime) +
             T(" · 状态每秒刷新", " · refreshing every second");
        l3 = T("按 A 查看连接与设置", "Press A for connection & settings");
      } else if (st.denied) {
        l1 = T("配对码不正确", "Wrong pairing code");
        l2 = T("请在掌机 token.txt 中填写电脑端配对码后重启",
               "Put the PC's pairing code in token.txt, then restart");
        l3 = T("按 A 查看连接说明", "Press A for connection help");
      } else {
        l1 = T("正在寻找电脑…", "Looking for your PC…");
        l2 = T("请确认电脑端 BananaDeck 已启动并在同一 Wi-Fi",
               "Make sure BananaDeck PC runs on the same Wi-Fi");
        l3 = T("按 A 查看连接说明", "Press A for connection help");
      }
      const int ix = px + 18, iw = pw - 36;
      c.fillRect(ix, py + 18 + (36 - 12) / 2, 12, 12, dot);
      c.textEllipsis(FONT_LATIN, 28, ix + 24, py + 18, iw - 24, theme::TEXT, l1, 0);
      c.textEllipsis(FONT_LATIN, 22, ix, py + 18 + 36 + 12, iw, theme::TEXT_DIM, l2, 0);
      c.textEllipsis(FONT_LATIN, 20, ix, py + 18 + 36 + 12 + 30 + 12, iw,
                     theme::TEXT_FAINT, l3, 0);
    }
  }

  if (showMessages) {
    const int count = int(st.notifies.size());
    std::string meta = T("暂无新消息", "No new messages");
    Color metaColor = theme::TEXT_FAINT;
    if (count > 0) {
      meta = "QQ " + std::to_string(st.unread_qq) + " · Discord " + std::to_string(st.unread_discord);
      metaColor = theme::ACCENT;
    }
    ui::sectionHeading(c, RX, ui::MainY, RW, T("消息", "Messages"), meta, metaColor);

    // N02 / N03 — notifications.
    if (count == 0) {
      const int ex = RX, ey = NotifyY, ew = RW, eh = 284;
      ui::surface(c, ex, ey, ew, eh, theme::SURFACE, theme::BORDER, true);
      ui::topAccent(c, ex, ey, ew, theme::LINE);

      const std::string t1 = T("暂无新消息", "No new messages");
      const std::string t2 = T("QQ / Discord 消息会出现在这里",
                               "QQ / Discord messages show up here");
      const std::string t3 = T("电脑端开启通知权限即可同步", "Allow notifications on the PC to sync");
      const int innerX = ex + 18, innerW = ew - 36;
      const int bodyW = innerW;
      const auto lines = c.wrapText(FONT_LATIN, 22, bodyW, t2, 2);
      const int bodyH = int(lines.size()) * 30;
      const int totalH = 48 + 12 + 32 + 8 + bodyH + 8 + 24;
      int ty = ey + 18 + (eh - 36 - totalH) / 2;
      ui::icon(c, ui::Icon::Chat, ex + ew / 2, ty + 24, 48, theme::TEXT_FAINT, theme::SURFACE);
      ty += 48 + 12;
      c.textEllipsis(FONT_LATIN, 28, innerX, ty, innerW, theme::TEXT, t1, 1);
      ty += 32 + 8;
      for (const auto& line : lines) {
        c.textEllipsis(FONT_LATIN, 22, innerX, ty, innerW, theme::TEXT_DIM, line, 1);
        ty += 30;
      }
      ty += 8;
      c.textEllipsis(FONT_LATIN, 20, innerX, ty, innerW, theme::TEXT_FAINT, t3, 1);
    } else {
      const int cw = RW, ch = NotifyH, gap = NotifyGap;
      const int shown = std::min(3, count);
      for (int i = 0; i < shown; ++i) {
        const Notify& n = st.notifies[size_t(i)];
        const int cy = NotifyY + i * (ch + gap);
        const bool newest = (i == 0);
        const bool flash = newest && now < flashUntil;
        const Color ac = notifyAppColor(n.app);
        ui::surface(c, RX, cy, cw, ch, flash ? theme::SURFACE2 : theme::SURFACE,
                    flash ? theme::ACCENT : theme::BORDER, true);
        ui::topAccent(c, RX, cy, cw, ac);

        const int ax = RX + 18, ay = cy + 18, asz = 44;
        drawBadge(c, ax, ay, asz, ac);
        const std::string glyph = notifyBadgeGlyph(n.app);
        ui::textCenter(c, 24, ax + 2, ay + 2, asz - 4, asz - 4, rgb(0xFFFFFF), glyph);

        const std::string name = notifyAppName(n.app);
        const int nlh = c.fontLineHeight(FONT_LATIN, 24);
        c.text(FONT_LATIN, 24, ax + asz + 12, ay + (asz - nlh) / 2, theme::TEXT, name);
        const std::string ago = timeAgo(n.ts, epochNow);
        const int aw = c.textWidth(FONT_LATIN, 18, ago);
        const int alh = c.fontLineHeight(FONT_LATIN, 18);
        c.text(FONT_LATIN, 18, RX + cw - 18 - aw, ay + (asz - alh) / 2, theme::TEXT_FAINT, ago);

        c.textEllipsis(FONT_LATIN, 28, RX + 18, cy + 68, cw - 36, theme::TEXT, n.title, 0);
        if (!n.body.empty())
          c.paragraph(FONT_LATIN, 22, RX + 18, cy + 102, cw - 36, 26, theme::TEXT_DIM, n.body, 2);
      }
    }
    if (count > 0) {
      const int hw = ui::keyHintWidth(c, "Y", T("清除消息", "Clear"));
      ui::keyHint(c, ui::Right - hw, 720, "Y", T("清除消息", "Clear"), theme::TEXT, theme::TEXT_DIM);
    }
  }
}

void App::drawTopClockCenter(Canvas& c, const State& st, const DateTime& dt, double now,
                             double epochNow) {
  constexpr int PanelW = 1024;
  if (theme::LAYOUT.topShowClock) {
    char hm[16], ss[8];
    std::snprintf(hm, sizeof(hm), "%02d:%02d", dt.hour, dt.min);
    std::snprintf(ss, sizeof(ss), "%02d", dt.sec);
    int size = 240;
    const int sw = c.textWidth(FONT_LATIN, 64, ss);
    int tw = c.textWidth(FONT_LATIN, size, hm);
    while (size > 120 && tw + 18 + sw > 880) {
      size -= 8;
      tw = c.textWidth(FONT_LATIN, size, hm);
    }
    const int totalW = tw + 18 + sw;
    const int tx = (PanelW - totalW) / 2;
    const int ty = 150;
    c.text(FONT_LATIN, size, tx, ty, theme::TEXT, hm);
    c.text(FONT_LATIN, 64, tx + tw + 18, ty + 128, theme::ACCENT, ss);

    const std::string date = dateText(dt);
    const int dw = c.textWidth(FONT_LATIN, 40, date);
    c.text(FONT_LATIN, 40, (PanelW - dw) / 2, 430, theme::TEXT_DIM, date);
  }

  const bool showMessages = theme::LAYOUT.topShowMessages;
  const bool showStatus = theme::LAYOUT.topShowStatus;
  if (showMessages && !st.notifies.empty()) {
    const Notify& n = st.notifies.front();
    const int bx = 112, by = 516, bw = 800, bh = 160;
    const Color ac = notifyAppColor(n.app);
    const bool flash = now < flashUntil;
    ui::surface(c, bx, by, bw, bh, flash ? theme::SURFACE2 : theme::SURFACE,
                flash ? theme::ACCENT : theme::BORDER, true);
    ui::topAccent(c, bx, by, bw, ac);

    const int ax = bx + 18, ay = by + 18, asz = 44;
    drawBadge(c, ax, ay, asz, ac);
    const std::string glyph = notifyBadgeGlyph(n.app);
    ui::textCenter(c, 24, ax + 2, ay + 2, asz - 4, asz - 4, rgb(0xFFFFFF), glyph);

    const std::string name = notifyAppName(n.app);
    const int nlh = c.fontLineHeight(FONT_LATIN, 24);
    c.text(FONT_LATIN, 24, ax + asz + 12, ay + (asz - nlh) / 2, theme::TEXT, name);
    const std::string ago = timeAgo(n.ts, epochNow);
    const int aw = c.textWidth(FONT_LATIN, 18, ago);
    const int alh = c.fontLineHeight(FONT_LATIN, 18);
    c.text(FONT_LATIN, 18, bx + bw - 18 - aw, ay + (asz - alh) / 2, theme::TEXT_FAINT, ago);

    c.textEllipsis(FONT_LATIN, 28, bx + 18, by + 68, bw - 36, theme::TEXT, n.title, 0);
    if (!n.body.empty())
      c.paragraph(FONT_LATIN, 22, bx + 18, by + 100, bw - 36, 26, theme::TEXT_DIM, n.body, 2);

    const int hw = ui::keyHintWidth(c, "Y", T("清除消息", "Clear"));
    ui::keyHint(c, ui::Right - hw, 720, "Y", T("清除消息", "Clear"), theme::TEXT, theme::TEXT_DIM);
    return;
  }

  if (!showStatus) return;
  const bool conn = st.connected;
  const int bx = 192, by = 548, bw = 640, bh = 88;
  ui::surface(c, bx, by, bw, bh, theme::SURFACE, theme::BORDER, true);
  const Color tone = conn ? theme::OK : (st.denied ? theme::ERR : theme::WARN);
  ui::topAccent(c, bx, by, bw, tone);
  const int ix = bx + 18, iw = bw - 36;
  c.fillRect(ix, by + (bh - 12) / 2, 12, 12, tone);
  std::string msg;
  if (conn) {
    msg = T("已连接 · ", "Connected · ") + hostName(st) + " · " + fmtUptime(st.uptime);
  } else if (st.denied) {
    msg = T("配对码不正确 · 按 A 查看连接说明", "Wrong pairing code · Press A for help");
  } else {
    msg = T("正在寻找电脑… 按 A 查看连接说明", "Looking for your PC… Press A for help");
  }
  const int lh = c.fontLineHeight(FONT_LATIN, 24);
  c.textEllipsis(FONT_LATIN, 24, ix + 24, by + (bh - lh) / 2, iw - 24, theme::TEXT_DIM, msg, 0);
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
    drawBarCard(c, x, y, w, h, ui::Icon::Chip, "CPU", T("处理器", "Processor"), theme::ACCENT,
                st.has_cpu_pct, st.cpu_pct, chip, chipOk, rows);
  else
    drawGaugeCard(c, x, y, w, h, ui::Icon::Chip, "CPU", T("处理器", "Processor"), theme::ACCENT,
                  st.has_cpu_pct, st.cpu_pct, chip, chipOk, rows);
}

void App::drawMemWidget(Canvas& c, const State& st, int x, int y, int w, int h,
                        const std::string& style) {
  std::vector<std::pair<std::string, std::string>> rows;
  if (st.has_mem) {
    rows.push_back({T("已用", "Used"), fmtBytes(st.mem_used)});
    rows.push_back({T("可用", "Free"),
                    fmtBytes(st.mem_total > st.mem_used ? st.mem_total - st.mem_used : 0)});
    rows.push_back({T("总量", "Total"), fmtBytes(st.mem_total)});
  } else {
    rows.push_back({T("已用", "Used"), "--"});
    rows.push_back({T("可用", "Free"), "--"});
    rows.push_back({T("总量", "Total"), "--"});
  }
  std::string chip = st.has_mem ? fmtBytes(st.mem_total) : "--";
  if (style == "bar")
    drawBarCard(c, x, y, w, h, ui::Icon::Memory, T("内存", "RAM"), "RAM", theme::BLUE,
                st.has_mem, st.mem_pct, chip, st.has_mem, rows);
  else
    drawGaugeCard(c, x, y, w, h, ui::Icon::Memory, T("内存", "RAM"), "RAM", theme::BLUE,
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
    drawBarCard(c, x, y, w, h, ui::Icon::Gpu, "GPU", sub, theme::OK,
                st.has_gpu_pct, st.gpu_pct, chip, chipOk, rows);
  else
    drawGaugeCard(c, x, y, w, h, ui::Icon::Gpu, "GPU", sub, theme::OK,
                  st.has_gpu_pct, st.gpu_pct, chip, chipOk, rows);
}

void App::drawNetWidget(Canvas& c, const State& st, int x, int y, int w, int h) {
  ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);
  ui::topAccent(c, x, y, w, theme::BLUE);
  drawCardHeader(c, x, y, w, ui::Icon::Network, T("网络", "Network"),
                 T("实时流量", "Live traffic"), theme::BLUE, T("60 秒窗口", "60s window"), true);

  const int lx = x + 18;
  const int statGap = 24;
  const int colW = (w - 36 - statGap) / 2;
  const int ux = lx + colW + statGap;
  const int labelY = y + 78;
  const int valueY = labelY + 24 + 4;
  c.fillRect(lx, labelY + 6, 12, 12, theme::BLUE);
  c.text(FONT_LATIN, 20, lx + 20, labelY, theme::TEXT_FAINT, T("下载", "Down"));
  std::string dv = st.has_net ? fmtSpeed(st.net_down) : "--";
  int dsz = 34;
  while (dsz > 24 && c.textWidth(FONT_LATIN, dsz, dv) > colW) dsz -= 2;
  c.textEllipsis(FONT_LATIN, dsz, lx, valueY, colW, theme::TEXT, dv, 0);

  c.fillRect(ux, labelY + 6, 12, 12, theme::WARN);
  c.text(FONT_LATIN, 20, ux + 20, labelY, theme::TEXT_FAINT, T("上传", "Up"));
  std::string uv = st.has_net ? fmtSpeed(st.net_up) : "--";
  int usz = 34;
  while (usz > 24 && c.textWidth(FONT_LATIN, usz, uv) > colW) usz -= 2;
  c.textEllipsis(FONT_LATIN, usz, ux, valueY, colW, theme::TEXT, uv, 0);

  if (st.has_net) {
    // Both traces share one scale so a 18x difference in magnitude is visible.
    double sparkMax = 1.0;
    for (double v : downHist) sparkMax = std::max(sparkMax, v);
    for (double v : upHist) sparkMax = std::max(sparkMax, v);
    const int sparkH = 40;
    const int sparkY = y + h - ui::Inset - sparkH;
    drawSpark(c, lx, sparkY, w - 36, sparkH, downHist, theme::BLUE, sparkMax);
    drawSpark(c, lx, sparkY, w - 36, sparkH, upHist, theme::WARN, sparkMax);
  }
}

void App::drawSysWidget(Canvas& c, const State& st, int x, int y, int w, int h) {
  ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);
  ui::topAccent(c, x, y, w, theme::ACCENT);
  drawCardHeader(c, x, y, w, ui::Icon::System, T("系统", "System"),
                 T("电脑环境", "PC environment"), theme::ACCENT,
                 st.sys_os.empty() ? std::string("--") : st.sys_os, true);

  std::string batt = "--";
  if (st.has_batt) {
    batt = std::to_string(st.batt_pct) + "% · " +
           (st.batt_full ? T("已充满", "Full")
                         : (st.batt_charging ? T("充电中", "Charging") : T("放电中", "On battery")));
  }
  std::string values[3] = {
      st.sys_fg.empty() ? std::string("--") : st.sys_fg,
      st.uptime ? fmtUptime(st.uptime) : std::string("--"),
      batt,
  };
  std::string labels[3] = {T("当前前台", "Foreground"), T("运行时间", "Uptime"),
                           T("掌机电量", "Battery")};
  const int rowsTop = y + h - 18 - 92;
  for (int i = 0; i < 3; ++i) {
    const int rowY = rowsTop + i * 32;
    c.textEllipsis(FONT_LATIN, 20, x + 18, rowY + 1, 104, theme::TEXT_FAINT, labels[i], 0);
    c.textEllipsis(FONT_LATIN, 24, x + 134, rowY, w - 18 - 134, theme::TEXT, values[i], 0);
  }
}

void App::drawOverview(Canvas& c, const State& st, double epochNow) {
  (void)epochNow;
  auto drawWidgets = [&](const std::vector<WidgetSpec>& list) {
    for (const auto& ws : list) {
      if (!ws.visible || ws.w <= 0 || ws.h <= 0) continue;
      const int wy = BY + ws.y;
      if (ws.type == "cpu") drawCpuWidget(c, st, ws.x, wy, ws.w, ws.h, ws.style);
      else if (ws.type == "mem") drawMemWidget(c, st, ws.x, wy, ws.w, ws.h, ws.style);
      else if (ws.type == "gpu") drawGpuWidget(c, st, ws.x, wy, ws.w, ws.h, ws.style);
      else if (ws.type == "net") drawNetWidget(c, st, ws.x, wy, ws.w, ws.h);
      else if (ws.type == "sys") drawSysWidget(c, st, ws.x, wy, ws.w, ws.h);
    }
  };

  if (!theme::LAYOUT.bottomWidgets.empty()) {
    drawWidgets(theme::LAYOUT.bottomWidgets);
    return;
  }
  if (theme::LAYOUT.bottomPreset == "no_gpu") {
    const std::vector<WidgetSpec> noGpu = {
        {"cpu", "gauge", true, ui::Margin, ui::MainY, ui::HalfW, 304},
        {"mem", "gauge", true, ui::Margin + ui::HalfW + ui::Gutter, ui::MainY, ui::HalfW, 304},
        {"net", "", true, ui::Margin, ui::MainY + 304 + ui::Gutter, ui::HalfW, 238},
        {"sys", "", true, ui::Margin + ui::HalfW + ui::Gutter, ui::MainY + 304 + ui::Gutter,
         ui::HalfW, 238},
    };
    drawWidgets(noGpu);
    return;
  }

  // Default layout: 3 gauge cards + 2 wide cards (identical to the built-in UI).
  const int top = BY + ui::MainY;
  const int cw = ui::ThirdW, ch = 304;
  const int xs[3] = {ui::Margin, ui::Margin + cw + ui::Gutter,
                     ui::Margin + 2 * (cw + ui::Gutter)};
  drawCpuWidget(c, st, xs[0], top, cw, ch, "gauge");
  drawMemWidget(c, st, xs[1], top, cw, ch, "gauge");
  drawGpuWidget(c, st, xs[2], top, cw, ch, "gauge");
  const int ry = top + ch + ui::Gutter;
  const int rh = BY + ui::ContentBottom - ry;
  drawNetWidget(c, st, ui::Margin, ry, ui::HalfW, rh);
  drawSysWidget(c, st, ui::Margin + ui::HalfW + ui::Gutter, ry, ui::HalfW, rh);
}

void App::drawBarCard(Canvas& c, int x, int y, int w, int h, ui::Icon kind,
                      const std::string& title, const std::string& sub, Color accent,
                      bool hasPct, double pct, const std::string& chip, bool chipOk,
                      const std::vector<std::pair<std::string, std::string>>& rows) {
  ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);
  ui::topAccent(c, x, y, w, accent);
  drawCardHeader(c, x, y, w, kind, title, sub, accent, chip, chipOk);

  const int ix = x + 18;
  const int iw = w - 36;
  const int pctTop = y + 86;
  const std::string num = hasPct ? (std::to_string(pctInt(true, pct)) + "%") : std::string("--%");
  int nsize = 44;
  while (nsize > 28 && c.textWidth(FONT_LATIN, nsize, num) > iw) nsize -= 2;
  c.text(FONT_LATIN, nsize, ix, pctTop, theme::TEXT, num);

  const int barH = 18;
  const int barY = pctTop + c.fontLineHeight(FONT_LATIN, nsize) + 10;
  const int barR =
      theme::STYLE.radius > 0 ? std::min(barH / 2, std::max(2, theme::STYLE.radius / 2)) : 0;
  if (barR > 0) {
    c.roundRect(ix, barY, iw, barH, barR, theme::SURFACE3);
    if (hasPct) {
      const int fw = int(std::lround(double(iw) * std::clamp(pct, 0.0, 100.0) / 100.0));
      if (fw > 0) c.roundRect(ix, barY, std::min(iw, std::max(fw, barR * 2)), barH, barR, accent);
    }
  } else {
    c.fillRect(ix, barY, iw, barH, theme::SURFACE3);
    if (hasPct) {
      const int fw = int(std::lround(double(iw) * std::clamp(pct, 0.0, 100.0) / 100.0));
      if (fw > 0) c.fillRect(ix, barY, fw, barH, accent);
    }
  }

  const int n = std::min(int(rows.size()), 3);
  if (n <= 0) return;
  const int rowsTop = barY + barH + 14;
  if (y + h - 12 - rowsTop < 30) return;
  const int colW = iw / n;
  for (int i = 0; i < n; ++i) {
    const int cx = ix + i * colW;
    const int cw = colW - 8;
    const std::string& label = rows[size_t(i)].first;
    const std::string& value = rows[size_t(i)].second;
    c.textEllipsis(FONT_LATIN, 20, cx, rowsTop, cw, theme::TEXT_FAINT, label, 0);
    int vsize = 24;
    while (vsize > 16 && c.textWidth(FONT_LATIN, vsize, value) > cw) vsize -= 2;
    if (y + h - 12 - (rowsTop + 26) >= vsize) {
      c.textEllipsis(FONT_LATIN, vsize, cx, rowsTop + 26, cw, theme::TEXT, value, 0);
    }
  }
}

void App::drawFooter(Canvas& c, const State& st) {
  (void)st;
  const int y = BY + ui::FooterY;
  const int bx = ui::Margin;
  ui::button(c, bx, y, T("概览", "Overview"), page == 0);
  ui::button(c, bx + ui::ButtonW + ui::ButtonGap, y, T("连接", "Connect"), page == 1);
  ui::themeButton(c, bx + 2 * (ui::ButtonW + ui::ButtonGap), y, theme::currentLabel());

  struct Hint { const char* key; const char* desc; };
  const Hint hints[5] = {
      {"A", T("切页", "Page")},
      {"Y", T("清消息", "Clear")},
      {"X", T("重搜", "Scan")},
      {"SELECT", T("主题", "Theme")},
      {"START", T("退出", "Exit")},
  };
  const int gap = 4;
  int total = gap * 4;
  for (const auto& h : hints) total += ui::keyHintWidth(c, h.key, h.desc);
  int hx = ui::Right - total;
  const int cy = y + ui::ButtonH / 2;
  for (const auto& h : hints) {
    int w = ui::keyHint(c, hx, cy, h.key, h.desc, theme::TEXT, theme::TEXT_DIM);
    hx += w + gap;
  }
}

void App::drawConnection(Canvas& c, const State& st, double now, double epochNow) {
  (void)epochNow;

  if (!st.connected) {
    const int x = ui::Margin, y = BY + ui::MainY, h = ui::MainH;
    const int w = ui::ContentW - ui::ThirdW - ui::Gutter;
    ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);
    ui::topAccent(c, x, y, w, theme::WARN);

    const int ix = x + 18;
    const int iw = w - 36;
    const std::string title = st.denied ? T("需要配对码", "Pairing code needed")
                                        : T("正在寻找电脑或本机服务…", "Looking for PC or local service…");
    c.textEllipsis(FONT_LATIN, 40, ix, y + 18, iw, theme::TEXT, title, 0);
    const std::string sub =
        st.denied ? T("请在掌机 token.txt 写入配对码，然后重启应用。",
                      "Write the pairing code into token.txt on the handheld, then restart the app.")
                  : T("优先连接电脑端 exe；未开 exe 时自动使用本机 CFM 或 BFM 内嵌服务，可在网页里推送消息与切主题。",
                      "PC exe is preferred; without it CFM / BFM embedded service is used automatically.");
    const int bodyTop = y + 18 + 48 + 8;
    const int bodyH = c.paragraph(FONT_LATIN, 22, ix, bodyTop, iw, 30, theme::TEXT_DIM, sub, 2);
    int rowsY = bodyTop + bodyH + 16;

    if (!st.beacons.empty()) {
      const int shown = std::min(2, int(st.beacons.size()));
      for (int i = 0; i < shown; ++i) {
        const Beacon& b = st.beacons[size_t(i)];
        const std::string addr = b.ip + ":" + std::to_string(b.port);
        beaconRow(c, ix, rowsY + i * 72, iw, false, b.name, addr);
      }
      rowsY += shown * 64 + (shown - 1) * 8 + 20;
    } else {
      beaconRow(c, ix, rowsY, iw, true,
                T("未发现设备，正在广播搜索…", "No PC found yet, broadcasting…"), std::string());
      rowsY += 64 + 20;
    }

    const std::string steps[3] = {
        T("电脑上双击 BananaDeck-PC.bat", "Double-click BananaDeck-PC.bat on the PC"),
        T("允许通知访问（QQ / Discord）", "Allow notifications (QQ / Discord)"),
        T("保持电脑端运行，掌机会自动连接", "Keep the PC agent running — it connects automatically"),
    };
    for (int i = 0; i < 3; ++i) {
      const int sy = rowsY + i * 44;
      ui::surface(c, ix, sy, 32, 32, theme::SURFACE2, theme::BORDER, false);
      ui::textCenter(c, 20, ix + 2, sy + 2, 28, 28, theme::TEXT_DIM, std::to_string(i + 1));
      c.textEllipsis(FONT_LATIN, 22, ix + 44, sy + 2, iw - 44, theme::TEXT_DIM, steps[i], 0);
    }

    const int footY = y + h - ui::Inset - 24;
    if (!st.denied) {
      // Searching radar breathes in the free space between the steps and the footnote.
      const int stepsBottom = rowsY + 2 * 44 + 32;
      const int freeH = footY - stepsBottom;
      const int maxR = (freeH - 20) / 2;
      if (maxR >= 30) drawRadar(c, x + w / 2, stepsBottom + 10 + maxR, maxR, now, theme::WARN);
    }
    c.text(FONT_LATIN, 20, ix, footY, theme::TEXT_FAINT, "UDP 47820 · TCP 47821");

    drawQrCard(c, ui::Right - ui::ThirdW, y, ui::ThirdW, h);
    return;
  }

  // C02 — connected device header card.
  {
    const int x = ui::Margin, y = BY + ui::MainY, w = ui::ContentW, h = 160;
    ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);
    ui::topAccent(c, x, y, w, theme::OK);

    const int tx = x + 18 + 116 + 16;
    const int rightEdge = x + w - 18;
    ui::iconTile(c, x + 18, y + (h - 116) / 2, 96, ui::Icon::Monitor, theme::ACCENT);

    struct Proto { std::string text; Color tone; };
    const Proto protos[3] = {
        {T("协议 v1", "Protocol v1"), theme::BLUE},
        {T("每秒刷新", "1s refresh"), theme::WARN},
        {T("自动发现", "Auto discovery"), theme::OK},
    };
    int groupW = 8 * 2;
    int chipWs[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
      chipWs[i] = ui::chipWidth(c, protos[i].text, false);
      groupW += chipWs[i];
    }
    const int groupX = rightEdge - groupW;
    for (int i = 0; i < 3; ++i) {
      const int cx = groupX + (i == 0 ? 0 : chipWs[0] + 8 + (i == 2 ? chipWs[1] + 8 : 0));
      ui::chip(c, cx, y + 22 + 4, protos[i].text, protos[i].tone, protos[i].tone);
    }

    const std::string pcName = hostName(st);
    c.textEllipsis(FONT_LATIN, 40, tx, y + 18, std::max(40, groupX - 12 - tx), theme::TEXT, pcName, 0);

    const int my = y + 78;
    const std::string connLbl = T("已连接", "Connected");
    const int connW = ui::chip(c, tx, my, connLbl, theme::BORDER, theme::TEXT, true, theme::OK);
    const std::string addr = st.pc_ip + " : " + std::to_string(st.pc_port);
    const int alh = c.fontLineHeight(FONT_LATIN, 24);
    c.textEllipsis(FONT_LATIN, 24, tx + connW + 12, my + (36 - alh) / 2,
                   rightEdge - tx - connW - 12, theme::TEXT, addr, 0);

    const bool isLocal = (st.source_kind == "cfm" || st.source_kind == "bfm");
    const std::string line1 =
        isLocal
            ? T("内嵌服务直连 · 开启电脑 exe 后几秒内自动优先切回",
                "Embedded service · auto-switches to PC exe once online")
            : (T("电脑端 ", "PC agent ") +
               (st.pc_ver.empty() ? std::string("BananaDeck PC") : ("BananaDeck PC " + st.pc_ver)) +
               T(" · 修改设置后重启电脑端即可生效",
                 " · restart the PC agent after changing settings"));
    c.textEllipsis(FONT_LATIN, 20, tx, y + 122, rightEdge - tx, theme::TEXT_DIM, line1, 0);

    const std::string discovery =
        T("协议 v1 · 每秒刷新 · 自动发现", "Protocol v1 · 1s refresh · auto discovery");
    (void)discovery;
  }

  // C03 features + C04 QR on the second row.
  {
    const int fy = BY + ui::MainY + 160 + ui::Gutter;
    const int fh = BY + ui::ContentBottom - fy, fw = ui::ThirdW;
    struct Feat { ui::Icon icon; const char* title; const char* desc; Color accent; };
    const Feat feats[2] = {
        {ui::Icon::Wifi, T("自动发现", "Auto discovery"),
         T("同一 Wi-Fi 下通过 UDP 47820 广播发现，无需手动填写 IP。",
           "Finds the PC via UDP 47820 on the same Wi-Fi — no manual IP needed."),
         theme::BLUE},
        {ui::Icon::Chat, T("消息镜像", "Message mirror"),
         T("Windows 通知中的 QQ / Discord 消息实时同步到上屏。",
           "Mirrors QQ and Discord notifications from Windows to the top screen."),
         theme::ACCENT},
    };
    for (int i = 0; i < 2; ++i) {
      const int fx = ui::Margin + i * (ui::ThirdW + ui::Gutter);
      ui::surface(c, fx, fy, fw, fh, theme::SURFACE, theme::BORDER, true);
      ui::topAccent(c, fx, fy, fw, feats[i].accent);
      ui::iconTile(c, fx + 18, fy + 18, 32, feats[i].icon, feats[i].accent);
      c.textEllipsis(FONT_LATIN, 32, fx + 18, fy + 18 + 52 + 16, fw - 36, theme::TEXT,
                     feats[i].title, 0);
      c.paragraph(FONT_LATIN, 22, fx + 18, fy + 18 + 52 + 16 + 36 + 8, fw - 36, 30,
                  theme::TEXT_DIM, feats[i].desc, 6);
    }
    drawQrCard(c, ui::Right - ui::ThirdW, fy, fw, fh);
  }
}

void App::drawBottom(Canvas& c, const State& st, double now, double epochNow) {
  const int hy = BY + ui::HeaderY;
  if (page == 0) {
    const bool isLocal = (st.source_kind == "cfm" || st.source_kind == "bfm");
    const std::string host = st.connected ? hostName(st) : T("未连接", "Offline");
    const std::string right = st.connected ? (isLocal ? T("本机模式 · 1 秒", "Local · 1s")
                                                     : T("实时同步中 · 1 秒", "Live sync · 1s"))
                                            : T("等待连接", "Waiting for PC");
    ui::pageHeader(c, hy, T("电脑状态", "PC Status"), host,
                   st.connected ? theme::OK : theme::TEXT_FAINT, right,
                   st.connected ? theme::OK : theme::WARN);
  } else {
    const std::string right = st.connected ? T("已连接", "Connected") : T("未连接", "Offline");
    ui::pageHeader(c, hy, T("连接与设置", "Connection & Settings"), std::string(), theme::OK,
                   right, st.connected ? theme::OK : theme::WARN);
  }
  ui::divider(c, BY + ui::RuleY);

  if (page == 0)
    drawOverview(c, st, epochNow);
  else
    drawConnection(c, st, now, epochNow);

  drawFooter(c, st);
}

void App::paintBackground(Canvas& c) {
  c.clear(theme::BG);
  if (theme::BG_CFG.type == "gradient") {
    // One continuous gradient across both panels (no seam at y = 768).
    c.gradientV(0, 0, 1024, 1536, theme::BG_TOP, theme::BG_BOT);
  } else if (theme::BG_CFG.type == "image") {
    const std::string& topImg = theme::BG_CFG.topImage;
    const std::string& botImg =
        theme::BG_CFG.bottomImage.empty() ? theme::BG_CFG.topImage : theme::BG_CFG.bottomImage;
    if (!topImg.empty()) c.drawImageCover(0, 0, 1024, 768, topImg, theme::BG_CFG.dim);
    if (!botImg.empty()) c.drawImageCover(0, 768, 1024, 768, botImg, theme::BG_CFG.dim);
  }
}

void App::showBrightness(int level, double now) {
  brightLevel_ = std::clamp(level, 0, 1000);
  brightUntil_ = now + 2.0;
}

void App::drawBrightnessOsd(Canvas& c, double now) {
  if (now >= brightUntil_) return;
  const int w = 384, h = 96, x = 320, y = BY + 336;
  ui::surface(c, x, y, w, h, theme::SURFACE, theme::BORDER, true);

  const int lx = x + 18;
  const int ly = y + 18;
  const int innerW = w - 36;
  const int innerH = h - 36;
  const std::string label = T("亮度", "Brightness");
  const int lw = c.textWidth(FONT_LATIN, 24, label);
  const int lh = c.fontLineHeight(FONT_LATIN, 24);
  c.text(FONT_LATIN, 24, lx, ly + (innerH - lh) / 2, theme::TEXT, label);

  const std::string pct = std::to_string((brightLevel_ + 5) / 10) + "%";
  const int pwText = c.textWidth(FONT_LATIN, 24, pct);
  const int pw = std::max(56, pwText);
  const int barX = lx + lw + 12;
  const int pctX = lx + innerW - pw;
  const int barW = std::max(1, pctX - 12 - barX);
  const int barY = y + (h - 16) / 2;
  c.fillRect(barX, barY, barW, 16, theme::BORDER);
  c.fillRect(barX + 2, barY + 2, barW - 4, 12, theme::SURFACE3);
  const int fillW = int(std::lround(double(barW - 4) * double(std::max(0, brightLevel_)) / 1000.0));
  if (fillW > 0) c.fillRect(barX + 2, barY + 2, fillW, 12, theme::ACCENT);

  const int plh = c.fontLineHeight(FONT_LATIN, 24);
  c.text(FONT_LATIN, 24, pctX + (pw - pwText), y + (h - plh) / 2, theme::TEXT, pct);
}

namespace {

constexpr int kPickerCols = 2;
constexpr int kPickerRows = 3;
constexpr int kPickerPerPage = kPickerCols * kPickerRows;
constexpr int kPickerCardW = 464;
constexpr int kPickerCardH = 186;
constexpr int kPickerGapX = 16;
constexpr int kPickerGapY = 12;
constexpr int kPickerTop = 96;

struct PickerCard {
  int x, y, w, h;
};

PickerCard pickerCard(int slot) {
  const int col = slot % kPickerCols;
  const int row = slot / kPickerCols;
  return PickerCard{ui::Margin + col * (kPickerCardW + kPickerGapX),
                    kPickerTop + row * (kPickerCardH + kPickerGapY), kPickerCardW, kPickerCardH};
}

void drawThemeSwatch(Canvas& c, const ThemeDef& d, int x, int y, int w, int h) {
  const ThemeColors& col = d.colors;
  c.fillRect(x, y, w, h, col.bg_top);
  c.fillRect(x, y + 36, w, 2, col.border);
  c.text(FONT_LATIN, 24, x + 12, y + 5, col.text, "12:34");

  const int cw = (w - 36) / 2;
  const int cardY = y + 50;
  const int cardH = h - 62;
  c.fillRect(x + 12, cardY, cw, cardH, col.surface);
  c.fillRect(x + 12, cardY, 4, 20, col.accent);
  c.fillRect(x + 12 + cw + 12, cardY, cw, cardH, col.surface2);
  c.fillRect(x + 12 + cw + 12, cardY, 4, 20, col.accent);
  c.fillRect(x + 24, cardY + 30, cw - 24, 8, col.line);
  c.fillRect(x + 24, cardY + 48, cw - 52, 8, col.text_dim);
  c.fillRect(x + 12 + cw + 24, cardY + 30, cw - 24, 8, col.line);
  c.fillRect(x + 12 + cw + 24, cardY + 48, cw - 52, 8, col.text_dim);
  c.fillRect(x + w - 18, y + 8, 4, h - 16, col.accent);
}

}  // namespace

void App::openThemePicker() {
  const int n = theme::count();
  themePickerSel = n > 0 ? theme::themeFromName(theme::currentName()) : 0;
  themePickerOpen = true;
}

void App::moveThemePicker(int delta) {
  const int n = theme::count();
  if (n <= 0) return;
  themePickerSel = ((themePickerSel + delta) % n + n) % n;
}

void App::moveThemePickerGrid(int dcol, int drow) {
  const int n = theme::count();
  if (n <= 0) return;
  const int pages = std::max(1, (n + kPickerPerPage - 1) / kPickerPerPage);
  const int page = std::min(pages - 1, themePickerSel / kPickerPerPage);
  const int slot = themePickerSel % kPickerPerPage;
  int col = slot % kPickerCols;
  int row = slot / kPickerCols;
  if (dcol != 0) {
    col = ((col + dcol) % kPickerCols + kPickerCols) % kPickerCols;
  } else if (drow != 0) {
    row += drow;
    // Wrap between pages, keeping the column. When the next page has fewer
    // cards, clamp to its last valid slot.
    if (row < 0) {
      const int p = (page - 1 + pages) % pages;
      const int lastRow = (std::min(n, (p + 1) * kPickerPerPage) - 1 - p * kPickerPerPage) /
                          kPickerCols;
      row = std::min(lastRow, kPickerRows - 1);
      themePickerSel = p * kPickerPerPage + row * kPickerCols + col;
    } else if (row >= kPickerRows) {
      const int p = (page + 1) % pages;
      const int lastRow = (std::min(n, (p + 1) * kPickerPerPage) - 1 - p * kPickerPerPage) /
                          kPickerCols;
      row = std::min(lastRow, kPickerRows - 1);
      themePickerSel = p * kPickerPerPage + row * kPickerCols + col;
    } else {
      themePickerSel = page * kPickerPerPage + row * kPickerCols + col;
    }
    themePickerSel = std::min(themePickerSel, n - 1);
    return;
  }
  themePickerSel = page * kPickerPerPage + row * kPickerCols + col;
}

int App::themePickerTap(int x, int y) {
  if (!themePickerOpen || x < 0 || y < 0 || y >= ui::PanelH) return -1;
  const int n = theme::count();
  const int page = themePickerSel / kPickerPerPage;
  for (int slot = 0; slot < kPickerPerPage; ++slot) {
    const int idx = page * kPickerPerPage + slot;
    if (idx >= n) break;
    const PickerCard card = pickerCard(slot);
    if (x >= card.x && x <= card.x + card.w && y >= card.y && y <= card.y + card.h) return idx;
  }
  return -1;
}

void App::drawThemePicker(Canvas& c) {
  if (!themePickerOpen) return;
  const int n = theme::count();
#ifdef BD_PROFILE_PICKER
  const double tp0 = nowSeconds();
#endif
  c.fillRect(0, BY, ui::PanelW, ui::PanelH, rgb(0x000000));
#ifdef BD_PROFILE_PICKER
  const double tp1 = nowSeconds();
#endif

  const std::string title = T("选择主题", "Select theme");
  c.text(FONT_LATIN, 30, ui::Margin, BY + 26, theme::TEXT, title);
  const std::string hint =
      T("方向键选择   A 确认   B 取消", "D-pad select   A apply   B cancel");
  c.text(FONT_LATIN, 20, ui::Right - c.textWidth(FONT_LATIN, 20, hint), BY + 34,
         theme::TEXT_DIM, hint);

  const int pages = std::max(1, (n + kPickerPerPage - 1) / kPickerPerPage);
  const int page = std::min(pages - 1, themePickerSel / kPickerPerPage);
  if (pages > 1) {
    const std::string pager = std::to_string(page + 1) + "/" + std::to_string(pages);
    c.text(FONT_LATIN, 20, ui::Right - c.textWidth(FONT_LATIN, 20, pager) - 4, BY + 60,
           theme::ACCENT, pager);
  }

#ifdef BD_PROFILE_PICKER
  const double tp2 = nowSeconds();
#endif
  const int current = n > 0 ? theme::themeFromName(theme::currentName()) : -1;
  for (int slot = 0; slot < kPickerPerPage; ++slot) {
    const int idx = page * kPickerPerPage + slot;
    if (idx >= n) break;
    const ThemeDef& d = theme::all()[size_t(idx)];
    const bool selected = idx == themePickerSel;
    const PickerCard card = pickerCard(slot);
    if (selected) {
      // Unmistakable selection frame: a thick accent ring plus a bold top bar
      // and left rail, distinguishable even on a busy preview image.
      const int k = 5;
      c.fillRect(card.x - k, BY + card.y - k, card.w + 2 * k, card.h + 2 * k, theme::ACCENT);
      c.fillRect(card.x, BY + card.y, card.w, card.h, theme::SURFACE);
      c.fillRect(card.x, BY + card.y, card.w, 8, theme::ACCENT);
      c.fillRect(card.x, BY + card.y, 6, card.h, theme::ACCENT);
    } else {
      ui::surface(c, card.x, BY + card.y, card.w, card.h, theme::SURFACE, theme::BORDER, false);
    }

    const int ix = card.x + 12, iy = BY + card.y + 12;
    const int iw = card.w - 24, ih = 116;
    if (d.previewPath.empty() || !c.drawImageCover(ix, iy, iw, ih, d.previewPath)) {
      drawThemeSwatch(c, d, ix, iy, iw, ih);
    }

    const std::string name = isEn() ? d.nameEn : d.nameZh;
    if (selected) {
      const std::string arrow = "▶";
      c.text(FONT_LATIN, 24, card.x + 14, BY + card.y + 138, theme::ACCENT, arrow);
      c.text(FONT_LATIN, 26, card.x + 48, BY + card.y + 140, theme::ACCENT, name);
    } else {
      c.text(FONT_LATIN, 24, card.x + 14, BY + card.y + 140, theme::TEXT, name);
    }
    if (idx == current) {
      const std::string active = T("当前", "active");
      const int aw = c.textWidth(FONT_LATIN, 20, active);
      c.text(FONT_LATIN, 20, card.x + card.w - 14 - aw, BY + card.y + 142,
             theme::TEXT_FAINT, active);
    }
  }
#ifdef BD_PROFILE_PICKER
  const double tp3 = nowSeconds();
  static double lastProfile = 0.0;
  if (tp3 - lastProfile > 1.0) {
    lastProfile = tp3;
    std::printf("[picker] dim=%.1f head=%.1f cards=%.1f total=%.1f ms\n",
                (tp1 - tp0) * 1000.0, (tp2 - tp1) * 1000.0, (tp3 - tp2) * 1000.0,
                (tp3 - tp0) * 1000.0);
  }
#endif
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
  drawThemePicker(c);
}

}  // namespace bd
