#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
if [ "${1:-}" != "--preconverted" ]; then
    for image in lily58/*.gif; do
        if [ -f "$image" ]; then
            python3 lily58/convert.py
            break
        fi
    done
fi
for half in left right; do
    if [ ! -s "app/boards/shields/nice_view/lily58_${half}.h" ]; then
        echo "Missing $half artwork. Add lily58/$half.gif and rerun." >&2
        exit 1
    fi
done
for half in left right; do
    blank=y
    if [ "$half" = right ]; then blank=n; fi
    west build -p always -s app -d "build-$half" -b nice_nano//zmk -- \
        -DSHIELD="lily58_$half nice_view_adapter nice_view" \
        -DCONFIG_ZMK_DISPLAY=y -DCONFIG_ZMK_DISPLAY_BLANK_ON_IDLE="$blank"
    cp "build-$half/zephyr/zmk.uf2" "lily58-$half.uf2"
done
