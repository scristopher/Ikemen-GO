# NOTICE

This repository is a **fork of [Ikemen GO](https://github.com/ikemen-engine/Ikemen-GO)** by the Ikemen GO team, ported to
the PlayStation 5. The engine is under the MIT licence in [LICENCE.txt](LICENCE.txt).

The port's own files are in `ps5/`. The changes to the engine are in this repository's git history, on top of
the 1.0.0 release.

Not affiliated with or endorsed by the Ikemen GO team, Elecbyte or Sony.

## Licences of the PS5 parts

Some PS5 files are under the **GPL-3.0-or-later**, or follow code that is:

- `ps5/boilerplate/`, from BlackBearReloaded's ps5-native-app-boilerplate (its `LICENSE` is there), with one fix in
  `sce_module_writer.cpp`. `SDL_ps5joystick.h` is from SDL, under the zlib licence.
- `ps5/sdl2/sdl/platform_freebsd.c`, whose video and controller setup follow the same project.
- The program links [ps5-opengl](https://github.com/BlackBearRevived/ps5-opengl), which is not in this repository.

Anyone who distributes a built PS5 program has to follow the GPL for it.

`ps5/go/go1.27.1-ps5.patch` is from [ps5-tailscale](https://github.com/holdmysocks/ps5-tailscale) and changes
[Go](https://go.dev), under Go's BSD licence. The build also uses the public
[ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk), fetched separately.

The icon in `ps5/app/sce_sys/` is the Ikemen GO logo by Cylia Margatroid,
[CC BY 3.0](https://creativecommons.org/licenses/by/3.0/).
