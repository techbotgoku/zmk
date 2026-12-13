/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>
#include <zmk/display.h>
#include "lily58_ui.h"
#include "lily58_art.h"

static uint8_t frame[LV_CANVAS_BUF_SIZE(160, 68, 8, LV_DRAW_BUF_STRIDE_ALIGN)] __aligned(4);
static lv_obj_t *canvas;
static unsigned stride;
static uint32_t start_ms;

static void pixel(void *ctx, int x, int y, bool white) {
    ARG_UNUSED(ctx);
    frame[x * stride + 159 - y] = white ? 255 : 0;
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/battery.h>
#include <zmk/ble.h>
#include <zmk/wpm.h>
static l58_slide slide;
static uint32_t phase, prev_ms;
static void paint(l58_screen screen, uint32_t ms) {
    unsigned speed = zmk_wpm_get_state();
    phase += MIN(ms - prev_ms, 100U) * (100 + MIN(speed, 120U)) / 100;
    prev_ms = ms;
    for (int y = 18; y < 128; y++) {
        for (int x = 0; x < 68; x++) {
            pixel(NULL, x, y, source_pixel(phase, x, y, speed));
        }
    }
    for (int i = 0; i < MIN(20U, speed / 5); ++i) {
        int x = (i & 1 ? 60 : 1) + (i * 5) % 7;
        int y = 125 - (phase / (10 + i % 5) + 31 * i) % 108;
        l58_box(screen, x, y, 1, 2 + speed / 28, true);
    }
    l58_left(screen, &slide, ms, zmk_ble_active_profile_index(), ZMK_BLE_PROFILE_COUNT,
             speed, zmk_battery_state_of_charge(), zmk_ble_active_profile_is_connected());
}
#else
#include <zmk/split/bluetooth/peripheral.h>

// Draw after the flip so the link stays upright on both faces of the card.
static void split_hotspot(l58_screen screen, uint32_t ms, bool linked) {
    const int cx = 10, cy = 9;
    const unsigned rings = linked ? 2U : (ms / 360U) % 3U;
    l58_box(screen, cx-9, cy-7, 19, 15, false);
    l58_box(screen, cx-1, cy-1, 3, 3, true);
    for (int side = -1; side <= 1; side += 2) {
        if (rings >= 1) {
            for (int y = -3; y <= 3; y++) {
                int radius = (y == -3 || y == 3) ? 3 : 4;
                l58_box(screen, cx+side*radius, cy+y, 1, 1, true);
            }
        }
        if (rings >= 2) {
            for (int y = -5; y <= 5; y++) {
                int dy = y < 0 ? -y : y;
                int radius = dy == 5 ? 5 : dy >= 3 ? 6 : 7;
                l58_box(screen, cx+side*radius, cy+y, 1, 1, true);
            }
        }
    }
}

static bool card(void *ctx, bool title, int x, int y) {
    uint32_t ms = *(uint32_t *)ctx;
    if (!title) return source_pixel(ms, x, y, 0);
    static const uint8_t letters[5][9] = {
        {10,10,31,10,31,10,10,0,0},
        {0,0,15,17,17,17,15,1,14},
        {0,0,14,17,17,17,14,0,0},
        {16,16,18,20,24,20,18,0,0},
        {0,0,17,17,17,17,15,0,0}
    };
    if (x < 5 || x >= 63 || y < 71 || y >= 89) return false;
    int col = (x - 5) / 2;
    return col % 6 < 5 && (letters[col / 6][(y-71)/2] & (16 >> (col%6)));
}
static void paint(l58_screen screen, uint32_t ms) {
    uint32_t cycle = ms % 6400;
    l58_right(screen, cycle, card, &cycle);
    split_hotspot(screen, ms, zmk_split_bt_peripheral_is_connected());
}
#endif

static void redraw(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    paint((l58_screen){.put = pixel}, k_uptime_get_32() - start_ms);
    lv_obj_invalidate(canvas);
}

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *root = lv_obj_create(NULL);
    lv_obj_remove_style_all(root);
    lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    canvas = lv_canvas_create(root);
    lv_canvas_set_buffer(canvas, frame, 160, 68, LV_COLOR_FORMAT_L8);
    stride = lv_canvas_get_draw_buf(canvas)->header.stride;
    lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 0, 0);
    start_ms = k_uptime_get_32();
    redraw(NULL);
    lv_timer_create(redraw, 40, NULL);
    return root;
}
