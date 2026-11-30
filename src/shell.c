#include <stdio.h>
#include <string.h>
#include "shell.h"

int gizmo_command(const char *line)
{
    if (strcmp(line, "exit") == 0) return 0;
    if (strcmp(line, "help") == 0)
        puts("help  version  about  exit");
    else if (strcmp(line, "version") == 0)
        puts("Gizmo 0.1.0-dev");
    else if (strcmp(line, "about") == 0)
        puts("Honey Badger Universe | native RP6502 shell");
    else if (*line != '\0')
        puts("Unknown command. Try help.");
    return 1;
}
