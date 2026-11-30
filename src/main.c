#include <stdio.h>
#include <string.h>
#include "shell.h"

int main(void)
{
    char line[80];
    puts("Gizmo OS | Mellivora family | development shell");
    for (;;) {
        size_t n;
        int c;
        fputs("gizmo> ", stdout);
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) break;
        n = strcspn(line, "\r\n");
        if (line[n] == '\0' && n == sizeof line - 1) {
            while ((c = getchar()) != '\n' && c != EOF) {}
            puts("Command too long.");
            continue;
        }
        line[n] = '\0';
        if (!gizmo_command(line)) break;
    }
    return 0;
}
