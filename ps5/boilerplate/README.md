# Vendored PS5 app tooling (not our code)

These files come from a fork of **BlackBearReloaded's ps5-native-app-boilerplate**, licensed
**GPL-3.0-or-later** (see `LICENSE`), and are kept unchanged from that fork.

| Path | What it is |
|---|---|
| `tooling/native/app_crt.cpp` | `_start`: runtime init, constructors, calls `main` (linked into the app) |
| `tooling/native/ps5-pie.ld`, `app-symbols.map` | Linker script and symbol visibility for the intermediate PIE |
| `tooling/native/{native_app_builder,elf_object,sce_module_writer,self_container}.*`, `hash.hpp` | Host tool: PIE to PS5 ELF conversion and FSELF signing |
| `tooling/native/libc_builder.cpp`, `runtime/*.txt` | Generator of the clean-room `sce_module/libc.prx` loader companion |
| `tooling/prospero-clang18` | Compiler wrapper: target `x86_64-sie-ps5` with the SDK paths |
| `include/SDL_ps5joystick.h` | Pad structures and prototypes, from SDL's PS5 support (zlib licence, `include/SDL-LICENSE.txt`) |

Because `app_crt.cpp` is linked into `eboot.bin`, a released build carries GPL-3.0 obligations
for that part. The public ps5-payload-sdk (github.com/ps5-payload-dev/sdk, v0.42) and LLVM 18
are build-time tools fetched separately (see `../README.md`), not stored here.
