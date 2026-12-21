# ORBIT PS4

ORBIT is a public source project for a PS4 streaming-style interface. It contains
two separate implementations:

- [`webapp/`](webapp/) — the original HTML, CSS, JavaScript, and TMDB integration.
- [`native/`](native/) — a native OpenOrbis graphics proof-of-concept.

## Current status

The native PS4 build now has an ORBIT CLOUD client. On launch it discovers the
API through `https://orbit.lxi.be/v1/bootstrap`, checks a saved device token,
supports device-code activation, and loads remote UI configuration,
announcements, categories, and movie/series catalog endpoints. The network and
JSON code is isolated in `native/src/orbit_api.*`.

The web application is preserved for reference and development. It is not
currently embedded or executed by the native PS4 proof-of-concept.

The native interface remains an early proof-of-concept. Search, detail pages,
QR rendering, video playback, full Arabic shaping, and interactive remote UI
layout are not implemented yet. The configured API host could not be resolved
from the build environment, so live API compatibility has not been verified.

Before a production release is possible, the project still needs:

- full controller navigation through `libScePad`
- search, movie/series detail views, and playback integration
- QR rendering for device activation
- native Arabic text shaping and fonts
- poster and media image decoding
- controller testing on PS4 hardware
- official Sony signing (the community toolchain produces homebrew packages)

## Build a PS4 package

Open **Actions → Build ORBIT PS4 PKG → Run workflow**. The workflow downloads
the pinned OpenOrbis toolchain, builds the native application, creates the PKG,
and uploads it as the `ORBIT-PS4-PKG` artifact.

The artifact is a homebrew package for compatible test environments. It is not
an official Sony-signed release and requires a compatible PS4 setup to install.
The current native package is version `01.03` and includes the OpenOrbis runtime
modules. Remove earlier ORBIT builds before installing this one.

## Build locally

```bash
cd native
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis-PS4-Toolchain
make clean
make pkg
```

The native build target requires an OpenOrbis-compatible Linux x86_64 toolchain.
See [`native/README.md`](native/README.md).

## Repository

- Public repository: https://github.com/orbi-t/orbit
- License: [MIT](LICENSE)
