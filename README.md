# ORBIT PS4

ORBIT is a public source project for a PS4 streaming-style interface. It contains
two separate implementations:

- [`webapp/`](webapp/) — the original HTML, CSS, JavaScript, and TMDB integration.
- [`native/`](native/) — a native OpenOrbis graphics proof-of-concept.

## Current status

The native source is an early 1920x1080 rendering demo. It has not been compiled
or tested with a current PS4 SDK, and it does not provide an installable PKG.

The web application is preserved for reference and development. It is not
currently embedded or executed by the native PS4 proof-of-concept.

Before a production release is possible, the project still needs:

- controller navigation through `libScePad`
- native Arabic text shaping and fonts
- TMDB networking and JSON integration
- poster and media image decoding
- an SDK build and runtime test
- signed and valid PS4 package metadata

## Source archive

Open **Actions → ORBIT PS4 - Source Package → Run workflow** to validate the
repository and download `ORBIT-PS4-SOURCE.zip`.

Do not install a source archive on a PS4. It is source code only.

## Native build

```bash
cd native
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis-PS4-Toolchain
make clean
make
```

The native build target requires an OpenOrbis-compatible Linux x86_64 toolchain
and graphics sample headers. See [`native/README.md`](native/README.md).

## Repository

- Public repository: https://github.com/orbi-t/orbit
- License: [MIT](LICENSE)
