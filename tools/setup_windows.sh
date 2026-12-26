#!/bin/sh
# Install the toolchain on Windows. Run in an MSYS2 UCRT64 shell.
set -e
cd "$(dirname "$0")/.."
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
AGBCC_COMMIT=da598c1
OBJDIFF_URL=https://github.com/encounter/objdiff/releases/download/v3.8.2/objdiff-cli-windows-x86_64.exe
OBJDIFF_SHA256=36d229ac6ce74a26b47f42cf86ea8e808d8cd834a54aa62d7ed3f47b765d971b
CAPSTONE_VERSION=5.0.7
CAPSTONE_SHA256=4ab8bcb7da8f221ff45926ca168ca33e76f7237d06fbf3c10780002faa2670e1

P=mingw-w64-ucrt-x86_64
pacman -S --needed --noconfirm git make gcc $P-gcc $P-python $P-python-pip $P-ninja $P-arm-none-eabi-binutils
mkdir -p tools/agbcc/bin tools/pylib

if [ ! -x tools/objdiff-cli.exe ]; then
    echo "== objdiff-cli"
    curl -fsSL -o "$WORK/objdiff-cli.exe" "$OBJDIFF_URL"
    echo "$OBJDIFF_SHA256  $WORK/objdiff-cli.exe" | sha256sum -c --quiet
    mv "$WORK/objdiff-cli.exe" tools/
fi

if [ ! -d tools/pylib/capstone ]; then
    echo "== capstone"
    python3 -m pip download -q --no-deps --only-binary=:all: --platform win_amd64 -d "$WORK" "capstone==$CAPSTONE_VERSION"
    echo "$CAPSTONE_SHA256  $(echo "$WORK"/capstone-*.whl)" | sha256sum -c --quiet
    python3 -m zipfile -e "$WORK"/capstone-*.whl tools/pylib
fi

if [ ! -x tools/agbcc/bin/old_agbcc.exe ]; then
    echo "== agbcc ($AGBCC_COMMIT)"
    git clone -q https://github.com/pret/agbcc.git "$WORK/agbcc"
    git -C "$WORK/agbcc" checkout -q "$AGBCC_COMMIT"
    cp -r "$WORK/agbcc/gcc" "$WORK/agbcc/gcc_old"
    # agbcc needs a 64-bit long, which only the MSYS compiler has
    PATH=/usr/bin make -C "$WORK/agbcc/gcc" CC=/usr/bin/gcc >"$WORK/new.log" 2>&1 &
    new=$!
    PATH=/usr/bin make -C "$WORK/agbcc/gcc_old" old CC=/usr/bin/gcc >"$WORK/old.log" 2>&1 || { tail "$WORK/old.log"; exit 1; }
    wait $new || { tail "$WORK/new.log"; exit 1; }
    cp -R "$WORK/agbcc/libc/include" tools/agbcc/
    cp "$WORK"/agbcc/ginclude/* tools/agbcc/include/
    cp "$WORK/agbcc/gcc/agbcc.exe" "$WORK/agbcc/gcc_old/old_agbcc.exe" tools/agbcc/bin/
fi
echo "toolchain ready"
