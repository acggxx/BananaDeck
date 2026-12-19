#!/bin/sh
# BananaDeck launcher for BananaOS (RG DS Plus / RG DS).
# Restores panels parked by the launcher, then starts the native dual-screen app.
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$SELF_DIR" || exit 1

# Ports' one_panel_dark parks the bottom panel: /run/banana/panel-off holds its
# backlight path on line 1 and the DSI connector name on line 2 (follow mode).
# Take only the path, turn the backlight back on right away and drop the file
# so bananad neither waits for a bottom-screen draw nor parks it on wake-up.
BL=$(head -n 1 /run/banana/panel-off 2>/dev/null | tr -d ' \r')
if [ -n "$BL" ] && [ -w "$BL/bl_power" ]; then
  echo 0 > "$BL/bl_power" 2>/dev/null
fi
rm -f /run/banana/panel-off

mkdir -p data
export BANANADECK_ROOT="$SELF_DIR"
: >"$SELF_DIR/bananadeck.log"
exec "$SELF_DIR/bin/bananadeck" "$@" >>"$SELF_DIR/bananadeck.log" 2>&1
