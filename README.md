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

1. Choose a destination folder, prefix, format,
   rotation and the resolution for each acquisition mode. The next number
   is discovered from existing files with that prefix; it can be edited.
2. Select **Acquire preview** to acquire the entire platen in color at 100 dpi.
   Move or resize the single rectangle. It is reused across subsequent scans.
3. Press Color, Gray or B/W on the scanner (or in the application). A page
   is acquired, oriented, saved automatically and displayed. The file number
   advances only on successful saving.
4. Press Delete to permanently remove the most recent eligible file from this
   session and reuse its number. The image display becomes empty; the crop
   and cached preview remain available.

Use **Crop preview** and **Last page** to switch between the cached images
without scanning again. Use the mouse wheel for zoom, Fit or 100% to change scale, and drag with
the middle/right mouse button to pan (left drag also pans in page view).
Use the three rotation buttons to rotate the last saved page and update its
file without changing its number or the automatic rotation setting. The preview
remains in physical platen orientation. Open **Preferences** for the number
width, JPEG quality and binary threshold.
Settings are retained across launches. No acquisition occurs on launch or
while editing settings. PNG is the default; JPEG and optional TIFF are
available. New acquisitions never overwrite existing files: choose a different next
number, prefix or destination if a collision is reported.

This is an early development version. The initial version was exercised
on the physical scanner by the project owner; this update has been tested
with the simulation backend. See the project state for remaining validation.
See [project state](docs/PROJECT_STATE.md), [requirements](docs/REQUIREMENTS.md),
[architecture](docs/ARCHITECTURE.md) and [development](docs/DEVELOPMENT.md).
