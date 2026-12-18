// BananaDeck — shared UI kit: spacing, surfaces and reusable controls.
//
// The values here are the single source of truth for both panels. Page code
// composes these primitives; it should not invent borders, shadow offsets,
// paddings or control heights of its own.
#pragma once

#include <string>

#include "canvas.h"

namespace bd {
namespace ui {

// 1024×768 logical pixels per panel. The right page is the only touch
// surface, so page layout uses these coordinates and lets the presenter map
// the physical rotation.
constexpr int PanelW = 1024;
constexpr int PanelH = 768;
constexpr int Margin = 40;
constexpr int Right = 984;
constexpr int ContentW = 944;

constexpr int HeaderY = 24;
constexpr int HeaderH = 60;
constexpr int RuleY = 96;
constexpr int MainY = 114;
constexpr int MainH = 558;
constexpr int FooterY = 684;
constexpr int FooterH = 60;

// The four-pixel spacing ladder. Every gap/padding below is one of these;
// micro controls (icon tiles, chips, key caps) use their own fixed inset.
constexpr int Space4 = 4;
constexpr int Space8 = 8;
constexpr int Space12 = 12;
constexpr int Space16 = 16;
constexpr int Space20 = 20;
constexpr int Space24 = 24;
constexpr int Space32 = 32;
constexpr int Space40 = 40;

constexpr int Border = 2;
constexpr int Shadow = 2;  // only two elevations: 0 (flat) or 2
constexpr int Inset = Border + Space16;  // 18: border + 16px card padding

// Shared column grid: 944 content width, 16 gutter.
constexpr int Gutter = Space16;
constexpr int HalfW = (ContentW - Gutter) / 2;      // 464: two-column row
constexpr int ThirdW = (ContentW - 2 * Gutter) / 3; // 304: three-column row
constexpr int ContentBottom = FooterY - Space12;    // 672: bottom edge of page content

constexpr int ButtonW = 120;
constexpr int ButtonH = 60;
constexpr int ButtonGap = Space8;

enum class Icon {
  Chip,
  Memory,
  Gpu,
  Network,
  System,
  Chat,
  Monitor,
  Wifi,
  Clock,
  Shield,
};

// Surfaces: hard 2px border, optional 2px offset shadow, square corners.
void surface(Canvas& c, int x, int y, int w, int h,
             Color fill = theme::SURFACE, Color border = theme::BORDER,
             bool shadow = true);
void topAccent(Canvas& c, int x, int y, int w, Color color);
void divider(Canvas& c, int y);

// Square icon tile: glyph + 2px border + 8px inner inset on every side.
void icon(Canvas& c, Icon kind, int cx, int cy, int glyph, Color color,
          Color cutout = theme::SURFACE2);
void iconTile(Canvas& c, int x, int y, int glyph, Icon kind, Color color);

// Chip: 36 high, 4px internal inset, 20/24 label. A status dot adds 10+8.
int chipWidth(Canvas& c, const std::string& text, bool dot = false);
int chip(Canvas& c, int x, int y, const std::string& text,
         Color border = theme::BORDER, Color textColor = theme::TEXT,
         bool dot = false, Color dotColor = theme::OK);

// Top-bar chip: 60 high, 16px inset, 2px shadow.
int headerChipWidth(Canvas& c, const std::string& text, bool dot = true);
int headerChip(Canvas& c, int x, int y, const std::string& text,
               Color dotColor, Color textColor = theme::TEXT,
               float dotAlpha = 1.0f);

// Button: 60 high, 16px horizontal inset. Selected uses accent border,
// surface2 fill, accent label and a bottom inset bar.
void button(Canvas& c, int x, int y, const std::string& label, bool selected);
// The theme button grows with the active theme label (CJK names need more width).
int themeButtonWidth(Canvas& c, const std::string& label);
void themeButton(Canvas& c, int x, int y, const std::string& label);

// Key hint: 32-high keycap (min width 36) + 8 gap + 20/24 action label.
int keyHintWidth(Canvas& c, const std::string& key, const std::string& desc);
int keyHint(Canvas& c, int x, int cy, const std::string& key,
            const std::string& desc, Color keyColor = theme::TEXT,
            Color descColor = theme::TEXT_DIM);

// B07: 4×32 accent rail + 12 gap + 32/32 title (+ optional 20/24 meta).
void sectionHeading(Canvas& c, int x, int y, int w, const std::string& title,
                    const std::string& meta = std::string(),
                    Color metaColor = theme::ACCENT);

// H01: 944×60 page header with rail/title, optional host chip and status.
void pageHeader(Canvas& c, int y, const std::string& title,
                const std::string& hostChip, Color hostDot,
                const std::string& status, Color statusDot);

int textCenter(Canvas& c, int size, int x, int y, int w, int h, Color color,
               const std::string& text);

}  // namespace ui
}  // namespace bd
