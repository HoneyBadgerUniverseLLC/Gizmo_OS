#include <stdio.h>
#include <string.h>
#include "shell.h"
#include "platform.h"

int gizmo_command(const char *line)
{
    const char *arg;
    while (*line == ' ' || *line == '\t') ++line;
    if (strcmp(line, "exit") == 0) return 0;
    if (strcmp(line, "help") == 0) {
        puts("help     Show commands");
        puts("version  Show version");
        puts("about    Project information");
        puts("sysinfo  CPU and memory information");
        puts("pwd      Current directory");
        puts("ls [path] List directory (read only)");
        puts("exit     Return to system");
    } else if (strcmp(line, "version") == 0)
        puts("Gizmo OS 0.1.0-dev");
    else if (strcmp(line, "about") == 0)
        puts("Honey Badger Universe | native RP6502 shell");
    else if (strcmp(line, "sysinfo") == 0)
        platform_info();
    else if (strcmp(line, "pwd") == 0)
        platform_pwd();
    else if (strcmp(line, "ls") == 0)
        platform_ls(".");
    else if (strncmp(line, "ls ", 3) == 0) {
        arg = line + 3;
        while (*arg == ' ') ++arg;
        platform_ls(*arg ? arg : ".");
    } else if (*line != '\0')
        puts("Unknown command. Try help.");
    return 1;
}
