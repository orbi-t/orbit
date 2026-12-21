# ORBIT Native PS4 application

This is a **native PS4 graphics proof-of-concept**, not yet the full HTML/TMDB application.

## What it does
- Builds a basic 1920x1080 ORBIT-branded screen using OpenOrbis `Scene2D`.
- Uses the OpenOrbis graphics sample support (`samples/_common/graphics.cpp` and `graphics.h`).
- Produces `eboot.bin` and an installable homebrew `.pkg` with the OpenOrbis toolchain.
- Packages the OpenOrbis runtime modules (`libc.prx`, `libSceFios2.prx`, and `right.sprx`) required by the app.
- Connects to `https://orbit.lxi.be` through the `/v1` API, supports device-code activation, and loads remote catalog/UI data.
- Preserves the original HTML/CSS/JS project under `data/orbit-web/` for the next integration stage.

## Important limitations
- The HTML project is **not executed** by this native proof-of-concept.
- Search, detail views, playback, Arabic shaping, and interactive remote layout are not implemented yet.
- The backend hostname could not be resolved from the build environment, so live API responses and PS4 TLS connectivity have not been verified.
- The activation code and URL are shown, but QR-code rendering and user-facing account/login screens are not implemented yet.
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

On startup the app calls `GET /v1/bootstrap`, checks `/v1/me` if a saved device
token exists, then requests and polls a device code when needed. The token is
stored under `/data/orbit_access_token` and is not written to logs. D-pad input
and complete navigation are still pending; Cross retries a failed connection,
and Options revokes an active device link.

## Android / Termux
Termux on ARM64 is suitable for editing, archiving and uploading this project. The OpenOrbis compiler binaries in the standard release target x86_64 Linux, so the included build-termux.sh only explains the handoff; it does not pretend to build the PS4 package on Android.

## Next engineering stage
Replace the static screen with a native interface and implement:
1. DualShock 4 input via `libScePad`.
2. Text rendering (including Arabic shaping/font support).
3. TMDB HTTP client and JSON parsing.
4. Image decoding and poster caching.
5. Only then, decide whether to port/embed a browser engine to run the original HTML app.
