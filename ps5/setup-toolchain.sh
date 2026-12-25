#!/bin/bash
set -euo pipefail
H=$(cd "$(dirname "$0")" && pwd)
T=$HOME/toolchains
mkdir -p "$T/dl" "$T/go-ps5"
cd "$T/dl"

fetch() {
    if [ ! -f "$2" ] || ! echo "$3  $2" | sha256sum --check --strict --status; then
        wget -q -O "$2" "$1"
    fi
    echo "$3  $2" | sha256sum --check --strict
}

fetch https://github.com/ps5-payload-dev/sdk/releases/download/v0.42/ps5-payload-sdk.zip \
      ps5-payload-sdk.zip 8cfbc7cd5811e719eb4f0c47eea668d3dc7b40bc8ab11c4a5031d40c23ec02da
[ -d "$T/ps5-sdk-unpack/ps5-payload-sdk" ] || { mkdir -p "$T/ps5-sdk-unpack"; unzip -q ps5-payload-sdk.zip -d "$T/ps5-sdk-unpack"; }

fetch https://go.dev/dl/go1.27.1.linux-amd64.tar.gz \
      go1.27.1.linux-amd64.tar.gz 63d339f0da5ab53635a56f2490a7984dfe12dfcff22ad749f63edaf590168445
if [ ! -d "$T/go-ps5/goroot-ps5" ]; then
    rm -rf "$T/go-ps5/unpack"
    mkdir "$T/go-ps5/unpack"
    tar -xzf go1.27.1.linux-amd64.tar.gz -C "$T/go-ps5/unpack"
    (cd "$T/go-ps5/unpack/go" && patch -s -p1 < "$H/go/go1.27.1-ps5.patch")
    python3 "$H/go/patch-go.py" "$T/go-ps5/unpack/go"
    mv "$T/go-ps5/unpack/go" "$T/go-ps5/goroot-ps5"
    rmdir "$T/go-ps5/unpack"
fi

if [ ! -x "$T/llvm-18/bin/clang-18" ]; then
    wget -q -O llvm18.tar.xz \
        https://github.com/llvm/llvm-project/releases/download/llvmorg-18.1.8/clang+llvm-18.1.8-x86_64-linux-gnu-ubuntu-18.04.tar.xz
    mkdir -p "$T/llvm-18"
    tar -xJf llvm18.tar.xz -C "$T/llvm-18" --strip-components=1
    rm -f llvm18.tar.xz
fi

D=$T/llvm-18/lib-compat
mkdir -p "$D"
if [ ! -f "$D/libtinfo.so.5" ]; then
    cat > "$D/tinfo5.c" <<'C'
int setupterm(const char *term, int fd, int *err) { (void)term; (void)fd; if (err) *err = 0; return -1; }
void *set_curterm(void *t) { (void)t; return 0; }
int del_curterm(void *t) { (void)t; return 0; }
int tigetnum(const char *cap) { (void)cap; return -2; }
C
    printf 'NCURSES_TINFO_5.0.19991023 { global: setupterm; set_curterm; del_curterm; tigetnum; local: *; };\n' > "$D/tinfo5.map"
    gcc -shared -fPIC -O2 -Wl,--version-script="$D/tinfo5.map" -Wl,-soname,libtinfo.so.5 -o "$D/libtinfo.so.5" "$D/tinfo5.c"
fi
LD_LIBRARY_PATH=$D "$T/llvm-18/bin/clang" --version | head -1
[ -d "$T/ps5-opengl-sdk-1.0.4/sdk" ] || { echo "Unpack the ps5-opengl 1.0.4 SDK to $T/ps5-opengl-sdk-1.0.4"; exit 1; }
echo "Toolchain ready in $T"
