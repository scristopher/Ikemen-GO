# Ikemen GO: PS5 port

This is a fork of [Ikemen GO](https://github.com/ikemen-engine/Ikemen-GO) 1.0.0 that runs on jailbroken PS5 consoles.
The engine is the work of the Ikemen GO team, not ours. Credits and licences are in [NOTICE.md](NOTICE.md).

Please report problems with the PS5 version here, not to the Ikemen GO team.

## What works

Menus, 1v1 and 4-player matches, sound and Lua mods, at 60 fps in 1920x1080. Tested on firmware 14.23.

Not included: videos, tracker music (XM, MOD, IT, S3M) and Vulkan. Online play has not been tested.

## Building

On 64-bit Linux or WSL, with gcc, zlib, wget, unzip, patch and pkg-config installed:

1. Unpack the [ps5-opengl](https://github.com/BlackBearRevived/ps5-opengl) 1.0.4 SDK to `~/toolchains/ps5-opengl-sdk-1.0.4`.
2. Run `bash ps5/setup-toolchain.sh`.
3. Run `bash ps5/build.sh`.

The app folder is `ps5/build/PPSA99740`. Copy it to `/data/homebrew/` on the PS5.

The game goes to `/data/ikemen-go/`: use the files of the Ikemen GO 1.0.0 release for Linux, without `Ikemen_GO_Linux` and `lib`.
Characters, stages and screenpacks are added there as on a PC. Messages are in `/data/ikemen-go/ps5-log.txt`.

## Controls

| Buttons | |
|---|---|
| D-pad or left stick | directions |
| Cross, Circle, R2 | A, B, C |
| Square, Triangle, R1 | X, Y, Z |
| L1, L2 | D, W |
| Options | Start |
| Touch pad | Menu, back |

---

The rest is upstream's README.

<p align="center">
  <a href="https://ikemen-engine.github.io/">
    <img src="https://github.com/user-attachments/assets/0dcd7ae1-5c9d-44e1-aa32-9ec4b9ed3952" style="width: 699px; alt="IKEMEN GO Logo"/>
  </a>
</p>

Ikemen GO is an open source fighting game engine that supports resources from the [M.U.G.E.N](https://en.wikipedia.org/wiki/Mugen_(game_engine)) engine, written in Google’s programming language, [Go](https://go.dev/). It is a complete rewrite of a prior engine known simply as Ikemen.

## Features
Ikemen GO aims for backwards-compatibility on par with M.U.G.E.N version 1.1 Beta, while simultaneously expanding on its features in a variety of ways.

This does not mean bug-for-bug emulation. Behavior may intentionally differ when matching M.U.G.E.N would mean preserving bugs, quirks, or unnecessarily limiting the engine.

Refer to [our wiki](https://github.com/ikemen-engine/Ikemen-GO/wiki) to see a comprehensive list of new features that have been added in Ikemen GO.

## Installing
Ready-to-use builds are available in the [releases section](https://github.com/ikemen-engine/Ikemen-GO/releases). Stable releases use tags such as `v1.0.0`, while release candidates use tags such as `v1.0.0-rc.1` and are marked as pre-releases. [Nightly builds](https://github.com/ikemen-engine/Ikemen-GO/releases/tag/nightly) are updated after each commit to `develop` and may be less stable.

## Running
Download the ZIP archive that matches your operating system and extract its contents to your preferred location.

On Windows, double-click `Ikemen_GO.exe`.
On macOS or Linux, double-click `Ikemen_GO.command`.

## Developing
These instructions are for those interested in developing the Ikemen GO engine itself. Instructions for creating custom stages, fonts, characters and other resources can be found in the community forum.

### Building
For setup and platform-specific steps, see [BUILDING.md](./BUILDING.md).
It covers Windows, Linux, macOS, and Android.

### Debugging
In order to run the compiled Ikemen GO executable, you will need to download the [engine dependencies](https://github.com/ikemen-engine/Ikemen-GO-Screenpack) and unpack them into the Ikemen-GO source directory. After that, you can use [Goland](https://www.jetbrains.com/go/) or [Visual Studio Code](https://code.visualstudio.com/) to debug.

## Troubleshooting
If you run into any issues with Ikemen Go, you can report it on our [issue tracker](https://github.com/ikemen-engine/Ikemen-GO/issues). It is recommend to read [this page](https://github.com/ikemen-engine/Ikemen-GO/blob/develop/CONTRIBUTING.md) before submitting a bug report.

## References
- [The original reposity of Ikemen GO.](https://osdn.net/users/supersuehiro/pf/ikemen_go/) This project was forked from this repository due to its original author seemingly abandoning the project.

- [The default motif bundled with the engine.](https://github.com/ikemen-engine/Ikemen-GO-Screenpack) Note that this motif is licensed under CC-BY 3 rather than Ikemen GO's source, which is MIT.

## Name
"Ikemen" is an acronym of:

**い**つまでも **完**成しない **永**遠に **未**完成 **エン**ジン  
**I**tsu made mo **K**ansei shinai **E**ien ni **M**ikansei **EN**gine

## License
Ikemen GO engine is under the MIT License.
Bundled screenpack assets are under Creative Commons licenses.
See [LICENCE.txt](LICENCE.txt) for more details.
This program dynamically links FFmpeg (LGPL v2.1).

The exact corresponding source for the FFmpeg build is provided on the [release page](https://github.com/ikemen-engine/Ikemen-GO/releases/latest) as `src_ffmpeg.tar.gz`. You may rebuild this application against a modified FFmpeg.
