/*
 * Miryoku Strata: ZMK events and the screen itself. Based on Strata's
 * screen.c (https://github.com/am/nice-view-strata, v0.3.0, MIT); event
 * handling follows ZMK's stock nice!view widget.
 *
 * nice!view: the panel is 160x68 in landscape and sits upright on the
 * keyboard, so the 68x160 portrait image from draw.c is written into one
 * full-screen canvas turned a quarter: the portrait's top edge is the panel's
 * right edge.
 *
 * Corne-ish Zen: the e-paper panel is already 80x128 portrait, so the image
 * goes into the canvas as it is. The screen only redraws when something it
 * shows changes (battery, connection, profile), which suits e-paper.
 *
 * 144x168 (the Toucan's Sharp memory panel): portrait as well, as it is.
 *
 * With the zmk-ble-midi module the left half also shows a MIDI panel in place
 * of the logo while a MIDI layer is active.
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#include <zmk/battery.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/usb.h>

#define SV_CENTRAL (!IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL))

#if SV_CENTRAL
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>
#else
#include <zmk/split/bluetooth/peripheral.h>
#include <zmk/events/split_peripheral_status_changed.h>
#endif

#include <lvgl.h>

#include "draw.h"

#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_PANEL_ZEN)
#define PANEL_W SV_WIDTH
#define PANEL_H SV_HEIGHT
#define PANEL_INDEX(x, y) ((y) * PANEL_W + (x))
/* E-paper: LVGL black is black ink. */
#define LIT_IS_BLACK (!IS_ENABLED(CONFIG_MIRYOKU_STRATA_DARK))
#elif IS_ENABLED(CONFIG_MIRYOKU_STRATA_PANEL_144X168)
#define PANEL_W SV_WIDTH
#define PANEL_H SV_HEIGHT
#define PANEL_INDEX(x, y) ((y) * PANEL_W + (x))
/* Same Sharp memory LCD driver as the nice!view, so the same colour rule. */
#define LIT_IS_BLACK (IS_ENABLED(CONFIG_MIRYOKU_STRATA_DARK))
#else
#define PANEL_W 160
#define PANEL_H 68
#define PANEL_INDEX(x, y) ((x) * PANEL_W + (PANEL_W - 1 - (y)))
/* The nice!view shows LVGL black as light pixels (as the stock widget and
 * Strata assume), so a dark background means lit pixels are drawn black. */
#define LIT_IS_BLACK (IS_ENABLED(CONFIG_MIRYOKU_STRATA_DARK))
#endif

#define FOREGROUND (LIT_IS_BLACK ? lv_color_black() : lv_color_white())
#define BACKGROUND (LIT_IS_BLACK ? lv_color_white() : lv_color_black())

static lv_obj_t *canvas;
static lv_color_t cbuf[PANEL_W * PANEL_H];

static struct sv_state state = {.peripheral = !SV_CENTRAL};

void sv_px(int x, int y, bool on) {
    if (x < 0 || x >= SV_WIDTH || y < 0 || y >= SV_HEIGHT) {
        return;
    }
    cbuf[PANEL_INDEX(x, y)] = on ? FOREGROUND : BACKGROUND;
}

static void redraw(void) {
    if (canvas == NULL) {
        return;
    }
    lv_color_t background = BACKGROUND;
    for (int i = 0; i < PANEL_W * PANEL_H; i++) {
        cbuf[i] = background;
    }
    sv_render(&state);
    lv_obj_invalidate(canvas);
}

/* Battery (both halves) */

struct battery_state {
    uint8_t level;
    bool usb_present;
};

static void battery_update_cb(struct battery_state battery) {
    state.battery = battery.level;
    state.charging = battery.usb_present;
    redraw();
}

static struct battery_state battery_get_state(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);
    return (struct battery_state){
        .level = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb_present = zmk_usb_is_powered(),
#endif
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(sv_battery, struct battery_state, battery_update_cb,
                            battery_get_state)
ZMK_SUBSCRIPTION(sv_battery, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(sv_battery, zmk_usb_conn_state_changed);
#endif

#if SV_CENTRAL

/* Output */

struct output_state {
    enum sv_output output;
    int profile_index;
    bool connected;
    bool bonded;
};

static void output_update_cb(struct output_state output) {
    state.output = output.output;
    state.profile_index = output.profile_index;
    state.connected = output.connected;
    state.bonded = output.bonded;
    state.profile_count = IS_ENABLED(CONFIG_ZMK_BLE) ? ZMK_BLE_PROFILE_COUNT : 0;
    redraw();
}

static struct output_state output_get_state(const zmk_event_t *_eh) {
    struct zmk_endpoint_instance endpoint = zmk_endpoints_selected();
    struct output_state output = {.output = SV_OUTPUT_NONE};

    switch (endpoint.transport) {
    case ZMK_TRANSPORT_USB:
        output.output = SV_OUTPUT_USB;
        break;
    case ZMK_TRANSPORT_BLE:
        output.output = SV_OUTPUT_BLE;
        break;
    }

#if IS_ENABLED(CONFIG_ZMK_BLE)
    output.profile_index = zmk_ble_active_profile_index();
    output.connected = zmk_ble_active_profile_is_connected();
    output.bonded = !zmk_ble_active_profile_is_open();
#endif
    return output;
}

ZMK_DISPLAY_WIDGET_LISTENER(sv_output, struct output_state, output_update_cb, output_get_state)
ZMK_SUBSCRIPTION(sv_output, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(sv_output, zmk_usb_conn_state_changed);
#endif
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(sv_output, zmk_ble_active_profile_changed);
#endif

#if IS_ENABLED(CONFIG_ZMK_BLE_MIDI)

/* MIDI panel (zmk-ble-midi): the mode, then key / octave / velocity /
 * channel, or the scratch deck, while a MIDI layer is active. */

#include <stdio.h>
#include <zmk/keymap.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk_ble_midi/midi_state.h>

struct midi_view {
    uint8_t layer;
    struct zmk_midi_state_changed midi;
};

/* "+1", "-2"; on half-octave layers "+1.5", "-0.5" (shift is in half
 * octaves). Off those layers the keys use only the whole-octave part,
 * truncated toward 0, so show that. */
static void format_shift(char *buf, size_t len, int shift, bool half) {
    int mag = shift < 0 ? -shift : shift;
    char sign = shift < 0 ? '-' : '+';
    if (half) {
        snprintf(buf, len, "%c%d%s", sign, mag / 2, (mag % 2) ? ".5" : "");
    } else {
        snprintf(buf, len, "%c%d", (mag / 2) ? sign : '+', mag / 2);
    }
}

static void midi_update_cb(struct midi_view view) {
    const struct zmk_midi_state_changed *m = &view.midi;
    memset(state.midi_title, 0, sizeof(state.midi_title));
    memset(state.midi_lines, 0, sizeof(state.midi_lines));
    state.midi = zmk_ble_midi_layer_is_midi(view.layer);

    if (state.midi) {
        const char *name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(view.layer));
        if (name == NULL || name[0] == '\0') {
            name = "MIDI";
        }
        for (size_t i = 0; i < sizeof(state.midi_title) - 1 && name[i] != '\0'; i++) {
            char c = name[i];
            state.midi_title[i] = (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
        }

        bool scratch = zmk_ble_midi_layer_is_scratch(view.layer);
        if (!m->connected) {
            snprintf(state.midi_lines[0], sizeof(state.midi_lines[0]), "NO MIDI");
        } else if (scratch) {
            snprintf(state.midi_lines[0], sizeof(state.midi_lines[0]), "DECK %d", m->scratch_deck);
        } else {
            snprintf(state.midi_lines[0], sizeof(state.midi_lines[0]), "%s %s",
                     zmk_ble_midi_key_name(m->transpose),
                     m->scale == ZMK_MIDI_SCALE_MINOR ? "MIN" : "MAJ");
        }

        if (scratch) {
            snprintf(state.midi_lines[1], sizeof(state.midi_lines[1]), "JOG + CUT");
        } else {
            bool half = zmk_ble_midi_layer_uses_half(view.layer);
            char l[8], r[8];
            format_shift(l, sizeof(l), m->shift, half);
            format_shift(r, sizeof(r), m->shift_r, half);
            if (strcmp(l, r) == 0) {
                snprintf(state.midi_lines[1], sizeof(state.midi_lines[1]), "OCT %s", l);
            } else {
                snprintf(state.midi_lines[1], sizeof(state.midi_lines[1]), "L%s R%s", l, r);
            }
            snprintf(state.midi_lines[2], sizeof(state.midi_lines[2]), "VEL %d", m->velocity);
            snprintf(state.midi_lines[3], sizeof(state.midi_lines[3]), "CH %d", m->channel + 1);
        }
    }
    redraw();
}

static struct midi_view midi_get_state(const zmk_event_t *eh) {
    const struct zmk_midi_state_changed *ev = eh ? as_zmk_midi_state_changed(eh) : NULL;
    return (struct midi_view){
        .layer = zmk_keymap_highest_layer_active(),
        .midi = ev ? *ev : zmk_ble_midi_state(),
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(sv_midi, struct midi_view, midi_update_cb, midi_get_state)
ZMK_SUBSCRIPTION(sv_midi, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(sv_midi, zmk_midi_state_changed);

#endif /* CONFIG_ZMK_BLE_MIDI */

#else /* peripheral */

/* Link to the central half */

struct link_state {
    bool connected;
};

static void link_update_cb(struct link_state link) {
    state.connected = link.connected;
    redraw();
}

static struct link_state link_get_state(const zmk_event_t *_eh) {
    return (struct link_state){.connected = zmk_split_bt_peripheral_is_connected()};
}

ZMK_DISPLAY_WIDGET_LISTENER(sv_link, struct link_state, link_update_cb, link_get_state)
ZMK_SUBSCRIPTION(sv_link, zmk_split_peripheral_status_changed);

#endif /* SV_CENTRAL */

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);

    canvas = lv_canvas_create(screen);
    lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_canvas_set_buffer(canvas, cbuf, PANEL_W, PANEL_H, LV_IMG_CF_TRUE_COLOR);
    redraw();

    sv_battery_init();
#if SV_CENTRAL
    sv_output_init();
#if IS_ENABLED(CONFIG_ZMK_BLE_MIDI)
    sv_midi_init();
#endif
#else
    sv_link_init();
#endif

    return screen;
}
