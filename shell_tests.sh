#!/bin/sh
set -eu
# Gizmo OS shell tests: validate host file ops for N01 native storage
test_dir="${1:-/tmp/gizmo_shell_tests}"
mkdir -p "$test_dir"
cd "$test_dir"

echo "=== Shell file operations test suite ==="

# Setup test files with various bytes
printf 'synthetic test data\n' > "fixture.txt"
printf 'quoted path\n' > "a b.txt"
printf 'binary\033[31mred' > "bin.dat"
printf 'control\007\033[x' > "control.txt"

# Help and about
{
    printf 'help\r\n'
    printf 'version\n'
    printf 'about\r'
    printf 'sysinfo\n'
    printf 'pwd\n'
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
    printf 'cat fixture.txt\n'
    printf 'cat copy.txt\n'
    printf 'rm missing.txt\n'
    printf 'y\n'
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
    printf '%s\n' "a longer command that tests line boundary detection at exactly 90 characters"
    printf 'help'
} > "input.txt"

# Run the shell and capture output
echo "Running shell with input..."
./shell-test < "input.txt" > "output.txt" 2>&1 || true

echo "=== Output summary ==="
cat "output.txt"

# Verify key outputs
grep -q 'Show commands' "output.txt" && echo "✓ Help renders" || echo "✗ Help rendered"
grep -q 'Gizmo OS 0.1.0-dev' "output.txt" && echo "✓ Version shown" || echo "✗ Version shown"
grep -q 'native RP6502 shell' "output.txt" && echo "✓ Shell label present" || echo "✗ Shell label present"
grep -q 'Platform: host test' "output.txt" && echo "✓ Platform reported" || echo "✗ Platform reported"
grep -q 'pwd: native target only' "output.txt" && echo "✓ Pwd native-only" || echo "✗ Pwd native-only"
grep -q 'ls: native target only' "output.txt" && echo "✓ Ls native-only" || echo "✗ Ls native-only"
grep -q '20 bytes  file' "output.txt" && echo "✓ File size reported" || echo "✗ File size reported"
grep -q 'stat: missing.txt: not found' "output.txt" && echo "✓ Stat missing found" || echo "✗ Stat missing found"
grep -q 'cat: missing.txt: not found' "output.txt" && echo "✓ Cat missing found" || echo "✗ Cat missing found"
grep -q 'cd: /no-such-gizmo_directory: not found' "output.txt" && echo "✓ Cd path found" || echo "✗ Cd path found"
grep -q 'KiB free of' "output.txt" && echo "✓ Df free space" || echo "✗ Df free space"
grep -q 'mkdir: newdir created' "output.txt" && echo "✓ Mkdir created" || echo "✗ Mkdir created"
grep -q 'mkdir: newdir: already exists' "output.txt" && echo "✓ Mkdir already exists" || echo "✗ Mkdir already exists"
grep -q 'copy: fixture.txt -> copy.txt: copied' "output.txt" && echo "✓ Copy done" || echo "✗ Copy done"
grep -q 'copy: copy.txt: already exists' "output.txt" && echo "✓ Copy already exists" || echo "✗ Copy already exists"
grep -q 'rename: copy.txt -> renamed.txt: renamed' "output.txt" && echo "✓ Rename done" || echo "✗ Rename done"
grep -q 'rename: fixture.txt: already exists' "output.txt" && echo "✓ Rename already exists" || echo "✗ Rename already exists"
grep -q 'rm: missing.txt: not found' "output.txt" && echo "✓ Rm missing found" || echo "✗ Rm missing found"
grep -q 'cancelled' "output.txt" && echo "✓ Cancelled detected" || echo "✗ Cancelled detected"
grep -q 'rm: renamed.txt deleted' "output.txt" && echo "✓ Rm deleted" || echo "✗ Rm deleted"
grep -q 'uptime: native target only' "output.txt" && echo "✓ Uptime native-only" || echo "✗ Uptime native-only"
grep -q 'clear: native target only' "output.txt" && echo "✓ Clear native-only" || echo "✗ Clear native-only"
grep -q 'beep: native target only' "output.txt" && echo "✓ Beep native-only" || echo "✗ Beep native-only"
grep -q 'video: native target only' "output.txt" && echo "✓ Video native-only" || echo "✗ Video native-only"
grep -q 'run: native target only' "output.txt" && echo "✓ Run native-only" || echo "✗ Run native-only"
grep -q 'XRAM allocation map' "output.txt" && echo "✓ Xram map present" || echo "✗ Xram map present"
grep -Eq '[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2}' "output.txt" && echo "✓ Date timestamp" || echo "✗ Date timestamp"
[ "$(grep -c 'Unknown command' "output.txt")" -eq 1 ] && echo "✓ Unknown command count" || echo "✗ Unknown command count"
grep -Fq 'synthetic test data$' "output.txt" && echo "✓ Synthetic data present" || echo "✗ Synthetic data present"
grep -Fq 'quoted path$' "output.txt" && echo "✓ Quoted path present" || echo "✗ Quoted path present"
grep -Fq '\033[31mred' "output.txt" && echo "✓ Binary escape present" || echo "✗ Binary escape present"
grep -q 'cat: missing.txt: not found' "output.txt" && echo "✓ Cat missing found" || echo "✗ Cat missing found"
grep -q 'cd: usage: cd <path>' "output.txt" && echo "✓ Cd usage shown" || echo "✗ Cd usage shown"
grep -q 'KiB free of' "output.txt" && echo "✓ Df free space" || echo "✗ Df free space"
grep -q 'mkdir: newdir created' "output.txt" && echo "✓ Mkdir created" || echo "✗ Mkdir created"
grep -q 'copy: fixture.txt -> copy.txt: copied' "output.txt" && echo "✓ Copy fixture to copy" || echo "✗ Copy fixture to copy"
grep -q 'rename: copy.txt -> renamed.txt: renamed' "output.txt" && echo "✓ Rename copy to rename" || echo "✗ Rename copy to rename"
grep -q 'rm: renamed.txt deleted' "output.txt" && echo "✓ Rm renamed deleted" || echo "✗ Rm renamed deleted"
grep -q 'uptime: native target only' "output.txt" && echo "✓ Uptime native-only" || echo "✗ Uptime native-only"
grep -q 'clear: native target only' "output.txt" && echo "✓ Clear native-only" || echo "✗ Clear native-only"
grep -q 'beep: native target only' "output.txt" && echo "✓ Beep native-only" || echo "✗ Beep native-only"
grep -q 'video: native target only' "output.txt" && echo "✓ Video native-only" || echo "✗ Video native-only"
grep -q 'run: native target only' "output.txt" && echo "✓ Run native-only" || echo "✗ Run native-only"
grep -q 'XRAM allocation map' "output.txt" && echo "✓ Xram allocation map" || echo "✗ Xram allocation map"
grep -Eq '[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2}' "output.txt" && echo "✓ Date timestamp" || echo "✗ Date timestamp"

echo "=== Shell tests complete ==="
