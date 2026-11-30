/* Gizmo OS sample C application.
 *
 * Built as an ordinary RP6502 ROM. argv[0] is the program's path; the
 * launcher passes further words after --. */
#include <stdio.h>

int main(int argc, char *argv[])
{
    int i;

    puts("Hello from a Gizmo application");
    printf("argc=%d\n", argc);
    for (i = 0; i < argc; ++i)
        printf("argv[%d]=%s\n", i, argv[i]);
    return 0;
}
