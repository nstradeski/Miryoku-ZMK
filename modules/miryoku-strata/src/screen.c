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
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>
#else
#include <zmk/split/bluetooth/peripheral.h>
#include <zmk/events/split_peripheral_status_changed.h>
#endif

#include <lvgl.h>

#include "draw.h"

#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_HELPER)
#include <dt-bindings/zmk/miryoku_helper.h>
#include <zmk/keymap.h>

#include "helper.h"
#include "screen_helper.h"

BUILD_ASSERT(HLP_UP == SV_HELP_KEY_UP && HLP_DOWN == SV_HELP_KEY_DOWN &&
                 HLP_BKSP == SV_HELP_KEY_BKSP && HLP_ENTER == SV_HELP_KEY_ENTER &&
                 HLP_ESC == SV_HELP_KEY_ESC,
             "helper key codes differ between the devicetree header and helper.h");
#endif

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

#if SV_CENTRAL
/* Typing layout: which alphas are active, as the tag under the logo, and
 * for the key helper's search. Found by layer name, as Miryoku names them:
 * EXTRA ("Extra", Colemak-DH here) and TAP ("Tap", QWERTY without home-row
 * mods) sit above BASE (QWERTY). */

enum layout { LAYOUT_QWERTY, LAYOUT_COLEMAK, LAYOUT_TAP };

static int layer_named(const char *name) {
    for (int i = 0; i < ZMK_KEYMAP_LAYERS_LEN; i++) {
        zmk_keymap_layer_id_t id = zmk_keymap_layer_index_to_id(i);
        const char *layer_name = zmk_keymap_layer_name(id);
        if (layer_name != NULL && strcmp(layer_name, name) == 0) {
            return id;
        }
    }
    return -1;
}

static enum layout current_layout(void) {
    int tap = layer_named("Tap");
    int extra = layer_named("Extra");
    if (tap >= 0 && zmk_keymap_layer_active(tap)) {
        return LAYOUT_TAP;
    }
    if (extra >= 0 && zmk_keymap_layer_active(extra)) {
        return LAYOUT_COLEMAK;
    }
    return LAYOUT_QWERTY;
}
#endif

void sv_px(int x, int y, bool on) {
    if (x < 0 || x >= SV_WIDTH || y < 0 || y >= SV_HEIGHT) {
        return;
    }
    cbuf[PANEL_INDEX(x, y)] = on ? FOREGROUND : BACKGROUND;
}

#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_HELPER)
/* Key helper (helper.c): while it is on, it has the whole screen. Its keys
 * arrive from the &hlp behavior in ZMK's event context; the screen is drawn
 * on the display work queue; the lock keeps the two apart. */
static K_MUTEX_DEFINE(helper_lock);
static bool helper_on;
#endif

static void redraw(void) {
    if (canvas == NULL) {
        return;
    }
    lv_color_t background = BACKGROUND;
    for (int i = 0; i < PANEL_W * PANEL_H; i++) {
        cbuf[i] = background;
    }
#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_HELPER)
    k_mutex_lock(&helper_lock, K_FOREVER);
    if (helper_on) {
        sv_help_render();
    } else {
        sv_render(&state);
    }
    k_mutex_unlock(&helper_lock);
#else
    sv_render(&state);
#endif
    lv_obj_invalidate(canvas);
}

#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_HELPER)
static void helper_work_cb(struct k_work *work) {
    redraw();
}

static K_WORK_DEFINE(helper_work, helper_work_cb);

/* The helper layer sends the letter printed at each key's QWERTY position;
 * while Colemak-DH is active, type what that layout puts there instead. */
static int colemak_key(int key) {
    static const char qwerty[] = "qwertyuiop" "asdfghjkl'" "zxcvbnm,./";
    static const char colemak[] = "qwfpbjluy'" "arstgmneio" "zxcdvkh,./";
    if (current_layout() != LAYOUT_COLEMAK) {
        return key;
    }
    for (int i = 0; qwerty[i] != '\0'; i++) {
        if (qwerty[i] == key) {
            return colemak[i];
        }
    }
    return key;
}

void sv_helper_key(int key, int layer_index) {
    zmk_keymap_layer_id_t layer = zmk_keymap_layer_index_to_id(layer_index);

    k_mutex_lock(&helper_lock, K_FOREVER);
    bool was_on = helper_on;
    if (key == HLP_TOGGLE) {
        helper_on = !helper_on;
        if (helper_on) {
            sv_help_reset();
        }
    } else if (helper_on && !sv_help_input(colemak_key(key))) {
        helper_on = false;
    }
    bool now_on = helper_on;
    k_mutex_unlock(&helper_lock);

    if (now_on && !was_on) {
        zmk_keymap_layer_activate(layer);
    } else if (!now_on) {
        /* Also if the layer was somehow on without the helper. */
        zmk_keymap_layer_deactivate(layer);
    }
    k_work_submit_to_queue(zmk_display_work_q(), &helper_work);
}
#endif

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

#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_PERIPHERAL_STATUS)

/*
 * The right half's link and battery, next to this half's battery.
 *
 * ZMK v0.3 has no public "peripheral connected" call on the central, and it
 * keeps the last battery level after the link drops, so the link is read
 * from the Bluetooth stack: this half is the Bluetooth central only on the
 * split link (hosts connect to it as a peripheral, which is how ZMK's own
 * ble.c tells them apart), so a connected central-role link is the right
 * half. It is looked up fresh on every redraw, and connection callbacks
 * only trigger one, handed to the display work queue since they run on the
 * Bluetooth thread.
 */

#include <zephyr/bluetooth/conn.h>
#include <zmk/display.h>
#include <zmk/split/central.h>

static void count_split_link(struct bt_conn *conn, void *data) {
    struct bt_conn_info info;
    if (bt_conn_get_info(conn, &info) == 0 && info.role == BT_CONN_ROLE_CENTRAL &&
        info.state == BT_CONN_STATE_CONNECTED) {
        (*(int *)data)++;
    }
}

static void peer_refresh(void) {
    int links = 0;
    uint8_t level = 0;

    bt_conn_foreach(BT_CONN_TYPE_LE, count_split_link, &links);
    state.peer = true;
    state.peer_connected = links > 0;
    if (zmk_split_central_get_peripheral_battery_level(0, &level) == 0) {
        state.peer_battery = level;
    }
}

static void peer_work_cb(struct k_work *work) {
    ARG_UNUSED(work);
    peer_refresh();
    redraw();
}

/* Delayed a little so a link that is just coming up or going down has
 * settled into its new state before it is read. */
static K_WORK_DELAYABLE_DEFINE(peer_work, peer_work_cb);

static void peer_queue_redraw(void) {
    if (zmk_display_is_initialized()) {
        k_work_reschedule_for_queue(zmk_display_work_q(), &peer_work, K_MSEC(250));
    }
}

static void peer_connected(struct bt_conn *conn, uint8_t err) {
    ARG_UNUSED(conn);
    ARG_UNUSED(err);
    peer_queue_redraw();
}

static void peer_disconnected(struct bt_conn *conn, uint8_t reason) {
    ARG_UNUSED(conn);
    ARG_UNUSED(reason);
    peer_queue_redraw();
}

BT_CONN_CB_DEFINE(sv_peer_conn_cb) = {
    .connected = peer_connected,
    .disconnected = peer_disconnected,
};

struct peer_battery_state {
    uint8_t level;
};

static void peer_battery_update_cb(struct peer_battery_state battery) {
    ARG_UNUSED(battery);
    peer_refresh();
    redraw();
}

static struct peer_battery_state peer_battery_get_state(const zmk_event_t *eh) {
    const struct zmk_peripheral_battery_state_changed *ev =
        eh ? as_zmk_peripheral_battery_state_changed(eh) : NULL;
    return (struct peer_battery_state){.level = ev ? ev->state_of_charge : 0};
}

ZMK_DISPLAY_WIDGET_LISTENER(sv_peer_battery, struct peer_battery_state, peer_battery_update_cb,
                            peer_battery_get_state)
ZMK_SUBSCRIPTION(sv_peer_battery, zmk_peripheral_battery_state_changed);

#endif /* CONFIG_MIRYOKU_STRATA_PERIPHERAL_STATUS */

/* Typing layout tag (see current_layout()). */
#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_LAYOUT)
struct layout_state {
    enum layout layout;
};

static void layout_update_cb(struct layout_state layout) {
    static const char *const names[] = {"qwerty", "colemak", "tap"};
    strncpy(state.layout, names[layout.layout], sizeof(state.layout) - 1);
    redraw();
}

static struct layout_state layout_get_state(const zmk_event_t *_eh) {
    return (struct layout_state){.layout = current_layout()};
}

ZMK_DISPLAY_WIDGET_LISTENER(sv_layout, struct layout_state, layout_update_cb, layout_get_state)
ZMK_SUBSCRIPTION(sv_layout, zmk_layer_state_changed);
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
            snprintf(state.midi_lines[2], sizeof(state.midi_lines[2]), "VEL %d CH%d",
                     m->velocity, m->channel + 1);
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
#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_LAYOUT)
    sv_layout_init();
#endif
#if IS_ENABLED(CONFIG_MIRYOKU_STRATA_PERIPHERAL_STATUS)
    sv_peer_battery_init();
#endif
#if IS_ENABLED(CONFIG_ZMK_BLE_MIDI)
    sv_midi_init();
#endif
#else
    sv_link_init();
#endif

    return screen;
}
