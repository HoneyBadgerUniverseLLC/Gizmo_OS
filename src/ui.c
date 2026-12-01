#include <stdio.h>
#include <unistd.h>
#include "ui.h"
#include "platform.h"

/* Contemporary Classic keyboard-first interface on the RP6502 console.
 * The console is a VT-style terminal, so the interface is drawn with
 * cursor, color and reverse-video sequences. All text is ASCII so it
 * renders on the default code page 437. */

#define UI_MENU_ITEMS 4
#define UI_MAX_ROWS 20

static void ui_clear(void)
{
    fputs("\x1B[2J\x1B[H", stdout);
    fflush(stdout);
}

static void ui_bold_cyan(void) { fputs("\x1B[1;36m", stdout); }
static void ui_bold_amber(void) { fputs("\x1B[1;33m", stdout); }
static void ui_bold_white(void) { fputs("\x1B[1;37m", stdout); }
static void ui_reverse(void) { fputs("\x1B[7m", stdout); }
static void ui_reset(void) { fputs("\x1B[0m", stdout); }
static void ui_flush(void) { fflush(stdout); }

/* Read one key. The console's readline layer consumes escape sequences
 * (arrow keys) before they reach a program reading raw stdin, so the
 * interface uses plain printable keys: j/k move the focus and q quits. */
static int ui_getkey(void)
{
    return getchar();
}

static void ui_press_any_key(void)
{
    fputs("Press any key...", stdout);
    ui_flush();
    ui_getkey();
}

/* ------------------------------------------------------------------ */
/* Menu                                                               */
/* ------------------------------------------------------------------ */

static const char *const menu_labels[UI_MENU_ITEMS] = {
    "System information",
    "List files",
    "About Gizmo OS",
    "Return to shell",
};

static void menu_draw(int focus)
{
    int i;
    ui_clear();
    ui_bold_cyan();
    fputs("Gizmo OS - Contemporary Classic\n", stdout);
    ui_reset();
    fputs("--------------------------------\n", stdout);
    for (i = 0; i < UI_MENU_ITEMS; ++i) {
        ui_bold_white();
        printf("  %d  ", i + 1);
        if (i == focus) ui_reverse();
        printf("%-24s", menu_labels[i]);
        ui_reset();
        putchar('\n');
    }
    ui_bold_amber();
    fputs("q quit   j/k move   enter select", stdout);
    ui_reset();
    ui_flush();
}

/* Run the focused item. Returns 1 when the menu should return to the
 * shell, 0 to keep showing the menu. */
static int menu_run(int focus)
{
    ui_clear();
    switch (focus) {
    case 0:
        platform_info();
        break;
    case 1:
        platform_ls(".");
        break;
    case 2:
        puts("Honey Badger Universe LLC | native RP6502 shell");
        puts("Gizmo OS 0.1.0-dev");
        break;
    default:
        return 1;
    }
    ui_press_any_key();
    return 0;
}

int gizmo_menu(int argc, char *argv[])
{
    int focus = 0;
    (void)argc;
    (void)argv;
    for (;;) {
        int key = 0;
        menu_draw(focus);
        key = ui_getkey();
        if (key == EOF || key == 'q' || key == 'Q')
            break;
        if (key == 'k' || key == 'K') {
            focus = (focus + UI_MENU_ITEMS - 1) % UI_MENU_ITEMS;
            continue;
        }
        if (key == 'j' || key == 'J') {
            focus = (focus + 1) % UI_MENU_ITEMS;
            continue;
        }
        if (key >= '1' && key < '1' + UI_MENU_ITEMS)
            focus = key - '1';
        if (key == '\r' || key == '\n' ||
            (key >= '1' && key < '1' + UI_MENU_ITEMS)) {
            if (menu_run(focus))
                break;
        }
    }
    ui_clear();
    return 1;
}

/* ------------------------------------------------------------------ */
/* File browser                                                       */
/* ------------------------------------------------------------------ */

static void browser_draw(const gizmo_dirent_t *entries, int count, int focus)
{
    int i;
    ui_clear();
    ui_bold_cyan();
    fputs("Gizmo OS - Files\n", stdout);
    ui_reset();
    if (count < 0) {
        fputs("cannot read directory\n", stdout);
    } else {
        printf("%d entries in current directory\n", count);
        fputs("--------------------------------\n", stdout);
        if (count == 0) {
            fputs("(empty directory)\n", stdout);
        }
        for (i = 0; i < count; ++i) {
            if (i == focus) ui_reverse();
            if (entries[i].isdir)
                printf("[DIR] %-42s\n", entries[i].name);
            else
                printf("%-5lu %-40s\n", entries[i].size, entries[i].name);
            ui_reset();
        }
    }
    ui_bold_amber();
    fputs("q quit   j/k move   enter open", stdout);
    ui_reset();
    ui_flush();
}

int gizmo_browser(int argc, char *argv[])
{
    static gizmo_dirent_t entries[UI_MAX_ROWS];
    int count = 0;
    int focus = 0;
    (void)argc;
    (void)argv;

    for (;;) {
        int key;
        count = platform_listdir(".", entries, UI_MAX_ROWS);
        browser_draw(entries, count, focus);
        key = ui_getkey();
        if (key == EOF || key == 'q' || key == 'Q')
            break;
        if (key == 'k' || key == 'K') {
            if (count > 0) focus = (focus + count - 1) % count;
            continue;
        }
        if (key == 'j' || key == 'J') {
            if (count > 0) focus = (focus + 1) % count;
            continue;
        }
        if (key == '\r' || key == '\n') {
            if (count <= 0)
                continue;
            if (entries[focus].isdir) {
                if (chdir(entries[focus].name) < 0) {
                    ui_clear();
                    printf("cannot enter directory\n");
                    ui_press_any_key();
                }
                focus = 0;
            } else {
                ui_clear();
                platform_cat(entries[focus].name);
                ui_press_any_key();
            }
        }
    }
    ui_clear();
    return 1;
}
