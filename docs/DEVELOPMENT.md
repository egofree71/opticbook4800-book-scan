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

Both layouts must contain the executable, desktop file and the scalable SVG
and 96x96 PNG icons with the same application ID. The desktop file uses a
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

The default CTest suite is independent of scanner hardware. `gui_offline.restore-page`
exercises startup restoration with a published PNG fixture, output mismatches,
invalid crop, missing/undecodable files, retouches between sessions, output edits,
rotation from cached pixels across restarts, deletion and refusal of symlink
targets. It also checks that legacy records are migrated once and current
records are not re-emitted. `page_tests` checks decoding of color, grayscale and
monochrome pages, retouch acceptance and symlink rejection.
`simulation.resume-session` now verifies the restored Page view and direct scan
without Preview, physical crop, save retry, numbering/alternating parity,
deletion/rescan and subsequent Preview preserving the crop. These new checks
must be run with the matching simulation backend before release.
The `gui_offline.*` scenarios use isolated configurations and inject a missing
backend before calling SANE's loader, so they run even without a simulation
driver. `scanner_validation_tests` compiles the production Scanner source
with intercepted SANE session and acquisition calls: it checks RGB, grayscale
and packed mono payloads, short reads, backend padding and aligned rows.
Invalid dimensions, format, depth, frame count, stride, allocation size,
read lengths, incomplete/extra data and missing EOF are rejected. The tests
also verify SANE status propagation, option adjustment, acquisition cleanup,
no completed frame on failure and successful acquisition on the same handle.
No real backend is opened by this test. Display sampling
tests exercise RGB, Gray and packed mono, bounded dimensions, immutable
snapshots and all rotation policies against full-resolution output. It also covers
frame conversion, rotation and metadata, last-page deletion, Unix permissions and format-specific lowest-free-number discovery across prefixes, extension aliases, case and widths, including multiple gaps, oversized suffixes and occupied non-file names, path validation, file encoding and no-replace publication,
including simultaneous attempts to publish the same path. Manual replacement
tests cover repeated rotations, replacement of externally changed pages,
missing rotation targets, already-absent deletion targets and non-regular
targets, and preserving the original file if encoding fails. Regression
coverage includes maximum-length names, destination permissions (non-root),
real bounded-file write failure, injected file/directory fsync failures and
invalid persisted crop geometry. Startup restoration regression coverage also
checks manual rotation with current JPEG quality and optional TIFF compression,
including preferences changed after restoration.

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

CTest registers each offline GUI and simulation scenario independently from
the script's manifest. The simulation preparation fixture runs once for
the selected tests, rebuilding the driver's `build/simulation` library with
`--simulation` even if it already exists, so tests use the current checkout.
Without a configured driver, simulation
scenarios return skip status 77. Each scenario has a separate process,
isolated `dll.conf`, XDG configuration/data/cache/state/runtime locations,
temporary directory, driver journal/lock and test files; inherited simulation
fault settings are cleared. The direct full-suite command reports each
result and continues after failures. Both runners have bounded scenario
timeouts. The suite can run with two workers; each scenario owns its own temporary state. The offscreen
Qt platform is used. The simulation backend cannot operate USB
hardware. The application is linked against standard libsane; the loader
selects the simulation backend through the isolated environment. Do not
run the integration executables directly against a hardware backend. The
robustness scenarios also verify both startup dialogs with all three
termination signals, destination rejection before `sane_start`, revoked
literal overwrite approval on retry, deferred close through save and return,
and external deletion of an eligible page followed by same-number rescan.
The `frame-parameters` scenario injects an inconsistent width after the real
simulated start and verifies that no file is published, the previous page
remains eligible and a subsequent scan succeeds in the same session.

The full GUI and literal-retry scenarios hold a successful simulated
`sane_start` return until the prepared destination directory or approved
literal target has been removed. A bounded test-only barrier replaces
assumptions about GUI/worker timing. The tests verify that the save fails,
the pending page survives and the original path can be retried safely.
The production application and the backend have no such test barrier.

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

The 7 December 2026 snapshot screening (91 files before documentation
updates) found the expected GPL-3.0-or-later SPDX identifiers in all C/C++
and shell sources and matching GPL texts. The 16 SVG and 21 PNG resources
were confirmed by the owner as project-specific artwork (no
third-party icon library reused); no PNG metadata was reported by Pillow.
The asset attribution now matches the rest of the project in REUSE.toml. No obvious credential pattern was found in the targeted text scan.
These checks are preliminary, not legal clearance or a complete audit.
The independent 7 December audit passed REUSE lint before the attribution
update and all 63 CTest tests with Qt and the real SANE loader. Repeat
license and build checks on the final public export. Book Scan remains separate from the private
backend research repository. Any public export must exclude private backend
research and preserve only reviewed public history; validate its build and
CTest suite from a clean export.

Do not include proprietary research material, private logs, capture files,
secrets or local build products in a distribution. Verify both tracked files
and the history before publication. Keep this documentation focused on
current behavior; Git records implementation history. See
[Project state](PROJECT_STATE.md) for validation evidence and release gates.
