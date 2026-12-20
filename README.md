# ORBIT PS4

Repository layout:
- `webapp/` — original ORBIT HTML/CSS/JavaScript + TMDB integration.
- `native/` — early native PS4 graphics proof-of-concept source.
- `.github/workflows/package-source.yml` — GitHub Actions workflow that validates the source tree and uploads a ZIP artifact.

## Run the workflow
Open **Actions → ORBIT PS4 - Source Package → Run workflow**.
The workflow currently packages and validates source files. It does **not** compile `eboot.bin` or create an installable PKG.

## PS4 build status
The native code is an early proof-of-concept and has not been compiled or tested. The original web app is preserved but is not yet running inside a PS4 native app. A compatible browser/runtime or a native UI port, controller support, Arabic text rendering, networking and packaging still need implementation.

Do not install the source archive on a PS4.
