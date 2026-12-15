#!/bin/sh
# BananaDeck launcher for BananaOS (RG DS Plus / RG DS).
# Restores panels parked by the launcher, then starts the native dual-screen app.
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$SELF_DIR" || exit 1

BL=$(cat /run/banana/panel-off 2>/dev/null)
if [ -n "$BL" ] && [ -w "$BL/bl_power" ]; then
  echo 0 > "$BL/bl_power" 2>/dev/null
  rm -f /run/banana/panel-off
fi

mkdir -p data
export BANANADECK_ROOT="$SELF_DIR"
: >"$SELF_DIR/bananadeck.log"
exec "$SELF_DIR/bin/bananadeck" "$@" >>"$SELF_DIR/bananadeck.log" 2>&1
