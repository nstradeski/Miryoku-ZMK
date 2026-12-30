/*
 * Miryoku Strata key helper. See helper.h.
 *
 * Two pages:
 *
 *   list    a search bar (inverted) with the match count, the matches one
 *           per row with the selected one inverted, and a key hint
 *   detail  the action's name, a drawing of all 42 keys with the ones to
 *           press filled (numbered in order where they're big enough), and
 *           the description, which scrolls
 *
 * Sizes follow the panel: the Toucan's 144 px fits whole names and layer
 * tags; the 68 px nice!view and 80 px Zen show what fits.
 */

#include <stdint.h>
#include <string.h>

#include "draw.h"
#include "helper.h"
#include "assets_list.h"
#include "helper_data.h"

#define W SV_WIDTH
#define H SV_VISIBLE_HEIGHT
#define CHAR_W 6
#define ROW_H 10
#define BAR_H 11
#define HINT_H 10
#define WIDE (W >= 120)

#define QUERY_MAX 20
#define RESULTS_MAX 256

enum page { PAGE_LIST, PAGE_DETAIL };

static enum page page;
static char query[QUERY_MAX + 1];
static int query_len;
static uint16_t results[RESULTS_MAX];
static int result_count;
static int selected;
static int list_top;
static int detail_scroll;

/* ---- search ---------------------------------------------------------- */

static char lower(char c) {
    return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

/* Does `text` contain the n characters at `word`, ignoring case? */
static bool contains(const char *text, const char *word, int n) {
    for (; *text != '\0'; text++) {
        int i = 0;
        while (i < n && text[i] != '\0' && lower(text[i]) == lower(word[i])) {
            i++;
        }
        if (i == n) {
            return true;
        }
    }
    return false;
}

/* Every space-separated word of the query appears in the entry's search
 * words (or its name). */
static bool matches(const struct sv_help_entry *e) {
    const char *q = query;
    while (*q != '\0') {
        while (*q == ' ') {
            q++;
        }
        int n = 0;
        while (q[n] != '\0' && q[n] != ' ') {
            n++;
        }
        if (n > 0 && !contains(e->search, q, n) && !contains(e->name, q, n)) {
            return false;
        }
        q += n;
    }
    return true;
}

/* How well an entry's name fits the query: 0 the name starts with it,
 * 1 the name contains it, 2 only the search words do. */
static int rank(const struct sv_help_entry *e) {
    bool prefix = true;
    for (int i = 0; i < query_len && prefix; i++) {
        prefix = e->name[i] != '\0' && lower(e->name[i]) == lower(query[i]);
    }
    if (prefix) {
        return 0;
    }
    return contains(e->name, query, query_len) ? 1 : 2;
}

/* Matches best rank first, in keymap order within a rank. */
static void search(void) {
    result_count = 0;
    int passes = query_len > 0 ? 3 : 1;
    for (int pass = 0; pass < passes; pass++) {
        for (int i = 0; i < sv_help_entry_count && result_count < RESULTS_MAX; i++) {
            const struct sv_help_entry *e = &sv_help_entries[i];
            if (matches(e) && (passes == 1 || rank(e) == pass)) {
                results[result_count++] = i;
            }
        }
    }
    selected = 0;
    list_top = 0;
}

/* ---- input ----------------------------------------------------------- */

static int list_rows(void) {
    return (H - BAR_H - 2 - HINT_H) / ROW_H;
}

static void keep_selection_visible(void) {
    int rows = list_rows();
    if (selected < list_top) {
        list_top = selected;
    } else if (selected >= list_top + rows) {
        list_top = selected - rows + 1;
    }
}

static int detail_lines_total(void);
static int detail_lines_visible(void);

void sv_help_reset(void) {
    page = PAGE_LIST;
    query[0] = '\0';
    query_len = 0;
    detail_scroll = 0;
    search();
}

bool sv_help_input(int key) {
    if (page == PAGE_DETAIL) {
        int max_scroll = detail_lines_total() - detail_lines_visible();
        switch (key) {
        case SV_HELP_KEY_UP:
            if (detail_scroll > 0) {
                detail_scroll--;
            }
            break;
        case SV_HELP_KEY_DOWN:
            if (detail_scroll < max_scroll) {
                detail_scroll++;
            }
            break;
        case SV_HELP_KEY_ESC:
        case SV_HELP_KEY_BKSP:
        case SV_HELP_KEY_ENTER:
            page = PAGE_LIST;
            break;
        default:
            break;
        }
        return true;
    }

    switch (key) {
    case SV_HELP_KEY_UP:
        if (selected > 0) {
            selected--;
        }
        break;
    case SV_HELP_KEY_DOWN:
        if (selected < result_count - 1) {
            selected++;
        }
        break;
    case SV_HELP_KEY_ENTER:
        if (result_count > 0) {
            page = PAGE_DETAIL;
            detail_scroll = 0;
        }
        break;
    case SV_HELP_KEY_BKSP:
        if (query_len > 0) {
            query[--query_len] = '\0';
            search();
        }
        break;
    case SV_HELP_KEY_ESC:
        if (query_len == 0) {
            return false;
        }
        query_len = 0;
        query[0] = '\0';
        search();
        break;
    default:
        if (key >= ' ' && key < 127 && query_len < QUERY_MAX &&
            !(key == ' ' && (query_len == 0 || query[query_len - 1] == ' '))) {
            query[query_len++] = (char)key;
            query[query_len] = '\0';
            search();
        }
        break;
    }
    keep_selection_visible();
    return true;
}

/* ---- drawing helpers ------------------------------------------------- */

/* Draw at most `max_chars` characters of `text`. */
static void text_clipped(int x, int y, const char *text, int max_chars) {
    char buf[64];
    int n = 0;
    while (n < max_chars && n < (int)sizeof(buf) - 1 && text[n] != '\0') {
        buf[n] = text[n];
        n++;
    }
    buf[n] = '\0';
    sv_text(x, y, buf, 1);
}

static void box(int x, int y, int w, int h) {
    sv_rect(x, y, w, 1);
    sv_rect(x, y + h - 1, w, 1);
    sv_rect(x, y, 1, h);
    sv_rect(x + w - 1, y, 1, h);
}

/* ---- list page ------------------------------------------------------- */

static void render_list(void) {
    char count[8];
    int n = result_count, len = 0;
    char digits[8];
    do {
        digits[len++] = '0' + n % 10;
        n /= 10;
    } while (n > 0);
    for (int i = 0; i < len; i++) {
        count[i] = digits[len - 1 - i];
    }
    count[len] = '\0';

    /* Search bar: "> query_" with the match count on the right. */
    sv_rect(0, 0, W, BAR_H);
    sv_ink(false);
    sv_text(2, 2, ">", 1);
    int room = (W - 2 - sv_text_width(count, 1) - 4 - 9) / CHAR_W - 1;
    const char *shown = query_len > room ? query + (query_len - room) : query;
    sv_text(9, 2, shown, 1);
    int cursor_x = 9 + (int)strlen(shown) * CHAR_W;
    sv_rect(cursor_x, 2, 5, 7);
    sv_text(W - 2 - sv_text_width(count, 1), 2, count, 1);
    sv_ink(true);

    int y = BAR_H + 3;
    int rows = list_rows();
    if (result_count == 0) {
        sv_text(2, y + 1, WIDE ? "No matches" : "None", 1);
    }
    for (int r = 0; r < rows && list_top + r < result_count; r++, y += ROW_H) {
        int index = list_top + r;
        const struct sv_help_entry *e = &sv_help_entries[results[index]];
        const char *layer = WIDE ? sv_help_layers[e->layer] : NULL;
        int chars = (W - 4) / CHAR_W;
        if (layer != NULL) {
            chars -= (int)strlen(layer) + 1;
        }
        if (index == selected) {
            sv_rect(0, y - 1, W, ROW_H);
            sv_ink(false);
        }
        text_clipped(2, y, e->name, chars);
        if (layer != NULL) {
            sv_text(W - 2 - sv_text_width(layer, 1), y, layer, 1);
        }
        sv_ink(true);
    }

    const char *hint = WIDE ? SV_SYM_UP SV_SYM_DOWN " pick " SV_SYM_ENTER " open Esc quit"
                            : SV_SYM_UP SV_SYM_DOWN " " SV_SYM_ENTER " Esc";
    sv_text((W - sv_text_width(hint, 1)) / 2, H - HINT_H + 1, hint, 1);
}

/* ---- detail page ----------------------------------------------------- */

#define BODY_COLS ((W - 2 - 4) / CHAR_W)

static const struct sv_help_entry *current(void) {
    return &sv_help_entries[results[selected]];
}

/* Word-wrap the body to BODY_COLS; calls `line` for each output line (or
 * just counts them when it is NULL). Returns the number of lines. */
static int wrap(const char *body, void (*line)(int n, const char *s, int len, void *ctx),
                void *ctx) {
    int count = 0;
    const char *p = body;
    while (*p != '\0') {
        const char *end = p;
        while (*end != '\0' && *end != '\n') {
            end++;
        }
        /* One paragraph: break at the last space that fits. */
        while (p < end) {
            int len = (int)(end - p);
            if (len > BODY_COLS) {
                len = BODY_COLS;
                int space = len;
                while (space > 0 && p[space] != ' ') {
                    space--;
                }
                if (space > 0) {
                    len = space;
                }
            }
            if (line != NULL) {
                line(count, p, len, ctx);
            }
            count++;
            p += len;
            while (p < end && *p == ' ') {
                p++;
            }
        }
        if (*end == '\n') {
            end++;
        }
        p = end;
    }
    return count;
}

struct body_draw {
    int top;
    int first;
    int visible;
};

static void draw_body_line(int n, const char *s, int len, void *ctx) {
    struct body_draw *d = ctx;
    if (n < d->first || n >= d->first + d->visible) {
        return;
    }
    char buf[64];
    if (len > (int)sizeof(buf) - 1) {
        len = sizeof(buf) - 1;
    }
    memcpy(buf, s, len);
    buf[len] = '\0';
    sv_text(2, d->top + (n - d->first) * ROW_H, buf, 1);
}

/* Keyboard drawing geometry. */
#define KEY_GAP (WIDE ? 2 : 1)
#define KEY_SIZE ((W - 4) / 12 - KEY_GAP)
#define KEY_STEP (KEY_SIZE + KEY_GAP)
#define BOARD_X ((W - 12 * KEY_STEP) / 2)

static int title_scale(const char *title) {
    return sv_text_width(title, 2) <= W - 4 ? 2 : 1;
}

static int board_top(void) {
    return 2 + 8 * title_scale(current()->title) + 3;
}

static int body_top(void) {
    return board_top() + 4 * KEY_STEP + KEY_GAP + 4;
}

static int detail_lines_visible(void) {
    return (H - body_top()) / ROW_H;
}

static int detail_lines_total(void) {
    return wrap(current()->body, NULL, NULL);
}

static void key_xy(int key, int *x, int *y) {
    int top = board_top();
    if (key >= SV_HELP_THUMB0) {
        int col = 3 + (key - SV_HELP_THUMB0);
        *x = BOARD_X + col * KEY_STEP + (col >= 6 ? KEY_GAP : 0);
        *y = top + 3 * KEY_STEP + KEY_GAP;
    } else {
        int col = key % 12;
        *x = BOARD_X + col * KEY_STEP + (col >= 6 ? KEY_GAP : 0);
        *y = top + (key / 12) * KEY_STEP;
    }
}

static void draw_board(const struct sv_help_entry *e) {
    /* Step numbers, in the order the description gives them. */
    int step = 1;
    int held_step = e->held != SV_HELP_NONE ? step++ : 0;
    int shift_step = e->shift != SV_HELP_NONE ? step++ : 0;
    int target_step = step > 1 ? step : 0;

    for (int key = 0; key < SV_HELP_THUMB0 + 6; key++) {
        int x, y, number = 0;
        key_xy(key, &x, &y);
        if (key == e->target) {
            number = target_step ? target_step : -1;
        } else if (key == e->held) {
            number = held_step;
        } else if (key == e->shift) {
            number = shift_step;
        }
        if (number == 0) {
            box(x, y, KEY_SIZE, KEY_SIZE);
            continue;
        }
        sv_rect(x, y, KEY_SIZE, KEY_SIZE);
        if (number > 0 && KEY_SIZE >= 9) {
            char digit[2] = {(char)('0' + number), '\0'};
            sv_ink(false);
            sv_text(x + (KEY_SIZE - 5) / 2, y + (KEY_SIZE - 7) / 2, digit, 1);
            sv_ink(true);
        }
    }
}

static void render_detail(void) {
    const struct sv_help_entry *e = current();
    int scale = title_scale(e->title);
    int max_chars = (W - 4) / (CHAR_W * scale);
    char title[32];
    int n = 0;
    while (n < max_chars && n < (int)sizeof(title) - 1 && e->title[n] != '\0') {
        title[n] = e->title[n];
        n++;
    }
    title[n] = '\0';
    sv_text((W - sv_text_width(title, scale)) / 2, 2, title, scale);

    draw_board(e);

    struct body_draw d = {
        .top = body_top(),
        .first = detail_scroll,
        .visible = detail_lines_visible(),
    };
    int total = wrap(e->body, draw_body_line, &d);

    /* Scroll bar when the text doesn't fit. */
    if (total > d.visible && d.visible > 0) {
        int track = H - d.top - 1;
        int bar = track * d.visible / total;
        if (bar < 4) {
            bar = 4;
        }
        int y = d.top + (track - bar) * detail_scroll / (total - d.visible);
        sv_rect(W - 2, y, 2, bar);
    }
}

void sv_help_render(void) {
    sv_ink(true);
    if (page == PAGE_DETAIL && result_count > 0) {
        render_detail();
    } else {
        render_list();
    }
}
