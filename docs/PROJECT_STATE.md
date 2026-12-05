# Project state — OpticBook 4800 Book Scan

**Current as of 5 December 2026 — version 0.1.61.** Read this first;
[requirements](REQUIREMENTS.md), [architecture](ARCHITECTURE.md) and
[development/testing](DEVELOPMENT.md) describe the current implementation.
Git retains the detailed history of earlier releases and artwork revisions.

## Scope and architecture

Dedicated Linux book-scanning frontend, C++17, Qt 6 Widgets (minimum 6.4),
CMake and direct libsane. No KDE, direct USB access, gallery, document manager
or OCR. Book Pavilion is the ergonomic reference, not a clone target.
The separately installed backend owns all physical operations. Use
`opticbook4800-scan 2026-12-02 adaptive-threshold-exact` for automatic B&W;
`frontend-busy-status`
is the minimum compatible backend, `progressive-sane-read` the minimum for
live delivery. There is no requirement for a frontend-specific USB protocol.

`Scanner` owns SANE, `Worker` performs blocking acquisitions and file work
on a QThread, `Page` handles naming, rotation and publication, and
`MainWindow` owns the GUI operation state and settings. SettingsDialog,
FormatSettingsDialog and AboutDialog supply graphical content inside
caller-owned dialogs; FooterLabel handles footer rendering. The controller
retains modal interlocks and applies only accepted settings. `ImageView` holds the
current committed view and transient acquisition display; `LiveImage` builds
bounded snapshots. MainWindow retains the original full-platen Color preview at 100 dpi
while it is displayed, for shared tonal previews and refresh after Settings
acceptance. Switching to the page view discards the raw preview. The worker
keeps one eligible file record. All scanner calls except asynchronous
cancellation are serialized; GUI controls and panel polling are interlocked
until backend release. See the architecture document for thread contracts.

## Current workflow and settings

- Main window opens immediately with a black synthetic full-platen image
  and the restored editable crop, without acquiring. Direct opening of
  `opticbook4800` runs on the worker; absence retries approximately every
  2.5 seconds with a footer notice, not a modal wait. Other SANE backends
  are not enumerated or initialized by the frontend. Scan, preview and
  toolbar Settings actions are disabled until the first SANE session opens.
  Selection, scan resolution and output controls are editable offline.
  Nominal display bounds are replaced by the actual SANE bounds on opening.
  Genuine opening failures remain terminal after acknowledgment. Once open,
  the existing attachment polling and standby policy are unchanged.
  Recoverable acquisition errors keep the session open. Failure to verify
  backend activity closes the application after error acknowledgment.
- Automatic firmware standby with the matching backend revision
  `opticbook4800-scan 2026-12-04 standby-cold-init`. There is no user setting;
  obsolete `automaticStandby` values are removed. Older backends retain
  the previous open-handle behavior without automatic arm. Worker uses
  a monotonic five-minute idle policy after observed backend release,
  availability or new attachment. Explicit close arms immediately if
  present and at rest; an existing arm is not restarted. USB absence
  disables scan, preview and toolbar Settings; the old page and file
  commands remain usable.
  Reconnection resets the timer and does not auto-acquire in an existing
  session. Opening and new USB attachments explicitly disarm on compatible
  backends, best effort. The backend now supports stationary cold HOME arm.
  A possible-standby prompt is distinct from generic absence or
  unknown status. The backend owns all GPIO, admission disarm and button
  safety. Explicit size-zero SANE buttons have no timer inspection; only
  DEVICE_BUSY is retried (one arm retry). Refusals remain nonmodal, including
  COLD refusal on older standby-audit backends. On 4 December the owner confirmed the
  0.1.46 Qt build and all seven CTest suites, including simulation integration.
  The main physical standby workflow passed on Linux Mint (see
  [results](DEVELOPMENT.md#firmware-standby--physical-results)). Startup wait
  was observed while asleep; completing startup after wake was not reported
  separately. Since 0.1.47 the footer presentation uses one full-width
  row, metadata left, scanner notice right, elision with full-text hover.
  Version 0.1.48 aligns its left inset at 13 logical pixels and removes
  the startup preview, preserving the manual and Settings preview paths.
  The owner confirmed all seven CTest suites for 0.1.47. For 0.1.48,
  Mint compilation and the six non-integration CTest suites passed. The
  integration test stopped at a stale 12-pixel footer margin assertion,
  now corrected to 9 pixels. The owner subsequently reported all seven CTest suites passing and
  confirmed the main physical workflow on Mint: cold close/expiry,
  wake without startup scan, direct scan after cold idle arm, reopen
  disarm/new arm and Settings preview with crop preserved. Visual
  confirmation of the exact footer alignment remains open.
- Fixed top toolbar, 40-logical-pixel icons with SVG/96-pixel PNG fallbacks:
  zoom in/out, Fit, actual size; two quarter-turns; Preview and three scan
  modes; Delete; Image settings; About at the far right. About is available
  in Ready even offline, and uses the existing modal interlock to prevent scan
  commands and panel events. It shows the application icon, runtime version,
  author, copyright, license, contact email and public project/technology links. The
  license is GPL-3.0-or-later; the SANE link uses the official HTTP URL.
  Section headings share the disclaimer’s left edge; both form columns are
  aligned across sections. The header is limited to the short Linux subtitle.
  The display name is
  OpticBook 4800 Book Scan; the executable, launcher and installed icon ID
  are `opticbook4800-book-scan`. The CMake project and Qt settings identity
  are `OpticBook4800BookScan`. Older settings can be copied manually as
  described in the README; the instance-lock directory changes as well. The toolbar tooltips are “Preview” and
  “Image settings”; the Settings dialog title is unchanged. Preview and empty views disable all four zoom
  actions. No manual half-turn button (two quarter-turns remain available); automatic half-turn unchanged.
- Default light appearance: Qt Fusion and the owner-approved modern-light
  stylesheet, with five embedded PNG arrow resources. The theme is applied
  before any windows or startup error dialogs; no external files or
  additional dependencies. The scan workflow and settings are unchanged.
- An embedded flatbed scanner icon (flat side profile, transparent background)
  is set before creating windows; optional
  CMake installation also installs its desktop launcher and SVG/PNG artwork.
  The right panel groups the three mode resolutions under Scan resolution (dpi),
  without repeating units in each label. Both groups share a label column,
  with a wider right panel and a one-time enlargement of existing windows
  when screen space allows. It also holds output settings, conditional
  Cancel and save retry/discard. Cancel scan appears only during acquisition
  (preview or final scan, including preparation), with normal button styling,
  the standard Qt Cancel icon shared with the Settings dialog and an Esc shortcut.
  After a cancellation request, it is disabled and reads Cancelling… until
  the acquisition result arrives. It is hidden during saving and return. A square folder icon opens the destination
  chooser and leaves more width for the editable path. Preview acquires the whole platen in color
  at 100 dpi without consuming a number. All previews preserve the stored
  rectangle; edit it in millimeters via the image. A preview-only context action
  selects the full platen without another acquisition. Each
  dimension must be at least 12.7 mm (half an inch); older undersized stored
  crops are enlarged and shifted inward as needed. Invalid or non-finite
  persisted rectangles are restored as the full platen.
  Preview always fits the platen, including on resize; no wheel zoom or
  panning. Left drag moves/resizes the selection. Page view has horizontal
  and vertical scroll bars on overflowing axes, synchronized with zoom and
  mouse panning. Navigation stays within the image bounds; fitting axes are
  centered. Fit, preview, empty and transient acquisition views hide the bars.
  Failed or cancelled preview preserves the prior view and crop. To edit
  the crop after a page scan, acquire a new preview. No cached-view switch
  or separate Full area button. Crop survives scans and restarts.
- Default 300 dpi per mode; editable integer 100–1200 dpi. Presets: 100,
  200, 300, 400, 600. The Settings dialog uses an icon category list and stacked pages:
  Color, Grayscale and Black
  and white (Automatic and Manual radio buttons, with a linked slider and
  numeric field). All Settings forms use a shared label width based on the
  actual text and font, single-line labels and 16 logical pixels of spacing. Automatic is preferred on supported drivers; older compatible
  drivers use manual fallback without losing the saved method. Manual default
  is 129; stored legacy thresholds are preserved, with manual mode retained
  for non-default legacy values. Gamma, brightness and contrast are independent
  by mode; saturation is color-only. Category and comparison headings are
  not repeated; the Gamma decimal field shares the integer spin-box style
  and aligned field widths. The worker applies a single composed LUT
  and optional saturation in place, before progressive display and saving.
  Tonal controls use compatible adjustment scales and defaults (Color:
  gamma 1.20, brightness +15, contrast +35, saturation 0; Gray: gamma 2.00,
  brightness and contrast 0). Gamma spans 0.01–4.00. Neutral values remain
  an exact identity. Legacy tonal preferences reset silently once;
  other preferences are preserved. Binary output is unchanged. The main preview
  displays committed Color corrections progressively and on completion, without
  modifying its raw source. Opening Settings when no real platen preview is displayed acquires a
  fresh preview in the main window (including after a final scan) and opens
  the dialog after backend release; cancellation or a
  recoverable error leaves Settings accessible without a sample. The comparison
  uses a small sample of the raw preview and current selection, with grayscale
  approximated by the green channel. Only Original and Adjusted captions appear
  with a sample; the acquisition hint remains without one. The comparison panel
  fills the remaining vertical space to align with the bottom of the category
  list on both tonal pages, without a fixed height. There is no separate
  Settings Preview button. Edits and image Restore Defaults remain staged
  until OK, which refreshes a displayed preview from its raw source, not a
  saved page. Settings and geometry persist via QSettings. No acquisition while
  changing settings.
- Scan via toolbar or physical buttons. Before each final acquisition,
  discover the lowest unoccupied positive number matching the exact
  prefix and selected format across number widths and extension case. PNG, JPEG
  and TIFF have independent sequences (jpg/jpeg and tif/tiff are equivalent).
  Switching back resumes the corresponding sequence. No manual number field;
  fill gaps in ascending order, including external deletions between scans.
  Automatic numbering is enabled by default, with a fixed minimum of four
  digits. Disable it to use a literal filename (extension supplied by format),
  with explicit confirmation before replacing an existing regular file.
  Numbered acquisitions never overwrite a file. Retry keeps the prepared path
  and replacement approval unless the approved literal target is observed
  missing; in that case approval is revoked and retry is strictly no-replace.
  The worker checks destination write/search access and the final path before
  acquisition; storage errors can still occur afterward.
  Rotation parity follows that number, including across restarts; the policy is
  persisted. Modes are none, ±90°, 180° odd/even. Disabling numbering disables
  odd/even rotation and resets an alternating choice to None.
- Each successful page is displayed and saved automatically. Manual 90°
  rotation uses cached pixels and atomically replaces only the eligible
  last saved page when that page is displayed. Delete permanently removes
  the last eligible file from this session (including when a preview is
  displayed), clears the display and preserves the crop. It targets the last
  acquisition, not the highest number. The next scan reuses the lowest gap.
  Output folder/prefix/format/numbering changes invalidate the target. External
  deletion between scans is supported; deleting an already-absent eligible page
  clears the normal last-page state. External replacement/editing of the
  eligible last page is unsupported.
- PNG default, JPEG and optional TIFF. The gear beside Format opens a modal
  for JPEG quality (linked slider and percentage field, 95% default) or TIFF compression (None or LZW, default LZW)
  independently of preview. PNG has no settings. Accepted encoder settings
  persist; TIFF LZW is a checkbox (checked by default). Cancel and image Restore Defaults leave them unchanged. Save retries
  and rotation retain the encoding snapshot. Settings navigation uses #B9DCFC without an inner focus frame;
  focus is indicated at the category list border.
  Atomic no-replace publication
  via renameat2 or hard link; directory sync failure after commit is a warning.
  Short independent temporary names avoid consuming the final name's length
  budget. Actual write, encoder, flush and file-sync failures include their
  available diagnostics. Preserve permission policy. Save failure retains pixels for retry or
  discard; no further scans until resolved. Discard restores the last saved
  page or an empty view, not an earlier preview.
- Progressive display uses immutable snapshots at most 1200 px on either
  axis and at most 10 updates/s with one outstanding snapshot; final files
  retain full resolution. A 64-logical-pixel translucent spinner remains
  active through preparation, receipt, saving and backend release. Idle
  footer shows selection dimensions in preview or saved-page metadata,
  with a 13-logical-pixel text-contents inset from the window edge, aligned
  with the first toolbar icon and the same typography and colour as the right-panel labels; during acquisition it shows the
  operation and row progress. Both footer labels reserve extra vertical space
  for descenders such as underscores. File sizes are decimal KB (integer,
  below 1 MB) or MB (one decimal). Successful return has no extra warning.
- Scan/file actions and physical buttons remain disabled until `scan-busy`
  clears after acquisition, including success. No queued scan or voluntary
  cancellation dialog. Errors are reported. SIGINT/SIGTERM/SIGHUP use the
  ordinary orderly close path, including dismissal of the two startup error
  dialogs. A deferred close during file work or return is indicated in the
  footer. Active dialogs are rejected, staged edits
  and overwrite approval are not committed, and the pending-page save policy
  is preserved. New non-save errors during explicit shutdown are logged
  without introducing a new acknowledgment barrier. Panel sensor polling
  remains suspended during dialogs. A short dialog extends the interruption
  until the driver's >3 s stale-event drain is guaranteed; GUI commands and
  presence/standby checks are not delayed. In-flight panel results overlapping
  a dialog are discarded. Persistent polling errors are reported when eligible,
  once per episode, until a successful sensor poll or a different error.
  SIGKILL and power loss cannot be intercepted.

## Validation and evidence

- 0.1.61: Post-audit maintainability/installation cycle (F-01, S-04).
  Extracted Settings, encoder and About content and FooterLabel from
  MainWindow, retaining the same QDialog ownership, exec/open modality,
  interlocks, state machine and physical-button/presence polling. MainWindow.cpp
  reduced from 1556 to 1108 lines; MainWindow.h remains 216 lines. Shared
  widget/icon creation uses Appearance and the corrected preview copy is
  shared through LiveImage. Installation destinations use GNUInstallDirs.
  Minimum Qt 6.4 is unchanged: the independent 0.1.58 audit passed with
  Qt 6.4.2, but no Qt 6.2 or Qt 6.4 development environment was available
  for 0.1.61. Debian 13 / GCC 14.2 / Qt 6.8.2 / SANE 1.2.1: warning-free
  direct compilation, all seven unit executables and all 52 individual
  offline/simulation scenarios passed both Release and frontend ASan/UBSan.
  Footer/encoder checks passed at Qt scales 1.5 and 2; the complete GUI
  scenario and offline About check also passed at scale 1.5.
  The unchanged 0.1.60 baseline also passed all 59 tests. Tests and driver
  are unchanged. CMake/CTest still unavailable, so actual CMake build,
  fixture orchestration and installation require local validation.
  Manually staged default/custom artifact layouts and desktop-file-validate
  passed. LeakSanitizer was blocked by ptrace restrictions. No physical test.

- 0.1.60: Post-audit code/test consolidation (F-11, F-12, S-05), with no
  functional or ergonomic change. Removed unused ScanPreview and rotatePage;
  tests call the production rotation functions. The new isolated Scanner
  validator covers 31 rejected acquisitions and successful RGB, gray and mono
  streams, including cleanup and same-session recovery. One real simulation
  GUI scenario also verifies that inconsistent post-start parameters cannot
  publish or replace a page and that acquisition can resume. CTest registration
  now uses individual names from the shell manifest and a single simulation
  preparation fixture; each scenario has its own files, environment and timeout.
  On Debian 13 / GCC 14.2 / Qt 6.8.2 / SANE 1.2.1, all seven unit executables
  and all 52 individual scenarios (six offline, 46 simulation) passed in Release
  and with frontend ASan/UBSan, using two concurrent script workers for the
  scenarios. The original 0.1.59 baseline also passed its eight suite commands.
  Compilation with `-Wall -Wextra -Wpedantic -Wshadow=local` was warning-free.
  The direct runner continued after an intentional fixture failure and returned
  nonzero; the preparation command reused the unchanged simulated library.
  The relative footer alignment also passed at Qt scale factors 1.5 and 2.
  CMake and CTest remained unavailable (not in the dependency archive);
  configuration and fixture orchestration were pending on delivery; the
  owner subsequently validated and committed 0.1.60 on Mint.
  LeakSanitizer was blocked by ptrace restrictions. No driver changes or
  physical scanner tests.

- 0.1.59: Functional robustness corrections from the independent frontend
  audit (F-04, F-05, F-06, F-08, F-09 and F-10). On Debian 13 with GCC 14,
  Qt 6.8.2 and SANE 1.2.1, all targets compiled with the project's warning
  flags. All eight suite commands passed in Release (also on the unmodified
  0.1.58 baseline) and with frontend AddressSanitizer/UndefinedBehaviorSanitizer;
  CMake/CTest were unavailable, so the equivalent targets and commands were
  built/run directly with Qt moc/rcc. LeakSanitizer could not run under the
  environment's ptrace restrictions. The supplied 4 December driver was built
  unmodified with `--simulation`. An isolated 2 MiB tmpfs reproduced the
  original PNG save diagnostic; the corrected PNG, JPEG and TIFF saves all
  reported ENOSPC, left no partial file and succeeded on a larger tmpfs.
  Non-root permission tests, startup signals, maximum-length names, actual
  write and injected fsync failures, missing literal target/collision retry,
  crop repair, deferred close and already-absent deletion all passed.
  No native desktop or physical scanner test was performed during that
  delivery; the owner subsequently validated and committed 0.1.59 on Mint.

- 0.1.58: Added project copyright and SPDX headers to C++ sources, tests
  and shell scripts, centralized metadata for other project files in
  `REUSE.toml`, and added the About copyright line. CMake retains its SPDX
  license identifier. The GPL v3 text and artwork are unchanged. Release build on Debian 13 / Qt 6.8.2 / SANE 1.2.1;
  all eight CTest suites passed (87.91 s) on the initial 0.1.58 candidate,
  including integration with the supplied 4 December driver simulation.
  After simplifying the SPDX metadata, the Release rebuild and all seven
  standalone CTest suites passed (4.75 s); integration was not repeated
  because the application and test code were unchanged. The offline GUI test checks the
  copyright text and its alignment; an offscreen Qt capture was inspected.
  No acquisition logic or driver changes, no physical or native Mint test.
  SPDX coverage was checked locally; full REUSE certification and legal
  provenance review were not performed.

- 0.1.57: Harmonized the application, CMake, executable, launcher, icon and
  settings identifiers. Release build on Debian 13 / Qt 6.8.2 / SANE 1.2.1;
  all seven standalone CTest suites passed (4.85 s), and isolated integration
  with the supplied 4 December driver simulation passed (83.19 s).
  Temporary-prefix installation produced the four renamed artifacts. The
  installed executable reported 0.1.57, opened offline with a manually
  copied configuration, preserved a JPEG quality setting, used the new
  instance-lock path and released the lock on SIGTERM. The old configuration
  was unchanged. The 0.1.56 owner reported testing and committing that release.
  No scanner behavior changed; native desktop launcher grouping and physical
  hardware were not tested for 0.1.57.

- 0.1.56: Resolved the About audit's D1/T1 test issues and generalized
  dialog shutdown, retained-panel-event handling and polling-error reporting
  (R1/R2/R4). Release build on Debian 13 / Qt 6.8.2 / SANE 1.2.1;
  all eight CTest suites passed (86.90 s), including the complete isolated
  simulation suite using the supplied 4 December `standby-cold-init` backend.
  Offline GUI coverage is now a separate CTest entry. No driver source changes
  or physical scanner tests. Native desktop dialog behavior and the short
  post-dialog button-pause experience remain to be confirmed on Mint.
  Publication URLs and the contact address still require owner confirmation.

- 0.1.55: Declared GPL-3.0-or-later in the README and About, restored the
  official SANE HTTP link and aligned the section headings and disclaimer.
  Release build, all six non-integration CTest suites and the isolated
  `--startup-no-backend` GUI scenario passed on Debian 13 / Qt 6.8.2 /
  SANE 1.2.1. The GUI test verifies the license, links and alignment.
  Full driver simulation and native Mint visual/physical validation were
  not performed; no acquisition or file-operation logic changed.

- 0.1.54: Simplified About by removing the feature description and separate
  Issues link, retaining SANE as plain text and updating the dedicated Contact
  mailto address to `opticbook4800.linux@gmail.com`. Address creation and
  availability remain to be confirmed by the owner before publication.
  The GUI regression checks the remaining links, plain SANE label and row counts.
  Release build, six non-integration CTest suites and the injected missing-backend
  GUI scenario passed on Debian 13 / Qt 6.8.2 / SANE 1.2.1. Full simulation
  integration was skipped because the supplied driver is older than required;
  no hardware test or native desktop visual check was performed.

- 0.1.52: About dialog and user-visible application name only; no scanner or
  file-operation changes. Debian 13 / Qt 6.8.2 / SANE 1.2.1 build and all six
  non-integration CTest suites passed. The GUI smoke `--startup-no-backend`
  scenario passed with an injected missing backend and isolated SANE config;
  it checks the About content, modal interlock and offline command restoration.
  Actual offscreen dialog rendering was inspected. Full driver simulation and
  online About regression remain to be run with the matching December backend
  (the supplied driver archive is from 29 November). No hardware testing.
  Public repository links are planned addresses until the repositories are
  published. The existing GPL v3 license file is unchanged.

- 0.1.51: footer-only changes following the owner's report that literal
  underscores in filenames were missing visually during and after scans,
  although saved filenames were correct. Extra vertical space and unclipped
  text drawing address the suspected glyph clipping; the actual Mint rendering
  remains to be checked. GUI smoke now checks painted underscores and the
  decimal size of a saved file. No scanner or file-naming logic changes.

- 0.1.50: the independent 0.1.49 audit found no blocking defect or hardware
  regression by code inspection. F1 is addressed by direct SANE backend
  opening; F2 removes the obsolete pre-session adaptive-editing branch.
  F3 adds an offline JPEG-dialog opening-error regression. The GUI fixture
  rejects global enumeration, counts completed retries, and injects the
  missing-backend status without risking fallback to an installed hardware
  library. The standby policy and backend are unchanged; the optional
  Image settings availability change (S1) is intentionally not implemented.
  The strict C++17 adapter build, fake-clock standby tests and existing
  Scanner smoke test pass with a locally built SANE 1.4.0 dll loader and the
  matching synthetic backend. A separate local adapter probe confirms two
  retries with the library absent, two powered-off retries, opening after
  simulated wake even with an empty `dll.conf`, clean closure and zero
  `sane_get_devices` calls. Qt6 was unavailable in the delivery environment.
  The owner subsequently confirmed the Mint build and all requested targeted
  physical checks; the CTest result was not explicitly reported.

- 0.1.49: frontend-only offline startup; no SANE or Worker changes.
  Updated GUI scenarios exercise powered-off and no-backend startup,
  offline crop/resolution, disabled toolbar Settings, clean offline close,
  wake and preservation of edits on first connection, and terminal opening
  error. Settings is also checked for disablement in standby and restoration
  after wake. The tonal comparison layout is also checked against the category
  list at the normal and enlarged dialog sizes. Standalone
  fake-clock standby policy tests pass; Qt6 development dependencies are
  unavailable in the delivery environment, so full build/CTest and targeted
  physical startup validation remain pending on Mint.

- 0.1.48: no acquisition at opening; synthetic black platen using ImageView,
  editable restored crop, direct scanning, attachment disarm and cold
  automatic/close arm with the matching backend. Updated simulation GUI
  scenarios check startup, direct scan/persistence, manual and Settings
  preview failures/cancellation, wake-button drain, legacy arm refusal
  and nonmodal disarm failure. The strict standalone Scanner smoke test
  passes against the new simulation, previous standby-audit simulation
  and a legacy backend without standby actions. The fake-clock
  standby policy tests pass. The delivery environment lacked Qt6/CMake;
  the subsequent Mint build and all seven CTest suites passed (owner
  report, after a test-only correction of the footer margin assertion).
  The main cold-init physical workflow passed; see
  [DEVELOPMENT](DEVELOPMENT.md#startup-and-standby--0148) for evidence
  and limits.

- 0.1.43: JPEG quality uses the same linked slider/spin-box row as the
  tonal controls; the footer shares the form-label typography and colour.
  GUI checks cover both directions of synchronization, stored values,
  cancellation and footer appearance. Build and GUI tests pending on Mint
  (Qt6 development packages unavailable here). No encoder or backend changes.

- 0.1.42: five appearance refinements (TIFF checkbox, shared main form
  column, wider panel, category focus styling and aligned left insets).
  GUI regression checks updated; build/visual validation pending on Mint
  because Qt6 development packages are absent in the delivery environment.
  No scanner or encoder changes.

- 0.1.41: output preferences moved out of the image Settings dialog; literal
  names and explicit overwrite confirmation added. Tests updated and new
  isolated output-settings scenario added. CMake configuration attempted,
  blocked by absent Qt6 development package; build, CTest and visual checks
  pending on Linux Mint. No backend changes or physical tests.

- 0.1.40 Release build and all six CTest suites passed (43.05 s, current
  isolated simulation). The version adds the startup preview, crop preservation on every preview, and
  full-area context selection without acquisition. Rotation and numbering code
  are unchanged. Offline restart, cancellation, save retry, deletion and
  orientation regression checks cover the resumed session. Targeted physical
  GUI validation remains pending.

- 0.1.39 Release build and all six CTest suites passed (33.71 s, current
  isolated simulation). Both crop axes are bounded at 12.7 mm; tests cover
  edge/corner resizing and movement at two viewport sizes, stored-crop
  restoration, undersized request rejection and saving at the minimum.
  The owner confirmed the targeted physical GUI and small-crop scan validation.
  The independent audit of commit `b7d9938` found no critical or major defects;
  Release and ASan/UBSan passed (leak detection disabled). The follow-up integrates
  outer-margin resize and close-during-Settings-preview tests, queued Settings
  opening with modal interlock, and corrected progressive preview samples.
  Follow-up Release: all six suites passed (34.41 s, current simulation).
  The owner confirmed the targeted GUI validation of the follow-up.

- 0.1.38 Release build and all six CTest suites passed on 3 December 2026
  (30.59 s, current `adaptive-threshold-exact` simulation). Tests verify
  automatic preview, reuse, crop preservation, committed-only refresh,
  no cumulative correction or saved-page mutation, interruption, release and
  retry. The follow-up preview refresh fix passed all six suites (33.28 s);
  the owner confirmed the targeted physical workflow on Linux Mint, including
  fresh preview after a final scan and reuse while a preview is displayed.
  Legacy backend not rerun for this change.

- Independent 0.1.37 tonal audit (3 December 2026): no critical or major
  issues, favorable to targeted physical validation. The audit checked 4,624,000
  transfer tables and all RGB colors at ten saturation settings, and passed
  the six suites under ASan/UBSan (leak detection disabled). Follow-up tests
  address the two coverage findings (m1/m2). The uncorrected platen preview (m3) was initially retained for framing;
  0.1.38 now applies committed Color corrections, following the reference
  workflow. The follow-up Release build
  passed all six CTest suites (28.98 s) and 23 integration scenarios on
  each simulation backend; four clamping mutants were rejected. Updated
  tonal unit tests also passed ASan/UBSan (leak detection disabled).
  Targeted physical validation on Linux Mint was completed on 3 December.
  Seven saved images and the owner's confirmation cover the default color
  and gray rendering, gamma endpoints, saturation at 600 dpi, adaptive B&W,
  silent migration, retained preferences and responsive Settings previews.
  The real default scans closely match the Book Pavilion reference cover
  (median ΔE76 1.18 in color and median absolute ΔL* 0.42 in gray, after
  registration and local averaging). No physical timing benchmark was recorded.
  See DEVELOPMENT.md.

- 0.1.37 Release build and all six CTest suites passed on 2 December 2026
  (29.32 s, Debian 13 / Qt 6.8.2). All 23 integration scenarios passed with
  each of the current and legacy simulation backends. The new LUT matched
  69,236 independent reference tables exactly, including selected extreme
  gamma settings. Permanent tests cover full gamma range monotonicity,
  reference tables, saturation, migration and adjusted output. This initial
  offline campaign did not use a physical scanner or native Cinnamon;
  subsequent physical checks are recorded above.

- 0.1.36 Release build and all six CTest suites passed on 2 December 2026
  (27.27 s, isolated simulation). All 21 integration scenarios also passed
  with the legacy backend. GUI checks verify radio labels, mutual exclusion,
  mouse and keyboard selection, stable threshold geometry, preserved values
  and shared single-line form alignment at the dialog minimum size. No
  physical scanner validation was required for 0.1.36. The owner subsequently
  confirmed the targeted visual and interaction check on Mint passed.

- 0.1.35 Release build and all six CTest suites passed on 2 December 2026
  (26.84 s, isolated simulation). All 21 integration scenarios passed against
  both `adaptive-threshold-exact` and `interruptible-restart`. Tests cover
  method selection, manual threshold preservation, migration, reset, legacy
  fallback, SANE option writes, actual binary output and simulated panel buttons.
  The owner subsequently reported that all requested physical frontend
  checks passed on Linux Mint and committed the change on 2 December 2026.

- 0.1.34 Release build and all six CTest suites passed on 1 December 2026
  (26.36 s, isolated simulation). GUI checks cover caption-only Color and
  Grayscale comparisons and the acquisition hint when no preview exists.
  No physical scanner or Cinnamon visual validation was performed.

- 0.1.33 Settings refinement: Release build and all six CTest suites passed
  on 1 December 2026 (five standalone suites in 0.11 s; simulation integration
  in 26.09 s). Tests verify the Settings title, General category, titleless
  panels, aligned numeric fields and decimal spin-box arrow geometry and
  stepping. No physical scanner or Cinnamon visual validation was performed.

- 0.1.33 Release build and all six CTest suites passed on 1 December 2026
  (25.91 s, Debian 13 / Qt 6.8.2, isolated simulation integration). Tonal
  tests cover neutral RGB/gray identity, gamma, contrast, brightness,
  desaturation and unchanged padding. GUI regression verifies independent
  settings, staged defaults and cancellation, bounded comparison preview,
  and corrected color/gray output saved through the acquisition path.
  No physical scanner or Cinnamon visual validation was performed.

- 0.1.32 Release build and all five CTest suites passed on 1 December 2026
  (25.05 s, Debian 13 / Qt 6.8.2, 17 isolated simulation scenarios). GUI
  tests cover category selection by mouse and keyboard, visibility of the
  selected page, staged values across page switches, OK/Cancel, global
  Restore Defaults followed by either OK or Cancel, and unchanged Cancel
  artwork. No physical scanner or Cinnamon visual validation was performed.

- 0.1.31 Release build and all five CTest suites passed on 1 December 2026
  (25.07 s, Debian 13 / Qt 6.8.2, 17 isolated simulation scenarios). Page
  tests cover multiple gaps, format aliases, mixed widths, oversized suffixes
  and occupied non-file names. GUI integration deletes a page externally while
  the application remains open, fills its gap with the original orientation,
  verifies that Delete targets the latest acquisition rather than a higher
  number, and resumes numbering without replacing existing pages. No physical
  scanner validation was performed.

- 0.1.30 Release build and all five CTest suites passed on 1 December 2026
  (25.00 s, Debian 13 / Qt 6.8.2, 17 isolated driver simulation scenarios).
  Appearance regression checks the normal Cancel palette, distinct destructive
  Discard palette. GUI regression also compares the scan and Preferences Cancel icons.
  GUI regression checks cancellation visibility at idle, during progressive
  page/preview acquisition, after cancellation request, during saving and
  backend return, and after save failure. Esc cancels a blocked preview and
  does not cancel during saving or idle. No physical or Cinnamon visual
  validation was performed.

- 0.1.29 icon refinement: the SVG and 96 px PNG use a flat side profile
  with a thin white document outlined in muted gray, clear of the lid.
  Release build, all four standalone CTest suites (0.20 s), and staged
  installation of both icon resources passed on Debian 13 / Qt 6.8.2.
  The simulation integration suite was not repeated for this artwork-only
  change. Actual Cinnamon taskbar rendering remains to be checked.

- 0.1.29 Release build and all five CTest suites passed on 1 December 2026
  (25.08 s; same environment and 17 simulation scenarios). Tests check the
  shared resolution title and all three labels, embedded icon resources,
  pixmaps at common sizes and window inheritance. Staged installation and
  an actual X11 window under Xvfb were checked: WM_CLASS matches the desktop
  launcher and _NET_WM_ICON contains the scanner icon. Cinnamon's taskbar
  rendering and physical hardware were not tested.

- 0.1.28 Release build and all five CTest suites passed on 1 December 2026
  (24.70 s; same environment and 17 simulation scenarios). GUI checks cover
  compact folder-button geometry, icon resources, accessibility and opening/
  cancelling the directory chooser. Mint rendering remains to be checked.

- 0.1.27 Release build and all five CTest suites passed on 1 December 2026
  (25.08 s; Debian 13 / Qt 6.8.2, same driver simulation). The new standalone
  image view suite checks one- and two-axis overflow, bar ranges, actual
  slider drags, pixel mapping, bounded mouse panning, wheel zoom, zoom-out,
  resize, fit, preview, and cached navigation after transient acquisition.
  The existing 17 integration scenarios passed. No physical test was performed.

- 0.1.26 Release build and all four CTest suites passed on 1 December 2026
  (24.86 s; same Debian 13 / Qt 6.8.2 environment and driver simulation).
  GUI regression checks disabled preview navigation via actions, direct calls,
  wheel and mouse panning, automatic fit on resize, crop editing and
  restoration after cancellation, and unchanged page zoom and panning.
  No physical test was performed.

- 0.1.25 Release build and all four CTest suites passed on 1 December 2026
  (25.15 s; GCC 14.2, Qt 6.8.2, Debian 13, libsane 1.2.1). The full
  integration suite ran with the `interruptible-restart` simulation backend.
  Numbering tests cover format isolation, case-insensitive extension aliases,
  mixed number widths, exhaustion, rotation parity and deletion. GUI tests
  cover switching between PNG and JPEG, actual JPEG saves, resuming sequences
  and deleting/rescanning a JPEG without affecting PNG files. JPEG and TIFF
  encoding round trips passed. No new physical test was performed.
- 0.1.24 Release build passed on Debian 13 with Qt 6.8.2. All three
  standalone CTest suites passed, including the new embedded appearance test
  (resource decoding from an empty working directory, spin-box clicks and
  bounds). The themed GUI startup-failure scenario passed with an empty
  isolated SANE configuration. The full integration suite was skipped: the
  supplied driver archive predates `interruptible-restart`. No new physical
  scan was performed. Final embedded-theme rendering on Mint, Qt 6.4 and
  dark desktop palettes remains to be checked.
- The 0.1.23 Release build and all three CTest suites passed (23.74 s)
  with the `interruptible-restart` simulation backend. Environment of this
  development series: GCC 14.2, Qt 6.8.2, Debian 13 x86-64, isolated libsane
  and offscreen Qt. The integration suite includes 17 executable scenarios.
  Latest GUI regression covers exact DPI presets, custom 150/1200 dpi
  persistence and footer padding, in addition to the 0.1.22 preview reset,
  live crop dimensions, cancelled/failed preview restoration and reused crop.
- The independent 0.1.8 audit led to 0.1.9 fixes for orderly Unix signals,
  release interlocks, literal percent placeholders and the Qt 6.4 header-only
  image test. Progressive partial delivery, orientation, errors, bounded
  snapshots, cancellation, save integrity, physical-button simulation and
  shutdown have dedicated tests (see DEVELOPMENT). Actual Qt 6.4 and native
  SVG rendering have not been independently tested in the offline environment.
- Owner-confirmed targeted physical validation of 0.1.6–0.1.9 on Linux Mint
  on 30 November includes automatic startup, progressive display, rotation,
  cancellation/restart and orderly shutdown. Subsequent screenshots confirm
  the updated toolbar and Preview workflow appearance through 0.1.22.
  The full latest crop/scan/reset scenario and 0.1.23 visual check have not
  been explicitly confirmed. No new physical test was performed for this
  documentation review.
- `scanner-progressive(1).log` records 12 completed and one cancelled scan
  under the progressive backend, all with HOME/rest; no significant
  acquisition slowdown in the measured cases. `scanner-windows-linux.log`
  records later use of `interruptible-restart`: 37 completed, 5 cancelled
  (all 42 reached HOME/rest), plus one admission refusal before BEGIN_SCAN
  after Windows. Subsequent scans succeeded. The log does not identify the
  GUI version, GUI state, save result or button origin, and does not establish
  the reason for the transition to COLD. See the driver's DEVELOPMENT.md.

## Next priorities and limits

The image-processing studies support the current division of responsibilities.
The tonal comparison on one real cover and synthetic transfer tables supports
compatible correction scales, not a proprietary implementation. Follow-up
Windows acquisitions at saturation +50 and combined gamma/brightness/contrast
supported the revised formulas; the observed gamma range is 0.01–4.00.
Full equivalence across every setting and document is not claimed. The
new defaults intentionally clip some paper texture; neutral values remain
available. Automatic levels are deferred because their benefit was not
established and simulated recrops revealed color shifts. No smoothing is
applied. No backend change is required.

Real-page B1 evaluation (six pages at 300 dpi, two at 600 dpi), backend
integration, independent audit and targeted physical validation are complete.
The backend implements Sauvola with a roughly 3 mm window; the frontend
selects the backend method (since 0.1.35). The backend retains manual as its own
default; the application prefers automatic. No 1200 dpi physical adaptive test
was required, and no B&W preview is implemented.

Targeted tonal validation is complete; no further dedicated acquisitions are
required for this change.

The shared preview workflow is complete, including the owner's targeted
physical confirmation on Linux Mint.

1. **Resume a book-scanning session:** implemented in 0.1.40. All previews
   preserve the crop; startup displays it without acquisition since 0.1.48. Alternating rotation
   uses the persisted policy and actual available number, without a separate
   toggle. Targeted physical workflow validation remains pending.
2. **Partial acquisition:** study reducing physical carriage travel for a
   selected area in the backend. Validate HOME/return, cancellation and
   recovery as part of this change; preserve conservative motion admission.
   No direct hardware control in the frontend.
3. **Standby and wake-up:** main workflows physically validated in 0.1.46
   and 0.1.48; all seven CTest suites passed. Check exact footer alignment
   during normal use. Remaining standby edge cases are listed in
   DEVELOPMENT; do not repeat completed tests.
4. **Release preparation:** review code and documentation, licenses, private
   research exclusion, installation, representative distributions, memory
   and workflow regressions. Mechanical safety remains a release gate, with
   validation integrated into the relevant backend changes rather than a
   separate repetition of the earlier qualification campaign. Release need
   not wait for upstream acceptance.

Validate tonal adjustments on additional real pages during normal use.
The default rendering is reference-compatible rather than a calibrated
colorimetric reproduction. Automatic levels,
bleed-through reduction, adaptive sensitivity and advanced B&W previews are
optional later work, not release requirements. Do not add generic scanner or
document-management features. No backend change is required for the Settings
layout or manual tonal adjustments. Keep the conservative admission rule after Windows; power-cycle at
rest if required, investigate only if reproducible. No broad physical
requalification for visual-only changes. Verify targeted functional changes,
long book-scanning sessions, memory and responsiveness at high DPI, other
Linux distributions and packaging separately. Large/slow output directories
and long physical sessions remain unverified. A `scan-busy` false result is
not a physical-health or HOME guarantee.
