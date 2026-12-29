/*
 * Miryoku Strata: drawing. See draw.h.
 *
 * Central half, top to bottom:
 *
 *   connection icon (USB / Bluetooth) and link status, in the top corners
 *   one circle per Bluetooth profile, the selected one filled
 *   the 魅力 (miryoku) logo
 *   battery: five cells, or a bolt while charging
 *
 * Peripheral half: link icon and status, the logo, battery.
 *
 * Integer arithmetic only: the keyboard builds without an FPU.
 */

#include <stddef.h>

#include "assets.h"
#include "draw.h"

#define OUTPUT_H 21
#define OUTPUT_INSET 0
#define ROW_OUTPUT 0
#define ROW_PROFILES (ROW_OUTPUT + OUTPUT_H + 8)
#define ROW_BATTERY (SV_HEIGHT - 12)

/* Width of the battery icon without its terminal. */
#define BATTERY_BODY 25

#define MAX_PROFILES 5

static void draw_bitmap(int x, int y, int width, int height, const uint8_t *data) {
    int stride = (width + 7) / 8;
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            if (data[row * stride + col / 8] & (0x80 >> (col % 8))) {
                sv_px(x + col, y + row, true);
            }
        }
    }
}

static void draw_icon(int x, int y, const struct sv_icon *icon) {
    draw_bitmap(x, y, icon->width, icon->height, icon->data);
}

/* Draw an icon after clearing `border` pixels around each of its pixels. */
static void draw_icon_cutout(int x, int y, const struct sv_icon *icon, int border) {
    int stride = (icon->width + 7) / 8;
    for (int row = 0; row < icon->height; row++) {
        for (int col = 0; col < icon->width; col++) {
            if (!(icon->data[row * stride + col / 8] & (0x80 >> (col % 8)))) {
                continue;
            }
            for (int dy = -border; dy <= border; dy++) {
                for (int dx = -border; dx <= border; dx++) {
                    sv_px(x + col + dx, y + row + dy, false);
                }
            }
        }
    }
    draw_icon(x, y, icon);
}

static void draw_rect(int x, int y, int width, int height) {
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            sv_px(x + col, y + row, true);
        }
    }
}

static void draw_output(const struct sv_state *state) {
    const struct sv_icon *icon = NULL;
    const struct sv_icon *status = NULL;

    if (state->peripheral) {
        icon = &sv_icon_bluetooth;
        status = state->connected ? &sv_icon_linked : &sv_icon_unlinked;
    } else if (state->output == SV_OUTPUT_USB) {
        icon = &sv_icon_usb;
        status = &sv_icon_linked;
    } else if (state->output == SV_OUTPUT_BLE) {
        icon = &sv_icon_bluetooth;
        if (!state->bonded) {
            status = &sv_icon_pairing;
        } else {
            status = state->connected ? &sv_icon_linked : &sv_icon_unlinked;
        }
    }
    if (icon == NULL) {
        return;
    }

    /* One in each top corner, centred on the row. */
    draw_icon(OUTPUT_INSET, ROW_OUTPUT + (OUTPUT_H - icon->height) / 2, icon);
    draw_icon(SV_WIDTH - OUTPUT_INSET - status->width,
              ROW_OUTPUT + (OUTPUT_H - status->height) / 2, status);
}

static void draw_profiles(const struct sv_state *state) {
    int count = state->profile_count > MAX_PROFILES ? MAX_PROFILES : state->profile_count;
    if (count <= 0) {
        return;
    }
    int size = sv_icon_profile.width;
    /* Spread evenly over the full width: the first and last circles touch
     * the sides. Five 8 px circles leave exact 7 px gaps. */
    int span = SV_WIDTH - size;

    for (int i = 0; i < count; i++) {
        int x = count > 1 ? i * span / (count - 1) : span / 2;
        draw_icon(x, ROW_PROFILES,
                  i == state->profile_index ? &sv_icon_profile_active : &sv_icon_profile);
    }
}

/*
 * The logo, centred in the band between the icons. Of the logo sizes, the
 * largest that fits the band is drawn, so each panel and half gets the
 * biggest one it has room for.
 */
static void draw_logo(int band_top, int band_bottom) {
    static const struct sv_icon *const logos[] = {
        &sv_icon_logo_tall,
        &sv_icon_logo_mid,
        &sv_icon_logo_wide,
    };
    int band = band_bottom - band_top;

    for (size_t i = 0; i < sizeof(logos) / sizeof(logos[0]); i++) {
        const struct sv_icon *logo = logos[i];
        if (logo->height <= band && logo->width <= SV_WIDTH) {
            draw_icon((SV_WIDTH - logo->width) / 2, band_top + (band - logo->height) / 2, logo);
            return;
        }
    }
}

static void draw_battery(const struct sv_state *state) {
    int x = (SV_WIDTH - sv_icon_battery.width) / 2;
    draw_icon(x, ROW_BATTERY, &sv_icon_battery);

    if (state->charging) {
        /* The bolt replaces the cells, with a clear pixel around it where it
         * meets the outline. */
        draw_icon_cutout(x + (BATTERY_BODY - sv_icon_charging.width) / 2,
                         ROW_BATTERY + (sv_icon_battery.height - sv_icon_charging.height) / 2,
                         &sv_icon_charging, 1);
        return;
    }

    /* Five cells of 20 % each; the first stays lit until the battery is
     * truly empty. */
    int level = state->battery > 100 ? 100 : state->battery;
    int cells = (level + 19) / 20;
    for (int i = 0; i < cells; i++) {
        draw_rect(x + 3 + i * 4, ROW_BATTERY + 3, 3, 6);
    }
}

void sv_render(const struct sv_state *state) {
    draw_output(state);
    draw_battery(state);

    if (state->peripheral) {
        draw_logo(ROW_OUTPUT + OUTPUT_H + 2, ROW_BATTERY - 2);
    } else {
        draw_profiles(state);
        draw_logo(ROW_PROFILES + sv_icon_profile.height + 2, ROW_BATTERY - 2);
    }
}
