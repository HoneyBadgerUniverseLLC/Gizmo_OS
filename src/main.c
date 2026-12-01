#include <stdio.h>
#include "shell.h"

int main(void)
{
    char line[GIZMO_LINE_MAX];

    puts("Gizmo OS | Honey Badger Universe LLC | development shell");
    for (;;) {
        size_t n = 0;
        int overflow = 0;
        int c;

        fputs("gizmo> ", stdout);
        fflush(stdout);

        c = getchar();
        if (c == EOF) {
            if (ferror(stdin)) {
                fputs("gizmo: stdin read error\n", stderr);
                return 1;
            }
            break;
        }
        while (c != '\n' && c != '\r' && c != EOF) {
            if (n + 1 < sizeof line)
                line[n++] = (char)c;
            else
                overflow = 1;
            c = getchar();
        }
        if (c == '\r') {
            /* Accept CR, CRLF and LF line endings. A lone CR leaves the
             * following character for the next line; CR then EOF ends the
             * session after this line. */
            int d = getchar();
            if (d == EOF)
                c = EOF;
            else if (d != '\n')
                ungetc(d, stdin);
        }
        line[n] = '\0';

        if (overflow)
            puts("Command too long.");
        else if (n > 0 && !gizmo_command(line))
            break;

        if (c == EOF) break;
    }
    return 0;
}
