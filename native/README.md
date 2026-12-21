# ORBIT Native PS4 application

This is a native PS4 TMDB discovery app built with OpenOrbis.

## What it does
- Renders a 1920x1080 cinematic home screen using OpenOrbis `Scene2D`.
- Uses the OpenOrbis graphics sample support (`samples/_common/graphics.cpp` and `graphics.h`).
- Calls TMDB directly for trending/popular/top-rated titles, search, and details.
- Downloads and caches poster/backdrop artwork under `/data/orbit/`.
- Supports D-pad navigation, Cross to select/save, Circle to go back, and L1/R1 to switch screens.
- Includes a searchable on-screen keyboard suitable for controller-only input.
- Produces `eboot.bin` and an installable homebrew `.pkg` with the OpenOrbis toolchain.
- Packages the OpenOrbis runtime modules (`libc.prx`, `libSceFios2.prx`, and `right.sprx`) required by the app.

## Important limitations
- This first phase intentionally has no login or ORBIT Cloud dependency.
- TMDB API keys are embedded in the resulting PKG and can be extracted; set usage restrictions and monitor the key in TMDB.
- Playback is not implemented. TMDB provides movie/series metadata and artwork, not streaming rights or media.
- Network/API and controller behavior have not been verified on PS4 hardware.
- The display font is an ASCII bitmap font; Arabic text shaping is not implemented.
- The generated package is unsigned homebrew output, not an official Sony-signed release.
- The package build is validated, but the application has not been tested on PS4 hardware.

## Build on Linux x86_64
Install/use the OpenOrbis PS4 Toolchain release and ensure it includes:
- `bin/linux/create-fself`, `create-gp4`, and `PkgTool.Core`
- `samples/_common/graphics.cpp` and `graphics.h`
- `include/`, `lib/`, and `link.x`

Also install LLVM 18 (`clang-18` and `ld.lld-18`). `PkgTool.Core` requires
OpenSSL 1.1 compatibility libraries and .NET invariant globalization mode on
newer Linux distributions; the GitHub Actions workflow configures these for you.

Then:
```bash
export OO_PS4_TOOLCHAIN="$HOME/OpenOrbis-PS4-Toolchain"
make clean
make pkg
```
Successful output: `IV0000-ORBT00001_00-ORBIT00000000001.pkg` in this directory.

On startup the app requests TMDB trending, popular movie/series, and top-rated
lists. Poster and backdrop images are cached in `/data/orbit/`. Search uses an
on-screen keyboard and can filter to movies or series; title details are loaded
directly from TMDB. Favorites are held in memory for the current app session.

## Android / Termux
Termux on ARM64 is suitable for editing, archiving and uploading this project. The OpenOrbis compiler binaries in the standard release target x86_64 Linux, so the included build-termux.sh only explains the handoff; it does not pretend to build the PS4 package on Android.

## Next engineering stage
The next phase can add the requested QR/device activation screen. Do not treat
TMDB as a source of playable media.
