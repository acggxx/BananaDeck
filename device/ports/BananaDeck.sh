#!/bin/sh
# BananaOS Ports entry for BananaDeck (RG DS Plus / RG DS dual-screen PC dashboard).
# The launcher hands DRM master to us when this entry is started from Ports.
SELF_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SELF_DIR/../.." && pwd)
D="$ROOT/BananaDeck"
[ -f "$D/launch.sh" ] || D="/data/BananaDeck"
if [ ! -f "$D/launch.sh" ]; then
  echo "BananaDeck: launch.sh not found under $D" >&2
  exit 1
fi
exec sh "$D/launch.sh" "$@"
