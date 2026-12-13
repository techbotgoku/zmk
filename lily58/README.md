# Lily58 · dual nice!view

This branch targets nice!nano v2 with the standard nice_view_adapter wiring, a left central and a right peripheral. The Lily58 keymap is from techbotgoku/zmk at 95baedc. Separate external ZMK config repositories are not included.

The bottom left shows WPM. The active Bluetooth profile rises between two smaller neighbours over 240 ms. The filled square beside the Bluetooth symbol means connected. Pairing and profile selection use the existing ZMK bindings.

The left half responds at 20, 40, 60 and 80 WPM. The effect progresses from normal playback to crown lift, aura, lightning and full power. These effects follow typing speed in both directions. They use the same source artwork across all five stages. The active slot blinks when disconnected. The right half shows pulsing hotspot rings until the split link is established. The icon remains upright while the card flips.

## Artwork

Upload both new GIFs to this directory. The left side accepts `left.gif`, `dfscbpz-657bc8d6-1e9d-42e1-9647-8393056afe34.gif`, `goku_2(2).gif` or `goku_2.gif`, in priority order. The right side accepts `right.gif` or `dfrmrmv-79636a1e-cc4f-43d5-90fb-8ba1b813805a.gif`. The paired build requires both sides. The old sprite is never substituted.

Run `python3 lily58/convert.py` with Pillow to generate a header per supplied side and a preview PNG. The build script does this automatically when GIFs are present. To keep originals local, commit only the generated lily58_left.h or lily58_right.h in app/boards/shields/nice_view. For a local build with previously generated headers, run the build script directly. The GitHub workflow expects the GIF files.

The right animation fills all 68 × 160 pixels. A shot-by-shot crop follows the uploaded 129-frame GIF, keeping the face and attack in view. The sides are cropped, with no letterboxing. The left artwork sits between the status bars. The right screen’s 3.8 second playback flips into a two-second #goku card, then returns. The two flips each last 280 ms. No network calls are made by the converter.

## Build

In a fresh clone with the ZMK development environment, run `west init -l app`, `west update` and `west zephyr-export` once. With Pillow installed in the Python environment, run `sh lily58/build.sh`. Each half has its own UF2. Check controller revision and display wiring before flashing. This build uses the standard adapter, without custom CS pin overrides.

The right display starts on #goku. A keypress on either half starts playback. The last press holds it open for 1.5 seconds. Continued typing keeps the two-second title flip in the loop. Both halves must use this firmware. The right display remains visible until keyboard sleep or power-off.

The left artwork uses a still outlined Super Saiyan pose (source frame 14) at startup and after 1.5 seconds without a keypress on either half. Only the final powered-up cycle (source frames 15–22, zero-based) plays during typing. Hair and aura share a smoothed clock that ramps from 0.55× at 0 WPM to 1.75× at 100 WPM. The hair moves even at low WPM. The right display shows its own battery percentage and gauge beside the split connection indicator. The WPM counter, Bluetooth and battery indicators remain independent of animation playback. Both halves use the reversed monochrome output polarity for this pair of displays.
