/* GizmoOS VGA text console implementation. See vgatext.h. */
#include "vgatext.h"

#include <string.h>

void vgatext_init(vgatext_t *t)
{
    memset(t, 0, sizeof *t);
    t->cursor_visible = true;
    vgatext_clear(t);
}

void vgatext_clear(vgatext_t *t)
{
    for (uint8_t row = 0; row < VGATEXT_ROWS; row++)
        for (uint8_t col = 0; col < VGATEXT_COLS; col++)
            t->cells[row][col].ch = ' ';
    t->cursor_col = 0;
    t->cursor_row = 0;
}

static void scroll_up(vgatext_t *t)
{
    for (uint8_t row = 0; row < VGATEXT_ROWS - 1; row++)
        memcpy(t->cells[row], t->cells[row + 1], sizeof t->cells[0]);
    for (uint8_t col = 0; col < VGATEXT_COLS; col++)
    {
        t->cells[VGATEXT_ROWS - 1][col].ch = ' ';
        t->cells[VGATEXT_ROWS - 1][col].attr = t->attr;
    }
}

static void newline(vgatext_t *t)
{
    t->cursor_col = 0;
    if (t->cursor_row + 1 >= VGATEXT_ROWS)
    {
        scroll_up(t);
        t->cursor_row = VGATEXT_ROWS - 1;
    }
    else
        t->cursor_row++;
}

void vgatext_putchar(vgatext_t *t, uint8_t ch)
{
    /* Bounded subset: the native shell emits ESC[2J and ESC[H. */
    if (ch == 27) { t->escape_state = 1; t->escape_arg = 0; return; }
    if (t->escape_state == 1) {
        t->escape_state = ch == '[' ? 2 : 0;
        return;
    }
    if (t->escape_state == 2) {
        if (ch >= '0' && ch <= '9') {
            t->escape_arg = t->escape_arg < 25 ? (uint8_t)(t->escape_arg * 10 + ch - '0') : 255;
            return;
        }
        if (ch == 'J' && t->escape_arg == 2) vgatext_clear(t);
        if (ch == 'H' && t->escape_arg == 0) t->cursor_col = t->cursor_row = 0;
        t->escape_state = 0;
        return;
    }
    switch (ch)
    {
    case '\r':
        t->cursor_col = 0;
        return;
    case '\n':
        newline(t);
        return;
    case 0x08: /* backspace */
    case 0x7F:
        if (t->cursor_col > 0)
            t->cursor_col--;
        else if (t->cursor_row > 0)
        {
            t->cursor_row--;
            t->cursor_col = VGATEXT_COLS - 1;
        }
        t->cells[t->cursor_row][t->cursor_col].ch = ' ';
        return;
    default:
        if (ch < 32 || ch > 126) return;
        t->cells[t->cursor_row][t->cursor_col].ch = ch;
        t->cells[t->cursor_row][t->cursor_col].attr = t->attr;
        if (t->cursor_col + 1 >= VGATEXT_COLS)
            newline(t);
        else
            t->cursor_col++;
        return;
    }
}

size_t vgatext_write(vgatext_t *t, const uint8_t *data, size_t len)
{
    for (size_t i = 0; i < len; i++)
        vgatext_putchar(t, data[i]);
    return len;
}

bool vgatext_get(const vgatext_t *t, uint8_t row, uint8_t col,
                 vgatext_cell_t *cell)
{
    if (row >= VGATEXT_ROWS || col >= VGATEXT_COLS)
        return false;
    *cell = t->cells[row][col];
    return true;
}
