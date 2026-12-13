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

static void energy(l58_screen s, unsigned stage, uint32_t tick) {
    // The middle stays clear so the animation remains legible at 68 px.
    for (unsigned i = 0; i < stage * 4; i++) {
        int edge = 1 + (i * 5) % 7;
        int y = 125 - (int)((tick / (11 + i % 5) + 31 * i) % 106);
        l58_box(s, i & 1 ? 67 - edge : edge, y, 1, 1 + stage, true);
    }
    if (stage < 2) return;
    static const uint8_t ripple[] = {0,1,2,3,2,1,0,1,2,1,0,0};
    for (int side = 0; side < 2; side++) {
        for (int y = 0; y < 94; y++) {
            int p = (y + tick / 32 + side * 9) % 24;
            int edge = 2 + ripple[p/2] + (y-48)*(y-48)/340;
            if (p < 18) l58_box(s, side ? 67-edge : edge, 25+y, 1, 1, true);
            if (stage == 4 && p > 4)
                l58_box(s, side ? 70-edge : edge-3, 25+y, 1, 1, true);
        }
    }
    if (stage < 3 || (tick / 120) % 5 > (stage == 4 ? 2 : 0)) return;
    for (int side = 0; side < (stage == 4 ? 2 : 1); side++) {
        int y = 22 + (tick / 120 * 17 + side * 37) % 65;
        for (int j = 0; j < 30; j++) {
            int x = j < 13 ? 11-j*3/4 : 10-(j-13)/2;
            if ((side + tick / 120) & 1) x = 67-x;
            l58_box(s, x, y+j, 2, 1, true);
            if (j == 13) l58_box(s, 2+(x>33 ? 55 : 0), y+j, 10, 1, true);
        }
    }
}

static void paint(l58_screen screen, uint32_t ms) {
    unsigned speed = zmk_wpm_get_state();
    unsigned stage = (speed >= 20) + (speed >= 40) + (speed >= 60) + (speed >= 80);
    phase += MIN(ms - prev_ms, 100U) * (100 + 25 * stage) / 100;
    prev_ms = ms;
    for (int y = 18; y < 128; y++) {
        int row = y;
        if (stage && y < 60) {
            // Lift the crown gradually, anchoring the lower part of the sprite.
            int rise = 1 + stage/2 + ((phase / 180) & 1);
            row += (60-y) * rise / 42;
        }
        for (int x = 0; x < 68; x++) pixel(NULL, x, y, source_pixel(phase, x, row, speed));
    }
    energy(screen, stage, phase);
    l58_left(screen, &slide, ms, zmk_ble_active_profile_index(), ZMK_BLE_PROFILE_COUNT,
             speed, zmk_battery_state_of_charge(), zmk_ble_active_profile_is_connected());
}
#else
#include <zmk/split/bluetooth/peripheral.h>

// Draw after the flip so the link stays upright on both faces of the card.
static void split_hotspot(l58_screen screen, uint32_t ms, bool linked) {
    const int cx = 10, cy = 9;
    const unsigned rings = linked ? 2U : (ms / 360U) % 3U;
    for(int y=-7;y<=7;y++) {
        int inset=(y==7 || y==-7)?3:(y==6 || y==-6)?1:0;
        l58_box(screen,cx-10+inset,cy+y,21-2*inset,1,false);
    }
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
    if (!title) return source_pixel(ms < 3940 ? MIN(ms, 3799U) : 0, x, y, 0);
    // #goku, rendered once in DejaVu Sans Bold.
    static const uint8_t label[22][8] = {
        {0,0,0,0,0,0,0,0},
        {0,0,0,0,0,0,0,0},
        {0,0,0,0,0,112,0,0},
        {1,24,0,0,0,112,0,0},
        {3,48,0,0,0,112,0,0},
        {3,48,24,0,64,112,0,0},
        {31,252,127,195,248,113,207,28},
        {31,252,127,199,252,115,143,28},
        {6,96,241,199,30,127,15,28},
        {6,96,225,207,30,126,15,28},
        {63,248,225,207,14,126,15,28},
        {63,248,225,207,30,127,15,28},
        {12,192,243,199,30,119,143,60},
        {12,192,127,199,252,115,199,252},
        {12,192,61,195,248,113,231,252},
        {0,0,1,192,64,0,1,0},
        {0,0,99,192,0,0,0,0},
        {0,0,127,128,0,0,0,0},
        {0,0,63,0,0,0,0,0},
        {0,0,0,0,0,0,0,0},
        {0,0,0,0,0,0,0,0},
        {0,0,0,0,0,0,0,0},
    };
    if (x < 2 || x >= 66 || y < 69 || y >= 91) return false;
    return label[y-69][(x-2)/8] & (128 >> ((x-2)%8));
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
