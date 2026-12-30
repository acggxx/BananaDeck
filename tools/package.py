#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Package BananaDeck release zips.

Outputs:
  dist/BananaDeck-<version>-aarch64.zip          handheld installer (install.sh)
  dist/BananaDeck-<version>-直接放根目录.zip      handheld, unzip straight onto /data
  dist/BananaDeck-PC-<version>.zip               Windows PC agent

Usage:  python tools/package.py [--skip-pc]
"""
from __future__ import annotations

import os
import sys
import time
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIST = os.path.join(ROOT, "dist")
VERSION = open(os.path.join(ROOT, "VERSION"), encoding="utf-8").read().strip()
ARM_BIN = os.path.join(ROOT, "build", "bananadeck-arm")

README_FIRST = """BananaDeck {ver} —— BananaOS 双屏电脑副驾（aarch64 / RG DS Plus / RG DS）
=====================================================================

包内容
  BananaDeck.sh         Ports 入口（install.sh 会复制到 /data/roms/ports/）
  install.sh            一键安装脚本
  BananaDeck/           应用目录（可执行文件、字体、图片、电脑端独立程序、截图、README.md）

安装（二选一）
  A. 推荐：把整个压缩包解压到任意目录，SSH 或终端里执行：
         sh install.sh
     或者解压后直接运行： sh BananaDeck/install.sh  （等价，需在本目录内运行）
  B. 懒人版：下载 BananaDeck-{ver}-直接放根目录.zip，把解压出的内容
     （BananaDeck/、roms/）原样放进掌机数据分区根目录 /data（能看到 roms/ 的那层）即可，
     不用执行 install.sh。
  C. 手动：把 BananaDeck/ 拷到 /data/BananaDeck/，
           把 BananaDeck.sh 拷到 /data/roms/ports/BananaDeck.sh，
           把 BananaDeck/assets/icon.png 拷到 /data/roms/ports/images/BananaDeck.png

启动
  掌机桌面 -> Ports 栏 -> BananaDeck（看不到就先退出 Ports 再进一次）
  {ver} 三方兼容（电脑 exe > CFM > BFM）：电脑 exe 优先；未开 exe 时自动连本机 CFM(8081)/BFM(8080)
  内嵌服务，可在 CFM 或 BFM 网页顶栏「🖥 BananaDeck」面板里给掌机上屏发消息、切主题；
  电脑 exe 上线后约 2 秒自动热切回电脑数据。网页转发通知需新版 PC exe（包内已附带）。
  电脑端：解压 BananaDeck-PC-{ver}.zip，双击 BananaDeck-PC.bat
          （内置独立程序 BananaDeck-PC.exe，无需安装 Python / pip / 任何运行库；
           没开电脑端时可用 BananaDeck-PC-demo.bat 看演示）

按键
  A / L1 / R1  切换下屏页面（概览 <-> 连接）
  B            连接页返回概览；概览页退出
  Y            清空上屏消息（同时通知电脑端）
  X            重新搜索电脑
  START / MODE 退出
  SELECT       打开主题选择菜单（主题名 + 预览图，方向键预览，A 确认 / B 取消）
  音量键 +/-   运行期间调节双屏亮度（步进 5%，按住连调，自动保存到 /data/banana/backlight）
  触摸下屏底部“概览 / 连接”页签切页，“主题”按钮切换主题

电脑端（Windows）
  解压 BananaDeck-PC-{ver}.zip，双击 BananaDeck-PC.bat（独立 exe，无需 Python / pip / 额外依赖）
  没开电脑端时可用 BananaDeck-PC-demo.bat 看演示
  QQ / Discord 走 Windows 通知镜像（需允许通知访问，Discord 需在客户端开启桌面通知）。
  CPU 温度由内置 LibreHardwareMonitorLib 读取，需要系统装有 PawnIO 驱动
  （管理员终端 winget install namazso.PawnIO，装完重开电脑端）；没有驱动时仅 CPU 温度显示 --°C。

更多说明见包内 BananaDeck/README.md。
"""

README_ROOT = """BananaDeck {ver} —— 直接放根目录版
==================================

适用：BananaOS 的 RG DS Plus（1024x768 双屏）与 RG DS（640x480 双屏，自动缩放）。

这个压缩包解压后原样放进掌机存储卡的数据分区根目录（就是能看到 roms/ 目录的那一层，
一般是 /data；用读卡器、SMB 或 scp 直接把内容解压/复制到 /data 即可）：

    BananaDeck/                        <- 程序本体（静态二进制、字体、电脑端脚本/独立 exe、截图）
    roms/ports/BananaDeck.sh           <- Ports 菜单入口
    roms/ports/images/BananaDeck.png   <- 菜单图标
    README-FIRST-直接放根目录.txt      <- 就是本文件，看完可以删

放好以后目录应该是：

    /data/BananaDeck/bin/bananadeck
    /data/BananaDeck/assets/fonts/...
    /data/roms/ports/BananaDeck.sh
    /data/roms/ports/images/BananaDeck.png

然后在掌机菜单进 Ports -> BananaDeck 就能打开（列表里看不到就先退出 Ports 再进一次）。
不用执行 install.sh，也不用装 Python / SDL / PortMaster。
不想走 Ports 也行：SSH 里执行 sh /data/BananaDeck/launch.sh 直接启动。

首次使用要点
------------
1. 掌机端零依赖：单个静态 aarch64 二进制 + 包内字体，解压即用，不装任何东西。
   没开电脑时也能当时钟 + 掌机电量页用。
   同一份二进制同时支持 RG DS Plus（1024x768 双屏）与 RG DS（640x480 双屏，
   自动缩放，无需另装版本）。
2. 电脑端：解压 BananaDeck-PC-{ver}.zip（本包 BananaDeck/pc/ 里也带一份），
   双击 BananaDeck-PC.bat —— 独立 exe，不用装 Python。
   CPU 温度由内置 LibreHardwareMonitorLib 读取，需要 PawnIO 驱动
   （管理员终端 winget install namazso.PawnIO），否则 CPU 温度显示 --°C。
   首次运行若 Windows 弹通知授权 / 防火墙，选“允许专用网络”。
3. 掌机和电脑在同一个 WiFi / 局域网；打开后自动发现电脑，连上后上屏出现 QQ / Discord 消息。
4. 消息同步：QQ / Discord 走 Windows 系统通知（需允许通知访问，Discord 需在客户端开启桌面通知）。
5. 没开电脑想看效果：双击 BananaDeck-PC-demo.bat（演示模式）。

{ver} 特性
----------
  * 双屏：上屏时钟 + 消息列表，下屏电脑概览 / 连接页。
  * 概览：CPU / 内存 / GPU 环形仪表，网络速率与 60 秒曲线，系统信息卡（含掌机电量）。
  * 消息：QQ / Discord 卡片，应用色方标、大字号标题与正文，最多显示 3 条，Y 清空。
  * 连接与设置页内嵌 Releases 下载二维码（https://github.com/acggxx/BananaDeck/releases/），
    未连接 / 已连接两种状态都能直接扫码下载电脑端。
  * 主题：内置粉色（默认）/ 蓝色 / 黑色，并随包附带赛博绿示例主题。按 SELECT 或触摸下屏底部
    主题按钮打开主题选择菜单（名称 + 预览图），确认后自动保存到 /data/BananaDeck/theme.txt。
    可导入自定义主题（含 preview.png 预览图）：把主题目录放进 /data/BananaDeck/themes/，
    详见包内 README.md 与 docs/CUSTOM_THEMES.md。
  * 按键：A/L1/R1 切换下屏页面，B 返回/退出，Y 清消息，X 重新搜索电脑，
    SELECT 打开主题菜单，START/MODE 退出；音量键 +/- 调节双屏亮度（运行期间独占，
    下屏短暂显示亮度条，退出后恢复系统音量键）；下屏底部页签和主题按钮都可触摸。
  * 界面：直角像素网格风（40px 页边距、2px 描边、4px 硬阴影、0 圆角），字体整体放大
    （最小 20px、正文 22–24px、标题 30–38px）；中英文界面随系统语言自动切换。

删掉的话
--------
    rm -rf /data/BananaDeck
    rm -f  /data/roms/ports/BananaDeck.sh /data/roms/ports/images/BananaDeck.png

更详细的说明（按键、配置 token.txt / host.txt、源码构建）见 /data/BananaDeck/README.md。
"""

PC_EXE = os.path.join(ROOT, "build", "BananaDeck-PC.exe")
PC_BAT = "BananaDeck-PC.bat"
PC_BAT_DEMO = "BananaDeck-PC-demo.bat"


def add(zf: zipfile.ZipFile, arcname: str, path: str, mode: int = 0o644) -> None:
    st = os.stat(path)
    zi = zipfile.ZipInfo(arcname, time.localtime(st.st_mtime)[:6])
    zi.create_system = 3  # Unix: unzip restores permissions
    zi.external_attr = ((0o100000 | mode) << 16)
    zi.compress_type = zipfile.ZIP_DEFLATED
    with open(path, "rb") as f:
        zf.writestr(zi, f.read())


def add_text(zf: zipfile.ZipFile, arcname: str, text: str, mode: int = 0o644) -> None:
    zi = zipfile.ZipInfo(arcname, time.localtime()[:6])
    zi.create_system = 3
    zi.external_attr = ((0o100000 | mode) << 16)
    zi.compress_type = zipfile.ZIP_DEFLATED
    data = text.replace("\r\n", "\n").replace("\n", "\r\n").encode("utf-8") if arcname.endswith(".txt") else text.encode("utf-8")
    zf.writestr(zi, data)


def handheld_files() -> list[tuple[str, str, int]]:
    """App tree (BananaDeck/...) shared by the installer zip and root-drop zip."""
    files: list[tuple[str, str, int]] = []  # (arcname, path, mode)

    def tree(src: str, arc: str, modes: dict[str, int] | None = None) -> None:
        modes = modes or {}
        for name in sorted(os.listdir(src)):
            p = os.path.join(src, name)
            a = arc + "/" + name
            if os.path.isdir(p):
                if name in ("__pycache__",):
                    continue
                tree(p, a, modes)
            elif os.path.isfile(p):
                rel = a
                mode = modes.get(rel, 0o644)
                files.append((a, p, mode))

    files += [
        ("BananaDeck/bin/bananadeck", ARM_BIN, 0o755),
        ("BananaDeck/launch.sh", os.path.join(ROOT, "device", "launch.sh"), 0o755),
        ("BananaDeck/VERSION", os.path.join(ROOT, "VERSION"), 0o644),
        ("BananaDeck/assets/icon.png", os.path.join(ROOT, "device", "images", "BananaDeck.png"), 0o644),
        ("BananaDeck/README.md", os.path.join(ROOT, "README.md"), 0o644),
        ("BananaDeck/pc/bananadeck_pc.py", os.path.join(ROOT, "pc", "bananadeck_pc.py"), 0o755),
        ("BananaDeck/pc/requirements.txt", os.path.join(ROOT, "pc", "requirements.txt"), 0o644),
        ("BananaDeck/pc/" + PC_BAT, os.path.join(ROOT, "pc", PC_BAT), 0o644),
        ("BananaDeck/pc/" + PC_BAT_DEMO, os.path.join(ROOT, "pc", PC_BAT_DEMO), 0o644),
        ("BananaDeck/pc/README-PC.txt", os.path.join(ROOT, "pc", "README-PC.txt"), 0o644),
    ]
    if os.path.isfile(PC_EXE):
        files.append(("BananaDeck/pc/BananaDeck-PC.exe", PC_EXE, 0o755))
    lhm_dir = os.path.join(ROOT, "pc", "lhm")
    if os.path.isdir(lhm_dir):
        for fn in sorted(os.listdir(lhm_dir)):
            files.append(("BananaDeck/pc/lhm/" + fn, os.path.join(lhm_dir, fn), 0o644))
    fonts_dir = os.path.join(ROOT, "device", "assets", "fonts")
    for fn in ("PixelifySans-Medium.ttf", "fusion-pixel-12px-proportional-zh_hans.ttf", "OFL-fusion-pixel.txt"):
        files.append(("BananaDeck/assets/fonts/" + fn, os.path.join(fonts_dir, fn), 0o644))
    shots_dir = os.path.join(ROOT, "docs", "screenshots")
    for fn in ("top.png", "bottom.png", "connect.png", "settings.png", "preview.png",
               "theme-pink.png", "theme-blue.png", "theme-black.png", "theme-picker.png",
               "top-en.png", "bottom-en.png", "connect-en.png", "settings-en.png", "preview-en.png",
               "theme-pink-en.png", "theme-blue-en.png", "theme-black-en.png", "theme-picker-en.png"):
        files.append(("BananaDeck/screenshots/" + fn, os.path.join(shots_dir, fn), 0o644))
    # docs/screenshots are referenced from README as docs/screenshots/... -> mirror that path too.
    for fn in ("top.png", "bottom.png", "connect.png", "settings.png", "preview.png", "icon.png",
               "theme-pink.png", "theme-blue.png", "theme-black.png", "theme-picker.png",
               "top-en.png", "bottom-en.png", "connect-en.png", "settings-en.png", "preview-en.png",
               "theme-pink-en.png", "theme-blue-en.png", "theme-black-en.png", "theme-picker-en.png"):
        files.append(("BananaDeck/docs/screenshots/" + fn, os.path.join(shots_dir, fn), 0o644))
    # 1.0.1+: importable custom themes and their documentation.
    themes_dir = os.path.join(ROOT, "themes")
    if os.path.isdir(themes_dir):
        tree(themes_dir, "BananaDeck/themes")
    custom_doc = os.path.join(ROOT, "docs", "CUSTOM_THEMES.md")
    if os.path.isfile(custom_doc):
        files.append(("BananaDeck/docs/CUSTOM_THEMES.md", custom_doc, 0o644))
    return files


def build_handheld() -> str:
    if not os.path.isfile(ARM_BIN):
        sys.exit("missing %s — build the ARM64 binary first" % ARM_BIN)
    out = os.path.join(DIST, "BananaDeck-%s-aarch64.zip" % VERSION)
    os.makedirs(DIST, exist_ok=True)
    files = handheld_files()

    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        add_text(zf, "README-FIRST.txt", README_FIRST.format(ver=VERSION))
        add(zf, "BananaDeck.sh", os.path.join(ROOT, "device", "ports", "BananaDeck.sh"), 0o755)
        add(zf, "install.sh", os.path.join(ROOT, "device", "install.sh"), 0o755)
        for arc, path, mode in files:
            add(zf, arc, path, mode)
    return out


def build_rootdrop() -> str:
    """Flat layout for extracting straight onto the SD data root (/data):
    BananaDeck/ + roms/ports/BananaDeck.sh + roms/ports/images/BananaDeck.png."""
    if not os.path.isfile(ARM_BIN):
        sys.exit("missing %s — build the ARM64 binary first" % ARM_BIN)
    out = os.path.join(DIST, "BananaDeck-%s-直接放根目录.zip" % VERSION)
    os.makedirs(DIST, exist_ok=True)
    files = handheld_files()

    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        add_text(zf, "README-FIRST-直接放根目录.txt", README_ROOT.format(ver=VERSION))
        add(zf, "roms/ports/BananaDeck.sh", os.path.join(ROOT, "device", "ports", "BananaDeck.sh"), 0o755)
        add(zf, "roms/ports/images/BananaDeck.png", os.path.join(ROOT, "device", "images", "BananaDeck.png"), 0o644)
        for arc, path, mode in files:
            add(zf, arc, path, mode)
    return out


def build_pc() -> str:
    if not os.path.isfile(PC_EXE):
        sys.exit("missing %s — build it first: python tools/build_pc_exe.py" % PC_EXE)
    out = os.path.join(DIST, "BananaDeck-PC-%s.zip" % VERSION)
    os.makedirs(DIST, exist_ok=True)
    base = "BananaDeck-PC"
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        def add_win(arc: str, path: str) -> None:
            zi = zipfile.ZipInfo(base + "/" + arc, time.localtime(os.stat(path).st_mtime)[:6])
            zi.create_system = 0
            zi.external_attr = 0x20
            zi.compress_type = zipfile.ZIP_DEFLATED
            with open(path, "rb") as f:
                zf.writestr(zi, f.read())

        add_win("BananaDeck-PC.exe", PC_EXE)
        lhm_dir = os.path.join(ROOT, "pc", "lhm")
        if os.path.isdir(lhm_dir):
            for fn in sorted(os.listdir(lhm_dir)):
                add_win("lhm/" + fn, os.path.join(lhm_dir, fn))
        add_win("bananadeck_pc.py", os.path.join(ROOT, "pc", "bananadeck_pc.py"))
        add_win("requirements.txt", os.path.join(ROOT, "pc", "requirements.txt"))
        add_win(PC_BAT, os.path.join(ROOT, "pc", PC_BAT))
        add_win(PC_BAT_DEMO, os.path.join(ROOT, "pc", PC_BAT_DEMO))
        add_text(zf, base + "/README-PC.txt", open(os.path.join(ROOT, "pc", "README-PC.txt"), encoding="utf-8").read())
    return out


if __name__ == "__main__":
    a = build_handheld()
    print("%s  %d bytes" % (a, os.path.getsize(a)))
    r = build_rootdrop()
    print("%s  %d bytes" % (r, os.path.getsize(r)))
    if "--skip-pc" not in sys.argv:
        p = build_pc()
        print("%s  %d bytes" % (p, os.path.getsize(p)))
