#ifndef GIZMO_SHELL_H
#define GIZMO_SHELL_H

/* Maximum command line length, including the NUL terminator. */
#define GIZMO_LINE_MAX 80
/* Maximum number of command-line tokens, including the command word. */
#define GIZMO_MAX_ARGS 8

/* Returns 0 to exit; 1 to continue. Tokenizes the command in place, so the
 * caller must not rely on the buffer's contents afterwards. */
int gizmo_command(char *line);

#endif
