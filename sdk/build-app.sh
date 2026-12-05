#!/bin/sh
# Build an assembly application using the independent GizmoOS ABI.
set -eu
cd "$(dirname "$0")/.."
[ "$#" = 3 ] || { echo "usage: $0 source.s name version" >&2; exit 2; }
source=$1
name=$2
version=$3
python3 -c 'import sys,re; sys.exit(0 if re.fullmatch(r"[a-z][a-z0-9-]{0,31}",sys.argv[1]) and re.fullmatch(r"[0-9]{1,6}\.[0-9]{1,6}\.[0-9]{1,6}",sys.argv[2]) else 2)' "$name" "$version"
SDK=${LLVM_MOS_SDK:-$HOME/.local/opt/llvm-mos-v23.4.0}
mkdir -p build/sdk
"$SDK/bin/clang" --target=mos -mcpu=mos65c02 -I sdk -c "$source" -o "build/sdk/$name.o"
"$SDK/bin/ld.lld" -T sdk/app.ld "build/sdk/$name.o" -o "build/sdk/$name.elf"
"$SDK/bin/llvm-objcopy" -O binary "build/sdk/$name.elf" "build/sdk/$name.bin"
python3 tools/gizmo_pkg.py pack "$name" "$version" "build/sdk/$name.bin" "build/sdk/$name.gpk"
