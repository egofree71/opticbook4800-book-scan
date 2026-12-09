# Development and testing

## Build and compatibility

See the [README](../README.md) for dependencies and build instructions.
The frontend uses C++17, CMake 3.20+, Qt Widgets and Test (when tests are
built), and libsane. It includes no driver headers and uses no direct USB
access. `BUILD_TESTING=OFF` builds the application without test targets.
The Qt minimum is 6.4; Qt 6.4.2 was tested on an earlier implementation,
and Qt 6.8.2 has been used for recent integration tests. Qt 6.2 compatibility
has not been established by a real build and test run. Do not lower the
minimum on the basis of an API review alone. In particular, the high-DPI
`QIcon::pixmap(size, devicePixelRatio)` rendering behavior differs before Qt
6.8; validate the footer/dialog tests when qualifying another version.

For reproducible Release builds, use identical source contents, toolchain,
dependencies and configuration. Set `SOURCE_DATE_EPOCH` to a fixed release
or commit timestamp to avoid resource timestamps varying with the source
checkout. An earlier reproducibility check obtained byte-identical binaries
across build directories and changed source file timestamps with this variable
set. This is not a guarantee across compiler or Qt versions.

```sh
export SOURCE_DATE_EPOCH=$(git log -1 --format=%ct)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

## UI resources and application identity

`resources/icons` contains the toolbar and application artwork. Each SVG
has a matching 96 × 96 PNG fallback for systems without SVG rendering.
Regenerate its PNG if the SVG changes, for example with the optional command
`cairosvg icon.svg -o icon.png -W 96 -H 96`. This is not a runtime or build
dependency. `resources/styles.qrc` embeds the stylesheet, five PNG arrows and
application icon; use resource URLs (`:/styles/`, `:/application/`) rather than
working-directory paths. The application uses Qt Fusion with the embedded
light theme, set by `Appearance` before window creation. Rebuild after resource
changes.

The executable, desktop launcher and installed icon ID are
`opticbook4800-book-scan`. The CMake project and Qt settings identity are
`OpticBook4800BookScan`; the organization is `OpticBook4800`. The visible
name is `OpticBook 4800 Book Scan`. QSettings and a per-user instance lock
use this identity. `MainWindow` retains dialog creation, modal interlocks,
completion and persistence. Settings, Format and About components supply
content only; the QDialog owns their widgets. `FooterLabel` owns footer
rendering. See [Architecture](ARCHITECTURE.md) for the session invariants.

The About version is read from `QCoreApplication::applicationVersion()`.
The project and driver links use the public repository names; the contact
address must be verified before publication. The About tests check link
values, license, icon, modality and shutdown behavior. Appearance tests
protect deliberate relative geometry, without depending on a fixed theme
inset for the footer.

## Installation layout checks

Prefer native packages for ordinary installations. For a manual CMake install,
`sudo cmake --install build` installs under the configured prefix (normally
`/usr/local`); set `-DCMAKE_INSTALL_PREFIX=...` for a writable user prefix
and install without sudo. Customize destinations with `CMAKE_INSTALL_BINDIR`
and `CMAKE_INSTALL_DATADIR`. For removal, inspect that real build's
`install_manifest.txt` and remove only its listed files with appropriate
permissions. Never use a staged test manifest to remove a real installation
or overwrite files owned by a native package.

Use separate temporary build directories to preserve the installation
manifest of any existing real installation. This checks the ordinary
default layout and custom relative install directories without installing
into the host system:

```sh
check_build=$(mktemp -d)
stage=$(mktemp -d)
cmake -S . -B "$check_build/default" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build "$check_build/default"
DESTDIR="$stage" cmake --install "$check_build/default"
find "$stage/usr/local" -type f
desktop-file-validate "$stage/usr/local/share/applications/opticbook4800-book-scan.desktop"
"$stage/usr/local/bin/opticbook4800-book-scan" --version

cmake -S . -B "$check_build/custom" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX=/opt/opticbook-check -DCMAKE_INSTALL_BINDIR=custom-bin -DCMAKE_INSTALL_DATADIR=custom-data
cmake --build "$check_build/custom"
DESTDIR="$stage" cmake --install "$check_build/custom"
find "$stage/opt/opticbook-check" -type f
desktop-file-validate "$stage/opt/opticbook-check/custom-data/applications/opticbook4800-book-scan.desktop"
"$stage/opt/opticbook-check/custom-bin/opticbook4800-book-scan" --version
```

Both layouts must contain the executable, desktop file, AppStream metainfo
and the scalable SVG and 96x96 PNG icons with the same application ID. The desktop file uses a
basename in Exec and Icon, so custom paths must be in PATH and the desktop
data search path (normally XDG_DATA_DIRS). The embedded icon does not depend
on installation. `desktop-file-validate` is an optional validation tool,
not an application dependency.

## Offline tests

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

The default suite is independent of scanner hardware. Run as an ordinary user
for permission checks. The main coverage groups are:

| Tests | Coverage |
| --- | --- |
| `scanner_validation_tests` | Intercepted SANE calls: RGB/gray/mono, short reads, padding, invalid dimensions/depth/stride/size/EOF, option adjustments, errors and same-handle recovery. No real backend. |
| `page_tests` | Formats, bounded decoding, restoration, aliases and numbering gaps, no-replace races, cached rotation/deletion, permissions, maximum names, injected write/fsync failures and symlink refusal. |
| `tone_tests`, `scan_preview_tests`, `image_view_tests` | Tonal scales, immutable bounded samples, rotation equivalence, crop and navigation. |
| `standby_policy_tests` | Idle/attachment policy and bounded retries. |
| `appearance_tests`, `gui_offline.*` | Widget geometry, rendering, dialogs, lifecycle and startup restoration with isolated settings and missing backend. |
| `simulation.*` | Full SANE-loader integration, including resume-session, save retry, cancel, buttons, standby, shutdown and frame-parameter faults. |

Release preparation runs the independent tests only. The full integration
suite remains a separate qualification step before first public publication
and after changes affecting SANE communication, acquisition, cancellation,
buttons or standby. For hosted integration, manually dispatch **Linux
packages** with `all` and the reviewed driver commit SHA (see Packaging).

For integration with the separately supplied **simulation** backend:

```sh
cmake -S . -B build -DOPTICBOOK4800_SIMULATION_DRIVER=/path/to/opticbook4800-sane
cmake --build build
ctest --test-dir build --output-on-failure
# Individual tests and the simulation group:
ctest --test-dir build -R '^scanner_validation_tests$' --output-on-failure
ctest --test-dir build -R '^simulation\.frame-parameters$' --output-on-failure
ctest --test-dir build -L simulation --output-on-failure
# List tests or run with two concurrent workers:
ctest --test-dir build -N
ctest --test-dir build -j2 --output-on-failure
# Or run the integration suite directly:
bash tools/test_simulation.sh /path/to/opticbook4800-sane build
# Direct individual scenario (preparation is needed once):
bash tools/test_simulation.sh --prepare /path/to/opticbook4800-sane
bash tools/test_simulation.sh --list simulation
bash tools/test_simulation.sh --run frame-parameters /path/to/opticbook4800-sane build
bash tools/test_simulation.sh --run restore-crop "" build
```

CTest registers scenarios independently from the script manifest. Preparation
rebuilds the driver's simulation DSO once per selected suite using `--simulation`;
no configured driver means skip status 77. Each scenario runs offscreen in its
own process with isolated `dll.conf`, XDG directories, journal/lock and files;
inherited fault settings are cleared. Timeouts are bounded and two-worker runs
are supported. Direct full-suite execution continues after individual failures.
**Never run integration executables directly against a hardware backend.**
The isolated simulation cannot operate USB hardware.

The `frame-parameters` scenario injects an inconsistent width after simulated
start: no publication, prior eligibility retained, same-session recovery.
The full GUI and literal-retry scenarios use a bounded test-only start barrier
to remove the prepared destination or approved target, verifying pending-pixel
retention and safe retry. Do not introduce this barrier into production.

Run the full GUI scenario repeatedly when investigating scheduling-dependent
failures, for example:

```sh
ctest --test-dir build -R '^simulation\.gui$' --repeat until-fail:10 --output-on-failure
```

## Sanitizers and diagnostics

Use a separate build directory, for example with GCC or Clang:

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined' \
  -DOPTICBOOK4800_SIMULATION_DRIVER=/path/to/opticbook4800-sane
cmake --build build-asan -j"$(nproc)"
ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build-asan --output-on-failure
```

The flags instrument the frontend; precompiled dependencies and the backend
are not automatically instrumented. LeakSanitizer may be unavailable under
ptrace. ThreadSanitizer results with uninstrumented Qt/GLib can be misleading:
queued Qt event synchronization is not fully visible to the instrumenter.
Record such limitations instead of claiming a clean run. For permissions
regressions, run as an ordinary user (root can bypass write restrictions).
For storage failures, the tests use isolated directories and injected failures;
do not deliberately exhaust an actual scanning destination.

## Tonal correction contract

The independent transfer uses brightness offset `int(B * 255 / 100 + 0.5)`
(truncation toward zero, intentionally asymmetric), followed by contrast
around 128: gain `1+C/100` for non-positive contrast, `1/(1-C/100)` for
positive contrast below 100, and a threshold at 128 for contrast 100.
Clamp after brightness and contrast. Non-neutral gamma maps `max(u,1)` using
exponent `1/gamma`, then rounds the final value; the one-level floor is
intentional. Neutral settings are byte-exact identity. Saturation uses RGB
midrange and a common gamut-limited gain, leaving gray pixels unchanged.
A LUT is built per request; no new full-frame buffer is required for the
row correction. Adaptive B&W belongs to the backend. Defaults and the
preview/settings lifecycle are in [Requirements](REQUIREMENTS.md) and
[Architecture](ARCHITECTURE.md). Reference-compatible adjustment scales are
not a claim of calibrated colorimetric reproduction.

## License metadata and release maintenance

Keep SPDX license identifiers in original source files, tests and shell
scripts; their copyright metadata is centralized in `REUSE.toml` along with
documentation, build metadata and graphical resources. Preserve third-party
notices when adding external material and adjust the annotation scope as needed. The GPL license text is available both in
`LICENSE` and in `LICENSES/GPL-3.0-or-later.txt` for REUSE tools; keep them
identical. The asset annotations grant the project license to the extent
rights exist, without asserting individual copyright status. External Qt
and SANE dependencies keep their own licenses. Check metadata with
`reuse lint` when the optional REUSE tool is installed.

The owner confirms the original 16 SVG and 21 PNG resources are project-specific
artwork. Keep the README illustration's provenance and license under review;
see [Project state](PROJECT_STATE.md) for publication gates and audit evidence.
Do not include private research, logs, captures, secrets or build products in
public distributions. Review both tracked files and history, then build and
run tests from the clean reviewed tree. Book Scan never requires access to the
private backend research repository.
