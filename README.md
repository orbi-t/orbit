# ORBIT PS4

ORBIT is a public source project for a PS4 streaming-style interface. It contains
two separate implementations:

- [`webapp/`](webapp/) — the original HTML, CSS, JavaScript, and TMDB integration.
- [`native/`](native/) — a native OpenOrbis graphics proof-of-concept.

## Current status

The native source is an early 1920x1080 rendering demo. It is not the full
web-based streaming application.

The web application is preserved for reference and development. It is not
currently embedded or executed by the native PS4 proof-of-concept.

Before a production release is possible, the project still needs:

- controller navigation through `libScePad`
- native Arabic text shaping and fonts
- TMDB networking and JSON integration
- poster and media image decoding
- controller testing on PS4 hardware
- official Sony signing (the community toolchain produces homebrew packages)

## Build a PS4 package

Open **Actions → Build ORBIT PS4 PKG → Run workflow**. The workflow downloads
the pinned OpenOrbis toolchain, builds the native application, creates the PKG,
and uploads it as the `ORBIT-PS4-PKG` artifact.

The artifact is a homebrew package for compatible test environments. It is not
an official Sony-signed release and requires a compatible PS4 setup to install.
The current native package is version `01.01` and includes the OpenOrbis runtime
modules. Remove the earlier `01.00` build before installing this one.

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
