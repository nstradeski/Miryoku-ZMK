/*
 * Miryoku Strata: drawing. A variant of Strata by am
 * (https://github.com/am/nice-view-strata, v0.3.0, MIT), with the 魅力
 * (miryoku) logo in place of the layer stack and the swell animation, and a
 * screen size that can be set for other panels (the Corne-ish Zen's 80x128).
 *
 * The screen is drawn as a portrait image, one bit per pixel, straight from
 * bitmap icons: nothing is scaled, rotated or smoothed on the way.
 * sv_render() calls sv_px() for the pixels it sets; the caller clears its
 * buffer first and maps portrait pixels to the panel.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Portrait size of the screen: the nice!view by default; the build sets
 * 80x128 for the Corne-ish Zen. */
#ifndef SV_WIDTH
#define SV_WIDTH 68
#endif
#ifndef SV_HEIGHT
#define SV_HEIGHT 160
#endif

enum sv_output {
    SV_OUTPUT_NONE,
    SV_OUTPUT_USB,
    SV_OUTPUT_BLE,
};

struct sv_state {
    bool peripheral;

    uint8_t battery;
    bool charging;

    /* Central: selected output. Peripheral: link to the central half. */
    enum sv_output output;
    int profile_index;
    int profile_count;
    bool connected;
    bool bonded;
};

/* Provided by the caller: set or clear one pixel of the portrait image. */
void sv_px(int x, int y, bool on);

void sv_render(const struct sv_state *state);
