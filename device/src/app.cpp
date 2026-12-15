// BananaDeck — dual-screen UI drawing (BananaOS dark / rounded theme).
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

std::string pctText(bool has, double pct) {
  if (!has) return "--";
  return std::to_string(pctInt(has, pct)) + "%";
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

void drawChatBubble(Canvas& c, int cx, int cy, int w, int h, Color col, bool fill) {
  if (fill) {
    c.roundRect(cx - w / 2, cy - h / 2, w, h, h / 3, col);
    c.circle(cx - w / 4, cy + h / 2 - 2, 4, col);
  } else {
    c.roundRectBorder(cx - w / 2, cy - h / 2, w, h, h / 3, 3, col, col);
  }
}

}  // namespace

void App::drawIcon(Canvas& c, int kind, int cx, int cy, Color col) {
  switch (kind) {
    case ICON_CHIP: {
      c.roundRectBorder(cx - 11, cy - 11, 22, 22, 4, 2, col, theme::SURFACE2);
      c.roundRect(cx - 4, cy - 4, 8, 8, 2, col);
      for (int i = -1; i <= 1; ++i) {
        c.line(cx - 16, cy + i * 6, cx - 11, cy + i * 6, 2, col);
        c.line(cx + 11, cy + i * 6, cx + 16, cy + i * 6, 2, col);
        c.line(cx + i * 6, cy - 16, cx + i * 6, cy - 11, 2, col);
        c.line(cx + i * 6, cy + 11, cx + i * 6, cy + 16, 2, col);
      }
      break;
    }
    case ICON_MEM: {
      c.roundRectBorder(cx - 15, cy - 8, 30, 16, 3, 2, col, theme::SURFACE2);
      for (int i = -1; i <= 1; ++i) {
        c.roundRect(cx + i * 8 - 3, cy - 4, 6, 8, 1, col);
        c.line(cx + i * 8, cy + 8, cx + i * 8, cy + 12, 2, col);
      }
      break;
    }
    case ICON_GPU: {
      c.roundRectBorder(cx - 15, cy - 10, 30, 18, 3, 2, col, theme::SURFACE2);
      c.ring(cx, cy - 1, 5, 2, col);
      c.circle(cx, cy - 1, 2, col);
      c.line(cx - 10, cy + 11, cx - 10, cy + 8, 2, col);
      c.line(cx - 4, cy + 11, cx - 4, cy + 8, 2, col);
      break;
    }
    case ICON_NET: {
      for (int i = 0; i < 3; ++i) {
        float r = 6.0f + i * 5.0f;
        c.arc(cx, cy + 11, r, 2.4f, -PI * 0.25f, PI * 0.25f, col);
      }
      c.circle(cx, cy + 9, 2.4f, col);
      break;
    }
    case ICON_SYS: {
      c.roundRectBorder(cx - 14, cy - 11, 28, 18, 3, 2, col, theme::SURFACE2);
      c.line(cx - 7, cy + 11, cx + 7, cy + 11, 2, col);
      c.line(cx, cy + 7, cx, cy + 11, 2, col);
      break;
    }
    case ICON_CHAT: {
      drawChatBubble(c, cx - 5, cy - 4, 26, 18, col, true);
      c.circle(cx + 9, cy + 8, 4, col);
      c.roundRect(cx - 5, cy + 2, 20, 14, 5, col);
      break;
    }
    case ICON_CLOCK: {
      c.ring(cx, cy, 10, 3, col);
      c.line(cx, cy, cx, cy - 6, 3, col);
      c.line(cx, cy, cx + 4, cy + 2, 3, col);
      break;
    }
    case ICON_MONITOR: {
      c.roundRectBorder(cx - 20, cy - 15, 40, 26, 4, 3, col, withAlpha(col, 30));
      c.roundRect(cx - 18, cy - 13, 36, 22, 2, withAlpha(col, 40));
      c.line(cx, cy + 11, cx, cy + 18, 3, col);
      c.line(cx - 10, cy + 18, cx + 10, cy + 18, 3, col);
      break;
    }
    case ICON_WIFI: {
      for (int i = 0; i < 3; ++i) c.arc(cx, cy + 10, 6.0f + i * 6.0f, 2.6f, -PI * 0.25f, PI * 0.25f, col);
      c.circle(cx, cy + 9, 2.6f, col);
      break;
    }
    case ICON_SHIELD: {
      c.roundRectBorder(cx - 12, cy - 14, 24, 28, 8, 2, col, theme::SURFACE2);
      c.line(cx - 5, cy, cx - 1, cy + 4, 2.4f, col);
      c.line(cx - 1, cy + 4, cx + 6, cy - 4, 2.4f, col);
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

void App::drawSpark(Canvas& c, int x, int y, int w, int h, const std::deque<double>& hist, Color color) {
  int n = int(hist.size());
  if (n < 2) return;
  double mx = 1.0;
  for (double v : hist) mx = std::max(mx, v);
  auto pt = [&](int i) {
    int px = x + int(std::lround(double(i) * double(w - 1) / double(n - 1)));
    int py = y + h - int(std::lround(std::clamp(hist[i] / mx, 0.0, 1.0) * double(h - 2)));
    return std::pair<int, int>(px, py);
  };
  // soft area fill
  Color fill = withAlpha(color, 26);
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
                         const std::string& sub, Color accent, const std::string& chip, bool chipOk) {
  (void)w;
  c.roundRect(x + 20, y + 18, 38, 38, 12, withAlpha(accent, 36));
  drawIcon(c, kind, x + 39, y + 37, accent);
  c.text(FONT_LATIN, 27, x + 70, y + 13, theme::TEXT, title);
  if (!sub.empty()) c.textEllipsis(FONT_CJK, 14, x + 71, y + 46, 120, theme::TEXT_FAINT, sub);
  if (!chip.empty()) {
    int tw = c.textWidth(FONT_CJK, 15, chip);
    int cw = tw + 24;
    int cx = x + w - 18 - cw;
    c.roundRect(cx, y + 20, cw, 30, 15, theme::SURFACE2);
    c.text(FONT_CJK, 15, cx + 12, y + 26, chipOk ? theme::TEXT_DIM : theme::TEXT_FAINT, chip);
  }
}

void App::drawGaugeCard(Canvas& c, int x, int y, int w, int h, int kind, const std::string& title,
                        const std::string& sub, Color accent, bool hasPct, double pct,
                        const std::string& chip, bool chipOk,
                        const std::vector<std::pair<std::string, std::string>>& rows) {
  c.roundRectBorder(x, y, w, h, 26, 1, theme::LINE, theme::SURFACE);
  drawCardHeader(c, x, y, w, kind, title, sub, accent, chip, chipOk);

  int cx = x + 96, cy = y + 178, r = 62;
  c.ring(cx, cy, float(r), 11, theme::SURFACE3);
  if (hasPct) {
    float sweep = float(std::clamp(pct, 0.0, 100.0) / 100.0) * 2.0f * PI;
    if (sweep > 0.01f) c.arc(cx, cy, float(r), 11, 0.0f, sweep, accent);
  }
  std::string num = hasPct ? std::to_string(pctInt(true, pct)) : "--";
  int nw = c.textWidth(FONT_LATIN, 46, num);
  int uw = c.textWidth(FONT_LATIN, 20, "%");
  int totalW = nw + (hasPct ? uw + 2 : 0);
  int nx = cx - totalW / 2;
  int lh = c.fontLineHeight(FONT_LATIN, 46);
  int ny = cy - lh / 2 + 2;
  c.text(FONT_LATIN, 46, nx, ny, theme::TEXT, num);
  if (hasPct) c.text(FONT_LATIN, 20, nx + nw + 2, ny + lh - 30, theme::TEXT_FAINT, "%");
  c.textEllipsis(FONT_CJK, 14, cx - 60, y + 250, 120, theme::TEXT_FAINT, "当前占用", 1);

  int colX = x + 178;
  int colW = w - 178 - 14;
  for (size_t i = 0; i < rows.size() && i < 3; ++i) {
    int ry = y + 104 + int(i) * 50;
    c.text(FONT_CJK, 14, colX, ry, theme::TEXT_FAINT, rows[i].first);
    int vsize = 25;
    while (vsize > 18 && c.textWidth(FONT_LATIN, vsize, rows[i].second) > colW) vsize -= 2;
    c.textEllipsis(FONT_LATIN, vsize, colX, ry + 19, colW, theme::TEXT, rows[i].second);
  }
}

void App::drawTop(Canvas& c, const State& st, const DateTime& dt, double now, double epochNow) {
  // app mark + title
  c.roundRect(48, 28, 42, 42, 13, theme::ACCENT);
  drawIcon(c, ICON_CLOCK, 69, 49, theme::ON_ACCENT);
  c.text(FONT_LATIN, 29, 102, 27, theme::TEXT, "BananaDeck");
  c.text(FONT_CJK, 13, 104, 65, theme::TEXT_FAINT, "BANANAOS · 电脑副屏");

  // connection pill (right)
  {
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
    int tw = c.textWidth(FONT_CJK, 17, label);
    int pw = 40 + tw + 18;
    int px = 976 - pw;
    c.roundRectBorder(px, 30, pw, 44, 22, 1, theme::LINE, theme::SURFACE2);
    float pulse = 0.65f + 0.35f * float(0.5 + 0.5 * std::sin(now * 4.0));
    Color dc = dot;
    if (!conn) dc.a = uint8_t(255 * pulse);
    c.circle(px + 24, 52, 5, dc);
    c.text(FONT_CJK, 17, px + 38, 39, theme::TEXT, label);

    // handheld battery pill (left of connection pill)
    if (st.has_batt) {
      bool charging = st.batt_charging && !st.batt_full;
      bool full = st.batt_full;
      bool low = !charging && !full && st.batt_pct <= 15;
      Color bc = (charging || full) ? theme::OK : (low ? theme::ERR : theme::TEXT_DIM);
      Color tc = (charging || full || low) ? bc : theme::TEXT;
      std::string pct = std::to_string(st.batt_pct) + "%";
      int tw2 = c.textWidth(FONT_LATIN, 17, pct);
      std::string suffix = full ? "已充满" : (charging ? "充电中" : "");
      int sw = suffix.empty() ? 0 : c.textWidth(FONT_CJK, 14, suffix) + 8;
      int bw = 16 + 32 + tw2 + sw + 16;
      int bx = px - 10 - bw;
      c.roundRectBorder(bx, 30, bw, 44, 22, 1, theme::LINE, theme::SURFACE2);
      int ix = bx + 16, iy = 30 + 16;
      c.roundRectBorder(ix, iy, 22, 12, 3, 1, bc, theme::SURFACE2);
      c.roundRect(ix + 23, iy + 4, 3, 5, 1, bc);
      int fillW = st.batt_pct > 0 ? std::max(2, int(std::lround(18.0 * std::clamp(st.batt_pct, 0, 100) / 100.0))) : 0;
      if (fillW > 0) c.roundRect(ix + 2, iy + 2, fillW, 8, 2, bc);
      int textX = ix + 32;
      c.text(FONT_LATIN, 17, textX, 39, tc, pct);
      if (!suffix.empty()) c.text(FONT_CJK, 14, textX + tw2 + 8, 42, bc, suffix);
    }
  }

  // left: clock
  c.roundRect(52, 197, 5, 20, 2, theme::ACCENT);
  c.text(FONT_CJK, 18, 68, 195, theme::TEXT_DIM, "本地时间");
  char hm[16], ss[8];
  std::snprintf(hm, sizeof(hm), "%02d:%02d", dt.hour, dt.min);
  std::snprintf(ss, sizeof(ss), "%02d", dt.sec);
  int size = 212;
  while (size > 140 && c.textWidth(FONT_LATIN, size, hm) > 520) size -= 4;
  int tw = c.textWidth(FONT_LATIN, size, hm);
  int tx = 44, ty = 226;
  c.text(FONT_LATIN, size, tx, ty, theme::TEXT, hm);
  c.text(FONT_LATIN, 48, tx + tw + 14, ty + 146, theme::ACCENT, ss);

  char dateBuf[128];
  std::snprintf(dateBuf, sizeof(dateBuf), "%d月%d日 %s", dt.month, dt.day, weekdayCN(dt.wday));
  c.text(FONT_CJK, 36, 52, 498, theme::TEXT, dateBuf);

  // connection status under date
  {
    int ly = 576;
    Color dot = theme::WARN;
    std::string l1, l2;
    if (st.connected) {
      dot = theme::OK;
      l1 = "已连接 · " + (st.pc_name.empty() ? (st.sys_host.empty() ? std::string("PC") : st.sys_host) : st.pc_name);
      l2 = "电脑已运行 " + fmtUptime(st.uptime) + " · 状态每秒刷新";
    } else if (st.denied) {
      dot = theme::ERR;
      l1 = "配对码不正确";
      l2 = "请在掌机 token.txt 中填写电脑端配对码后重启";
    } else {
      l1 = "正在寻找电脑…";
      l2 = "请确认电脑端 BananaDeck 已启动并在同一 Wi-Fi";
    }
    c.circle(58, ly + 11, 5, dot);
    c.text(FONT_CJK, 19, 74, ly, theme::TEXT_DIM, l1);
    c.textEllipsis(FONT_CJK, 16, 53, ly + 32, 540, theme::TEXT_FAINT, l2);
  }

  // right: notifications
  const int LX = 628, LW = 348;
  auto centerY = [&](int face, int size, int cy) { return cy - c.fontLineHeight(face, size) / 2; };
  const int headerSize = 24;
  c.text(FONT_CJK, headerSize, LX, 132, theme::TEXT, "消息");
  int titleW = c.textWidth(FONT_CJK, headerSize, "消息");
  int headerCy = 132 + c.fontLineHeight(FONT_CJK, headerSize) / 2;
  int count = int(st.notifies.size());
  if (count > 0) {
    std::string lbl = "QQ " + std::to_string(st.unread_qq) + " · 微信 " + std::to_string(st.unread_wechat);
    int bw = c.textWidth(FONT_CJK, 15, lbl) + 28;
    int bx = LX + titleW + 14;
    c.roundRect(bx, headerCy - 15, bw, 30, 15, theme::ACCENT_SOFT);
    c.text(FONT_CJK, 15, bx + 14, centerY(FONT_CJK, 15, headerCy), theme::ACCENT, lbl);
  } else {
    c.text(FONT_CJK, 16, LX + titleW + 14, centerY(FONT_CJK, 16, headerCy), theme::TEXT_FAINT, "暂无新消息");
  }

  int cardY = 178;
  if (count == 0) {
    c.roundRectBorder(LX, cardY, LW, 256, 24, 1, theme::LINE, theme::SURFACE);
    drawIcon(c, ICON_CHAT, LX + LW / 2, cardY + 72, theme::TEXT_FAINT);
    c.textEllipsis(FONT_CJK, 20, LX + 20, cardY + 118, LW - 40, theme::TEXT_DIM,
                   "QQ / 微信消息会出现在这里", 1);
    c.textEllipsis(FONT_CJK, 16, LX + 20, cardY + 154, LW - 40, theme::TEXT_FAINT,
                   "电脑端开启通知权限即可同步", 1);
    c.textEllipsis(FONT_CJK, 16, LX + 20, cardY + 188, LW - 40, theme::TEXT_FAINT,
                   "按 Y 清除此页消息", 1);
  } else {
    const int cardH = 174, cardGap = 186;
    int shown = std::min(3, count);
    for (int i = 0; i < shown; ++i) {
      const Notify& n = st.notifies[size_t(i)];
      int cy = cardY + i * cardGap;
      bool newest = (i == 0);
      bool flash = newest && now < flashUntil;
      Color border = newest ? (flash ? theme::ACCENT : withAlpha(theme::ACCENT, 100)) : theme::LINE;
      Color bg = newest ? theme::SURFACE2 : theme::SURFACE;
      c.roundRectBorder(LX, cy, LW, cardH, 24, 1, border, bg);
      if (newest && flash) c.glow(LX + LW - 30, cy + 20, 120, theme::ACCENT, 26);

      // app avatar (QQ / WeChat badge) — badge glyph and app name share its vertical center
      const int icx = LX + 40, icy = cy + 42, ir = 18;
      Color ac = notifyAppColor(n.app);
      c.circle(icx, icy, ir, ac);
      Color badgeInk = rgb(0xFFFFFF);
      if (n.app == "qq") {
        int qw = c.textWidth(FONT_LATIN, 22, "Q");
        c.text(FONT_LATIN, 22, icx - qw / 2, centerY(FONT_LATIN, 22, icy), badgeInk, "Q");
      } else if (n.app == "wechat") {
        int ww = c.textWidth(FONT_CJK, 17, "微");
        c.text(FONT_CJK, 17, icx - ww / 2, centerY(FONT_CJK, 17, icy), badgeInk, "微");
      } else {
        c.circle(icx, icy, 5, theme::TEXT);
      }
      c.text(FONT_CJK, 20, LX + 68, centerY(FONT_CJK, 20, icy), theme::TEXT, notifyAppName(n.app));
      std::string ago = timeAgo(n.ts, epochNow);
      int aw = c.textWidth(FONT_CJK, 15, ago);
      c.text(FONT_CJK, 15, LX + LW - 20 - aw, centerY(FONT_CJK, 15, icy), theme::TEXT_FAINT, ago);

      c.textEllipsis(FONT_CJK, 27, LX + 22, cy + 76, LW - 44, theme::TEXT, n.title);
      if (!n.body.empty())
        c.paragraph(FONT_CJK, 20, LX + 22, cy + 114, LW - 44, 28, theme::TEXT_DIM, n.body, 2);
    }
    // bottom hint
    std::string hint = "Y 清除消息";
    int hw = c.textWidth(FONT_CJK, 16, hint);
    c.text(FONT_CJK, 16, LX + LW - hw, 736, theme::TEXT_FAINT, hint);
  }
}

void App::drawOverview(Canvas& c, const State& st, double epochNow) {
  const int top = BY + 104;
  const int cw = 302, ch = 300;
  const int xs[3] = {40, 361, 682};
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
    // trim common prefixes for the small subtitle
    const std::string pre = "NVIDIA GeForce ";
    if (sub.rfind(pre, 0) == 0) sub = sub.substr(pre.size());
    drawGaugeCard(c, xs[2], top, cw, ch, ICON_GPU, "GPU", sub, theme::OK,
                  st.has_gpu_pct, st.gpu_pct, chip, chipOk, rows);
  }

  // row 2: network + system
  const int ry = BY + 425, rh = 224;
  // Network card
  {
    int x = 40, w = 462;
    c.roundRectBorder(x, ry, w, rh, 26, 1, theme::LINE, theme::SURFACE);
    drawCardHeader(c, x, ry, w, ICON_NET, "网络", "实时流量", theme::BLUE, "60 秒", true);
    int lx = x + 24;
    c.circle(lx + 4, ry + 94, 4, theme::BLUE);
    c.text(FONT_CJK, 15, lx + 16, ry + 83, theme::TEXT_FAINT, "下载");
    c.text(FONT_LATIN, 30, lx, ry + 105, theme::TEXT, st.has_net ? fmtSpeed(st.net_down) : "--");

    int ux = x + 236;
    c.circle(ux + 4, ry + 94, 4, theme::WARN);
    c.text(FONT_CJK, 15, ux + 16, ry + 83, theme::TEXT_FAINT, "上传");
    c.text(FONT_LATIN, 30, ux, ry + 105, theme::TEXT, st.has_net ? fmtSpeed(st.net_up) : "--");

    // sparkline baseline
    c.line(float(lx), float(ry + 204), float(x + w - 24), float(ry + 204), 1.0f, withAlpha(theme::LINE, 160));
    drawSpark(c, lx, ry + 158, w - 48, 44, downHist, theme::BLUE);
    drawSpark(c, lx, ry + 158, w - 48, 44, upHist, theme::WARN);
  }
  // System card
  {
    int x = 522, w = 462;
    c.roundRectBorder(x, ry, w, rh, 26, 1, theme::LINE, theme::SURFACE);
    std::string chip = "QQ " + std::to_string(st.unread_qq) + " · 微信 " + std::to_string(st.unread_wechat);
    drawCardHeader(c, x, ry, w, ICON_SYS, "系统", "电脑环境", theme::ACCENT, chip, true);
    auto row = [&](int idx, const std::string& label, const std::string& value, bool ellipsis) {
      int yy = ry + 82 + idx * 34;
      c.text(FONT_CJK, 14, x + 24, yy + 4, theme::TEXT_FAINT, label);
      if (ellipsis)
        c.textEllipsis(FONT_CJK, 18, x + 116, yy, w - 116 - 22, theme::TEXT, value);
      else
        c.text(FONT_CJK, 18, x + 116, yy, theme::TEXT, value);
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
    float r = 34.0f + phase * 78.0f;
    int alpha = int((1.0f - phase) * 110.0f);
    c.ring(cx, cy, r, 2, withAlpha(accent, alpha));
  }
  c.circle(float(cx), float(cy), 40.0f, theme::SURFACE2);
  drawIcon(c, ICON_MONITOR, cx, cy, accent);
}

void App::drawFooter(Canvas& c, const State& st) {
  (void)st;
  int y = BY + 676;
  const char* tabs[2] = {"概览", "连接"};
  for (int i = 0; i < 2; ++i) {
    int x = 40 + i * 100;
    bool active = page == i;
    c.roundRect(x, y, 92, 42, 21, active ? theme::ACCENT_SOFT : theme::SURFACE);
    c.textEllipsis(FONT_CJK, 17, x, y + 9, 92, active ? theme::ACCENT : theme::TEXT_DIM, tabs[i], 1);
  }
  // theme pill (tap or SELECT to cycle pink -> blue -> black)
  int tx = 246, tw = 144;
  c.roundRect(tx, y, tw, 42, 21, theme::SURFACE);
  c.circle(float(tx + 22), float(y + 21), 6.0f, theme::ACCENT);
  std::string themeLbl = std::string("主题 · ") + theme::currentLabel();
  c.textEllipsis(FONT_CJK, 16, tx + 36, y + 10, tw - 48, theme::TEXT_DIM, themeLbl, 0);
  c.textEllipsis(FONT_CJK, 15, 40, y + 11, 944, theme::TEXT_FAINT,
                 "A 切页 · Y 清消息 · X 重搜 · SELECT 主题 · START 退出", 2);
}

void App::drawConnection(Canvas& c, const State& st, double now, double epochNow) {
  (void)epochNow;
  if (!st.connected) {
    int x = 40, y = BY + 104, w = 944, h = 472;
    c.roundRectBorder(x, y, w, h, 28, 1, theme::LINE, theme::SURFACE);
    drawRadar(c, x + 170, y + 206, now, st.denied ? theme::ERR : theme::ACCENT);

    int tx = x + 340;
    c.text(FONT_CJK, 36, tx, y + 62, theme::TEXT, st.denied ? "需要配对码" : "正在寻找电脑…");
    std::string sub = st.denied
                          ? "电脑端设置了配对码。请在掌机 /data/BananaDeck/token.txt 写入配对码后重启应用。"
                          : "请确认电脑端 BananaDeck 正在运行，并且掌机与电脑连接在同一个 Wi-Fi。";
    c.paragraph(FONT_CJK, 18, tx, y + 122, w - 380, 28, theme::TEXT_DIM, sub, 2);

    // discovered list or hint
    int dy = y + 190;
    if (!st.beacons.empty()) {
      int shown = std::min(2, int(st.beacons.size()));
      for (int i = 0; i < shown; ++i) {
        const Beacon& b = st.beacons[size_t(i)];
        c.roundRect(tx, dy + i * 54, w - 400, 44, 14, theme::SURFACE2);
        c.circle(tx + 20, dy + i * 54 + 22, 4, theme::WARN);
        c.text(FONT_LATIN, 19, tx + 36, dy + i * 54 + 11, theme::TEXT, b.name);
        std::string addr = b.ip + ":" + std::to_string(b.port);
        int aw = c.textWidth(FONT_LATIN, 16, addr);
        c.text(FONT_LATIN, 16, tx + (w - 400) - 16 - aw, dy + i * 54 + 13, theme::TEXT_FAINT, addr);
      }
    } else {
      c.roundRect(tx, dy, w - 400, 44, 14, theme::SURFACE2);
      c.circle(tx + 20, dy + 22, 4, withAlpha(theme::TEXT_FAINT, 130));
      c.text(FONT_CJK, 16, tx + 36, dy + 11, theme::TEXT_DIM, "尚未发现电脑，正在广播搜索…");
    }

    // steps
    const char* steps[3] = {
        "电脑上解压并双击 BananaDeck-PC.bat",
        "首次运行请允许通知访问与专用网络（QQ / 微信）",
        "保持电脑端运行，掌机会自动连接",
    };
    int sy = y + 314;
    for (int i = 0; i < 3; ++i) {
      c.circle(tx + 12, sy + i * 42 + 12, 11, theme::SURFACE2);
      c.textEllipsis(FONT_LATIN, 15, tx + 5, sy + i * 42 + 4, 22, theme::ACCENT,
                     std::to_string(i + 1), 1);
      c.textEllipsis(FONT_CJK, 17, tx + 34, sy + i * 42 + 2, w - 390, theme::TEXT_DIM, steps[i], 0);
    }
    return;
  }

  // connected info card
  int x = 40, y = BY + 104, w = 944, h = 236;
  c.roundRectBorder(x, y, w, h, 28, 1, theme::LINE, theme::SURFACE);
  c.roundRect(x + 44, y + 48, 100, 100, 26, theme::ACCENT_SOFT);
  drawIcon(c, ICON_MONITOR, x + 94, y + 98, theme::ACCENT);
  c.textEllipsis(FONT_LATIN, 34, x + 176, y + 42, w - 220, theme::TEXT,
                 st.pc_name.empty() ? "PC" : st.pc_name, 1);
  {
    int pw = c.textWidth(FONT_CJK, 15, "已连接") + 40;
    c.roundRect(x + 176, y + 98, pw, 32, 16, withAlpha(theme::OK, 40));
    c.circle(x + 192, y + 114, 4, theme::OK);
    c.text(FONT_CJK, 15, x + 204, y + 105, theme::OK, "已连接");
  }
  std::string addr = st.pc_ip + " : " + std::to_string(st.pc_port);
  c.text(FONT_LATIN, 20, x + 176 + 90, y + 104, theme::TEXT_DIM, addr);
  std::string meta = "协议 v1 · 每秒刷新 · 自动发现";
  c.text(FONT_CJK, 15, x + 176, y + 150, theme::TEXT_FAINT, meta);
  // right meta block
  c.textEllipsis(FONT_CJK, 15, x + 176, y + 180, w - 230, theme::TEXT_FAINT,
                 "电脑端 " + (st.pc_ver.empty() ? std::string("BananaDeck PC") : ("BananaDeck PC " + st.pc_ver)) +
                     "  ·  修改设置后重启电脑端即可生效",
                 1);

  // feature cards
  int fy = BY + 362, fh = 226;
  struct Feat { int icon; const char* title; const char* desc; Color accent; };
  Feat feats[3] = {
      {ICON_WIFI, "自动发现", "同一 Wi-Fi 下通过 UDP 47820 广播发现，无需手动填写 IP。", theme::BLUE},
      {ICON_CHAT, "消息镜像", "Windows 通知中心的 QQ / 微信消息实时同步到上屏。", theme::ACCENT},
      {ICON_SHIELD, "本地直连", "局域网 TCP 47821，点对点传输，数据不经过外网。", theme::OK},
  };
  int fw = 302;
  for (int i = 0; i < 3; ++i) {
    int fx = 40 + i * 321;
    c.roundRectBorder(fx, fy, fw, fh, 26, 1, theme::LINE, theme::SURFACE);
    c.roundRect(fx + 22, fy + 22, 42, 42, 13, withAlpha(feats[i].accent, 36));
    drawIcon(c, feats[i].icon, fx + 43, fy + 43, feats[i].accent);
    c.text(FONT_CJK, 22, fx + 22, fy + 82, theme::TEXT, feats[i].title);
    c.paragraph(FONT_CJK, 16, fx + 22, fy + 122, fw - 44, 25, theme::TEXT_DIM, feats[i].desc, 3);
  }
}

void App::drawBottom(Canvas& c, const State& st, double now, double epochNow) {
  // header
  if (page == 0) {
    c.text(FONT_CJK, 30, 40, BY + 26, theme::TEXT, "电脑状态");
    int tw = c.textWidth(FONT_CJK, 30, "电脑状态");
    std::string host = st.connected ? (st.pc_name.empty() ? (st.sys_host.empty() ? "PC" : st.sys_host) : st.pc_name) : "未连接";
    int hw = c.textWidth(FONT_LATIN, 17, host) + 42;
    int hx = 40 + tw + 18;
    c.roundRect(hx, BY + 30, hw, 32, 16, theme::SURFACE2);
    c.circle(hx + 15, BY + 46, 4, st.connected ? theme::OK : theme::TEXT_FAINT);
    c.text(FONT_LATIN, 17, hx + 26, BY + 37, st.connected ? theme::TEXT_DIM : theme::TEXT_FAINT, host);

    std::string right = st.connected ? "实时同步中 · 1 秒" : "等待连接";
    int rw = c.textWidth(FONT_CJK, 16, right);
    Color rd = st.connected ? theme::OK : theme::WARN;
    c.circle(float(984 - rw - 14), float(BY + 47), 4, rd);
    c.text(FONT_CJK, 16, 984 - rw, BY + 37, theme::TEXT_DIM, right);
  } else {
    c.text(FONT_CJK, 30, 40, BY + 26, theme::TEXT, "连接与设置");
    std::string right = st.connected ? "已连接" : "未连接";
    int rw = c.textWidth(FONT_CJK, 16, right);
    Color rd = st.connected ? theme::OK : theme::WARN;
    c.circle(float(984 - rw - 14), float(BY + 47), 4, rd);
    c.text(FONT_CJK, 16, 984 - rw, BY + 37, theme::TEXT_DIM, right);
  }

  if (page == 0)
    drawOverview(c, st, epochNow);
  else
    drawConnection(c, st, now, epochNow);

  drawFooter(c, st);
}

void App::paintBackground(Canvas& c) {
  c.clear(theme::BG);
  c.gradientV(0, 0, 1024, TOP_H, theme::BG_TOP, theme::BG);
  c.glow(900, 80, 460, theme::ACCENT, 30);
  c.glow(60, 740, 420, theme::BLUE, 18);
  c.gradientV(0, BY, 1024, 768, theme::BG_BOT, theme::BG);
  c.glow(930, BY + 20, 380, theme::ACCENT, 12);
  c.glow(90, BY + 750, 340, theme::BLUE, 10);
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
