/*
 * Miryoku Strata: drawing. See draw.h.
 *
 * Central half, top to bottom:
 *
 *   connection icon (USB / Bluetooth) and link status, in the top corners
 *   one circle per Bluetooth profile, the selected one filled
 *   the 魅力 (miryoku) logo, or the MIDI panel in a MIDI mode
 *   battery: percentage, with a bolt while charging; optionally the right
 *   half's too, at the right end ("--" while the right is not linked)
 *
 * Peripheral half: link icon and status, the logo, battery.
 *
 * Integer arithmetic only: the keyboard builds without an FPU.
 */

#include <stddef.h>

#include "assets.h"
#include "draw.h"

#define OUTPUT_H 21
/* Side margin of the top icons: some room on the wide Toucan panel. */
#define OUTPUT_INSET (SV_WIDTH >= 100 ? 4 : 0)
#define ROW_OUTPUT 0
#define ROW_PROFILES (ROW_OUTPUT + OUTPUT_H + 8)

/* Left half: the band between the profile row and the battery. The right
 * half has no profile row, so its logo is centred between the top icons and
 * the battery instead. */
#define BAND_TOP (ROW_PROFILES + 8 + 6)
/* Space above the battery row: more on the taller Toucan panel. */
#define BAND_BOTTOM (ROW_BATTERY - (SV_HEIGHT > 160 ? 8 : 2))
/* Battery percentage: the 5x7 font at twice its size, 14 px tall. */
#define BATTERY_SCALE 2
/* Rows kept clear at the bottom of the panel: on the Toucan the bottom ~10
 * of the 168 rows sit behind the case (beekeeb's own screen draws nothing
 * below row 158); on the Zen a small gap so the battery row isn't flush
 * with the edge. */
#define BOTTOM_HIDDEN (SV_HEIGHT - SV_VISIBLE_HEIGHT + (SV_HEIGHT <= 128 ? 3 : 0))
#define ROW_BATTERY (SV_HEIGHT - BOTTOM_HIDDEN - 7 * BATTERY_SCALE)

/* The profile circles spread over at most this width, centred. */
#define PROFILES_SPAN_MAX 76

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

static bool ink = true;

void sv_ink(bool on) {
    ink = on;
}

void sv_rect(int x, int y, int width, int height) {
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            sv_px(x + col, y + row, ink);
        }
    }
}

/* Text in the 5x7 font, each pixel drawn as a scale x scale block, glyphs one
 * (scaled) pixel apart. Characters the font lacks are drawn blank. */
int sv_text_width(const char *text, int scale) {
    int n = 0;
    while (text[n] != '\0') {
        n++;
    }
    return n > 0 ? (n * 6 - 1) * scale : 0;
}

void sv_text(int x, int y, const char *text, int scale) {
    for (; *text != '\0'; text++, x += 6 * scale) {
        unsigned char c = (unsigned char)*text;
        if (c > 127) {
            continue;
        }
        for (int row = 0; row < 8; row++) {
            uint8_t bits = sv_font[c][row];
            for (int col = 0; col < 5; col++) {
                if (bits & (0x10 >> col)) {
                    sv_rect(x + col * scale, y + row * scale, scale, scale);
                }
            }
        }
    }
}

/* Largest scale (up to max_scale) at which the text fits the screen width. */
static int fit_scale(const char *text, int max_scale) {
    int scale = max_scale;
    while (scale > 1 && sv_text_width(text, scale) > SV_WIDTH) {
        scale--;
    }
    return scale;
}

static void draw_text_centred(int y, const char *text, int scale) {
    sv_text((SV_WIDTH - sv_text_width(text, scale)) / 2, y, text, scale);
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
    /* Spread evenly over the width, inset from the sides, up to
     * PROFILES_SPAN_MAX: on the 68 px nice!view five 8 px circles leave 6 px
     * gaps and 2 px side margins; wider panels keep them together. */
    int width = SV_WIDTH - 4 < PROFILES_SPAN_MAX ? SV_WIDTH - 4 : PROFILES_SPAN_MAX;
    int left = (SV_WIDTH - width) / 2;
    int span = width - size;

    for (int i = 0; i < count; i++) {
        int x = left + (count > 1 ? i * span / (count - 1) : span / 2);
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

/* "87%", "100%": a percentage into a buffer of at least 5. */
static void format_percent(char *text, int level) {
    int n = 0;
    if (level > 100) {
        level = 100;
    }
    if (level >= 100) {
        text[n++] = '1';
    }
    if (level >= 10) {
        text[n++] = '0' + (level / 10) % 10;
    }
    text[n++] = '0' + level % 10;
    text[n++] = '%';
    text[n] = '\0';
}

/* Battery as a percentage, with the bolt in front while charging. With the
 * other half's state as well, both halves share the row: this half's on the
 * left, the right half's (or "--" while it isn't linked) on the right, at
 * the largest size that fits. */
static void draw_battery(const struct sv_state *state) {
    char own[8];
    char peer[8];
    char *text = own;
    int bolt = state->charging ? sv_icon_charging.width + 3 : 0;

    format_percent(own, state->battery);
    if (state->peer_connected) {
        format_percent(peer, state->peer_battery);
    } else {
        peer[0] = '-';
        peer[1] = '-';
        peer[2] = '\0';
    }

    /* Keep the two-sided row off the edges where the panel has room. */
    int margin = SV_WIDTH >= 100 ? 4 : 0;
    int scale = BATTERY_SCALE;
    int width = sv_text_width(text, scale) + bolt;
    int gap = 4 * scale;
    if (state->peer) {
        while (scale > 1 && bolt + sv_text_width(own, scale) + gap + sv_text_width(peer, scale) >
                                SV_WIDTH - 2 * margin) {
            scale--;
            gap = 4 * scale;
        }
        width = sv_text_width(own, scale) + bolt;
    }

    int y = ROW_BATTERY + (7 * BATTERY_SCALE - 7 * scale) / 2;
    int x = state->peer ? margin : (SV_WIDTH - width) / 2;

    if (state->charging) {
        draw_icon(x, y + (7 * scale - sv_icon_charging.height) / 2, &sv_icon_charging);
    }
    sv_text(x + bolt, y, text, scale);
    int own_end = x + bolt + sv_text_width(text, scale);
    int peer_start = SV_WIDTH;
    if (state->peer) {
        peer_start = SV_WIDTH - margin - sv_text_width(peer, scale);
        sv_text(peer_start, y, peer, scale);
    }

    /* Colemak: a small dot, centred between the two percentages, or with a
     * lone (centred) one at the right edge of the row; left out if it would
     * touch the text. */
    if (state->colemak) {
        int dot = 2 * scale;
        int dot_x = state->peer ? (own_end + peer_start - dot) / 2 : SV_WIDTH - margin - dot;
        int limit = state->peer ? peer_start - 2 : SV_WIDTH - margin;
        if (dot_x >= own_end + 2 && dot_x + dot <= limit) {
            sv_rect(dot_x, y + (7 * scale - dot) / 2, dot, dot);
        }
    }
}

/* MIDI panel: the mode as large as it fits, then up to four lines, spaced
 * as widely as the band allows. */
static void draw_midi(const struct sv_state *state, int band_top, int band_bottom) {
    int title_scale = fit_scale(state->midi_title, 3);
    int line_scale = 2;
    int lines = 0;
    while (lines < 4 && state->midi_lines[lines][0] != '\0') {
        int s = fit_scale(state->midi_lines[lines], 2);
        if (s < line_scale) {
            line_scale = s;
        }
        lines++;
    }

    int band = band_bottom - band_top;
    int title_h = 7 * title_scale;
    int gap = 3 * line_scale;
    int height;
    for (;;) {
        height = title_h + gap + lines * (7 * line_scale + gap) - gap;
        if (height <= band || gap <= 1) {
            break;
        }
        gap--;
    }
    int y = band_top + (band - height) / 2;

    draw_text_centred(y, state->midi_title, title_scale);
    y += title_h + gap;
    for (int i = 0; i < lines; i++, y += 7 * line_scale + gap) {
        draw_text_centred(y, state->midi_lines[i], line_scale);
    }
}

void sv_render(const struct sv_state *state) {
    draw_output(state);
    draw_battery(state);

    if (state->peripheral) {
        draw_logo(ROW_OUTPUT + OUTPUT_H + 2, BAND_BOTTOM);
    } else {
        draw_profiles(state);
        if (state->midi) {
            draw_midi(state, BAND_TOP, BAND_BOTTOM);
        } else {
            draw_logo(BAND_TOP, BAND_BOTTOM);
        }
    }
}
