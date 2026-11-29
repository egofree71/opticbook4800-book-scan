# OpticBook 4800 Scanner

A native Linux desktop application for scanning books with the Plustek
OpticBook 4800. It uses Qt 6 Widgets and the SANE API directly, with the
separately installed OpticBook 4800 backend. It is not a general-purpose
scanner frontend.

## Build and run

On Debian, Ubuntu or Linux Mint with Qt 6.4 or newer:

```sh
sudo apt install build-essential cmake pkg-config qt6-base-dev libsane-dev qt6-image-formats-plugins
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
./build/opticbook4800-scanner
```

The TIFF image plugin is optional. Install the OpticBook 4800 SANE backend
separately and use its ordinary-user setup. Do not run this application as
root. Close other SANE frontends and button pollers before starting it.

## Workflow

1. Choose a destination folder, prefix, number width, next number, format,
   rotation and the resolution for each acquisition mode.
2. Select **New preview** to acquire the entire platen in color at 100 dpi.
   Move or resize the single rectangle. It is reused across subsequent scans.
3. Press Color, Gray or B/W on the scanner (or in the application). A page
   is acquired, oriented, saved automatically and displayed. The file number
   advances only on successful saving.
4. Press Delete to permanently remove the most recent eligible file from this
   session and reuse its number. The image display becomes empty; the crop
   and cached preview remain available.

Use the mouse wheel for zoom, Fit or 100% to change scale, and drag with
the middle/right mouse button to pan (left drag also pans in page view).
Settings are retained across launches. No acquisition occurs on launch or
while editing settings. PNG is the default; JPEG and optional TIFF are
available. Existing files are never overwritten: choose a different next
number, prefix or destination if a collision is reported.

This is an initial development version, validated offline against the
simulation backend. Physical testing and ergonomic feedback are still needed.
See [project state](docs/PROJECT_STATE.md), [requirements](docs/REQUIREMENTS.md),
[architecture](docs/ARCHITECTURE.md) and [development](docs/DEVELOPMENT.md).
