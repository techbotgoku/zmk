#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if [ -f lily58/left.gif ] && [ -f lily58/right.gif ]; then
    python3 lily58/convert.py lily58/left.gif lily58/right.gif
elif [ -f lily58/left.gif ] || [ -f lily58/right.gif ]; then
    echo "Supply both left.gif and right.gif" >&2
    exit 1
fi
for half in left right; do
    west build -p always -s app -d "build-$half" -b nice_nano -- \
        -DSHIELD="lily58_$half nice_view_adapter nice_view" \
        -DCONFIG_ZMK_DISPLAY=y -DCONFIG_ZMK_DISPLAY_BLANK_ON_IDLE=y
    cp "build-$half/zephyr/zmk.uf2" "lily58-$half.uf2"
done
