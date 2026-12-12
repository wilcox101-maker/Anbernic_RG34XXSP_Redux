#include "grid.h"
#include "font.h"
#include <string.h>

static unsigned char cells[GRID_ROWS][GRID_COLS];
static unsigned char invert[GRID_ROWS][GRID_COLS];
static unsigned char hi[GRID_ROWS][GRID_COLS];   /* drawn in the header/footer colour (help pane) */
static SDL_Color accent = { 0, 255, 255, 255 };
static SDL_Color col_text = { 255, 255, 255, 255 }, col_hf = { 255, 255, 255, 255 }, col_win = { 0, 0, 0, 255 };
static int size_h, size_f, size_w;   /* requested (grid_set_sizes) */
static int plain;                    /* this frame at Default sizes */
static int skin = GRID_SKIN_SETUP;
static char f_page[GRID_COLS + 1], f_right[GRID_COLS + 1], f_help[2 * GRID_COLS + 1], f_note[GRID_COLS + 1];
static int col_first, col_left;      /* two-column body (main menu); col_left 0 = off */
#define SETUP_CAP 21                 /* body rows inside the Setup frame */

/* Glyph atlas: 256 glyphs side by side, white on transparent, built once per renderer. */
static SDL_Texture *atlas;
static SDL_Renderer *atlas_owner;
static font_id_t atlas_font = FONT_COUNT;   /* font the atlas was built from */

/* The only non-ASCII characters the UI uses, and their CP437 codes. */
static const struct { uint32_t cp; unsigned char cp437; } box_map[] = {
    { 0x2500, 0xC4 }, /* ─ */  { 0x2502, 0xB3 }, /* │ */
    { 0x250C, 0xDA }, /* ┌ */  { 0x2510, 0xBF }, /* ┐ */
    { 0x2514, 0xC0 }, /* └ */  { 0x2518, 0xD9 }, /* ┘ */
    { 0x2593, 0xB2 }, /* ▓ */
    { 0x2550, 0xCD }, /* ═ */  { 0x2551, 0xBA }, /* ║ */
    { 0x2554, 0xC9 }, /* ╔ */  { 0x2557, 0xBB }, /* ╗ */
    { 0x255A, 0xC8 }, /* ╚ */  { 0x255D, 0xBC }, /* ╝ */
    { 0x2560, 0xCC }, /* ╠ */  { 0x2563, 0xB9 }, /* ╣ */
    { 0x255F, 0xC7 }, /* ╟ */  { 0x2562, 0xB6 }, /* ╢ */
    { 0x25BA, 0x10 }, /* ► */  { 0x2191, 0x18 }, /* ↑ */
    { 0x2193, 0x19 }, /* ↓ */  { 0x2192, 0x1A }, /* → */
    { 0x2190, 0x1B }, /* ← */
};

void grid_clear(void) {
    memset(cells, ' ', sizeof cells);
    memset(invert, 0, sizeof invert);
    memset(hi, 0, sizeof hi);
    plain = 0;
    col_left = 0;
}

void grid_set_skin(int k) { skin = k == GRID_SKIN_CLASSIC ? GRID_SKIN_CLASSIC : GRID_SKIN_SETUP; }
int grid_skin(void) { return skin; }

static void copy_str(char *d, size_t n, const char *s) {
    size_t l = s ? strlen(s) : 0;
    if (l >= n) l = n - 1;
    if (l) memcpy(d, s, l);
    d[l] = '\0';
}

void grid_set_frame_text(const char *page, const char *right, const char *help, const char *note) {
    copy_str(f_page, sizeof f_page, page);
    copy_str(f_right, sizeof f_right, right);
    copy_str(f_help, sizeof f_help, help);
    copy_str(f_note, sizeof f_note, note);
}

void grid_set_columns(int first, int left) { col_first = first; col_left = left > 0 ? left : 0; }

void grid_set_sizes(int header, int footer, int window) {
    size_h = header == 1;
    size_f = footer == 1;
    size_w = window < 0 ? 0 : window > 2 ? 2 : window;
}

void grid_set_colors(uint8_t tr, uint8_t tg, uint8_t tb, uint8_t hr, uint8_t hg, uint8_t hb,
                     uint8_t wr, uint8_t wg, uint8_t wb) {
    col_text = (SDL_Color){ tr, tg, tb, 255 };
    col_hf   = (SDL_Color){ hr, hg, hb, 255 };
    col_win  = (SDL_Color){ wr, wg, wb, 255 };
}

void grid_plain_frame(void) { plain = 1; }

/* Pixel layout of one set of sizes. */
typedef struct { int th, fh, sy, sx, cap; } layout_t;

static layout_t layout_of(int h, int f, int w) {
    layout_t L;
    L.th = FONT_H * (1 + h);
    L.fh = FONT_H * (1 + f);
    L.sy = w >= 1 ? 2 : 1;
    L.sx = w == 2 ? 2 : 1;
    int body_px = GRID_ROWS * FONT_H - L.th - L.fh - 2 * FONT_H;   /* minus the box's top and bottom */
    L.cap = body_px / (FONT_H * L.sy);
    if (L.cap > BODY_ROWS) L.cap = BODY_ROWS;
    return L;
}

static int setup_frame_on(void) { return skin == GRID_SKIN_SETUP && !size_h && !size_f && !size_w; }

int grid_body_capacity(void) { return setup_frame_on() ? SETUP_CAP : layout_of(size_h, size_f, size_w).cap; }

/* Body rows the current cells use (last non-blank or inverted body row + 1). */
static int body_used(void) {
    for (int i = BODY_ROWS - 1; i >= 0; i--)
        for (int c = 1; c < GRID_COLS - 1; c++)
            if (cells[ROW_BODY0 + i][c] != ' ' || invert[ROW_BODY0 + i][c]) return i + 1;
    return 0;
}

void grid_effective_sizes(int *header, int *footer, int *window) {
    int h = size_h, f = size_f, w = size_w;
    if (plain) h = f = w = 0;
    int used = body_used();
    while (used > layout_of(h, f, w).cap) {
        if (w > 0) w--;
        else if (f > 0) f--;
        else if (h > 0) h--;
        else break;
    }
    *header = h; *footer = f; *window = w;
}

/* Decode one UTF-8 character; returns its length (1 for invalid bytes). */
static int utf8_next(const char *s, uint32_t *cp) {
    const unsigned char *u = (const unsigned char *)s;
    if (u[0] < 0x80) { *cp = u[0]; return 1; }
    if ((u[0] & 0xE0) == 0xC0 && u[1]) { *cp = ((u[0] & 0x1F) << 6) | (u[1] & 0x3F); return 2; }
    if ((u[0] & 0xF0) == 0xE0 && u[1] && u[2]) {
        *cp = ((u[0] & 0x0F) << 12) | ((u[1] & 0x3F) << 6) | (u[2] & 0x3F); return 3;
    }
    *cp = '?'; return 1;
}

static unsigned char to_cp437(uint32_t cp) {
    if (cp >= 0x20 && cp < 0x7F) return (unsigned char)cp;
    for (size_t i = 0; i < sizeof box_map / sizeof box_map[0]; i++)
        if (box_map[i].cp == cp) return box_map[i].cp437;
    return '?';
}

static size_t utf8_len(const char *s) {
    size_t n = 0; uint32_t cp;
    while (*s) { s += utf8_next(s, &cp); n++; }
    return n;
}

void grid_puts(int col, int row, const char *s, int inverted) {
    if (row < 0 || row >= GRID_ROWS) return;
    uint32_t cp;
    while (*s && col < GRID_COLS) {
        s += utf8_next(s, &cp);
        if (col >= 0) {
            cells[row][col] = to_cp437(cp);
            invert[row][col] = (unsigned char)(inverted != 0);
        }
        col++;
    }
}

void grid_puts_right(int row, const char *s) {
    grid_puts(GRID_COLS - (int)utf8_len(s), row, s, 0);
}

void grid_invert(int row, int c0, int c1) {
    if (row < 0 || row >= GRID_ROWS) return;
    for (int c = c0 < 0 ? 0 : c0; c <= c1 && c < GRID_COLS; c++) invert[row][c] = 1;
}

void grid_highlight(int row, int c0, int c1) {
    if (row < 0 || row >= GRID_ROWS) return;
    for (int c = c0 < 0 ? 0 : c0; c <= c1 && c < GRID_COLS; c++) hi[row][c] = 1;
}

void grid_box(void) {
    cells[ROW_BOX_TOP][0] = 0xDA; cells[ROW_BOX_TOP][GRID_COLS - 1] = 0xBF;
    cells[ROW_BOX_BOT][0] = 0xC0; cells[ROW_BOX_BOT][GRID_COLS - 1] = 0xD9;
    for (int c = 1; c < GRID_COLS - 1; c++) cells[ROW_BOX_TOP][c] = cells[ROW_BOX_BOT][c] = 0xC4;
    for (int r = ROW_BOX_TOP + 1; r < ROW_BOX_BOT; r++) cells[r][0] = cells[r][GRID_COLS - 1] = 0xB3;
}

void grid_set_accent(uint8_t r, uint8_t g, uint8_t b) {
    accent.r = r; accent.g = g; accent.b = b;
}

static int build_atlas(SDL_Renderer *ren) {
    if (atlas && atlas_owner == ren && atlas_font == font_current()) return 0;
    if (atlas) SDL_DestroyTexture(atlas);
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 256 * FONT_W, FONT_H, 32, SDL_PIXELFORMAT_RGBA32);
    if (!s) return -1;
    SDL_LockSurface(s);
    for (int g = 0; g < 256; g++) {
        const uint8_t *glyph = font_glyph((unsigned char)g);
        for (int y = 0; y < FONT_H; y++) {
            Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch) + g * FONT_W;
            for (int x = 0; x < FONT_W; x++)
                row[x] = (glyph[y] & (0x80 >> x)) ? SDL_MapRGBA(s->format, 255, 255, 255, 255)
                                                  : SDL_MapRGBA(s->format, 0, 0, 0, 0);
        }
    }
    SDL_UnlockSurface(s);
    atlas = SDL_CreateTextureFromSurface(ren, s);
    SDL_FreeSurface(s);
    if (!atlas) return -1;
    SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND);
    atlas_owner = ren;
    atlas_font = font_current();
    return 0;
}

static void glyph(SDL_Renderer *ren, unsigned char ch, int x, int y, int w, int h, SDL_Color c) {
    if (ch == ' ') return;
    SDL_SetTextureColorMod(atlas, c.r, c.g, c.b);
    SDL_Rect src = { ch * FONT_W, 0, FONT_W, FONT_H };
    SDL_Rect dst = { x, y, w, h };
    SDL_RenderCopy(ren, atlas, &src, &dst);
}

static void bar(SDL_Renderer *ren, int x, int y, int w, int h) {
    SDL_SetRenderDrawColor(ren, accent.r, accent.g, accent.b, 255);
    SDL_Rect r = { x, y, w, h };
    SDL_RenderFillRect(ren, &r);
}

/* One full-width row (title, box edges, help) at height h, starting at pixel y. */
static void plain_row(SDL_Renderer *ren, int r, int y, int h, SDL_Color c) {
    static const SDL_Color black = { 0, 0, 0, 255 };
    for (int col = 0; col < GRID_COLS; col++) {
        if (invert[r][col]) bar(ren, col * FONT_W, y, FONT_W, h);
        glyph(ren, cells[r][col], col * FONT_W, y, FONT_W, h, invert[r][col] ? black : c);
    }
}

static int present_setup(SDL_Renderer *ren);

void grid_present(SDL_Renderer *ren) {
    static const SDL_Color black = { 0, 0, 0, 255 };
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (build_atlas(ren) != 0) return;
    if (!plain && setup_frame_on() && present_setup(ren) == 0) return;

    int h, f, w;
    grid_effective_sizes(&h, &f, &w);
    layout_t L = layout_of(h, f, w);
    const int H = GRID_ROWS * FONT_H, W = GRID_COLS * FONT_W;

    if (plain) {
        /* Pop-up: every row at Default, title and help rows in the header/footer colour. */
        if (skin == GRID_SKIN_SETUP) {   /* on the Setup Utility's background, not black */
            SDL_SetRenderDrawColor(ren, col_win.r, col_win.g, col_win.b, 255);
            SDL_RenderClear(ren);
        }
        for (int r = 0; r < GRID_ROWS; r++)
            plain_row(ren, r, r * FONT_H, FONT_H, (r == ROW_TITLE || r == ROW_HELP) ? col_hf : col_text);
        return;
    }

    int top = L.th, bot = H - L.fh - FONT_H;           /* pixel rows of the box's top and bottom edges */
    int rh = FONT_H * L.sy, cw = FONT_W * L.sx;

    /* Window background inside the box. */
    SDL_SetRenderDrawColor(ren, col_win.r, col_win.g, col_win.b, 255);
    SDL_Rect inside = { FONT_W, top + FONT_H, W - 2 * FONT_W, bot - top - FONT_H };
    SDL_RenderFillRect(ren, &inside);

    plain_row(ren, ROW_TITLE, 0, L.th, col_hf);
    plain_row(ren, ROW_BOX_TOP, top, FONT_H, col_text);
    plain_row(ren, ROW_BOX_BOT, bot, FONT_H, col_text);
    plain_row(ren, ROW_HELP, H - L.fh, L.fh, col_hf);

    /* Box sides: each visible row's own edge cells (a screen may mark them), at the row's height;
       below the last row, plain edge glyphs down to the box bottom. */
    for (int i = 0; i < L.cap; i++) {
        int r = ROW_BODY0 + i, y = top + FONT_H + i * rh;
        for (int k = 0; k < 2; k++) {
            int c = k ? GRID_COLS - 1 : 0, x = k ? W - FONT_W : 0;
            if (invert[r][c]) bar(ren, x, y, FONT_W, rh);
            glyph(ren, cells[r][c], x, y, FONT_W, rh, invert[r][c] ? black : hi[r][c] ? col_hf : col_text);
        }
    }
    for (int y = top + FONT_H + L.cap * rh; y < bot; y += FONT_H) {
        int gh = bot - y < FONT_H ? bot - y : FONT_H;
        glyph(ren, 0xB3, 0, y, FONT_W, gh, col_text);
        glyph(ren, 0xB3, W - FONT_W, y, FONT_W, gh, col_text);
    }

    /* Body cells 1..88 of each visible row, scaled; Largest clips at the right edge. */
    for (int i = 0; i < L.cap; i++) {
        int r = ROW_BODY0 + i, y = top + FONT_H + i * rh;
        for (int c = 1; c < GRID_COLS - 1; c++) {
            int x = FONT_W + (c - 1) * cw;
            if (x + cw > W - FONT_W) break;
            if (invert[r][c]) bar(ren, x, y, cw, rh);
            glyph(ren, cells[r][c], x, y, cw, rh, invert[r][c] ? black : hi[r][c] ? col_hf : col_text);
        }
    }
}

static size_t put_utf8(char *buf, size_t len, size_t at, unsigned char cp437) {
    uint32_t cp = cp437;
    for (size_t i = 0; i < sizeof box_map / sizeof box_map[0]; i++)
        if (box_map[i].cp437 == cp437) cp = box_map[i].cp;
    char tmp[3]; size_t n;
    if (cp < 0x80) { tmp[0] = (char)cp; n = 1; }
    else { tmp[0] = (char)(0xE0 | (cp >> 12)); tmp[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
           tmp[2] = (char)(0x80 | (cp & 0x3F)); n = 3; }
    if (at + n < len) memcpy(buf + at, tmp, n);
    return at + n;
}

size_t grid_dump(char *buf, size_t len) {
    size_t at = 0;
    for (int r = 0; r < GRID_ROWS; r++) {
        int marked = 0;
        for (int c = 0; c < GRID_COLS; c++) {
            unsigned char ch = cells[r][c];
            /* Spec convention: the selected row starts with "▓▓". */
            if (invert[r][c] && ch == ' ' && marked < 2) { ch = 0xB2; marked++; }
            at = put_utf8(buf, len, at, ch);
        }
        if (at + 1 < len) buf[at] = '\n';
        at++;
    }
    if (len) buf[at < len ? at : len - 1] = '\0';
    return at;
}

/* ---- Setup Utility frame ----------------------------------------------------------------------
 * Rows (16 px each): 0 ╔═╗ · 1 title · 2 ╠═╣ · body · ╟─╢ · legend (2 rows) · ╟─╢ · note · ╚═╝.
 * A screen whose body needs more rows first loses the note, then gets a one-row legend; past that
 * the classic box is drawn (returns -1). */

static void put_glyph(SDL_Renderer *ren, unsigned char ch, int col, int row, SDL_Color c) {
    glyph(ren, ch, col * FONT_W, row * FONT_H, FONT_W, FONT_H, c);
}

static int put_text(SDL_Renderer *ren, int col, int row, const char *s, int max_col, SDL_Color c) {
    uint32_t cp;
    while (*s && col <= max_col) {
        s += utf8_next(s, &cp);
        put_glyph(ren, to_cp437(cp), col++, row, c);
    }
    return col;
}

static void hline(SDL_Renderer *ren, int row, unsigned char l, unsigned char m, unsigned char r, SDL_Color c) {
    put_glyph(ren, l, 0, row, c);
    for (int x = 1; x < GRID_COLS - 1; x++) put_glyph(ren, m, x, row, c);
    put_glyph(ren, r, GRID_COLS - 1, row, c);
}

/* Text on the selection bar: black on a light bar, white on a dark one. */
static SDL_Color bar_text(void) {
    int lum = (accent.r * 299 + accent.g * 587 + accent.b * 114) / 1000;
    SDL_Color c = { 0, 0, 0, 255 };
    if (lum < 128) c.r = c.g = c.b = 255;
    return c;
}

/* One body row of cells [c0, c1] drawn at grid position (dcol, drow). A row inverted across the
   whole body (a list selection) gets a bar only behind its text, as in the BIOS menu. */
static void body_row(SDL_Renderer *ren, int r, int c0, int c1, int dcol, int drow) {
    int full = 1, first = -1, last = -1;
    for (int c = 1; c < GRID_COLS - 1; c++) if (!invert[r][c]) { full = 0; break; }
    for (int c = c0; c <= c1; c++) if (cells[r][c] != ' ') { if (first < 0) first = c; last = c; }
    SDL_Color bt = bar_text();
    for (int c = c0; c <= c1; c++) {
        int inv = invert[r][c];
        if (full) inv = first >= 0 && c >= first - 1 && c <= last + 1;
        int x = (dcol + c - c0) * FONT_W, y = drow * FONT_H;
        if (inv) bar(ren, x, y, FONT_W, FONT_H);
        glyph(ren, cells[r][c], x, y, FONT_W, FONT_H, inv ? bt : hi[r][c] ? col_hf : col_text);
    }
}

static int present_setup(SDL_Renderer *ren) {
    const int W = GRID_COLS * FONT_W, H = GRID_ROWS * FONT_H;
    int used = body_used();
    int legend_rows = 2, note_on = 1;
    if (used > SETUP_CAP) note_on = 0;
    if (used > SETUP_CAP + 2) legend_rows = 1;
    if (used > SETUP_CAP + 3) return -1;
    /* rows: 0 top, 1 title, 2 sep, body 3.., sep, legend, [sep, note], bottom (row 29) */
    int bottom = GRID_ROWS - 1;
    int note_row = note_on ? bottom - 1 : -1;
    int sep2 = note_on ? bottom - 2 : -1;
    int legend0 = (note_on ? sep2 : bottom) - legend_rows;
    int sep1 = legend0 - 1;
    int body0 = 3, cap = sep1 - body0;

    SDL_SetRenderDrawColor(ren, col_win.r, col_win.g, col_win.b, 255);
    SDL_Rect all = { 0, 0, W, H };
    SDL_RenderFillRect(ren, &all);

    SDL_Color fc = col_hf;   /* frame, title, legend keys */
    hline(ren, 0, 0xC9, 0xCD, 0xBB, fc);
    hline(ren, 2, 0xCC, 0xCD, 0xB9, fc);
    hline(ren, sep1, 0xC7, 0xC4, 0xB6, fc);
    if (note_on) hline(ren, sep2, 0xC7, 0xC4, 0xB6, fc);
    hline(ren, bottom, 0xC8, 0xCD, 0xBC, fc);
    for (int r = 1; r < bottom; r++) {
        if (r == 2 || r == sep1 || r == sep2) continue;
        put_glyph(ren, 0xBA, 0, r, fc);
        put_glyph(ren, 0xBA, GRID_COLS - 1, r, fc);
    }

    /* Title: centred "RG34XXSP Redux Setup Utility  -  <page>", status on the right. */
    char title[2 * GRID_COLS];
    snprintf(title, sizeof title, "RG34XXSP Redux Setup Utility  -  %s", f_page);
    int rlen = (int)utf8_len(f_right), tlen = (int)utf8_len(title);
    int tcol = (GRID_COLS - tlen) / 2;
    int rcol = GRID_COLS - 2 - rlen;
    if (tcol + tlen + 1 > rcol) tcol = 2;
    put_text(ren, tcol, 1, title, rcol - 2, fc);
    put_text(ren, rcol, 1, f_right, GRID_COLS - 2, col_text);

    /* Body: one column, or two with a divider (main menu). */
    if (col_left > 0) {
        const int mid = GRID_COLS / 2;
        for (int i = 0; i < cap; i++) put_glyph(ren, 0xB3, mid, body0 + i, fc);
        for (int i = 0; i < BODY_ROWS; i++) {
            int r = ROW_BODY0 + i;
            if (i < col_first) { if (i < cap) body_row(ren, r, 1, mid - 1, 1, body0 + i); continue; }
            int k = i - col_first;
            if (k < col_left) { if (col_first + k < cap) body_row(ren, r, 1, mid - 2, 1, body0 + col_first + k); }
            else if (col_first + k - col_left < cap)
                body_row(ren, r, 1, mid - 3, mid + 1, body0 + col_first + k - col_left);
        }
    } else {
        for (int i = 0; i < cap && i < BODY_ROWS; i++) body_row(ren, ROW_BODY0 + i, 1, GRID_COLS - 2, 1, body0 + i);
    }

    /* Legend: "A:Open  B:Back ..." as "A : Open" in columns, filled top to bottom. */
    char help[sizeof f_help];
    copy_str(help, sizeof help, f_help);
    char *tok[16]; int n = 0;
    for (char *p = help; *p && n < 16; ) {
        while (*p == ' ') p++;
        if (!*p) break;
        tok[n++] = p;
        char *e = strstr(p, "  ");
        if (!e) break;
        *e = '\0'; p = e + 2;
    }
    if (n > 0) {
        int cols = (n + legend_rows - 1) / legend_rows, cw = (GRID_COLS - 4) / cols;
        for (int i = 0; i < n; i++) {
            int col = 2 + (i / legend_rows) * cw, row = legend0 + i % legend_rows;
            char *colon = strchr(tok[i], ':');
            if (colon && colon != tok[i]) {
                *colon = '\0';
                int x = put_text(ren, col, row, tok[i], col + cw - 2, fc);
                x = put_text(ren, x, row, " : ", col + cw - 2, col_text);
                put_text(ren, x, row, colon + 1, col + cw - 2, col_text);
            } else put_text(ren, col, row, tok[i], col + cw - 2, col_text);
        }
    }
    if (note_on && f_note[0]) {
        int len = (int)utf8_len(f_note);
        put_text(ren, len < GRID_COLS - 4 ? (GRID_COLS - len) / 2 : 2, note_row, f_note, GRID_COLS - 3, col_text);
    }
    return 0;
}
