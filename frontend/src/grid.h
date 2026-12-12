#ifndef REDUX_GRID_H
#define REDUX_GRID_H

#include <SDL.h>
#include <stddef.h>
#include <stdint.h>

/* 90 x 30 character cells, 8 x 16 pixels each = 720 x 480. */
#define GRID_COLS 90
#define GRID_ROWS 30
#define FONT_W 8
#define FONT_H 16

/* Box layout used by every screen (docs/ui-spec.md section 2). */
#define ROW_TITLE   0
#define ROW_BOX_TOP 1
#define ROW_BODY0   2   /* first of 26 body rows */
#define BODY_ROWS   26
#define ROW_BOX_BOT 28
#define ROW_HELP    29

void grid_clear(void);

/* Write a UTF-8 string. ASCII and the box/shade characters the spec uses
 * (┌ ┐ └ ┘ ─ │ ▓) are mapped to CP437; anything else becomes '?'. Clipped at the edge. */
void grid_puts(int col, int row, const char *utf8, int inverted);

/* Same, but right-aligned so the last character lands in column GRID_COLS-1. */
void grid_puts_right(int row, const char *utf8);

/* Mark cells [c0, c1] of a row as inverted (accent bar, black text). */
void grid_invert(int row, int c0, int c1);

/* Draw cells [c0, c1] of a row in the header/footer colour (Item Help pane headings). grid_clear resets. */
void grid_highlight(int row, int c0, int c1);

/* Draw the standard screen box on rows ROW_BOX_TOP..ROW_BOX_BOT. */
void grid_box(void);

/* Accent colour for the selection bar. Default BIOS cyan (0, 255, 255). */
void grid_set_accent(uint8_t r, uint8_t g, uint8_t b);

/* Settings > UI sizes (uistyle.h): header and footer 0 Default / 1 Large (twice as tall); window
 * 0 Default / 1 Large (twice as tall) / 2 Largest (twice as tall and wide). The grid stays 90 x 30
 * for the code and the tests; only grid_present scales. Each frame falls back to the largest sizes
 * the screen's body content fits (window first, then footer, then header). */
void grid_set_sizes(int header, int footer, int window);

/* Menu text (body and box), header/footer text, and the window (box interior) background. */
void grid_set_colors(uint8_t tr, uint8_t tg, uint8_t tb, uint8_t hr, uint8_t hg, uint8_t hb,
                     uint8_t wr, uint8_t wg, uint8_t wb);

/* Body rows visible at the chosen sizes (26 at Default). Lists size their window from it. */
int grid_body_capacity(void);

/* This frame is drawn at Default sizes (pop-up windows that cover the whole grid).
 * grid_clear ends it. */
void grid_plain_frame(void);

/* Sizes grid_present will use for the current cells, after the fallback (tests). */
void grid_effective_sizes(int *header, int *footer, int *window);

/* ---- Setup Utility frame (the main menu's look, ReduxOS brand menu-main.png; the owner 2026-12-11) ----
 * Render-time only: the 90 x 30 cells and grid_dump stay as above, so the F0 mock-up text tests
 * are unchanged. In the Setup frame grid_present draws a double-line frame, the centred
 * "RG34XXSP Redux Setup Utility - <page>" title, the body, a two-row key legend and a note line.
 * Header/footer/window sizes other than Default draw the classic box. */
#define GRID_SKIN_CLASSIC 0
#define GRID_SKIN_SETUP   1
void grid_set_skin(int skin);
int  grid_skin(void);
/* Texts for the frame, set by the screen each frame (grid_clear does not reset them):
 * page = breadcrumb or version, right = status (battery, clock), help = "A:Open  B:Back ..." legend,
 * note = one line under the legend (may be NULL). */
void grid_set_frame_text(const char *page, const char *right, const char *help, const char *note);
/* Two-column body (main menu): body rows [first, first+left) on the left, the rest on the right.
 * left = 0 turns it off. grid_clear resets it. */
void grid_set_columns(int first, int left);
/* Body rows the Setup frame shows (21), or grid_body_capacity() when it draws the classic box. */

/* Render all cells. Glyphs are cached in one texture per renderer. */
void grid_present(SDL_Renderer *ren);

/* Text dump of the grid for tests: GRID_ROWS lines of UTF-8, each ending in '\n'.
 * A selected row shows its first two inverted cells as "▓▓", the spec's mock-up
 * convention. Returns bytes written (excluding the terminating NUL). */
size_t grid_dump(char *buf, size_t len);

#endif
