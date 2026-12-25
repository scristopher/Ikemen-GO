#!/bin/bash
set -euo pipefail
P=$(cd "$(dirname "$0")" && pwd)
R=$(dirname "$P")
O=$P/build
N=$P/boilerplate/tooling/native
T=$HOME/toolchains
SDK=$T/ps5-sdk-unpack/ps5-payload-sdk
GL=$T/ps5-opengl-sdk-1.0.4/sdk
VERSION=${VERSION:-v1.0.0}
mkdir -p "$O/stubs" "$O/pkgconfig" "$O/c"

export LD_LIBRARY_PATH=$T/llvm-18/lib-compat LLVM_CONFIG=$T/llvm-18/bin/llvm-config PATH=$T/llvm-18/bin:$PATH
export GOROOT=$T/go-ps5/goroot-ps5 GOPATH=$T/go-ps5/path GOCACHE=$T/go-ps5/cache GOTOOLCHAIN=local GOEXPERIMENT=arenas
export PKG_CONFIG_PATH=$O/pkgconfig
printf 'Name: egl\nDescription: ps5-opengl\nVersion: 1.5\nCflags: -I%s/include\nLibs:\n' "$GL" > "$O/pkgconfig/egl.pc"

echo "-- Go"
(cd "$R" && GOOS=freebsd GOARCH=amd64 CGO_ENABLED=1 CC="$P/ps5-cc" AR="$T/llvm-18/bin/llvm-ar" \
    "$GOROOT/bin/go" build -mod=readonly -modfile="$P/ps5.mod" -tags ps5,egl,netgo,osusergo -trimpath -buildmode=c-archive \
    -ldflags="-s -w -X 'main.Version=$VERSION'" -o "$O/ikemen.a" ./src)

echo "-- C"
for f in ps5_mem.c main_ps5.c ps5_syscall.S ps5_heap.c ps5_libc.c ps5_gltex.c ps5_wait.c; do
    "$P/ps5-cc" -O2 -mno-red-zone -Wall -fno-builtin -fvisibility=hidden -fvisibility-nodllstorageclass=hidden \
        -DPORT_PS5 -DPORT_OPENGL -DPORT_PTHREAD_IMPL -I"$GL/include" -I"$P/boilerplate/include" -c "$P/app/$f" -o "$O/c/$f.o"
done

echo "-- link"
rm -rf "$O/go"
mkdir -p "$O/go"
(cd "$O/go" && "$T/llvm-18/bin/llvm-ar" x ../ikemen.a)
cp "$SDK"/target/lib/*.so "$GL"/lib/libSceAgc.so "$GL"/lib/libSceAgcDriver.so "$O/stubs/"
"$SDK/bin/prospero-lld" -T "$P/app/app.ld" --eh-frame-hdr --gc-sections --version-script "$P/app/symbols.map" \
    --wrap=ps5_screen_create --wrap=glTexImage2D --wrap=glTexImage1D --wrap=eglGetProcAddress \
    --wrap=sceKernelUsleep --wrap=sceVideoOutIsFlipPending \
    --wrap=sceKernelAllocateDirectMemory --wrap=sceKernelReleaseDirectMemory \
    -e _start -u ps5_agc_gate2_run -Map "$O/app.map" -o "$O/llvm-pie.elf" "$O"/c/*.o "$O"/go/*.o -L"$GL/lib" -L"$SDK/target/lib" \
    --start-group "$GL/lib/libPS5OpenGL.a" "$SDK"/target/lib/{libunwind,libc++abi,libc++}.a \
    "$T"/llvm-18/lib/clang/18/lib/x86_64-unknown-linux-gnu/libclang_rt.builtins.a --end-group \
    --as-needed "$O"/stubs/*.so

echo "-- convert"
[ -x "$O/tool" ] || clang++ -std=c++20 -O2 "$N"/{native_app_builder,self_container,elf_object,sce_module_writer}.cpp -lz -o "$O/tool"
[ -x "$O/libcgen" ] || clang++ -std=c++20 -O2 "$N/libc_builder.cpp" -o "$O/libcgen"
"$O/tool" link --in "$O/llvm-pie.elf" --out "$O/eboot.elf" --stub-dir "$O/stubs" \
    --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf
"$O/tool" self --sign --in "$O/eboot.elf" --out "$O/eboot.bin" --magic 0x1D3D154F
"$O/libcgen" "$N/runtime/api-surface.txt" "$N/runtime/imports.txt" "$O/libc.raw.elf"
echo "8ee6e124993e1af26420cb455890fd002f5d6c7e78883c860ce45734e7d002bb  $O/libc.raw.elf" | sha256sum --check --strict
"$O/tool" self --sign --in "$O/libc.raw.elf" --out "$O/libc.prx"
echo "e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036  $O/libc.prx" | sha256sum --check --strict

D=$O/PPSA99740
mkdir -p "$D/sce_sys" "$D/sce_module"
cp "$O/eboot.bin" "$D/"
cp "$O/libc.prx" "$D/sce_module/"
cp "$P"/app/sce_sys/* "$D/sce_sys/"
echo "$D"
