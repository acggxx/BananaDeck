#!/usr/bin/env python3
"""Convert reviewer BMPs, check the full gallery, and build presentation sheets.

Run with a Python that has Pillow. On macOS + this repo's DSH runtime that is:
  /Users/majirefy/.dsh/dsh-runtimes/dsh-primary-runtime/dependencies/python/bin/python3
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
UI = ROOT / "ui-review"
SCREENS = UI / "screens"
SHEETS = UI / "sheets"

LANG = ("zh", "en")
THEME = ("pink", "blue", "black")

STATE_SHOTS = (
    "top_connected_notifications",
    "top_new_notification",
    "top_connected_empty",
    "top_searching",
    "top_pairing_required",
    "bottom_overview_connected",
    "bottom_overview_offline",
    "bottom_overview_offline_retained",
    "bottom_connect_connected",
    "bottom_connect_searching_beacon",
    "bottom_connect_two_beacons",
    "bottom_connect_searching_empty",
    "bottom_connect_pairing_required",
    "bottom_brightness_osd",
)
PREVIEW_SHOTS = (
    "preview_connected",
    "preview_connect_connected",
    "preview_connect_searching",
)
ALL_SHOTS = STATE_SHOTS + PREVIEW_SHOTS

BG = "#F4F0E9"
INK = "#241C18"
DIM = "#6D5E54"
ACCENT = "#A5413D"
LINE = "#D6CABB"

# Used only for the little palette swatches on the theme board.
THEME_SWATCHES = {
    "pink": ("粉色 · Pink", "#F3CEC9", "#A5413D", "#3A2223"),
    "blue": ("蓝色 · Blue", "#080B1A", "#6E86FF", "#F4F6FF"),
    "black": ("黑色 · EVA", "#07050D", "#B6FF3A", "#F4A81B"),
}


def font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    candidates = (
        ("/System/Library/Fonts/Hiragino Sans GB.ttc", 2 if bold else 0),
        ("/System/Library/Fonts/STHeiti Medium.ttc", 0),
        ("/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc" if bold else
         "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", 0),
        ("C:/Windows/Fonts/msyhbd.ttc" if bold else "C:/Windows/Fonts/msyh.ttc", 0),
    )
    for path, index in candidates:
        try:
            return ImageFont.truetype(path, size, index=index)
        except OSError:
            continue
    return ImageFont.load_default(size)


def convert_bmps() -> None:
    for bmp in sorted(SCREENS.rglob("*.bmp")):
        png = bmp.with_suffix(".png")
        with Image.open(bmp) as im:
            im.convert("RGB").save(png, "PNG", optimize=True)
        bmp.unlink()
        print("converted", bmp.relative_to(ROOT), "->", png.relative_to(ROOT))


def check_assets() -> None:
    missing: list[Path] = []
    wrong_size: list[str] = []
    for lang in LANG:
        for theme in THEME:
            for shot in ALL_SHOTS:
                path = SCREENS / lang / theme / f"{shot}.png"
                if not path.exists():
                    missing.append(path)
                    continue
                with Image.open(path) as im:
                    want = (1024, 1536) if shot.startswith("preview_") else (1024, 768)
                    if im.size != want:
                        wrong_size.append(f"{path.relative_to(ROOT)} {im.size} != {want}")
    if missing:
        raise SystemExit("missing screenshots:\n" + "\n".join(map(str, missing)))
    if wrong_size:
        raise SystemExit("wrong screenshot dimensions:\n" + "\n".join(wrong_size))

    html = (UI / "index.html").read_text(encoding="utf-8")
    wanted = re.findall(r'<img [^>]*data-shot="([^"]+)"', html)
    if len(wanted) != len(ALL_SHOTS) or set(wanted) != set(ALL_SHOTS):
        raise SystemExit(f"index.html data-shot list mismatch: {wanted}")
    for lang in LANG:
        for theme in THEME:
            for shot in ALL_SHOTS:
                if f"../screens/{lang}/{theme}/{shot}.png" in html:
                    raise SystemExit("index.html has a non-gallery page-relative screen path")
    print(
        f"checked {len(ALL_SHOTS)} shots x {len(LANG)} languages x {len(THEME)} themes "
        f"= {len(ALL_SHOTS) * len(LANG) * len(THEME)} PNGs; "
        f"index.html references {len(wanted)} unique shots"
    )


def save(im: Image.Image, name: str) -> None:
    SHEETS.mkdir(parents=True, exist_ok=True)
    out = SHEETS / name
    im.save(out, "PNG", optimize=True)
    print("wrote", out.relative_to(ROOT), im.size)


def make_overview() -> None:
    """2 x 2 board of the main surfaces, Chinese / pink."""
    w = 1400
    m, gap = 48, 24
    tile_w, tile_h = 640, 480
    label_h = 46
    tiles = [
        ("top_connected_notifications", "上屏 · 时钟与消息", "已连接 / 3 条通知"),
        ("bottom_overview_connected", "下屏 p0 · 电脑状态", "已连接 / 完整数据"),
        ("bottom_connect_connected", "下屏 p1 · 连接与设置", "已连接"),
        ("bottom_connect_searching_beacon", "下屏 p1 · 寻找电脑", "搜索中 / 发现 1 台"),
    ]
    top = 176
    rows = 2
    footer_h = 62
    h = top + rows * (label_h + tile_h) + gap + footer_h
    im = Image.new("RGB", (w, h), BG)
    d = ImageDraw.Draw(im)

    d.rectangle([m, 44, m + 5, 134], fill=ACCENT)
    d.text((m + 20, 42), "BANANADECK / UI REVIEW 02 · 已实现", font=font(14, True), fill=ACCENT)
    d.text((m + 20, 66), "主界面 · 粉色 / 中文", font=font(46, True), fill=INK)
    d.text(
        (m + 20, 132),
        "由实现后的 App::draw 真实渲染   ·   v0.3 规范 + v0.4 微调   ·   每块 1024 × 768",
        font=font(15), fill=DIM,
    )

    for i, (shot, label, meta) in enumerate(tiles):
        col, row = i % 2, i // 2
        x = m + col * (tile_w + gap)
        y = top + row * (label_h + tile_h + gap)
        d.text((x, y + 10), f"0{i + 1}", font=font(13, True), fill=ACCENT)
        d.text((x + 28, y), label, font=font(21, True), fill=INK)
        d.text((x + tile_w, y + 6), meta, font=font(13), fill=DIM, anchor="ra")
        with Image.open(SCREENS / "zh" / "pink" / f"{shot}.png") as src:
            shot_im = src.convert("RGB").resize((tile_w, tile_h), Image.LANCZOS)
        im.paste(shot_im, (x, y + label_h))
        d.rectangle(
            [x - 1, y + label_h - 1, x + tile_w, y + label_h + tile_h],
            outline=LINE, width=1,
        )

    fy = h - footer_h + 4
    d.line([m, fy, w - m, fy], fill=LINE, width=1)
    d.text(
        (m, fy + 16),
        "完整 102 张 · 3 配色 × 2 语言 × 17 张画面   →   ui-review/index.html",
        font=font(14), fill=DIM,
    )
    save(im, "overview-zh-pink.png")


def make_themes() -> None:
    """The same paired-screen view in all three existing palettes."""
    w = 1288
    m, gap = 48, 20
    col_w, col_h = 384, 576
    label_h = 52
    top = 176
    footer_h = 64
    h = top + label_h + col_h + footer_h
    im = Image.new("RGB", (w, h), BG)
    d = ImageDraw.Draw(im)

    d.text((m, 42), "SAME SCREEN / THREE PALETTES", font=font(14, True), fill=ACCENT)
    d.text((m, 68), "同一界面，三套现有配色", font=font(44, True), fill=INK)
    d.text(
        (m, 128),
        "上 / 下屏同时换色   ·   取“已连接”默认画面   ·   字体、栅格、状态不变",
        font=font(15), fill=DIM,
    )

    for i, theme in enumerate(THEME):
        x = m + i * (col_w + gap)
        label, bg, accent, text = THEME_SWATCHES[theme]
        d.text((x, top + 16), label, font=font(22, True), fill=INK)
        # Three semantic swatches, right-aligned in the label row.
        for j, colour in enumerate((bg, accent, text)):
            sx = x + col_w - 18 * 3 - 4 * 2 + j * 22
            d.rounded_rectangle([sx, top + 20, sx + 18, top + 38], radius=4,
                                fill=colour, outline=LINE, width=1)
        with Image.open(SCREENS / "zh" / theme / "preview_connected.png") as src:
            shot_im = src.convert("RGB").resize((col_w, col_h), Image.LANCZOS)
        im.paste(shot_im, (x, top + label_h))
        d.rectangle([x - 1, top + label_h - 1, x + col_w, top + label_h + col_h],
                    outline=LINE, width=1)

    fy = top + label_h + col_h + 18
    d.line([m, fy, w - m, fy], fill=LINE, width=1)
    d.text(
        (m, fy + 18),
        "粉色 Pink   /   蓝色 Blue   /   黑色 EVA   ·   色值定义见 device/src/util.h",
        font=font(14), fill=DIM,
    )
    save(im, "themes-zh.png")


def main() -> None:
    convert_bmps()
    check_assets()
    make_overview()
    make_themes()


if __name__ == "__main__":
    sys.exit(main())
