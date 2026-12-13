# Lily58 · dual nice!view

This branch targets nice!nano v2 with the standard nice_view_adapter wiring, a left central and a right peripheral. The Lily58 keymap is from techbotgoku/zmk at 95baedc. Separate external ZMK config repositories are not included.

The bottom left shows WPM. The active Bluetooth profile rises between two smaller neighbours over 240 ms. The filled square beside the Bluetooth symbol means connected. Pairing and profile selection use the existing ZMK bindings.

## Artwork

The default sprite is adapted from your fork's balloon_map. To use the two requested GIFs, save the left WPM image as `lily58/left.gif` and the right animation as `lily58/right.gif`. Keep these local if you prefer. The build script automatically converts both with Pillow. To prepare just the artwork, run `python3 lily58/convert.py lily58/left.gif lily58/right.gif`. This writes the header and a first-frame PNG for each side. Commit only the generated header if you want the branch to use it without the source GIFs.

Each clip uses one bounding box across all frames, uniform scaling and black padding. The left art has 68 × 110 pixels between the status bars. The right gets 68 × 160 pixels. Its 3.8 second playback flips into a two-second #goku card, then returns. The two flips each last 280 ms. No network calls are made by the converter.

## Build

In a fresh clone with the ZMK development environment, run `west init -l app`, `west update` and `west zephyr-export` once. With Pillow installed in the Python environment, run `sh lily58/build.sh`. Each half has its own UF2. Check controller revision and display wiring before flashing. This build uses the standard adapter, without custom CS pin overrides.
