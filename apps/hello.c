/* Gizmo OS sample C application.
 *
 * Built as an ordinary RP6502 ROM. argv[0] is the program's path; the
 * launcher passes further words after --. The crt0 only fills argc/argv
 * when the application provides storage through __argv_mem, so this sample
 * overrides it with a bounded static buffer. */
#include <stddef.h>
#include <stdio.h>

#define ARGV_BUF_MAX 512

static char argv_buf[ARGV_BUF_MAX];

void *__argv_mem(size_t size)
{
    return size <= sizeof argv_buf ? argv_buf : NULL;
}

int main(int argc, char *argv[])
{
    int i;

    puts("Hello from a Gizmo application");
    printf("argc=%d\n", argc);
    for (i = 0; i < argc; ++i)
        printf("argv[%d]=%s\n", i, argv[i]);
    return 0;
}
