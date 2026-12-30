/*
 * Miryoku Strata key helper: the search index, generated from the keymap by
 * cheatsheet/build.py into helper_data.c (the same data as the HTML cheat
 * sheet).
 *
 * Strings are ASCII plus the font's symbols at control codes (SV_SYM_* in
 * assets_list.h). Key positions use the cheat sheet's grid: rows 0-2 have
 * 12 columns (0 and 11 are the outer pinky keys), key = row * 12 + col; the
 * six thumbs are 36 + 0..5, left outer to right outer.
 */

#pragma once

#include <stdint.h>

#define SV_HELP_NONE 0xFF
#define SV_HELP_THUMB0 36

struct sv_help_entry {
    const char *name;   /* list line */
    const char *title;  /* detail page heading */
    const char *body;   /* detail text: paragraphs separated by '\n' */
    const char *search; /* lower-case search words */
    uint8_t layer;      /* index into sv_help_layers */
    uint8_t target;     /* the key that does it */
    uint8_t held;       /* the key holding its layer, or SV_HELP_NONE */
    uint8_t shift;      /* the Shift key to hold too, or SV_HELP_NONE */
};

extern const char *const sv_help_layers[];
extern const struct sv_help_entry sv_help_entries[];
extern const int sv_help_entry_count;
