#!/usr/bin/env bash
# Cross-build libczime.so (aarch64) for CardputerZero. Run on the host.
set -euo pipefail
source "$HOME/opt/env.sh"

CC=""
for c in aarch64-linux-gnu-gcc aarch64-linux-cc aarch64-buildroot-linux-gnu-gcc; do
    if command -v "$c" >/dev/null 2>&1; then CC="$c"; break; fi
done
if [ -z "$CC" ]; then
    echo "ERROR: no aarch64 cross compiler found (check ~/opt/env.sh)" >&2
    exit 1
fi
echo "[build] compiler: $CC"

mkdir -p build
"$CC" -shared -fPIC -O2 -Wall -o build/libczime.so src/engine.c src/hangul.c src/ja.c src/zh.c src/ime.c -ldl

echo "[build] output:"
file build/libczime.so