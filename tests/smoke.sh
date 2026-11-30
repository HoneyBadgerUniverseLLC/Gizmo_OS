#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror -Iinclude src/main.c src/shell.c src/platform.c src/ui.c -o "$tmp/gizmo"

# A line longer than GIZMO_LINE_MAX-1 characters, to exercise overflow
# detection and recovery.
long=$(printf '%090d' 0)
esc=$(printf '\033')

# Synthetic fixtures in the shell's working directory. Use octal \033 so the
# script stays POSIX-portable (dash printf has no \x).
printf 'synthetic test data\n' > "$tmp/fixture.txt"
printf 'quoted path\n' > "$tmp/a b.txt"
printf 'binary\033[31mred' > "$tmp/bin.dat"

(
    cd "$tmp"
    {
        printf 'help \r\n'
        printf 'version\n'
        printf 'about\r'
        printf 'sysinfo\n'
        printf 'pwd\n'
        printf 'ls\n'
        printf 'stat fixture.txt\n'
        printf 'stat missing.txt\n'
        printf 'cat fixture.txt\n'
        printf 'cat "a b.txt"\n'
        printf 'cat bin.dat\n'
        printf 'cat missing.txt\n'
        printf 'cd /no-such-gizmo-directory\n'
        printf 'cd\n'
        printf 'cat a b\n'
        printf 'df\n'
        printf 'mkdir newdir\n'
        printf 'mkdir newdir\n'
        printf 'copy fixture.txt copy.txt\n'
        printf 'copy fixture.txt copy.txt\n'
        printf 'cat copy.txt\n'
        printf 'rename copy.txt renamed.txt\n'
        printf 'rename renamed.txt fixture.txt\n'
        printf 'rm missing.txt\n'
        printf 'y\n'
        printf 'rm renamed.txt\n'
        printf 'n\n'
        printf 'rm renamed.txt\n'
        printf 'y\n'
        printf 'uptime\n'
        printf 'clear\n'
        printf 'beep\n'
        printf 'video\n'
        printf 'run app.rp6502\n'
        printf 'date\n'
        printf 'xram\n'
        printf 'unknown\n'
        printf '   \t \n'
        printf '  help  \n'
        printf '%s\n' "$long"
        printf 'help'
    } | "$tmp/gizmo" > "$tmp/out"
)

grep -q 'Show commands' "$tmp/out"
grep -q 'Gizmo OS 0.1.0-dev' "$tmp/out"
grep -q 'native RP6502 shell' "$tmp/out"
grep -q 'Platform: host test' "$tmp/out"
grep -q 'pwd: native target only' "$tmp/out"
grep -q 'ls: native target only' "$tmp/out"
grep -q '20 bytes  file' "$tmp/out"
grep -q 'stat: missing.txt: not found' "$tmp/out"
grep -Fq 'synthetic test data\x0A' "$tmp/out"
grep -Fq 'quoted path\x0A' "$tmp/out"
grep -Fq '\x1B[31mred' "$tmp/out"
grep -q 'cat: missing.txt: not found' "$tmp/out"
grep -q 'cd: /no-such-gizmo-directory: not found' "$tmp/out"
grep -q 'cd: usage: cd <path>' "$tmp/out"
grep -q 'cat: usage: cat <path>' "$tmp/out"
grep -q 'KiB free of' "$tmp/out"
grep -q 'mkdir: newdir created' "$tmp/out"
grep -q 'mkdir: newdir: already exists' "$tmp/out"
grep -q 'copy: fixture.txt -> copy.txt: copied' "$tmp/out"
grep -q 'copy: copy.txt: already exists' "$tmp/out"
grep -q 'rename: copy.txt -> renamed.txt: renamed' "$tmp/out"
grep -q 'rename: fixture.txt: already exists' "$tmp/out"
grep -q 'rm: missing.txt: not found' "$tmp/out"
grep -q 'cancelled' "$tmp/out"
grep -q 'rm: renamed.txt deleted' "$tmp/out"
grep -q 'uptime: native target only' "$tmp/out"
grep -q 'clear: native target only' "$tmp/out"
grep -q 'beep: native target only' "$tmp/out"
grep -q 'video: native target only' "$tmp/out"
grep -q 'run: native target only' "$tmp/out"
grep -q 'XRAM allocation map' "$tmp/out"
grep -Eq '[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2}' "$tmp/out"
[ "$(grep -c 'Unknown command' "$tmp/out")" -eq 1 ]
[ "$(grep -c 'Command too long' "$tmp/out")" -eq 1 ]
if grep -Fq "$esc" "$tmp/out"; then
    echo 'Raw ESC byte reached the terminal' >&2
    exit 1
fi

# The interactive interface renders on the host console and returns on q.
(
    cd "$tmp"
    printf 'menu\nq\nexit\n' | "$tmp/gizmo" > "$tmp/menu.out"
    printf 'browser\nq\nexit\n' | "$tmp/gizmo" > "$tmp/browser.out"
)
grep -q 'Contemporary Classic' "$tmp/menu.out"
grep -q 'enter select' "$tmp/menu.out"
grep -q 'Gizmo OS - Files' "$tmp/browser.out"
grep -q 'fixture.txt' "$tmp/browser.out"
echo 'Host smoke test passed'
