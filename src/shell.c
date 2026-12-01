#include <stdio.h>
#include <string.h>
#include "shell.h"
#include "platform.h"
#include "ui.h"

typedef int (*gizmo_cmd_fn)(int argc, char *argv[]);

typedef struct {
    const char *name;
    gizmo_cmd_fn fn;
    const char *help;
} gizmo_cmd_t;

static int cmd_exit(int argc, char *argv[]);
static int cmd_help(int argc, char *argv[]);
static int cmd_version(int argc, char *argv[]);
static int cmd_about(int argc, char *argv[]);
static int cmd_sysinfo(int argc, char *argv[]);
static int cmd_pwd(int argc, char *argv[]);
static int cmd_ls(int argc, char *argv[]);
static int cmd_cd(int argc, char *argv[]);
static int cmd_stat(int argc, char *argv[]);
static int cmd_cat(int argc, char *argv[]);
static int cmd_df(int argc, char *argv[]);
static int cmd_uptime(int argc, char *argv[]);
static int cmd_clear(int argc, char *argv[]);
static int cmd_date(int argc, char *argv[]);
static int cmd_xram(int argc, char *argv[]);
static int cmd_mkdir(int argc, char *argv[]);
static int cmd_copy(int argc, char *argv[]);
static int cmd_rename(int argc, char *argv[]);
static int cmd_rm(int argc, char *argv[]);
static int cmd_beep(int argc, char *argv[]);
static int cmd_video(int argc, char *argv[]);
static int cmd_run(int argc, char *argv[]);

static const gizmo_cmd_t commands[] = {
    { "help",    cmd_help,    "Show commands" },
    { "version", cmd_version, "Show version" },
    { "about",   cmd_about,   "Project information" },
    { "sysinfo", cmd_sysinfo, "CPU and memory information" },
    { "pwd",     cmd_pwd,     "Current directory" },
    { "ls",      cmd_ls,      "List directory (read only)" },
    { "cd",      cmd_cd,      "Change directory" },
    { "stat",    cmd_stat,    "File information" },
    { "cat",     cmd_cat,     "View a file, bounded and sanitized" },
    { "df",      cmd_df,      "Drive free space" },
    { "uptime",  cmd_uptime,  "Program runtime" },
    { "clear",   cmd_clear,   "Clear the console" },
    { "date",    cmd_date,    "Read-only date and time" },
    { "xram",    cmd_xram,    "XRAM allocation map" },
    { "mkdir",   cmd_mkdir,   "Create a directory" },
    { "copy",    cmd_copy,    "Copy a file (no overwrite)" },
    { "rename",  cmd_rename,  "Rename a file (no overwrite)" },
    { "rm",      cmd_rm,      "Delete a file (asks first)" },
    { "menu",    gizmo_menu,  "Keyboard-first menu" },
    { "browser", gizmo_browser, "File browser" },
    { "beep",    cmd_beep,    "PSG tone (off to stop)" },
    { "video",   cmd_video,   "Select a VGA canvas" },
    { "run",     cmd_run,     "Run another RP6502 program" },
    { "exit",    cmd_exit,    "Return to system" },
};

#define GIZMO_NCOMMANDS (sizeof commands / sizeof commands[0])

/* Split a line into argv tokens in place. Quotes group words and
 * backslashes escape the next character, inside or outside quotes. Returns
 * the argument count, 0 for an empty line, or -1 when the line has more
 * tokens than `max`. */
static int gizmo_tokenize(char *line, char *argv[], int max)
{
    int argc = 0;
    char *src = line;
    char *dst = line;

    while (*src) {
        while (*src == ' ' || *src == '\t') ++src;
        if (!*src) break;
        if (argc >= max) return -1;
        argv[argc++] = dst;
        while (*src && *src != ' ' && *src != '\t') {
            if (*src == '"') {
                ++src;
                while (*src && *src != '"') {
                    if (*src == '\\' && src[1] &&
                        (src[1] == '"' || src[1] == '\\'))
                        ++src;
                    *dst++ = *src++;
                }
                if (*src == '"') ++src;
            } else if (*src == '\\' && src[1]) {
                ++src;
                *dst++ = *src++;
            } else {
                *dst++ = *src++;
            }
        }
        /* Advance src past the whitespace that ended the token before
         * writing the terminator: dst may point at the same byte src just
         * left. */
        while (*src == ' ' || *src == '\t') ++src;
        *dst++ = '\0';
    }
    return argc;
}

int gizmo_command(char *line)
{
    char *argv[GIZMO_MAX_ARGS];
    int argc = gizmo_tokenize(line, argv, GIZMO_MAX_ARGS);
    size_t i;

    if (argc == 0) return 1;
    if (argc < 0) {
        puts("Too many arguments.");
        return 1;
    }
    for (i = 0; i < GIZMO_NCOMMANDS; ++i) {
        if (strcmp(argv[0], commands[i].name) == 0)
            return commands[i].fn(argc, argv);
    }
    puts("Unknown command. Try help.");
    return 1;
}

static int cmd_exit(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    return 0;
}

static int cmd_help(int argc, char *argv[])
{
    size_t i;
    (void)argc;
    (void)argv;
    for (i = 0; i < GIZMO_NCOMMANDS; ++i)
        printf("%-8s %s\n", commands[i].name, commands[i].help);
    return 1;
}

static int cmd_version(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    puts("Gizmo OS 0.1.0-dev");
    return 1;
}

static int cmd_about(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    puts("Honey Badger Universe LLC | native RP6502 shell");
    return 1;
}

static int cmd_sysinfo(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    platform_info();
    return 1;
}

static int cmd_pwd(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    platform_pwd();
    return 1;
}

static int cmd_ls(int argc, char *argv[])
{
    platform_ls(argc > 1 ? argv[1] : ".");
    return 1;
}

static int cmd_cd(int argc, char *argv[])
{
    if (argc != 2) {
        puts("cd: usage: cd <path>");
        return 1;
    }
    platform_cd(argv[1]);
    return 1;
}

static int cmd_stat(int argc, char *argv[])
{
    if (argc != 2) {
        puts("stat: usage: stat <path>");
        return 1;
    }
    platform_stat(argv[1]);
    return 1;
}

static int cmd_cat(int argc, char *argv[])
{
    if (argc != 2) {
        puts("cat: usage: cat <path>");
        return 1;
    }
    platform_cat(argv[1]);
    return 1;
}

static int cmd_df(int argc, char *argv[])
{
    platform_df(argc > 1 ? argv[1] : ".");
    return 1;
}

static int cmd_uptime(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    platform_uptime();
    return 1;
}

static int cmd_clear(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    platform_clear();
    return 1;
}

static int cmd_date(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    platform_date();
    return 1;
}

static int cmd_xram(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    puts("XRAM allocation map (proposed; nothing allocated yet)");
    puts("0x0000-0x3FFF  16 KiB  reserved: general / heap");
    puts("0x4000-0x7FFF  16 KiB  reserved: file buffers");
    puts("0x8000-0xBFFF  16 KiB  reserved: display / text");
    puts("0xC000-0xC03F  64 B     PSG channel block (8 x 8 bytes)");
    puts("0xC040-0xC07F  64 B     OPL2 FM block (reserved, unused)");
    puts("0xC080-0xFFFF  ~16 KiB  reserved: system / expansion");
    return 1;
}

/* Ask for confirmation before a destructive command. Only an explicit
 * y/Y answer proceeds; anything else, including EOF, cancels. */
static int confirm_delete(const char *kind, const char *path)
{
    int c;
    int yes;

    printf("%s: delete %s? (y/N) ", kind, path);
    fflush(stdout);
    c = getchar();
    yes = (c == 'y' || c == 'Y');
    while (c != '\n' && c != EOF)
        c = getchar();
    if (!yes && c != EOF)
        puts("cancelled");
    return yes;
}

static int cmd_mkdir(int argc, char *argv[])
{
    if (argc != 2) {
        puts("mkdir: usage: mkdir <path>");
        return 1;
    }
    platform_mkdir(argv[1]);
    return 1;
}

static int cmd_copy(int argc, char *argv[])
{
    if (argc != 3) {
        puts("copy: usage: copy <src> <dst>");
        return 1;
    }
    platform_copy(argv[1], argv[2]);
    return 1;
}

static int cmd_rename(int argc, char *argv[])
{
    if (argc != 3) {
        puts("rename: usage: rename <src> <dst>");
        return 1;
    }
    platform_rename(argv[1], argv[2]);
    return 1;
}

static int cmd_rm(int argc, char *argv[])
{
    if (argc != 2) {
        puts("rm: usage: rm <path>");
        return 1;
    }
    if (confirm_delete("rm", argv[1]))
        platform_rm(argv[1]);
    return 1;
}

static int cmd_beep(int argc, char *argv[])
{
    platform_beep(argc > 1 ? argv[1] : NULL);
    return 1;
}

static int cmd_video(int argc, char *argv[])
{
    unsigned code = 1;
    if (argc > 1) {
        const char *s = argv[1];
        code = 0;
        while (*s >= '0' && *s <= '9') {
            code = code * 10 + (unsigned)(*s - '0');
            ++s;
        }
        if (*s != '\0') {
            puts("video: usage: video [canvas]");
            return 1;
        }
    }
    platform_video(code);
    return 1;
}

static int cmd_run(int argc, char *argv[])
{
    if (argc != 2) {
        puts("run: usage: run <path>");
        return 1;
    }
    /* On success the exec is queued: exit the shell so the RIA starts the
     * new program. On failure, stay in the shell. */
    return platform_run(argv[1]) < 0 ? 1 : 0;
}
