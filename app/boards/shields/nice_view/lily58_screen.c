/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>
#include <zmk/display.h>
#include <zmk/battery.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zephyr/sys/atomic.h>

#define TYPING_HOLD_MS 1500U

static atomic_t last_press;
static atomic_t have_press;

static void note_press(void) {
    atomic_set(&last_press, (atomic_val_t)k_uptime_get_32());
    atomic_set(&have_press, 1);
}

static bool typing_active(void) {
    if (!atomic_get(&have_press)) return false;
    uint32_t pressed_at = (uint32_t)atomic_get(&last_press);
    return (k_uptime_get_32() - pressed_at) < TYPING_HOLD_MS;
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/split/central.h>

// Post from a work item so a full split transport queue cannot stall scanning.
static void send_display_pulse(struct k_work *work) {
    ARG_UNUSED(work);
    struct zmk_behavior_binding binding = {.behavior_dev = "l58pulse"};
    struct zmk_behavior_binding_event event = {.timestamp = k_uptime_get(),
        .source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL};
    zmk_split_central_invoke_behavior(0, &binding, event, true);
}
static K_WORK_DEFINE(display_pulse, send_display_pulse);
static void notify_right(void) {
    static uint32_t last;
    static bool sent;
    uint32_t now = k_uptime_get_32();
    if (!sent || now - last >= 100U) {
        last = now;
        sent = true;
        k_work_submit(&display_pulse);
    }
}
#else
#include <drivers/behavior.h>
#include <zmk/behavior.h>
static int remote_press(struct zmk_behavior_binding *binding,
                        struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    note_press();
    return ZMK_BEHAVIOR_OPAQUE;
}
static const struct behavior_driver_api pulse_api = {
    .binding_pressed = remote_press,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};
BEHAVIOR_DT_DEFINE(DT_NODELABEL(l58pulse), NULL, NULL, NULL, NULL, POST_KERNEL,
                   CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &pulse_api);
#endif

static int display_position(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *p = as_zmk_position_state_changed(eh);
    if (p && p->state) {
        // The central sees both local and forwarded positions. Only send
        // the pulse for a local press, since the right sees its own keys.
        note_press();
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
        if (p->source == ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL) notify_right();
#endif
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(lily58_display_keys, display_position);
ZMK_SUBSCRIPTION(lily58_display_keys, zmk_position_state_changed);
#include "lily58_ui.h"
#include "lily58_art.h"

static uint8_t frame[LV_CANVAS_BUF_SIZE(160, 68, 8, LV_DRAW_BUF_STRIDE_ALIGN)] __aligned(4);
static lv_obj_t *canvas;
static unsigned stride;
static uint32_t start_ms;

static void pixel(void *ctx, int x, int y, bool white) {
    ARG_UNUSED(ctx);
    // This nice!view output path drives a lit foreground with zero.
    frame[x * stride + 159 - y] = white ? 0 : 255;
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/ble.h>
#include <zmk/wpm.h>
static l58_slide slide;
static uint32_t phase, prev_ms;
static int rate = 550; // playback speed in thousandths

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
    bool active = typing_active();
    unsigned stage = (speed >= 20) + (speed >= 40) + (speed >= 60) + (speed >= 80);
    if (active) {
        // Share one continuous clock across the end-loop, hair and aura.
        // Smooth WPM updates without jumping to a different animation frame.
        int target = 550 + 12 * (int)MIN(speed, 100U);
        rate += (target - rate) / 5;
        phase += MIN(ms - prev_ms, 100U) * rate / 1000U;
    } else {
        // WPM decays more slowly than key activity. Keep the first pose
        // completely still, including the crown and particle effects.
        phase = 0;
        rate = 550;
        stage = 0;
    }
    prev_ms = ms;
    for (int y = 18; y < 128; y++) {
        int row = y;
        if (active && y < 66) {
            // Lift the crown gradually, anchoring the lower part of the sprite.
            static const int wave[] = {0, 1, 2, 1, 0, -1, -2, -1};
            int rise = wave[(phase / 80) % 8];
            row += (66-y) * rise / 30;
        }
        for (int x = 0; x < 68; x++) pixel(NULL, x, y, source_pixel(phase, x, row, active));
    }
    if (active) energy(screen, MAX(1U, stage), phase);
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
    static uint32_t began;
    static bool playing;
    bool active = typing_active();
    if (active && !playing) began = ms;
    playing = active;
    // The middle of the fully open title interval is the resting face.
    uint32_t cycle = active ? (ms - began) % 6400U : 5000U;
    bool linked = zmk_split_bt_peripheral_is_connected();
    static bool title_drawn;
    static unsigned last_rings, last_battery;
    unsigned battery = zmk_battery_state_of_charge();
    unsigned rings = linked ? 2U : (ms/360U)%3U;
    if (!active && title_drawn && rings == last_rings && battery == last_battery) return;
    title_drawn = !active;
    last_rings = rings;
    last_battery = battery;
    l58_right(screen, cycle, card, &cycle);
    split_hotspot(screen, ms, linked);
    // Mask only the status badge so it is legible over the brightest frames.
    l58_box(screen, 25, 2, 43, 14, false);
    l58_battery(screen, battery);
    lv_obj_invalidate(canvas);
}
#endif

static void redraw(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    paint((l58_screen){.put = pixel}, k_uptime_get_32() - start_ms);
#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    lv_obj_invalidate(canvas);
#endif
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
