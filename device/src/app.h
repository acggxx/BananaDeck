// BananaDeck — dual-screen UI (top: clock + messages, bottom: PC dashboard).
#pragma once

#include <deque>
#include <string>
#include <vector>

#include "canvas.h"
#include "model.h"
#include "theme.h"
#include "ui_kit.h"

namespace bd {

class App {
 public:
  App();

  // Called once per received state; feeds sparklines and detects new messages.
  void ingest(const State& st, double now);
  void addHistory(double down, double up, double cpu, double mem, double gpu);

  // Draw the whole 1024x1536 canvas.
  void draw(Canvas& c, const State& st, const DateTime& dt, double now, double epochNow);

  void invalidateBackground() { bgCache_.clear(); }

  // Brief on-screen brightness indicator (shown while adjusting with the
  // volume keys; level is 0..1000).
  void showBrightness(int level, double now);

  // Theme picker (secondary menu opened by SELECT / the footer theme button).
  void openThemePicker();
  void closeThemePicker() { themePickerOpen = false; }
  void moveThemePicker(int delta);
  // Grid navigation: dcol = -1/+1 moves within a row, drow = -1/+1 moves a row
  // up/down (wrapping pages). Used by the directional pad.
  void moveThemePickerGrid(int dcol, int drow);
  int themePickerSelection() const { return themePickerSel; }
  // Bottom-panel coordinates; returns the tapped theme index, or -1 to cancel.
  int themePickerTap(int x, int y);

  bool themePickerOpen = false;
  int themePickerSel = 0;

  int page = 0;  // 0 = overview, 1 = connection / settings
  double flashUntil = 0.0;
  int lastSeenNotify = -1;
  std::string lastNotifyApp, lastNotifyTitle;
  std::deque<double> downHist, upHist, cpuHist, memHist, gpuHist;

 private:
  void drawTop(Canvas& c, const State& st, const DateTime& dt, double now, double epochNow);
  void drawTopClockCenter(Canvas& c, const State& st, const DateTime& dt, double now,
                          double epochNow);
  void drawBottom(Canvas& c, const State& st, double now, double epochNow);
  void drawOverview(Canvas& c, const State& st, double epochNow);
  void drawConnection(Canvas& c, const State& st, double now, double epochNow);
  void drawCardHeader(Canvas& c, int x, int y, int w, ui::Icon kind, const std::string& title,
                      const std::string& sub, Color accent, const std::string& chip, bool chipOk);
  void drawGaugeCard(Canvas& c, int x, int y, int w, int h, ui::Icon kind, const std::string& title,
                     const std::string& sub, Color accent, bool hasPct, double pct,
                     const std::string& chip, bool chipValid,
                     const std::vector<std::pair<std::string, std::string>>& rows);
  void drawBarCard(Canvas& c, int x, int y, int w, int h, ui::Icon kind, const std::string& title,
                   const std::string& sub, Color accent, bool hasPct, double pct,
                   const std::string& chip, bool chipValid,
                   const std::vector<std::pair<std::string, std::string>>& rows);
  void drawCpuWidget(Canvas& c, const State& st, int x, int y, int w, int h,
                     const std::string& style);
  void drawMemWidget(Canvas& c, const State& st, int x, int y, int w, int h,
                     const std::string& style);
  void drawGpuWidget(Canvas& c, const State& st, int x, int y, int w, int h,
                     const std::string& style);
  void drawNetWidget(Canvas& c, const State& st, int x, int y, int w, int h);
  void drawSysWidget(Canvas& c, const State& st, int x, int y, int w, int h);
  void drawSpark(Canvas& c, int x, int y, int w, int h, const std::deque<double>& hist,
                 Color color, double scaleMax);
  void drawRadar(Canvas& c, int cx, int cy, int maxR, double now, Color accent);
  void drawFooter(Canvas& c, const State& st);
  void paintBackground(Canvas& c);
  void drawBrightnessOsd(Canvas& c, double now);
  void drawThemePicker(Canvas& c);
  double now_;
  double brightUntil_ = 0.0;
  int brightLevel_ = 0;
  std::vector<uint32_t> bgCache_;
};

}  // namespace bd
