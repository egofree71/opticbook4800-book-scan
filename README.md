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
  <em>Illustrative view of Book Scan with a fictional, generated illuminated manuscript.</em>
</p>

## Features

- Scan successive pages using the scanner's buttons or the toolbar.
- Resume a book with the last saved page, its crop and the previous settings.
- Progressive image display, zoom and pan; resizable window and preview area.
- Automatic file numbering and alternating 180° rotation, including after restart.
- Color, grayscale and black-and-white scans with independent 100–1200 dpi settings.
- Reusable full-platen preview and crop; manual rotation and last-page deletion.
- PNG, JPEG and optional TIFF, tonal controls, automatic/manual binary thresholding,
  save recovery and automatic standby with a compatible driver.

## Requirements

- Linux and a Plustek OpticBook 4800 (USB ID `07b3:1301`) with the separately installed
  [OpticBook 4800 SANE backend](https://github.com/egofree71/opticbook4800-sane).
  The backend must expose `scan-busy`; use the current compatible driver for
  progressive display, adaptive thresholding, presence and standby.
  The variant identified as OpticBook 4800 New (USB ID `07b3:1823`) is
  not supported or tested with this driver. Run `lsusb` to check your scanner.
- Qt 6.4 or newer, libsane and the Qt image plugins for JPEG/TIFF as needed.

Run as an ordinary user. Close other scanner applications and button pollers.
Book Scan 1.0.0 supports `Lineart` and legacy `Black & White`; update an older
Book Scan before upgrading to a Lineart-only backend.

## Installation

### From packages (recommended)

**[Download installation packages](https://github.com/egofree71/opticbook4800-book-scan/releases)**

Open the desired release and download its `.deb` or `.rpm` directly from
**Assets**. No GitHub Actions download or ZIP extraction is required.
Choose the x86-64 package format for your distribution:

| Distribution | Download |
| --- | --- |
| Debian 12/13, Ubuntu 24.04/26.04, Linux Mint 22.x | `.deb` |
| Fedora 44/45, openSUSE Tumbleweed | `.rpm` |

One DEB built on Debian 12 and one RPM built on Fedora 44 cover the
listed targets. Earlier package and physical test results are described in
[Validation](docs/VALIDATION.md).

If no release is published yet, use the [source installation instructions](#from-source). The table lists
intended compatibility targets, not independent physical qualification of every distribution.
To verify downloads, use each release's own `SHA256SUMS` file in a separate
directory with its corresponding package: `sha256sum --ignore-missing --check SHA256SUMS`.
The intended file must be reported OK. Checksums are not package signatures.
These initial RPMs are unsigned; use only trusted releases and retain the
system-wide signature policy.

Download the [compatible driver package](https://github.com/egofree71/opticbook4800-sane/releases)
for the same distribution first. Close all scanner clients and wait for
physical rest before installing or upgrading. Open a terminal in the download
directory containing both packages, with only one version of each:

```sh
sudo apt install ./opticbook4800-sane*.deb ./opticbook4800-book-scan*.deb        # Debian/Ubuntu/Mint
sudo dnf install ./opticbook4800-sane*.rpm ./opticbook4800-book-scan*.rpm        # Fedora
sudo zypper install ./opticbook4800-sane*.rpm ./opticbook4800-book-scan*.rpm     # openSUSE
```

**APT note (Debian, Ubuntu, Linux Mint):** APT may print
`N: Download is performed unsandboxed as root` when its existing system account
`_apt` cannot access a local DEB in your private home folder. This is an
informational notice, not an installation error. If installation completes
successfully, no action is needed. Do not run `adduser` or change your home
folder permissions because of this message.

If openSUSE refuses an unsigned local RPM, after verifying both checksums,
use `sudo zypper install --allow-unsigned-rpm ./opticbook4800-sane*.rpm ./opticbook4800-book-scan*.rpm`
for these two explicitly trusted files only. Do not disable signature checks
globally. If another verification error occurs, stop and report it.
To remove only Book Scan, use `sudo apt purge opticbook4800-book-scan`,
`sudo dnf remove opticbook4800-book-scan` or
`sudo zypper remove opticbook4800-book-scan`, as appropriate. This does not
remove your scans or preferences.

### From source

Install the [compatible SANE backend](https://github.com/egofree71/opticbook4800-sane)
first. On Debian, Ubuntu or Linux Mint with Qt 6.4 or newer, download and
extract the source archive (or clone this repository), then open a terminal
in the extracted source directory. Close Book Scan before updating it.
If Book Scan was installed from a package, remove that package first
with `sudo apt purge opticbook4800-book-scan`.

```sh
sudo apt install build-essential cmake pkg-config qt6-base-dev libsane-dev qt6-image-formats-plugins
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build -j"$(nproc)"
sudo cmake --install build
```

The default installation is under `/usr/local` and includes the desktop
launcher and icons. Keep `build/install_manifest.txt` to
[remove a source installation](docs/DEVELOPMENT.md#installation-layout-checks).
See [Development](docs/DEVELOPMENT.md) for builds with tests and simulation.

## Launch Book Scan

After either installation method, open **OpticBook 4800 Book Scan** from
the desktop application menu, or run from a terminal:

```sh
opticbook4800-book-scan
```

Run as an ordinary user, without `sudo`.

If Book Scan does not appear in the application menu immediately after
installation, log out and back in, or restart your system.

## Scan a book

1. Choose a dedicated existing output folder, prefix, format, rotation and DPI.
2. Resume directly or use **Preview** (eye icon) for a full-platen color scan at
   100 dpi. Drag the selection; right-click to select the entire platen.
3. Press Color, Gray or B/W on the scanner or toolbar. The page is displayed
   progressively, oriented and saved automatically. Wait for the spinner to stop.
4. Turn the page and repeat. Use **Delete** to remove the last eligible saved
   page permanently if a rescan is needed.

### Output and rotation

PNG is the default. Use the gear beside Format for JPEG quality (95% default)
or TIFF LZW compression. Avoid JPEG for packed black-and-white scans.

Automatic numbering fills the lowest free number for the selected folder,
prefix and format, using at least four digits. Alternating rotation follows
actual file parity, not a separate toggle. Numbered files are never overwritten;
literal-name replacement requires confirmation. Failed or cancelled acquisitions
consume no number. Manual rotation replaces only the eligible saved page, using
cached pixels and current encoding settings.

Reopening the same output series restores one readable last saved page. Deletion
clears that record; changing the series clears eligibility. External retouching
between sessions is supported, but **do not edit or replace an eligible file
while Book Scan is open**. Rotation can overwrite those edits. Restored JPEGs
may be recompressed when rotated.

### Image view and settings

In page view, use the wheel or toolbar to zoom and drag to pan. Preview always
fits the platen; left drag edits the crop (minimum 12.7 mm per axis). Acquire
another preview to change the crop after a saved page.

Settings provides gamma, brightness and contrast for Color and Grayscale,
Color saturation, and automatic/manual B&W thresholding (manual 0–255).
It uses a real preview or acquires one before opening. Edits apply only on OK;
saved pages are not reprocessed. Gamma 1.00 and zero for the other adjustments
are neutral. Preferences persist across launches.

## Recovery and standby

- Scanner absent? Connect or wake it; the window stays open.
- Cancel or Esc restores the prior view. Wait for backend worker release before
  another scan; the spinner covers this interval.
- Failed save? Fix the destination and retry at the same path or explicitly
  discard the pending page. Closing does not silently discard it.
- Physical buttons pause during dialogs and briefly afterward (about three
  seconds) to drain retained presses.
- Compatible drivers arm standby after about five minutes of inactivity, then
  firmware counts down roughly five more minutes. Closing may arm immediately.
  Wake with a button; the wake press is not intended to start acquisition.
- Ctrl+C, SIGTERM and SIGHUP request orderly shutdown. If backend activity
  cannot be verified, the application reports the error and closes. Check the
  scanner and driver diagnostics before restarting.

## Memory and limitations

Full-platen color at 1200 dpi needs substantial memory: allow roughly 2 GiB
available plus system headroom for rotation with a previous page retained.
This is based on simulation and an estimated physical peak; see
[Validation](docs/VALIDATION.md) for measurements and qualification limits.

Book Scan saves individual images, not PDFs; there is no OCR, gallery or document
manager. Prefer a local Linux filesystem supporting atomic file publication.
For hardware/access errors see the driver's instructions; report reproducible
frontend issues or suggestions via [GitHub Issues](https://github.com/egofree71/opticbook4800-book-scan/issues).

## Development

- [Functional requirements](docs/REQUIREMENTS.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Development and testing](docs/DEVELOPMENT.md)
- [Packaging](docs/PACKAGING.md)
- [Validation](docs/VALIDATION.md)

## License

Copyright © 2026 Philippe De Pol.

OpticBook 4800 Book Scan is licensed under the GNU General Public License,
version 3.0 or (at your option) any later version (`GPL-3.0-or-later`). See
[LICENSE](LICENSE). The software is provided without warranty.
Source files carry SPDX license identifiers; copyright metadata is centralized
in [REUSE.toml](REUSE.toml).
The README illustration is available under [CC0-1.0](LICENSES/CC0-1.0.txt),
to the extent rights exist. External dependencies retain their own licenses. The license applies to
project materials to the extent that copyright rights exist and can be granted.
