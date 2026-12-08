# OpticBook 4800 Book Scan

A native Linux desktop application for scanning books with the Plustek
OpticBook 4800. Scan successive pages using the scanner's physical buttons,
with a persistent crop, automatic file naming and rotation, and immediate
image feedback. The application uses Qt 6 Widgets and the SANE API directly;
it is not a general-purpose scanner frontend.

<p align="center">
  <img src="docs/images/book-scan-manuscript.webp"
       width="600"
       alt="OpticBook 4800 Book Scan interface with an illuminated manuscript">
</p>

<p align="center">
  <em>Illustrative view of Book Scan with an illuminated manuscript.</em>
</p>

## Features

- Color, grayscale and packed black-and-white scans with independent DPI settings.
- Full-platen preview and a reusable rectangular selection, saved between sessions.
- Progressive display, zoom, pan and rotation of the last saved page.
- Automatic numbering and optional alternating 180° rotation.
- PNG, JPEG and optional TIFF output, with encoder settings and save recovery.
- Physical Color, Gray, B/W and Delete buttons, as well as on-screen controls.
- Manual tonal adjustments, adaptive or manual B&W thresholding, and automatic
  standby with a supporting backend.

## Requirements

- Linux and a Plustek OpticBook 4800, with the separately installed
  [OpticBook 4800 SANE backend](https://github.com/egofree71/opticbook4800-sane).
  The backend must expose `scan-busy`; use the current compatible driver for
  progressive delivery, adaptive thresholding, presence and standby support.
  Book Scan 0.1.68 or later supports both `Lineart` and the legacy
  `Black & White` mode names. Update Book Scan before installing a
  backend that advertises only `Lineart`.
- Qt 6.4 or newer, libsane and the Qt image plugins for JPEG/TIFF as needed.
- To build: a C++17 compiler, CMake 3.20 or newer, and pkg-config.

Set up scanner access for an ordinary user according to the driver instructions.
Do not run the application as root. Close other scanner frontends and button
pollers before using it.

## Build and install

DEB and RPM package build instructions (pre-release): [docs/PACKAGING.md](docs/PACKAGING.md).

On Debian, Ubuntu or Linux Mint providing Qt 6.4 or newer:

```sh
sudo apt install build-essential cmake pkg-config qt6-base-dev libsane-dev qt6-image-formats-plugins
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
./build/opticbook4800-book-scan --version
./build/opticbook4800-book-scan
```

The default tests need no scanner; see [Development](docs/DEVELOPMENT.md)
for integration with the isolated simulation backend. TIFF requires its Qt
image plugin. The application can also be installed with
`sudo cmake --install build` for the default system prefix, including the
desktop launcher, icons and AppStream metadata. For a user-writable prefix, configure with
`-DCMAKE_INSTALL_PREFIX=...` and install without `sudo`.
The default destinations are `bin` and `share` under the prefix; CMake's
`CMAKE_INSTALL_BINDIR` and `CMAKE_INSTALL_DATADIR` can customize them.
Custom locations must be discoverable by the desktop and in `PATH` as needed.
For removal, review `build/install_manifest.txt` and remove only the listed
files with the appropriate permissions. Do not use a staged test installation
manifest to remove a real installation.

## Scan a book

1. Choose an existing output folder, filename prefix, file format, rotation
   policy and scan resolution. Use a folder dedicated to this scanning session.
2. When reopening the same output folder, prefix and format, the application
   restores the last successfully saved page and its acquisition crop if the
   file is still a readable regular image. Otherwise the initial black platen
   shows the stored selection. Scan directly or click
   **Preview** (the eye icon) for a full-platen Color preview at 100 dpi.
   Move or resize the selection (minimum 12.7 mm in each dimension). Right-click
   the platen and choose **Select entire platen** to reset it without scanning.
3. Press the scanner's Color, Gray or B/W button, or the corresponding toolbar
   action. The page is acquired, oriented, saved and displayed automatically.
   Wait for the activity spinner to disappear before starting the next page.
4. Turn the book page and repeat. Use **Delete** to remove the last eligible
   saved page if a rescan is needed. The crop and settings remain available.

### Output and rotation

PNG is the default; JPEG quality (default 95%) and TIFF lossless LZW compression
(default on) are configurable with the gear beside Format. Avoid JPEG for
packed black-and-white pages. Each mode accepts integer resolutions from 100
through 1200 dpi (presets 100, 200, 300 and 600; default 300).

Automatic numbering uses the lowest unused positive number for the selected
folder, prefix and format, with at least four digits. PNG, JPEG and TIFF have
independent sequences; JPEG/TIFF extension aliases are recognized. Gaps are
reused, including those created by deletion outside the application between
scans. No number is consumed by a failed or cancelled acquisition.
Alternating 180° rotation follows the actual file number (even or odd),
including after restart. Manual quarter-turns update only the eligible saved
page from its cached pixels using the current JPEG quality or TIFF compression,
without changing its file format or the automatic rotation policy.

Numbered saves never overwrite existing files. Disable automatic numbering to
use an exact name (the selected format supplies the extension); replacement of
an existing regular file requires confirmation. Alternating rotation is not
available in this mode. Delete permanently removes the eligible page from the
current session (or the page restored at startup), not the highest numbered
file on disk. Changing the output sequence clears eligibility without switching
images. Only the most recent successful save is remembered; deletion clears
that record, without looking for an earlier page. No scan or directory search
is performed to restore a page. Preview retains the crop as before.
External retouching between sessions is supported: the path identifies the page,
not its metadata. Do not edit or replace the eligible file while the application
is open: manual rotation uses cached pixels and deletion uses the recorded path.
Non-regular targets (including symlinks) and missing rotation targets are refused.
A restored JPEG is decoded once; rotating it re-encodes those pixels, so a
restart can introduce an additional generation of JPEG compression.

### Image view and settings

Preview always fits the full platen; left drag edits the crop. Acquire another
preview to change the selection after a saved page. In page view, use the
mouse wheel or toolbar for zoom, Fit or 100%, and drag to pan. Scroll bars
appear only where needed. Hover over toolbar icons to see their action names.

**Settings** provides independent gamma, brightness and contrast for Color and
Grayscale, plus Color saturation. Gamma ranges from 0.01 to 4.00. Use gamma
1.00 and zero for the other adjustments for neutral output. Black and white
offers Automatic thresholding when supported by the backend, or Manual with a
0–255 threshold (default 129). Edits apply only on OK. Settings reuses a real
platen preview if displayed; otherwise it acquires one before opening, keeping
the selection. If that preview fails recoverably or is cancelled, Settings
can open without a sample. Saved pages are not reprocessed by settings changes.
The crop, output and scan preferences persist between launches.

## Recovery and standby

- The window opens even when the scanner is absent. Wake or connect it; scan,
  preview and toolbar Settings become available after opening succeeds.
- Cancel scan or press Esc during acquisition. The previous image is restored
  on cancellation or acquisition failure. Commands remain interlocked until
  the backend releases its worker; a successful return does not need another scan.
- If saving fails, the acquired pixels are retained for retry at the original
  path or explicit discard. Fix the storage problem before retrying; an observed
  missing approved replacement target can only be retried without overwriting.
  Closing does not implicitly discard an unsaved page.
- Physical buttons are suspended during dialogs and can remain suspended for
  approximately three seconds afterwards to drain retained presses. On-screen
  commands are available as soon as the dialog and operation allow them.
- With the current standby-capable backend, the application requests firmware
  standby after approximately five minutes of scanner inactivity, followed by
  roughly five minutes of firmware countdown. Normal closing can arm the
  countdown immediately without a background service. A confirmed arm is only
  a hint about possible standby. Wake the scanner with a button; the wake press
  is not intended to start a scan. Older compatible drivers may lack standby
  or require an acquisition before cold arm.
- Ctrl+C, SIGTERM and SIGHUP request orderly shutdown. If backend activity
  cannot be verified after acquisition, the application closes after reporting
  the error. Check the scanner and driver diagnostic before restarting.

Use the driver's installation and troubleshooting instructions for access,
connection or hardware errors. Report reproducible application problems via
[GitHub Issues](https://github.com/egofree71/opticbook4800-book-scan/issues).

## Memory and limitations

Full-platen color at 1200 dpi requires substantial memory. In simulation the
process peaked at about 76 MiB at 300 dpi, 229 MiB at 600 dpi and 847 MiB at
1200 dpi without rotation; 1200 dpi with a previous page retained and a 90°
rotation reached 1,259 MiB. With the physical backend buffer overlapping
rotation, the peak is estimated at about 1.7 GiB, not yet measured. Allow
roughly 2 GiB of available memory for that workflow (more if the system is
under load). Actual image size, format, rotation and hardware affect the result.
See [Project state](docs/PROJECT_STATE.md) for validation status and limits.

The application produces individual image files only: no OCR, PDF assembly,
page gallery or document management. Filesystem support for atomic publication
is required; some network or removable storage configurations may not support
it. Prefer a local Linux filesystem for scanning. See
[Architecture](docs/ARCHITECTURE.md) for file integrity and recovery semantics.

## Development

- [Functional requirements](docs/REQUIREMENTS.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Development and testing](docs/DEVELOPMENT.md)
- [Project state](docs/PROJECT_STATE.md)

## License

Copyright © 2026 Philippe De Pol.

OpticBook 4800 Book Scan is licensed under the GNU General Public License,
version 3.0 or (at your option) any later version (`GPL-3.0-or-later`). See
[LICENSE](LICENSE). The software is provided without warranty.
Source files carry SPDX license identifiers; copyright metadata is centralized
in [REUSE.toml](REUSE.toml).
External dependencies retain their own licenses. The license applies to
project materials to the extent that copyright rights exist and can be granted.
