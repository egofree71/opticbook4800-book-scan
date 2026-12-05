# OpticBook 4800 Book Scan

A native Linux desktop application for scanning books with the Plustek
OpticBook 4800. It uses Qt 6 Widgets and the SANE API directly, with the
separately installed OpticBook 4800 backend. It is not a general-purpose
scanner frontend.

## License

Copyright © 2026 Philippe De Pol.

This project is licensed under the GNU General Public License, version 3.0
or (at your option) any later version (SPDX: `GPL-3.0-or-later`).
See [LICENSE](LICENSE) for the GPL v3 text. The software is provided
without warranty, as described in the license.

C++ sources, tests and shell scripts carry SPDX copyright and license notices.
Other project files are covered by the central metadata in
[REUSE.toml](REUSE.toml). External dependencies, including Qt and libsane,
retain their own licenses.

## Build and run

On Debian, Ubuntu or Linux Mint with Qt 6.4 or newer:

```sh
sudo apt install build-essential cmake pkg-config qt6-base-dev libsane-dev qt6-image-formats-plugins
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
./build/opticbook4800-book-scan --version
./build/opticbook4800-book-scan
```

The application uses an embedded flatbed scanner icon even when run directly
from the build directory. Optional installation with `cmake --install build`
(with appropriate permissions for the installation prefix) also installs a
Linux desktop launcher and its SVG/PNG icons.
Installation uses CMake's GNUInstallDirs: by default the executable is under
`bin` and the launcher and icons under `share`, relative to the install prefix.
Use `CMAKE_INSTALL_BINDIR` and `CMAKE_INSTALL_DATADIR` at configuration time
to customize those directories; nonstandard paths must be in the appropriate
desktop executable and data search paths. See the
[staged installation check](docs/DEVELOPMENT.md#installation-layout-checks).

### Upgrading from development versions through 0.1.56

The executable, desktop launcher and application icon ID are now
`opticbook4800-book-scan`. The Qt settings identity is now
`OpticBook4800BookScan` (organization `OpticBook4800`). Existing settings
are not migrated automatically. To retain them, close both versions of the
application before copying the old configuration, and do so before starting
version 0.1.57 for the first time:

```sh
config="${XDG_CONFIG_HOME:-$HOME/.config}/OpticBook4800"
cp -n -- "$config/OpticBook4800Scanner.conf" "$config/OpticBook4800BookScan.conf"
```

Skip the copy if the old file does not exist or if you prefer fresh defaults.
The copy does not overwrite an existing new configuration. The per-user
instance lock also moves to the new application configuration directory;
do not run the old and new versions concurrently. If upgrading an installed
copy, uninstall the old executable, launcher and icons using its original
installation manifest (review the paths and installation prefix first), then
install the new version. Do not use a staged test installation manifest
to uninstall a real installation.
A build-directory-only copy can simply use a fresh build directory.

The TIFF image plugin is optional. Install the OpticBook 4800 SANE backend
separately and use its ordinary-user setup. Version 0.1.4 and later require the driver
revision `frontend-busy-status` or a compatible newer revision exposing
`scan-busy`. For live image display, use `progressive-sane-read` (30 November
2026) or newer. Older compatible backends still work but may deliver pixels
only at the end. Update the driver before starting the application. Do not run this application as
root. Close other SANE frontends and button pollers before starting it.
The main window opens immediately, even with the scanner powered off, asleep
or disconnected, showing the black full platen with the stored editable
selection. No acquisition occurs until requested. Scan, preview and toolbar
Settings actions remain disabled until automatic opening succeeds. The footer
explains how to wake or connect the scanner; opening the dedicated backend
is retried approximately every 2.5 seconds without enumerating other SANE backends. Selection, scan resolution and output controls remain
editable offline; toolbar Settings requires a connected scanner. Genuine opening
or compatibility errors still show a diagnostic and close after acknowledgment.
The About button at the right of the toolbar shows the application version,
project links, copyright, license, contact email and technology references, even without
the scanner. Use GitHub Issues for technical reports and feedback.

## Workflow

1. Choose a destination folder, prefix, format,
   rotation and the resolution for each acquisition mode. The next number
   is the smallest available positive number, discovered before each scan from
   existing names with that prefix and format. Deleting an image in the file
   manager between scans makes its number available again. PNG, JPEG and TIFF have independent sequences; switching
   back to a format resumes its sequence. JPEG and TIFF extension aliases
   are recognized, regardless of case.
2. The black startup platen shows the stored selection; scan directly or use **Preview** (the eye icon in the toolbar) to acquire the entire platen in color at 100 dpi.
   All previews preserve the selection. Move or resize the single rectangle as needed (at least 12.7 mm wide and high); right-click the preview and choose **Select entire platen** to reset it without scanning.
   Its dimensions in millimeters appear in the footer. The selection is reused across scans and restarts; invalid stored geometry falls back to the full platen.
3. Press Color, Gray or B/W on the scanner (or in the application). A page
   is acquired, oriented, saved automatically and displayed. The file number
   is based on the files actually saved, not a manually editable counter. Alternating
   rotation follows this number and the persisted rotation policy, including after restarting.
4. Press Delete to permanently remove the most recent eligible file from this
   session. The next scan fills the lowest available number, which may be an earlier gap. The image display becomes empty; the crop
   remains available for the next scan. If the eligible file was already deleted externally, Delete clears the same state without an error.

The top icon toolbar groups zoom, two manual quarter-turns, preview and three scan modes, Delete
and Image settings, with 40-logical-pixel icons. Hover over an icon for its action name. The right panel keeps
the **Scan resolution (dpi)** and output settings, conditional cancellation and
save recovery commands. Both groups share an aligned field column; the wider
right panel preserves space for output fields. Cancel scan is visible only during acquisition (including
preview and preparation); click it or press Esc to cancel. It displays
Cancelling… and is disabled until the acquisition result arrives, then hides
during saving or backend release. A compact folder icon opens the destination
directory chooser, leaving more space for the editable path. The supplied SVG artwork is embedded;
Qt installations without SVG rendering use embedded 96-pixel PNG versions
of the same icons (no additional runtime dependency). The default light
appearance uses Qt Fusion and an embedded stylesheet, including the arrow
images for drop-down and spin-box controls. No external theme files or
launch arguments are required.

To change the selection after a final scan, acquire a new preview. Each
successful preview or saved page replaces the previous view. The preview
always fits the entire platen, including after a window resize; zoom, Fit,
100%, wheel zoom and panning are disabled. Left drag edits the selection.
In page view, use the mouse wheel for zoom, Fit or 100% to change scale,
and drag with any mouse button to pan. Horizontal and vertical scroll bars
appear only on overflowing axes and stay synchronized with mouse navigation.
The image is bounded at its edges; an axis that fits is centered. Fit, preview,
empty and transient acquisition views have no scroll bars. Zoom actions are
also disabled when the view is empty.
Use the two toolbar rotation actions (two quarter-turns for 180°) to rotate the last saved page and update its
file without changing its number or the automatic rotation setting. The preview
remains in physical platen orientation. You can delete unwanted images in the
file manager between scans. Delete removes the eligible last page by its
recorded path, not the highest number, and manual rotation replaces it from
the cached image, even if its file was changed externally. Do not replace or
edit the eligible file externally; perform post-processing after the session. Open **Settings** in the toolbar for tonal adjustments and the binary threshold method.
In Output, Automatic numbering is checked by default and uses at least four
digits. Uncheck it to enter an exact filename (the selected format supplies
the extension). Alternating even/odd rotation is unavailable in this mode.
The gear beside Format opens a separate modal for JPEG quality (linked slider and percentage field, default 95%)
or a TIFF LZW compression checkbox (lossless, checked by default), without acquiring a preview.
In Black and white, use the **Automatic** (default with a supporting
backend) or **Manual** radio button. The manual slider and numeric field share the 0–255
range; they are disabled in automatic mode but retain their last value.
The default manual threshold is 129. Automatic mode requires the backend's
`adaptive-threshold` option (use `adaptive-threshold-exact` or newer).
With an older compatible driver, Manual remains usable and the saved automatic
preference is retained. Existing saved threshold values are preserved; legacy
values other than 128 also retain manual mode. Legacy 128 was saved even
without an explicit choice, so it is retained as the manual value but the
method defaults to automatic when available.
Settings are retained across launches. No acquisition occurs on launch or
while editing settings. Opening Settings when no real platen preview is displayed acquires one
in the main window first, preserving the selected rectangle. PNG is the default; JPEG and optional TIFF are
available. Numbered acquisitions never overwrite existing files. Unnumbered
acquisitions require confirmation before replacing an existing regular file;
Cancel leaves it unchanged and does not start a scan. Retry a scan after
a collision; numbering will be rediscovered when enabled. A failed save retains the acquired
page for retry at its original path or explicit discard. Destination access is checked before
acquisition, but storage errors can still occur during saving. If an approved literal target
has disappeared, retry can publish the retained page only without replacing any file.
The image appears progressively in fit mode during acquisition, including
full-platen preview and the selected automatic page orientation. The footer
shows the operation name and received-row progress until the complete image
is available. A small translucent, animated spinner stays centered over the
image during preparation, progressive receipt, saving and backend release.
It also indicates other active operations; operation failures appear in a dialog. A deferred close
is indicated in the footer until the operation finishes. View navigation and crop editing
are unavailable during acquisition, saving and interrupted-scan return.
Cancellation or acquisition failure restores the preceding cached view;
only the complete validated frame is saved. The idle footer shows the scan area in preview mode and file metadata in page mode. Filenames retain their literal characters, and sizes use decimal KB below 1 MB and MB with one decimal above that threshold.
After every acquisition, scan and file commands remain disabled until the
driver has released its worker. The spinner disappears when the acquisition
and any saving are finished and the driver has released its worker. Successful
return leaves the finished image and its metadata visible without an extra message. Panel presses during that interval are
ignored; cancellation itself is not an error. Ctrl+C, SIGTERM and SIGHUP
request the same orderly close as the window close button. Open dialogs are
rejected on exit; unaccepted edits and overwrite confirmations are discarded.
The startup configuration and instance-lock error dialogs also close on these signals.
A failed save still requires retry or explicit discard. Physical buttons are
suspended during dialogs; after a brief dialog they may remain suspended for
approximately three seconds to allow the backend to discard retained presses.
The on-screen commands remain available after the dialog closes.
If the scanner is switched off during an open session, a scan
request racing disconnection reports an error; while absence is detected,
scan and preview commands are disabled. Image/file operations remain available.
After power-on, scanning can normally resume without restarting or acquiring
an automatic preview. If backend activity cannot be verified after an
acquisition, the application reports the error and closes.
TIFF supports lossless LZW compression or uncompressed output. JPEG is best avoided for
packed black-and-white pages. New files respect the startup umask; rotation
preserves existing Unix permission bits. At 1200 dpi, color can require over
1 GiB of working memory (additional memory for 90-degree rotation).

The current version is **0.1.61**. All three editable resolution lists offer
100, 200, 300, 400 and 600 dpi; any integer from 100 to 1200 dpi is accepted.
The Settings dialog uses Color, Grayscale and Black and white pages.
The selected category identifies the page without repeated headings.
With the `standby-cold-init` backend revision, automatic standby is always
active: the application asks the firmware to arm its timer after approximately
five minutes at rest; deep standby occurs roughly five more minutes later.
Pre-standby does not prevent scanning. When deep standby removes USB, press
a scanner button to wake it; the wake press does not intentionally trigger
a scan. When closing before pre-standby, the timer is armed immediately so
the scanner can sleep after approximately five minutes without a background
service. Closing during pre-standby leaves its original countdown intact.
A busy arm has a limited retry policy; other refusals are shown without a
modal dialog. Opening or reconnecting explicitly disarms a prior timer.
The matching backend can arm from recognized cold HOME without movement,
lamp or acquisition. Older standby-audit versions still refuse cold arm
until a scan; legacy backends without the standby options remain compatible.
The main standby workflow was physically validated on Linux Mint with 0.1.46 (4 December): timer cancellation and rearm, acquisition during
pre-standby, ten-minute automatic expiry, wake/reconnect and recalibration,
and five-minute expiry after closing. The startup wait was observed while
asleep. Version 0.1.47 places image metadata and scanner notices on one
full-width footer row; clipped text remains available on hover. Version 0.1.48
removes the automatic startup acquisition and aligns the footer inset;
the new cold-init workflow was physically exercised on Mint on 4 December
2026, including direct scanning without preview, wake, cold idle/close
arm, reopen disarm and automatic preview for Settings. All seven CTest
suites passed after a test-only footer assertion fix. See
[development](docs/DEVELOPMENT.md#startup-and-standby--0148) for scope.
Version 0.1.49 removes the startup waiting dialog. Version 0.1.50 opens
the dedicated backend directly, avoiding repeated initialization of unrelated
SANE backends during offline startup. The owner confirmed the Mint build and targeted physical startup checks for 0.1.50; the CTest result was not explicitly reported. Version 0.1.51 adds footer rendering and size-format polish. The backend is unchanged.
Settings forms share a single-line label column and consistent field spacing.
Color and Grayscale offer independent gamma, brightness and contrast; Color
also offers saturation. Adjustment scales and defaults are compatible with
Book Pavilion: Color gamma 1.20, brightness +15, contrast +35, saturation 0;
Grayscale gamma 2.00, brightness 0, contrast 0. Gamma ranges from 0.01 to 4.00.
For uncorrected output, select gamma 1.00 and all other adjustments 0. Existing
pre-0.1.37 tonal preferences are reset silently once; other settings
are preserved. Automatic levels and smoothing are not applied. The main preview
shows committed Color adjustments progressively, including the completed image.
Unreceived rows retain the neutral placeholder. Settings reuses the
uncorrected source and selected area (green-channel approximation for grayscale).
Only the currently displayed real platen preview is reusable. When a saved page,
empty view or synthetic black platen is displayed, opening Settings acquires a fresh full-platen
preview before opening the dialog, preserving the existing crop. The old raw
preview is discarded when the page view replaces it. If acquisition is cancelled
or fails recoverably, Settings opens without a sample after backend release
and any error acknowledgment. There is no separate Settings Preview button.
Edits update only the Adjusted comparison; OK commits them and refreshes a
currently displayed main-window preview without scanning again. Cancel leaves
committed adjustments unchanged. Previously saved pages are not reprocessed.
Opening Settings after a saved page replaces its view with a preview on success;
manual rotation of that page is then unavailable, but Delete remains available.
See [project state](docs/PROJECT_STATE.md), [requirements](docs/REQUIREMENTS.md),
[architecture](docs/ARCHITECTURE.md) and [development](docs/DEVELOPMENT.md)
for current behavior, validation and known limits. Git records the release history.
