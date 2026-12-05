# Development and testing

Build instructions are in the root README. Minimum Qt version: 6.4.
Development dependencies: a C++17 compiler, CMake 3.20, pkg-config, Qt 6
Widgets and Test (when tests are built), libsane; JPEG/TIFF image plugins
for their optional formats. No driver headers are included by the app.

The toolbar SVGs in `resources/icons` are artwork supplied by the project
owner, created in a ChatGPT conversation. The folder-open icon uses the same
resource collection and visual palette. The 96 × 96 PNG counterparts
are embedded fallbacks for Qt installations without SVG rendering. If an
SVG changes, regenerate its matching PNG (for example with the optional
CairoSVG command `cairosvg icon.svg -o icon.png -W 96 -H 96`). CairoSVG is
not a build or runtime dependency.

The default appearance is applied by `src/ui/Appearance.cpp` before any
window is created. Qt Fusion and `resources/styles/modern-light.qss` define
the light theme; `resources/styles.qrc` embeds the stylesheet and its five
PNG arrows plus the `:/application/` scanner SVG and PNG. The application
icon is set before windows are created. The desktop launcher ID is
`opticbook4800-book-scan`, matching the executable and installed icon ID.
The CMake project and Qt settings identity are `OpticBook4800BookScan`; the
organization remains `OpticBook4800`. The display name is
`OpticBook 4800 Book Scan`. See the README for manual migration of pre-0.1.57
settings and removal of old installed artifacts.
CMake installs the launcher and both icon formats into the standard data
subdirectories through GNUInstallDirs (`CMAKE_INSTALL_BINDIR` and
`CMAKE_INSTALL_DATADIR`, normally `bin` and `share`).
Use `:/styles/` resource URLs rather than working-directory
paths. Changes to the embedded theme require a rebuild. No external
style library is used. Integer and decimal spin boxes share the
QAbstractSpinBox stylesheet rules. Settings pages use titleless panels, with
the category list serving as the page heading. The Color and Grayscale
comparison panels use the remaining page height instead of a trailing spacer.
GUI smoke checks verify that their bottom edges align with the category list
at the normal dialog size and after vertical resizing.

As of 0.1.61, `SettingsDialog`, `FormatSettingsDialog` and `AboutDialog`
own dialog content only; `MainWindow` retains dialog creation, modal
interlocks and completion/commit. The caller's QDialog owns the widgets.
TonePage is private to SettingsDialog; `FooterLabel` owns footer rendering.
See [architecture](ARCHITECTURE.md#operation-state-and-command-eligibility)
for operation and dialog invariants.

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

## Qt version compatibility

The independent audit compiled and tested 0.1.58 with Qt 6.4.2. This cycle
was built and tested with Qt 6.8.2; neither a Qt 6.2 nor a Qt 6.4 development
environment was available. The minimum remains 6.4 until a real build
and complete relevant test run with an older Qt version establishes
compatibility. The extracted dialogs retain the existing Qt APIs.
The API review found no clear Qt 6.2 blocker, but does not establish
binary or graphical compatibility. In particular,
[`QIcon::pixmap(size, devicePixelRatio)`](https://doc.qt.io/qt-6/qicon.html)
exists since Qt 6.0 and has a documented scaling difference before 6.8.
Repeat the dialog/footer high-DPI tests on the candidate Qt version.

Project-owned C++ sources, tests and shell scripts carry SPDX copyright
and GPL-3.0-or-later notices. CMake retains a license identifier; copyright
for build metadata, documentation, configuration and artwork is centralized
along with license metadata in the root `REUSE.toml`. Artwork and the GPL
license text are unchanged. Preserve third-party license and copyright
notices when adding external material. SPDX metadata does not change the
licenses of external dependencies or establish the copyright status of
individual assets.

The About dialog uses the inherited application icon and
`QCoreApplication::applicationVersion()`. Its external links target the planned
public application and driver repositories, not the private research repository.
The Contact row uses a mailto link to `opticbook4800.linux@gmail.com`
(address creation to be confirmed before publication). The dialog links to
the application repository rather than a separate Issues URL. SANE links to
its official HTTP site (`http://www.sane-project.org/`);
HTTPS triggered a certificate warning on the owner’s browser. The license is
explicitly GPL-3.0-or-later, as declared in the README. The header uses only
the short Linux subtitle. The footer includes the project copyright notice.
Separate section headings align with the copyright and disclaimer
without changing the shared group-box title style.
The right-aligned action uses the existing modal interlock and deferred close
path. GUI smoke verifies offline/online availability, version, icon, link targets,
modal command interlocks and restoration after Close. The regression also
checks the exact link targets, explicit license text,
section row counts, heading/disclaimer and form column alignment, and rejects
the removed feature description. On 5 December 2026,
0.1.54 built on Debian 13 / Qt 6.8.2; all six non-integration CTest suites
and the injected missing-backend GUI scenario passed. The full integration
suite was skipped because the provided 29 November driver predates the
required `scan-busy` capability and the December standby additions. The
online About check is included for the matching simulation backend.
Version 0.1.55 passed the same offline build and test set, including the
new heading/disclaimer and form column geometry checks.

## Dialog lifecycle and panel polling — 0.1.56

The targeted 0.1.55 About audit found a permissive polling assertion (D1)
and missing standalone CTest coverage (T1). The offline GUI tests
(`gui_offline.*` since 0.1.60) run the injected missing-backend scenario
and modal close tests independently of the driver.
The online About assertion waits for any outstanding poll, then verifies
zero further sensor reads over multiple periods, including the continuity gap.

The same close path now rejects all tracked dialogs (About, image settings,
JPEG/TIFF, destination chooser, overwrite confirmation and operation errors).
It does not approve staged changes, overwrite a file or abandon a pending
unsaved page. Non-save errors arising during an explicit close are logged;
automatic terminal errors still use the acknowledgment path.

The matching 4 December `standby-cold-init` driver's `ButtonMonitor` only
guarantees a drain after continuity loss (including a gap > 3000 ms). Short
dialogs alone do not establish that condition. The frontend extends only the
physical-sensor pause until 3100 ms after the last completed requested sensor
poll, and ignores a result from a poll overlapping a dialog. This uses the
existing driver drain and requires no driver modification. GUI commands and
presence/standby polling remain unaffected; after a brief dialog, repeat a
press if necessary. Separate acknowledgment tracking prevents a persistent
polling error suppressed during a dialog from staying hidden or repeatedly
opening an already acknowledged message.

The simulation suite exercises a short modal interruption with two retained
endpoint reports and a subsequent new press, persistent polling failure and
recovery, signal-driven rejection of staged settings/overwrite confirmation,
and close during a failed save followed by a successful retry.

Validation: Release build on Debian 13 with Qt 6.8.2 and SANE 1.2.1;
all eight CTest suites passed (86.90 s) with the matching 4 December
simulation backend, including `gui_offline` and `simulation_integration`.
No hardware or native Mint desktop checks were performed.

## Footer text and file sizes — 0.1.51

The owner reported missing visible underscores in both scan progress and saved
page metadata, but correct filenames on disk. `FooterLabel` previously used
exact nominal font height; it now reserves two logical pixels above and below
and requests unclipped single-line text within the widget. Horizontal elision,
full-text hover and literal filename handling are unchanged. File sizes use
1 KB = 1000 bytes (integer, truncated below 1 MB) and 1 MB = 1000000 bytes
(one decimal). GUI smoke compares painted underscore pixels with a blank label
and checks saved-page metadata against the actual file size. Qt6 is unavailable
in the delivery environment; the rendering fix and tests need Mint confirmation.
No physical scanner qualification is needed for this display-only change.

## Offline startup — 0.1.49 / 0.1.50

The main window is shown before opening completes, using the existing
synthetic platen and selection controls. A failed opening due to absence
leaves the window usable; acquisition actions and toolbar Settings are
unavailable. The
same worker retries initial SANE opening about every 2.5 seconds. Actual
bounds and capabilities supersede the nominal view on first opening, without
losing offline edits. Existing open-session USB polling and standby actions
are unchanged. Toolbar Settings is disabled while absent (including standby)
and re-enabled on connection; it still acquires a real preview when needed. The previous terminal handling
of real opening errors is retained (deferred if a dialog is active).

`gui_smoke --startup-offline-close` and `--startup-no-backend` cover
powered-off and simulated missing-backend startup,
editable crop/resolution, disabled toolbar Settings, no acquisition/arm and
ordinary close with persisted settings. `--startup-wake` additionally checks
first connection with edits preserved, Settings re-enabled and no wake-triggered
scan, then the existing cold close arm. The standby lifecycle also checks
Settings disablement and re-enable on wake.
`--startup-open-error` checks an injected opening access error. All are run
by the existing simulation integration suite.

### Targeted audit corrections — 0.1.50

The independent 0.1.49 audit identified a needless global SANE enumeration
on each offline retry (F1). SANE 1.4.0 `backend/dll.c` confirms that
`sane_get_devices` initializes every configured backend, whereas named
`sane_open("opticbook4800", ...)` initializes only the requested backend.
The OpticBook backend accepts the resulting empty device name and returns
`INVAL` for absence; the dll loader also returns `INVAL` for a missing library.
Direct opening can load an installed backend omitted from `dll.conf`; this
is intentional for the dedicated frontend. There is no change to the retry
interval, SANE session cleanup, backend operations or standby policy.

The GUI test wraps `sane_get_devices` to reject global enumeration, counts
completed direct attempts and checks zero enumerations both offline and after
wake. The missing-library result is injected at `sane_open` rather than relying
on an empty `dll.conf` (which would allow fallback to an installed backend).
F2 removes the inaccessible pre-session adaptive threshold editing branch.
F3 adds `--startup-dialog-error`: a bounded gate holds an in-flight opening
error until the offline JPEG dialog is active, then verifies deferred reporting,
quality persistence, exit status 1 and no acquisition or standby arm.
The optional audit suggestion to enable Image settings without a scanner
is not implemented.

Local verification: the strict C++17 adapter build and fake-clock standby
policy test passed. Built SANE 1.4.0's dll loader and the matching simulation
backend from their sources; the unchanged `scanner_smoke` passed all checks
(three modes, preview, cancellation, buttons and standby). A temporary adapter
probe using the actual dll loader passed two attempts without the library,
two attempts with simulated power off, direct opening after simulated wake
with an empty `dll.conf`, and cleanup. Link wrapping rejects any global
`get_devices` call; the compiled adapter has no such reference. The shell
integration harness passes `bash -n`. Qt6 development dependencies are
unavailable in the correction environment; the new GUI tests and all seven
CTest suites remain to be run on Mint.


Targeted physical check after successful CTest: start the application with
scanner off at rest, edit the crop and resolution, verify scan, preview and
toolbar Settings are disabled, then switch on. Check automatic enablement within the
initial opening retry interval, no spontaneous scan, preserved settings and one
normal acquisition or Settings preview. Separately close while still offline
and confirm normal exit. Repeat initial opening from actual firmware standby
and verify that the physical wake press does not acquire a page. Compare
idle CPU usage over two minutes before and after the update if a 0.1.49
binary is available (e.g. `top -b -d 10 -n 12 -p PID` with the app PID).
The cost depends on the installed SANE backends and has not been measured
on Mint. No new hardware sequence or repeat of the full standby campaign
is required.

## Firmware standby — 0.1.46 (4 December 2026)

### Startup and standby — 0.1.48

Opening displays a black 100-dpi-proportioned synthetic QImage, via the
same ImageView selection/fit code. The raw preview is populated only by
actual acquisition. Direct scans, manual preview, full-area selection
and automatic real preview on Settings opening use existing paths.
Crop edits and restoration are unchanged. Opening and changed attachment
request explicit best-effort disarm before processing idle work; COLD
arm is now supported by the matching backend. The old UNSUPPORTED notice
remains for standby-audit and older backends without options are unchanged.
The footer's left margin is 9 instead of 12 (4 + 9 = 13 logical pixels).
The old toolbar padding compensation did not affect Fusion layout in the
independent offscreen measurements; it is removed. The GUI smoke test
checks the new 9-pixel label margin. The first Mint run of 0.1.48
compiled successfully and passed the six non-integration suites, but
stopped at the old margin assertion. After the test-only correction
(12 to 9), the owner reported successful execution of all seven CTest
suites on Mint. No production code changed.

Updated GUI simulation coverage: zero sane_start/preview at open, black
platen geometry, edit/reopen/direct scan, cold close and wake/idle arm,
stale wake event, explicit attachment disarm, nonmodal disarm failure and
legacy COLD refusal. Former startup-preview fault and cancellation/close
fixtures explicitly request a preview; no synthetic startup cancellation
is needed to protect other first-acquisition fixtures. Settings failure,
retry, tonal comparison and progressive failure restore the correct
committed view. The matching backend's DEVELOPMENT.md contains a combined
P1–P6 physical campaign; do not repeat the previous physical standby
qualification. The owner completed the targeted Mint workflow on
4 December 2026 with the installed standby-cold-init backend and frontend
0.1.48 (versions verified). Results:

- Startup and cold close: black platen without automatic acquisition;
  the cold E1/arm debug trace contains no motion or lamp-on command,
  and the owner confirmed no carriage movement and yellow LED after
  about five minutes.
- Start asleep: waiting dialog, wake and no reported automatic scan;
  after six minutes a direct Color 300-dpi acquisition succeeded from
  the E1-initialized pre-standby state. Verified disarm preceded BEGIN_SCAN,
  E1_KEPT and fresh LockPosition/calibration; HOME/GOOD (10.044 s).
- Close after scan and reopen: verified disarm A6=0x1C followed by a
  fresh idle arm A6=0x10. Settings opened successfully from the black
  platen with the crop unchanged and the tonal sample workflow working.
  Exact USB/deadline timestamps were not independently recorded.

The main physical workflow is validated; exact footer pixel alignment
remains a visual check on Mint. Manual power-off/on in an existing session
followed by idle rearm is covered by GUI simulation and the existing
attachment policy, not separately physically tested on 0.1.48. Other
previously listed edge cases remain available for targeted regression.
No new production changes or repeat of B0 are needed.
The standalone C++17 Scanner adapter smoke passes with current,
previous standby-audit (COLD arm refused) and legacy no-standby simulation
backends. The fake-clock standby-policy test also passes. Check
`./build/opticbook4800-book-scan --version` reports the current version before testing.

### Previous policy and tests (0.1.46)

- Automatic with the matching backend; no preference or General page.
  Worker serializes standby actions with the existing scan, status and
  file work. `StandbyPolicy` uses a monotonic clock, no timer thread.
  The backend's explicit disarm action and admission disarm remain unchanged.
- Fake-clock tests cover the five-minute deadline, already armed and absent
  states, busy retry and exhaustion, permanent refusal suppression, and
  retry cancellation on release/attachment changes. Build without Qt:

  ```sh
  g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror -Isrc/ui tests/standby_policy_tests.cpp -o /tmp/standby_policy_tests
  /tmp/standby_policy_tests
  ```

- Simulation GUI integration checks startup absence, wake, offline controls,
  no acquisition on reconnect, removal of the obsolete opt-out, no General
  page, and close arming. A test-only constructor timing (3 s idle, 350 ms
  retry) exercises the actual worker-timed arm and the backend's COLD refusal
  with no modal dialog (0.1.48 instead tests successful COLD arm and
  a separate simulated legacy refusal). The fixture simulates USB presence, not firmware
  expiry. No standby action GET; normal execution uses a null SET buffer.
- Run CMake and CTest with `OPTICBOOK4800_SIMULATION_DRIVER` pointing to
  the matching backend, or run `tools/test_simulation.sh /path/to/opticbook4800-linux build`.
  Rebuild the simulation backend first if an old simulated library exists.
  On 4 December 2026 the owner compiled 0.1.46 on Linux Mint and ran all
  seven CTest suites successfully, including simulation integration (51.75 s
  total). This includes the corrected Settings navigation test.

## Firmware standby — physical results

Linux Mint, 4 December 2026, frontend 0.1.46 and backend
`opticbook4800-scan 2026-12-04 standby-audit` (build ID
`413d237359a1e4d18d11549f7d6378ae716cbb10`). Owner observations and backend
logs establish:

- Explicit stationary B0 arm/disarm (A6 0x1C → 0x10 → 0x1C), continued USB
  presence beyond the original deadline, fresh rearm/expiry after ~5 min,
  yellow LED and physical wake with all 26 raw registers matching COLD.
- Startup preview at 100 dpi and Color 300-dpi partial-platen acquisition;
  GUI arm after ~5 min, disarm before movement on the next matching scan,
  calibration reused, GOOD and HOME. Two matching acquisitions took 10.098 s
  and 8.179 s; both returned 14,206,500 bytes. New automatic cycle expired
  after ~10 min, USB disappeared and scan commands were disabled.
- Wake in the existing session restored controls without a reported unwanted
  acquisition; deliberate scan recalibrated and returned GOOD/HOME (10.179 s).
  At orderly close, firmware arm was logged at 11:13:03 and owner observed
  yellow LED ~5 min later. Starting while asleep showed the expected
  cancellable waiting dialog. Completion of that startup after wake was not
  separately reported.

These are the main physical workflow results, not exhaustive coverage of
all buttons, COLD idle refusal, near-expiry stationary disarm, 600-dpi GPIO,
cancel, close during an existing arm, XSane or unexpected disconnection.
See the backend DEVELOPMENT campaign for the remaining optional regression
cases and stop conditions. No new hardware sequence is introduced in 0.1.47.

### Single-line footer — 0.1.47

Image metadata and scanner notices share a full-width row; the notice has
priority over metadata if space is limited. Both labels retain their full
text for hover when elided. The notice remains conditional because a
confirmed arm does not prove why USB disappeared. The lifecycle smoke test
checks row alignment, preserved image geometry and metadata, and narrow
window layout. Qt build and this new GUI assertion remain to be verified;
no change to the worker, SANE adapter or firmware policy.

## JPEG and footer polish — 0.1.43 (3 December 2026)

- JPEG quality reuses the tonal control row with an integer slider and
  percentage spin box (1–100, default 95); Cancel discards edits as before.
- The footer uses the standard form-label colour and normal font weight,
  retaining the 16-logical-pixel left inset. GUI smoke tests check the
  synchronized controls, persistence, cancellation and matching typography;
  the older footer margin assertion is updated to the current 12 + 4 inset.
- Build and GUI execution pending: Qt6 development packages unavailable here.

## Interface refinements — 0.1.42 (3 December 2026)

- The GUI smoke test checks the shared form column, including the automatic
  numbering checkbox, and TIFF checkbox persistence and cancellation.
- Category focus is drawn on the list border, rather than the selected label.
  The earlier footer starts at 16 logical pixels; the proposed toolbar
  padding compensation was ineffective (see 0.1.48 above). Visual
  confirmation of the corrected inset remains a Mint check.
- Layout version 3 widens a version-2 restored window once by up to 50
  logical pixels (screen permitting); new layouts retain portrait fitting.
- Qt6 development packages unavailable here: compilation and GUI tests pending.

## Output settings — 0.1.41 (3 December 2026)

- Test `page_tests`: fixed four-digit naming, literal filenames, no implicit
  overwrite, approved atomic replacement, invalid/occupied names and TIFF
  compression round trips.
- Test `gui_smoke --output-settings` in the isolated simulation suite: optional
  numbering, rotation policy, overwrite cancellation/approval, modal JPEG/TIFF
  preferences and no preview when opening encoder settings from page view.
- Existing Settings navigation and migration tests now expect three image
  categories and no configurable number width.
- Legacy `digits` is removed; existing numbered filenames of any width still
  participate in number discovery. Existing JPEG quality is preserved.
- Build and GUI validation pending: Qt6 development dependencies are absent
  from the delivery environment. No physical scanner tests performed.

## Offline tests

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

The default CTest suite is independent of scanner hardware. The
`gui_offline.*` scenarios use isolated configurations and inject a missing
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
invalid persisted crop geometry.

For integration with the separately supplied **simulation** backend:

```sh
cmake -S . -B build -DOPTICBOOK4800_SIMULATION_DRIVER=/path/to/opticbook4800-linux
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
bash tools/test_simulation.sh /path/to/opticbook4800-linux build
# Direct individual scenario (preparation is needed once):
bash tools/test_simulation.sh --prepare /path/to/opticbook4800-linux
bash tools/test_simulation.sh --list simulation
bash tools/test_simulation.sh --run frame-parameters /path/to/opticbook4800-linux build
bash tools/test_simulation.sh --run restore-crop "" build
```

CTest registers each offline GUI and simulation scenario independently from
the script's manifest. The simulation preparation fixture runs once for
the selected tests, building the driver's `build/simulation` library with
`--simulation` only if missing. Without a configured driver, simulation
scenarios return skip status 77. Each scenario has a separate process,
isolated `dll.conf`, XDG configuration/data/cache/state/runtime locations,
temporary directory, driver journal/lock and test files; inherited simulation
fault settings are cleared. The direct full-suite command reports each
result and continues after failures. Both runners have bounded scenario
timeouts. The simultaneous script runs were exercised with two workers;
CTest orchestration itself still requires local validation. The offscreen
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

## Tonal adjustments (0.1.37)

The independently implemented transfer uses a brightness offset (in percent
of the full 8-bit scale, rounded toward zero after adding 0.5), then contrast
about 128 (gain `1+C/100` for non-positive contrast, `1/(1-C/100)` for
positive contrast below 100, and a midpoint step at 100). Clamp after
brightness and contrast. Non-neutral gamma maps `max(u,1)` using the
exponent `1/gamma`, then round the final value. The one-level gamma floor
is intentional for comparable tonal effects; at gamma 2 an input of zero
maps to 16. The neutral transform is byte-exact identity. The brightness
rounding convention is slightly asymmetric: at -100, input 255 maps to 1
before gamma. Saturation uses the RGB midrange as pivot and limits the common
channel gain to the available gamut; round each channel once. Gray pixels
remain unchanged by saturation. A single LUT is built per request; the
saturation pass is skipped at zero. No additional image buffers or hardware
operations are needed.

Application defaults are distinct from neutral settings. Color uses
1.20/+15/+35/0 and grayscale uses 2.00/0/0. The `tone/version=2` preference
marks the revised semantics; unversioned tonal keys are reset once, because
combined old corrections cannot be converted reliably. The reset is silent;
other settings are preserved. Restore Defaults remains staged until OK.

The 0.1.37 Release build and all six CTest suites passed on 2 December
2026 (29.32 s, Debian 13, GCC 14.2, Qt 6.8.2, libsane 1.2.1). All 23
isolated integration scenarios passed with both the current and legacy
simulation backends. The tonal suite checks nine complete reference tables,
14,000 monotonicity cases spanning all 400 gamma values, 20,480 sampled
RGB/saturation combinations, row padding, clamping of out-of-range
settings, the one-level gamma floor between 0.89 and 0.99, and exact
midrange saturation values. The GUI scenarios cover the
silent one-time migration, versioned settings, unrelated
preferences, gamma endpoints, slider synchronization, staged reset, and
corrected saved pixels. A separate offline comparison with the independent
mathematical model matched all 17,724,416 entries of 69,236 tables, including
315 cases outside the previous gamma range. On a synthetic 300 dpi RGB
page, application of the default LUT took about 10–14 ms and LUT plus
saturation +50 took 0.27–0.35 s (three runs, shared test environment).
This initial offline campaign did not use a physical scanner or native
Cinnamon; subsequent physical validation is described below.

The independent 0.1.37 audit (3 December 2026) found no critical or major
issues. It compared 4,624,000 tonal tables with a high-precision reference
and exhaustively checked all 16,777,216 RGB colors at ten saturation values;
remaining discrepancies were rounding ties. All six suites also passed in
its ASan/UBSan build (leak detection disabled because of Qt offscreen noise).
The audit is favorable to targeted physical validation.

The audit follow-up strengthens parameter clamping and gamma-floor boundary
coverage (m1), and compares each pixel of a full-area adjusted grayscale PNG
at 300 dpi against a neutral simulated acquisition transformed with the
reference-tested ToneCurve (m2). Color and grayscale use distinct settings;
format, geometry and non-identity are checked. These checks cover the
application pipeline, not independent mathematical or physical accuracy.
The uncorrected platen preview (m3) was initially retained for framing.
Version 0.1.38 supersedes this decision with the shared preview workflow
described below.
No production source or driver change.

The follow-up Release build on 3 December 2026 (Debian 13, GCC 14.2,
Qt 6.8.2, libsane 1.2.1) passed all six CTest suites (28.98 s) and all
23 scenarios with each of the current and legacy simulation backends.
The grayscale comparison checks 8,950,500 pixels per backend. Four
independent mutations (upper gamma, saturation, lower brightness and lower
contrast clamping) were rejected by the updated tonal tests. The updated
tonal unit suite also passed ASan/UBSan with leak detection disabled.
No new full sanitizer campaign was performed during this test-only follow-up.

### Targeted physical validation — 3 December 2026

The owner completed the 0.1.37 checks on Linux Mint using the real OpticBook
4800. Seven original PNGs were supplied and inspected:

| Acquisition | Resolution | Saved dimensions | Result |
|---|---|---|---|
| Color defaults | 300 dpi | 2550 × 3510 | 8-bit RGB, close to reference |
| Grayscale defaults | 300 dpi | 2550 × 3510 | 8-bit gray, close to reference |
| Gray gamma 0.01 | 300 dpi | 2550 × 3510 | Very dark, range 0–255 |
| Gray gamma 4.00 | 300 dpi | 2550 × 3510 | Brightened, range 64–255 |
| Color saturation 0 | 600 dpi | 5100 × 7020 | Complete RGB output |
| Color saturation +50 | 600 dpi | 5100 × 7020 | Increased saturation, no evident artifacts |
| Adaptive B&W | 300 dpi | 1696 × 2419 | Cropped, 1-bit black/white PNG, legible text |

The default color and grayscale acquisitions were compared with the earlier
Book Pavilion scans of the same cover. The scanner and cover had been moved
between sessions. The recorded comparison used geometric registration, a
5 × 5 local average within the cover and an assumed sRGB interpretation:

| Metric | Color (ΔE76) | Grayscale (absolute ΔL*) |
|---|---:|---:|
| Median | 1.18 | 0.42 |
| 95th percentile | 2.92 | 1.14 |

This real-output comparison supports the expected reference-compatible
rendering on the test cover, rather than exact pixel or colorimetric identity
on all documents. The earlier simulated color result was ΔE76 median 0.99;
the old tonal formula gave 13.1 on the reference cover. The physical
comparison uses a separate acquisition and registration, so these are
indicative comparisons, not identical-input error measurements.

The owner also confirmed silent migration, the new defaults and preservation
of unrelated preferences, responsive Settings comparisons, successful gamma
endpoint acquisitions and no noticeable performance problem with saturation
+50 at 600 dpi. No instrumented physical timing or memory benchmark was
recorded. The binary control scan showed no visible regression. The targeted
physical validation of the tonal change is complete; no driver sequence was
changed or mechanically requalified for this frontend-only work.

### Shared preview workflow (0.1.38)

Opening Settings when no real platen preview is displayed starts a fresh 100-dpi
Color preview in the main window and preserves the existing crop. A final
scan replaces the preview with a saved page and releases the old raw preview;
Settings never uses that earlier sample. The modal dialog
opens only after backend release. Cancel or recoverable failure (after error
acknowledgment) still permits editing preferences without a comparison sample;
closing the application takes precedence. The displayed preview source remains immutable
and is shared by both Color and Grayscale comparisons. In 0.1.38 the main window
showed raw progressive pixels and applied committed Color adjustments at completion;
0.1.39 now corrects received display pixels progressively (see below).
Accepting Settings refreshes only a displayed preview, never a saved page.
If a fresh automatic preview is interrupted, the saved page remains displayed
and Settings opens without a stale comparison sample.
No driver or final scan pipeline change is needed.

Release build and all six CTest suites passed on 3 December 2026 (33.28 s,
Debian 13, GCC 14.2, Qt 6.8.2, libsane 1.2.1, isolated
`adaptive-threshold-exact` simulation). The GUI tests verify automatic preview on first opening and after
a final scan, reuse only while the preview is displayed, crop preservation,
both comparison samples,
committed preview refresh, Cancel and Restore Defaults without cumulative
correction, unchanged saved pixels and numbering, and the scanner release
interlock on cancellation and recoverable power failure followed by retry,
both before any scan and after a final scan. Interrupted previews leave the
previous view intact and supply no obsolete comparison sample. The existing
workflow and explicit preview tests also pass. The legacy backend and native
Cinnamon rendering were not retested for this change.

The owner confirmed the targeted physical and ergonomic workflow on Linux
Mint, including the follow-up fix for refreshing the preview after a final
scan and reusing an already displayed preview. No additional acquisition
qualification is required for that change.

### Minimum crop dimensions (0.1.39)

The selection must be at least 12.7 mm wide and high, as observed in the
reference application. This frontend policy is enforced during mouse edits,
restoration of saved preferences and validation of the outgoing SANE request.
Existing valid crops are retained. A nonempty undersized crop is enlarged
only where necessary and shifted inward if it reaches the far platen edge.
An empty crop defaults to full platen. The single rectangle remains movable
at minimum size, including on small fitted previews. There is no change to
the backend, scan resolution, preview acquisition or saved-page workflow.

Release build and all six CTest suites passed (33.71 s, current isolated
simulation backend). Image-view tests cover each edge, corner resizing,
movement and expansion at two fitted viewport sizes. The SANE smoke test
accepts the minimum and rejects undersized requests on either axis. The GUI
integration test restores an undersized crop near the far platen edge, saves
a minimum-size grayscale image and verifies the explicit full-area reset.
A press in the outer margin of the rectangle resizes the nearest edge and
never moves the selection, including at minimum size on small previews.
Closing during a Settings-triggered preview cancels it, waits for backend
release and exits without opening the deferred dialog or changing the crop.
No physical scanner or legacy backend was retested for this change.

The owner confirmed the targeted minimum-crop GUI and scan validation on
Linux Mint. SANE fixed-point geometry and pixel rounding can yield 149 rather
than 150 pixels for an exact half-inch crop.

### Follow-up audit (0.1.39)

The independent audit of commit `b7d9938` found no critical or major issues.
Its Release and ASan/UBSan builds passed all six suites (leak detection disabled
for Qt). The outer-margin hit test and close-during-Settings-preview regression
were integrated. Deferred Settings opening now runs through the GUI event queue
with the modal interlock held until opening; shutdown remains higher priority.
The worker applies committed Color adjustments to sampled preview pixels only,
leaving the raw acquisition and neutral unreceived rows untouched. The completed
preview and Settings comparisons still derive from the raw frame. The tests
cover corrected partial snapshots, source and placeholder preservation, and the
progressive GUI display before EOF. Opening Settings after a final page replaces
its view on successful preview; manual rotation then becomes unavailable, while
Delete remains available. No driver change.

The follow-up Release build passed all six CTest suites (34.41 s, Debian 13,
GCC 14.2, Qt 6.8.2, libsane 1.2.1, isolated `adaptive-threshold-exact`
simulation). A synthetic 850 × 1170 RGB preview sampled row by row took
about 8 ms with saturation 0 and 49–51 ms with saturation +50/+100 in a
standalone optimized benchmark; these are total sampling and correction times,
not physical acquisition timings. No extra full-frame copy is required.
The original audit's sanitizer results apply to the audited revision; the
follow-up was not rerun under sanitizers. The owner confirmed the outer-margin
and progressive-display GUI checks on Linux Mint.

### Session resumption (0.1.40)

In 0.1.40 successful scanner opening showed the main window and started the
cancellable preview workflow (replaced by the black platen in 0.1.48). Every preview preserves the restored or edited
crop. Right-click the ready preview and choose **Select entire platen** to
reset the crop without acquiring pixels. The action is disabled for a full
selection and unavailable during acquisition or in page view. The raw preview
lifetime, Settings workflow, physical buttons and scan interlocks are unchanged.

No additional rotation state is needed. The existing worker freezes the next
available file number before the scan and derives orientation from its parity
and the persisted policy. Save retries retain the destination and oriented
pixels; cancellation and failure consume no number. Deletion is still limited
to the eligible last page of the current session.

The Release build and all six CTest suites passed (43.05 s, Debian 13,
GCC 14.2, Qt 6.8.2, libsane 1.2.1, isolated `adaptive-threshold-exact`
simulation). The isolated GUI integration suite covers startup success, cancellation and
retry, close during startup preview, injected startup acquisition failure,
manual preview preserving the crop, and full-area selection without another
scan. A restart scenario closes one window/worker and opens another in the same
process with the same settings store and output folder. It verifies restoration
of the crop and odd-page rotation, the next numbered page after restart,
cancellation, failed save and retry, and deletion/rescan using pixel-exact
comparisons. Earlier gated/fault scenarios that require an empty initial view
used a test-only SANE admission cancellation for the startup preview.
0.1.48 removes this test hook: startup itself has no acquisition. The old
preview cancellation and fault cases now explicitly request Preview.
No driver or tonal algorithm changes in 0.1.40.

Targeted physical validation: select a rectangle, save a page in alternating
rotation, close and reopen the application with the same output settings. The
startup platen and a manual refresh must preserve the rectangle; scan the next
page and verify the correct orientation and number. Delete and rescan, then test
the full-area context action and manual preview cancellation. No mechanical
requalification is needed for this frontend change.

## Earlier validation

The 0.1.36 Release build and all six CTest suites passed on 2 December
2026 (27.27 s, Debian 13 / Qt 6.8.2, isolated simulation). The same 21
integration scenarios passed against the legacy backend. GUI tests exercise
radio selection by mouse and arrow keys, mutual exclusion, preserved manual
values, unchanged control geometry and aligned, unclipped form labels at
the minimum dialog size. No physical scanner was used.

The 0.1.35 Release build and all six CTest suites passed on 2 December
2026 (26.84 s, Debian 13, GCC 14.2, Qt 6.8.2, libsane 1.2.1, offscreen).
All 21 integration scenarios passed against both the current and previous
backend simulations. No physical scanner was used.

For automatic/manual threshold changes, run the same integration script against both
`adaptive-threshold-exact` and `interruptible-restart` simulation sources.
Set `OPTICBOOK_TEST_ADAPTIVE=1` or `0` respectively to assert the expected
capability. Tests cover actual binary output at manual threshold zero,
manual → adaptive → gray/preview → manual transitions, legacy fallback,
GUI staging and reset, slider synchronization, preservation of manual values,
legacy 128/non-default and explicitly persisted automatic/manual settings,
and the actual SANE writes for toolbar and physical-button binary scans. Neither preview nor RGB/gray processing
applies a binary threshold. The owner reported all requested 0.1.35
physical frontend checks passed on Linux Mint on 2 December 2026. For
0.1.36, the owner subsequently confirmed the targeted visual and interaction
check of the Settings dialog on Mint passed; no new hardware sequence is involved.

The 0.1.34 Release build and all six CTest suites passed on 1 December
2026 (26.36 s, including isolated simulation). GUI tests verify only the
Original and Adjusted captions are shown for available samples in both
modes, and the acquisition hint remains visible without a sample. No
physical scanner was used.

The 0.1.33 Settings refinement passed the Release build and all six CTest
suites on 1 December 2026 (standalone tests 0.11 s, simulation 26.09 s).
Appearance tests exercise decimal spin-box arrows, stepping and bounds;
GUI integration checks the Settings title, category names, absence of
repeated group titles and matching numeric field dimensions. No physical
scanner was used.

The 0.1.33 Release build and all six CTest suites passed on 1 December
2026 (25.91 s, same environment and isolated simulation scenarios).
The new tone_tests suite covers byte-exact neutral RGB and gray, gamma,
brightness, contrast, desaturation and untouched row padding. GUI integration
checks independent persisted tonal settings, staged restoration and cancellation,
the original/adjusted comparison and corrected final color/gray files.
No physical scanner was used.

The 0.1.32 Release build and all five CTest suites passed on 1 December
2026 (25.05 s; same environment and 17 simulation scenarios). GUI tests
exercise mouse and keyboard category navigation, visible page switching,
staged values across pages, acceptance and cancellation, and restoring all
defaults with both OK and Cancel. The existing settings keys, defaults and
acquisition interlock are unchanged. No physical scanner was used.

The 0.1.31 Release build and all five CTest suites passed on 1 December
2026 (25.07 s; same environment and 17 simulation scenarios). Unit tests
check filling gaps in ascending order, format independence, equivalent
extensions, oversized suffixes, duplicate numbers and occupied non-file
names. GUI integration verifies external deletion between acquisitions,
rotation parity on rescan, deletion of the most recently saved lower-numbered
page, and resumption without replacing higher-numbered pages. No physical
scanner was used.

The 0.1.30 Release build and all five CTest suites passed on 1 December
2026 (25.00 s; same environment and 17 simulation scenarios). Appearance
tests verify the standard Cancel button palette and distinct Discard styling.
GUI tests verify the same standard Qt Cancel icon and size as Preferences, and
check the contextual cancellation button, its pending label and disabled
state, Escape cancellation of a progressive preview, and absence of the
button at idle, during saving and backend return, and on save failure.
No physical scanner or Cinnamon visual validation was performed.

The 0.1.29 Release build and all five CTest suites passed on 1 December
2026 (25.08 s; same environment and 17 simulation scenarios). The appearance
suite checks the embedded application icon at 16, 24, 32, 48 and 96 px,
the PNG fallback resource and inherited window icon. GUI integration checks
the shared resolution group title and all three labels. A staged CMake
installation verified the executable, launcher and both installed icons.
An X11 launch under Xvfb with the isolated simulation backend confirmed
`WM_CLASS` matches `StartupWMClass` and `_NET_WM_ICON` is present. The
Cinnamon taskbar itself and physical hardware were not tested.

The 0.1.28 Release build and all five CTest suites passed on 1 December
2026 (24.70 s; same environment and 17 simulation scenarios). The GUI
checks the folder button geometry, icon and PNG fallback, accessibility
label, and opening/cancelling the destination chooser without changing
the path. No hardware was used.

The 0.1.27 Release build and all five CTest suites passed on 1 December
2026 (25.08 s; same environment and 17 simulation scenarios as 0.1.26).
`image_view_tests` uses synthetic pixel patterns and the embedded theme to
check scroll-bar visibility and ranges (including interdependent axes),
actual slider drags on both axes, pixel mapping at the bounds, mouse pan
synchronization, wheel zoom, zoom-out, resizing, Fit, disabled interaction,
preview and transient acquisition restoration. No hardware was used.

The 0.1.26 Release build and all four CTest suites passed on 1 December
2026 (24.86 s; same environment and 17 simulation scenarios as 0.1.25).
The GUI test checks page toolbar zoom, Fit, actual size, wheel and left
button panning; preview disables all four actions and rejects direct
zoom requests, wheel zoom and middle/right drag. It also checks fit on
window resize, selection resize/persistence and cancelled-preview recovery,
and reenabling zoom after a saved scan. No hardware was used.

The 0.1.25 Release build and all four CTest suites passed on 1 December
2026 (25.15 s; GCC 14.2, Qt 6.8.2, Debian 13, libsane 1.2.1), including
all 17 integration scenarios against the `interruptible-restart` simulation.
The new numbering tests cover independent PNG/JPEG/TIFF sequences, mixed
widths and case-insensitive extension aliases, format-specific exhaustion,
prepared destinations, rotation parity and deletion. The GUI workflow
switches from PNG to JPEG and back, checks actual saved JPEG files, resumes
numbering and verifies deletion and same-number rescan in the JPEG sequence.
JPEG and TIFF encoding round trips passed. No hardware was used.

The 0.1.24 Release build and all three standalone CTest suites passed
on 1 December 2026 (GCC 14.2, Qt 6.8.2, Debian 13). `appearance_tests`
checks that the default stylesheet and five arrow images load from
resources when the working directory is empty, and exercises spin-box
button clicks at ordinary values and both limits. `gui_smoke` now uses
the same startup appearance. Its isolated no-backend startup-failure
scenario passed; full simulation integration was not run because the
available driver archive predates the required revision.

The 0.1.23 Release build and three CTest suites passed (23.74 s) on
30 November 2026 with the `interruptible-restart` simulation backend
(GCC 14.2, Qt 6.8.2, Debian 13 x86-64; 17 isolated integration executable runs).
The integration checks cover automatic opening before showing the main window,
no connection button, failed startup with simulated power off or no registered
backend (error acknowledgment and nonzero exit request), cropped color/gray/mono scans,
full-platen preview, cancellation before and during acquisition and restart, four scripted
buttons, the GUI's crop edit and save, full-area reset on successful preview, custom resolution,
prefix and folder changes, deletion and same-number rescan,
external file additions before acquisition, induced save failure with modal
error and retry, I/O fault guidance, power-off/on recovery, and window shutdown, including close during acquisition and saving.
The GUI test also covers preference acceptance/cancellation, default color/gray
resolution, manual rotation of saved pages (including inverse rotations),
unchanged numbering/window size and disabling rotation in the preview view.
The GUI smoke test checks the twelve toolbar actions and separators, icon
rendering (including disabled state), tooltips, removal of the old buttons,
actual page zoom/fit/100% operations and the busy interlock on toolbar commands.
It checks preview acquisition from the eye action, absence of the old preview
button and half-turn action, and a half-turn via two quarter-turns.
It checks all four zoom actions on startup, after cancellation without an
image, after preview and page acquisition and after deletion. It verifies the preview footer,
full-area reset, edited-crop persistence across scans, and preservation of the
previous selection and display after preview cancellation or failure.
It checks footer padding, the five resolution presets for each mode and
manual entry/persistence of 150 and 1200 dpi without adding them to the list.
It also checks the centered activity spinner, its animation during
gated partial delivery, its disappearance and timer stop on completion, and
saved image metadata. It uses temporary settings and output files. The in-flight cancellation test
holds the simulated main transfer for 500 ms and checks that scan controls
remain disabled until release. Other checks cover crop persistence only on
release, deletion and rotation of externally replaced last pages, and compressed TIFF.
The 0.1.9 GUI smoke test extends the simulated busy result using a test-only
linker wrapper, so successful-return interlocks can be tested even when the
simulated return has no wall-clock duration. In 0.1.10, the same fixture
checks spinner visibility during successful page/preview return and cancelled
return. The quarter-turn progressive
scenario uses a prefix containing literal percent placeholders. Three signal
scenarios send real POSIX termination signals twice during a gated partial
acquisition and verify orderly shutdown without file publication.
Set `-DOPTICBOOK4800_SIMULATION_DRIVER=/path/to/opticbook4800-linux` during
configuration to run the isolated integration suite through CTest; otherwise
it is explicitly skipped. Rebuild the simulation backend after driver changes. The progressive GUI
scenario requires `progressive-sane-read` or newer: the synthetic prefix
gate prevents EOF until the test releases it, proving the partial display
is visible before completion. It checks normal publication, cancellation
after partial delivery, restoration of the previous view and live preview.
A separate prefix-gate fault run injects an I/O error after partial delivery
and checks that no partial file or transient display survives.

## Initial physical validation

Use the already validated installed backend, as an ordinary user. Exit
other frontends. Build and run the application on the target Linux system.
For startup changes, first launch with the scanner off at rest: the main
window and black platen should appear, with acquisition disabled. Switch on
and check automatic connection without an acquisition. For a broader workflow
check, select a new empty output directory.
Acquire a preview; adjust the rectangle; test a few pages in each mode,
using physical buttons and GUI controls. Check the saved images, crop,
rotation and numbering, then Delete and rescan the same number. Acquire a new
preview and verify that the crop is preserved; right-click the preview and select
the entire platen without another acquisition. Cancel or fail a
preview only through ordinary supported actions and check that the preceding
crop remains intact. Cancel a
scan during acquisition and verify that no file or number is consumed.
Confirm that scan controls remain disabled during return and are re-enabled
without a cancellation dialog once `scan-busy` becomes false. Restart with a
physical scan button. At rest, switch the scanner off, request acquisition,
check the error guidance, then switch it on and confirm that acquisition
resumes without restarting the application. Close and reopen;
check persisted settings, automatic preview and alternating rotation of the next
numbered page. Keep the
existing driver diagnostics available if anything fails.

For live display, acquire a new preview and a normal 300-dpi page with
alternating rotation; observe the image growing from the appropriate edge,
then cancel a subsequent acquisition after pixels appear. Verify that the
previous image returns, no page is saved and commands resume after return.
Use a high-resolution scan to check responsiveness and elapsed time if needed.
Verify a successful preview and page save with scan commands gray until
release. The spinner should remain active over the progressive and complete
image, then disappear without an extra message; the idle footer should show
selection dimensions for a preview or saved-page metadata for a final scan. Check the same behavior on cancellation. From a terminal, press Ctrl+C
during a scan after partial pixels appear; the application should cancel,
wait for return and exit without saving that page. Do not test SIGKILL or
physically interrupt a moving scanner.

The simulation checks do not prove real scanner timing, in-flight physical
cancellation, USB button latency or long-session performance. Validate these
proportionately after the first physical trial. Do not repeat full driver
qualification unless a relevant problem arises.
