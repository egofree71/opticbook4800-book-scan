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
separately and use its ordinary-user setup. Version 0.1.4 and later require the driver
revision `frontend-busy-status` or a compatible newer revision exposing
`scan-busy`. For live image display, use `progressive-sane-read` (30 November
2026) or newer. Older compatible backends still work but may deliver pixels
only at the end. Update the driver before starting the application. Do not run this application as
root. Close other SANE frontends and button pollers before starting it.
Power on and connect the scanner before launching the application. The main
window opens only after successful automatic SANE discovery and opening. If
startup fails, acknowledge the error, resolve the cause and restart the application.

## Workflow

1. Choose a destination folder, prefix, format,
   rotation and the resolution for each acquisition mode. The next number
   is discovered automatically before each scan from existing files with that prefix.
2. Select **Acquire preview** (the eye icon in the toolbar) to acquire the entire platen in color at 100 dpi.
   Each successful preview resets the selection to the entire platen. Move or resize the single rectangle as needed.
   Its dimensions in millimeters appear in the footer. The selection is reused across subsequent scans and restarts until a new preview succeeds.
3. Press Color, Gray or B/W on the scanner (or in the application). A page
   is acquired, oriented, saved automatically and displayed. The file number
   is based on the files actually saved, not a manually editable counter.
4. Press Delete to permanently remove the most recent eligible file from this
   session and normally reuse its number (unless the directory has changed externally). The image display becomes empty; the crop
   remains available for the next scan.

The top icon toolbar groups zoom, two manual quarter-turns, preview and three scan modes, Delete
and Settings, with 40-logical-pixel icons. Hover over an icon for its action name. The right panel keeps
the scan/output settings, Cancel and
conditional save recovery commands. The supplied SVG artwork is embedded;
Qt installations without SVG rendering use embedded 96-pixel PNG versions
of the same icons (no additional runtime dependency).

To change the selection after a final scan, acquire a new preview. Each successful preview or saved page replaces the previous view. Zoom actions are disabled when the displayed view is empty. Use the mouse wheel for zoom, Fit or 100% to change scale, and drag with
the middle/right mouse button to pan (left drag also pans in page view).
Use the two toolbar rotation actions (two quarter-turns for 180°) to rotate the last saved page and update its
file without changing its number or the automatic rotation setting. The preview
remains in physical platen orientation. During a scanning session, the output
directory is reserved for this application: Delete removes the eligible last
page by its recorded path and manual rotation replaces it from the cached
image, even if its file was changed externally. Perform post-processing after
the session. Open **Settings** in the toolbar for the number
width, JPEG quality and binary threshold.
Settings are retained across launches. No acquisition occurs on launch or
while editing settings. PNG is the default; JPEG and optional TIFF are
available. New acquisitions never overwrite existing files. Retry a scan after
a collision; numbering will be rediscovered. A failed save retains the acquired
page for retry at its original path or explicit discard.
The image appears progressively in fit mode during acquisition, including
full-platen preview and the selected automatic page orientation. The footer
shows the operation name and received-row progress until the complete image
is available. A small translucent, animated spinner stays centered over the
image during preparation, progressive receipt, saving and backend release.
It also indicates other active operations; operation failures appear in a dialog. View navigation and crop editing
are unavailable during acquisition, saving and interrupted-scan return.
Cancellation or acquisition failure restores the preceding cached view;
only the complete validated frame is saved. The idle footer shows the scan area in preview mode and file metadata in page mode.
After every acquisition, scan and file commands remain disabled until the
driver has released its worker. The spinner disappears when the acquisition
and any saving are finished and the driver has released its worker. Successful
return leaves the finished image and its metadata visible without an extra message. Panel presses during that interval are
ignored; cancellation itself is not an error. Ctrl+C, SIGTERM and SIGHUP
request the same orderly close as the window close button. If the scanner is switched off during an open session, a scan
request reports an error; after power-on, scanning can normally resume without
restarting the application. If backend activity cannot be verified after an
acquisition, the application reports the error and closes.
TIFF uses lossless LZW compression. JPEG is best avoided for
packed black-and-white pages. New files respect the startup umask; rotation
preserves existing Unix permission bits. At 1200 dpi, color can require over
1 GiB of working memory (additional memory for 90-degree rotation).

Version 0.1.22 simplifies the preview workflow: a successful preview resets
the selection to the full platen, with live dimensions in the footer. Remove
the cached view switches and separate full-area reset.
Version 0.1.21 matches the Preview icon frame to the three scan-mode icons.
Version 0.1.20 moves Acquire preview to the toolbar before the scan modes and
removes the dedicated manual half-turn action; automatic 180° rotation remains
unchanged. Version 0.1.19 revises the Fit icon with thinner inward-pointing arrows,
retaining the existing frame and action behavior. Version 0.1.18 uses the same warm brown for both magnifier handles as for
the color scan icon border. Version 0.1.17 differentiates the rotation controls with emerald green and
a warm brown border for the color scan icon. Version 0.1.16 widens the three scan-mode pictograms by 10% without changing
their height or the toolbar layout. Version 0.1.15 replaces the half-turn toolbar icon with two blue arrows, without a text label.
Version 0.1.14 disables zoom actions for an empty view. Version 0.1.13 updates the fit, rotation and scan-mode artwork without changing
command behavior or toolbar size. Version 0.1.12 increases toolbar icon size from 32 to 40 logical pixels.
Version 0.1.11 moves the twelve primary actions to a fixed icon toolbar
without changing their behavior. Version 0.1.10 replaces the central activity panel with a continuous translucent
spinner and moves operation text to the footer. Version 0.1.9 addresses the focused 0.1.8 audit, with orderly signal-driven
shutdown and a release interlock for successful scans; the owner confirmed
the targeted physical checks on Linux Mint on 30 November 2026. Version 0.1.8
adds bounded progressive display; the owner confirmed the targeted physical
GUI checks on Linux Mint on 30 November 2026. Version 0.1.7 removes manual connection and requires
successful scanner opening at startup; the owner confirmed its targeted physical
startup checks on 30 November 2026. Version 0.1.6 passed targeted physical
validation on Linux Mint on 30 November 2026 with the matching backend,
including cancellation, automatic control re-enabling and recovery after
power-on. Offline simulation tests passed after correcting an intermittent
synchronization issue in the scripted-button GUI test. Long physical sessions
remain unverified.
See [project state](docs/PROJECT_STATE.md), [requirements](docs/REQUIREMENTS.md),
[architecture](docs/ARCHITECTURE.md) and [development](docs/DEVELOPMENT.md).
