/* Host test for the VGA text console buffer. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/common/vgatext.h"

static void test_clear_and_write(void)
{
    vgatext_t t;
    vgatext_init(&t);
    vgatext_clear(&t);

    vgatext_write(&t, (const uint8_t *)"AB", 2);
    vgatext_cell_t cell;
    assert(vgatext_get(&t, 0, 0, &cell) && cell.ch == 'A');
    assert(vgatext_get(&t, 0, 1, &cell) && cell.ch == 'B');
    assert(vgatext_get(&t, 0, 2, &cell) && cell.ch == ' ');
    assert(t.cursor_col == 2 && t.cursor_row == 0);

    printf("PASS test_clear_and_write\n");
}

static void test_crlf(void)
{
    vgatext_t t;
    vgatext_init(&t);
    vgatext_clear(&t);

    vgatext_write(&t, (const uint8_t *)"abc\rXY", 6);
    vgatext_cell_t cell;
    assert(vgatext_get(&t, 0, 0, &cell) && cell.ch == 'X');
    assert(vgatext_get(&t, 0, 1, &cell) && cell.ch == 'Y');
    assert(t.cursor_row == 0 && t.cursor_col == 2);

    vgatext_write(&t, (const uint8_t *)"\nZ", 2);
    assert(vgatext_get(&t, 1, 0, &cell) && cell.ch == 'Z');
    assert(t.cursor_row == 1 && t.cursor_col == 1);

    printf("PASS test_crlf\n");
}

static void test_line_wrap(void)
{
    vgatext_t t;
    vgatext_init(&t);
    vgatext_clear(&t);

    for (int i = 0; i < VGATEXT_COLS + 5; i++)
        vgatext_putchar(&t, 'x');

    vgatext_cell_t cell;
    assert(t.cursor_row == 1);
    assert(t.cursor_col == 5);
    assert(vgatext_get(&t, 1, 0, &cell) && cell.ch == 'x');
    assert(vgatext_get(&t, 1, 4, &cell) && cell.ch == 'x');

    printf("PASS test_line_wrap\n");
}

static void test_scroll(void)
{
    vgatext_t t;
    vgatext_init(&t);
    vgatext_clear(&t);

    /* First row is all '#', then fill the rest with '.', then overflow by
     * one character so the '#' row scrolls off. */
    for (int i = 0; i < VGATEXT_COLS; i++)
        vgatext_putchar(&t, '#');
    for (int i = 0; i < (VGATEXT_ROWS - 1) * VGATEXT_COLS; i++)
        vgatext_putchar(&t, '.');
    vgatext_putchar(&t, 'X');

    vgatext_cell_t cell;
    assert(vgatext_get(&t, 0, 0, &cell) && cell.ch == '.');
    assert(vgatext_get(&t, VGATEXT_ROWS - 1, 0, &cell) && cell.ch == 'X');
    assert(t.cursor_row == VGATEXT_ROWS - 1);
    assert(t.cursor_col == 1);

    printf("PASS test_scroll\n");
}

static void test_backspace(void)
{
    vgatext_t t;
    vgatext_init(&t);
    vgatext_clear(&t);

    vgatext_write(&t, (const uint8_t *)"abc", 3);
    vgatext_putchar(&t, 0x08);
    vgatext_cell_t cell;
    assert(vgatext_get(&t, 0, 2, &cell) && cell.ch == ' ');
    assert(t.cursor_col == 2);

    printf("PASS test_backspace\n");
}

int main(void)
{
    test_clear_and_write();
    test_crlf();
    test_line_wrap();
    test_scroll();
    test_backspace();
    puts("VGA text console tests passed");
    return 0;
}
