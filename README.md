# ORBIT PS4

ORBIT is a public source project for a PS4 movie-discovery interface. It contains
two separate implementations:

- [`webapp/`](webapp/) — the original HTML, CSS, JavaScript, and TMDB integration.
- [`native/`](native/) — a native OpenOrbis app with TMDB discovery and controller navigation.

## Current status

The native PS4 app loads trending titles, popular movies and series, and top-rated
movies directly from TMDB. It has a cinematic home screen, search, movie/series
details, session favorites, cached artwork, and D-pad/controller input.
Login and the ORBIT Cloud API are intentionally not part of this first UI build.

The web application is preserved for reference and development. It is not
currently embedded or executed by the native PS4 proof-of-concept.

The application does not play movies; TMDB provides discovery metadata and
artwork only. Playback and device activation can be added in a later phase.
Controller and network behavior still need testing on PS4 hardware. The
community toolchain produces unsigned homebrew packages, not official Sony
signed releases.

## Build a PS4 package

Open **Actions → Build ORBIT PS4 PKG → Run workflow**. The workflow downloads
the pinned OpenOrbis toolchain, builds the native application, creates the PKG,
and uploads it as the `ORBIT-PS4-PKG` artifact.
The workflow accepts `ORBIT_TMDB_API_KEY` from repository Actions secrets and
otherwise uses the key already configured for the web app. It writes the key
only to a build-time header. A key compiled into a public PKG is extractable;
TMDB API keys should be treated as public client credentials and
restricted/monitored in TMDB settings.

The artifact is a homebrew package for compatible test environments. It is not
an official Sony-signed release and requires a compatible PS4 setup to install.
The current native package is version `01.04` and includes the OpenOrbis runtime
modules. Remove earlier ORBIT builds before installing this one.

## Build locally

```bash
cd native
export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis-PS4-Toolchain
make clean
make pkg
```

For a local build, set `ORBIT_TMDB_API_KEY` in `native/src/tmdb_config.h` before
building; do not commit a real key.

The native build target requires an OpenOrbis-compatible Linux x86_64 toolchain.
See [`native/README.md`](native/README.md).

## Repository

- Public repository: https://github.com/orbi-t/orbit
- License: [MIT](LICENSE)
