/* GizmoOS VGA text console: a fixed 80x30 character-cell buffer with cursor,
 * line wrap, backspace and scrolling. Hardware independent; the VGA renderer
 * reads the same cells this module maintains.
 */
#ifndef GIZMO_VGATEXT_H
#define GIZMO_VGATEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VGATEXT_COLS 80
#define VGATEXT_ROWS 30

typedef struct {
    uint8_t ch;
    uint8_t attr;
} vgatext_cell_t;

typedef struct {
    vgatext_cell_t cells[VGATEXT_ROWS][VGATEXT_COLS];
    uint8_t cursor_col;
    uint8_t cursor_row;
    bool cursor_visible;
    uint8_t attr;
    uint8_t escape_state;
    uint8_t escape_arg;
} vgatext_t;

void vgatext_init(vgatext_t *t);
void vgatext_clear(vgatext_t *t);

/* Put one character, honoring CR, LF, backspace and printable bytes. Lines
 * wrap and the screen scrolls; the buffer stays bounded. */
void vgatext_putchar(vgatext_t *t, uint8_t ch);

/* Write a byte string. Returns the number of bytes consumed. */
size_t vgatext_write(vgatext_t *t, const uint8_t *data, size_t len);

/* Read a cell (row, col). Returns 0 when out of range. */
bool vgatext_get(const vgatext_t *t, uint8_t row, uint8_t col,
                 vgatext_cell_t *cell);

#endif /* GIZMO_VGATEXT_H */
