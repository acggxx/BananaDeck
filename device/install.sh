#!/bin/sh
# BananaDeck installer for BananaOS (RG DS Plus / RG DS).
# Run from the unzipped release folder:  sh install.sh
#   -> /data/BananaDeck/                 app + fonts + PC agent + screenshots
#   -> /data/roms/ports/BananaDeck.sh    Ports entry
#   -> /data/roms/ports/images/BananaDeck.png
# Existing /data/BananaDeck/token.txt, host.txt and theme.txt are kept.
set -eu

SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC="$SELF_DIR/BananaDeck"
DEST="${BANANADECK_DEST:-/data/BananaDeck}"
PORTS="${BANANADECK_PORTS:-/data/roms/ports}"

[ -d "$SRC" ] || { echo "BananaDeck: 找不到 $SRC，请在解压后的发布包目录里运行 install.sh" >&2; exit 1; }
[ -f "$SRC/bin/bananadeck" ] || { echo "BananaDeck: 包内缺少 bin/bananadeck" >&2; exit 1; }
[ -f "$SELF_DIR/BananaDeck.sh" ] || { echo "BananaDeck: 包内缺少 BananaDeck.sh" >&2; exit 1; }

echo "安装到 $DEST ..."
mkdir -p "$DEST"
# token.txt / host.txt / theme.txt are user files not present in the package, so they survive the copy.
cp -a "$SRC/." "$DEST/"
chmod +x "$DEST/launch.sh" "$DEST/bin/bananadeck" 2>/dev/null || true

mkdir -p "$PORTS/images"
cp "$SELF_DIR/BananaDeck.sh" "$PORTS/BananaDeck.sh"
chmod +x "$PORTS/BananaDeck.sh"
cp "$DEST/assets/icon.png" "$PORTS/images/BananaDeck.png"

(cd "$DEST" && sync) 2>/dev/null || sync 2>/dev/null || true

echo "安装完成："
echo "  应用目录   $DEST"
echo "  Ports 入口 $PORTS/BananaDeck.sh"
echo "  图标       $PORTS/images/BananaDeck.png"
echo
echo "下一步："
echo "  1. 掌机回到桌面 -> Ports 栏 -> BananaDeck（列表没刷新就退出再进一次菜单）"
echo "  2. 电脑运行 BananaDeck-PC.bat（或 python bananadeck_pc.py）"
