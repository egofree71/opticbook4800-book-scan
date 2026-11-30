# Project state

## Version 0.1.22 — simplified preview workflow

Remove the cached Crop preview/Last page switches and Full area button.
A successful full-platen preview resets and persists the crop, with live
selection dimensions in millimeters in the footer. Cancelled or failed
previews preserve the previous view and crop. Final scans continue using the
selected area and existing metadata. Keep crop persistence across restarts,
last-page eligibility, progressive display and backend interlocks unchanged.
No separate preview cache or driver change.

## Version 0.1.21 — matching acquisition icon proportions

Match the Preview frame geometry to the three scan-mode pictograms,
retaining its blue colors. Scale the eye uniformly to keep clearance inside
the narrower frame. Regenerate the 96-pixel PNG fallback. Preserve the
40-logical-pixel toolbar size and action behavior. No driver change.

## Version 0.1.20 — preview toolbar action

Move explicit full-platen preview acquisition to an eye icon immediately
before the three scan modes. Remove the dedicated manual 180° action and its
unused artwork; two quarter-turns remain available. Keep the underlying
rotation implementation and automatic alternate rotation unchanged. Retain
the full-area reset and cached view switches in the right panel. Preview
uses the existing Ready interlock, spinner and unnumbered 100 dpi acquisition.
No driver change.

## Version 0.1.19 — inward Fit arrows

Replace the Fit artwork with the approved SVG using thinner inward-pointing
arrows. Preserve the existing blue frame, 40-logical-pixel toolbar size and
action behavior. Regenerate the 96-pixel PNG fallback. No driver change.

## Version 0.1.18 — magnifier handle color

Recolor both zoom icon handles in warm brown (`#98613e`), matching the
color scan icon border. Preserve lens and symbol colors, geometry, icon
size and action behavior. Regenerate both 96-pixel PNG fallbacks. No driver change.

## Version 0.1.17 — toolbar color groups

Recolor the three rotation icons in emerald green (`#32966f`) and the
color scan icon border in warm brown (`#98613e`). Preserve all SVG geometry,
interior artwork, icon size and action behavior. Regenerate the four
96-pixel PNG fallbacks. No driver change.

## Version 0.1.16 — wider scan-mode icons

Replace the three scan-mode SVGs with the owner-supplied artwork, widened
by 10% while retaining the original height, square canvas and 40-logical-pixel
toolbar icon size. Regenerate the three 96-pixel PNG fallbacks. All other
artwork, layout and command behavior remain unchanged. No driver change.

## Version 0.1.15 — double-arrow half-turn icon

Replace the half-turn icon with the owner-supplied blue double-arrow SVG
without text and regenerate its 96-pixel PNG fallback. Retain the
40-logical-pixel icon size, action behavior and other artwork. No driver change.

## Version 0.1.14 — empty-view navigation interlock

Disable all four zoom actions unless the displayed cached view contains an
image and the existing navigation state permits interaction. This covers
startup, deletion, cancellation and switching to a retained preview.
No artwork, acquisition or driver change.

## Version 0.1.13 — revised toolbar artwork

Replace the fit, three manual rotation and three scan-mode SVG icons with
owner-supplied artwork and regenerate their 96-pixel PNG fallbacks. Retain
40-logical-pixel icons, existing action order, resources and command behavior.
No driver change or additional dependency.

## Version 0.1.12 — larger toolbar icons

Increase toolbar icons from 32 to 40 logical pixels following feedback on
the Linux Mint layout. Artwork, action placement and behavior are unchanged.

## Version 0.1.11 — primary action toolbar

Move the twelve primary commands to a fixed top icon toolbar: zoom in/out,
fit, actual size, three manual rotations, three acquisition modes, deletion
and Settings. Group actions with separators, use 32-logical-pixel icons and
tooltips, and retain the existing command eligibility rules. Preserve the
right-hand scan/output settings, preview/crop actions, cached view switches,
Cancel and conditional save recovery. Embed the owner-supplied SVGs and
96-pixel PNG fallbacks; no new build or runtime dependency. No changes to
acquisition, file handling, spinner or driver.

## Version 0.1.10 — continuous activity spinner

Replace the central text/progress-bar panel with a 64-logical-pixel translucent
spinner of twelve rounded segments. Animate at approximately 12 frames/s on
the GUI thread only while visible. Keep the spinner throughout preparation,
progressive receipt, saving and backend release, including cancelled return;
restore cached metadata on interrupted acquisition. Move operation text to
the footer. Stop animation at Ready or when a save failure awaits a decision.
No change to acquisition, image delivery, driver, command interlock or numbering.

## Version 0.1.9 — focused audit corrections

Keep scanner and file commands disabled after successful preview, save and
discard until `scan-busy` clears; do not obscure the image or add a return
message. Route SIGINT, SIGTERM and SIGHUP through Qt to normal deferred
shutdown. Fix literal percent placeholders in filename metadata and the
Qt 6.4 large-image header-only test. Rename the bounded display sampler
`LiveImage`, extract the progress publication method, share the resolved
rotation angle and simplify cancellation error selection. No backend change.

## Version 0.1.8 — progressive image display

Receive completed rows through the standard SANE read loop and build a
bounded, fitted display image for previews and final scans. The temporary
image follows the resolved page orientation, uses at most 1200 pixels on
either axis, and updates at most ten times per second with at most one queued
snapshot. No full-resolution image copy is made for each refresh. Keep the
previous view separate until successful acquisition; restore it on failure
or cancellation. File publication, numbering, rotation and busy interlock
remain unchanged. The progressive driver is recommended; the older
`scan-busy` compatible backend can still be used without true live delivery.

## Version 0.1.7 — automatic scanner connection

Discover and open the OpticBook 4800 on the worker before displaying the main
window. Remove the manual connection button and reconnectable offline state.
A failed startup shows an actionable error and exits after acknowledgment and
worker shutdown, with a nonzero exit code. Recoverable acquisition errors,
including temporary power loss at rest, retain the active session and cached
images. If `scan-busy` cannot be read after a failed or cancelled scan, show
the error and close rather than permitting further commands. No driver change
or automatic acquisition.

## Version 0.1.6 — internal code documentation

Reviewed all application C++ headers, implementations and tests against the
project comment guidelines. Contracts, units, thread ownership, state transitions,
file-publication policy and synthetic test assumptions are documented in English.
Only comments and version metadata changed; all executable C++ source and test
assertions are unchanged. Driver requirement and workflow are unchanged.

## Version 0.1.5 — dedicated output directory policy

Deletion and manual rotation use the eligible last-page path without comparing
file identity or modification time. Missing and non-regular targets are still
refused. The output directory is dedicated to acquisition during the session;
external editing is unsupported. New acquisitions retain no-replace publication.
The driver requirement and all other 0.1.4 behavior are unchanged.

## Version 0.1.4 — reliability and audit corrections

Requires driver revision `frontend-busy-status` (read-only `scan-busy`).
Cancelled or failed acquisitions retain an interlock until worker release;
physical buttons are not polled during that interval. No cancellation dialog.
I/O errors include action guidance and the driver log location. Permissions
follow umask and are retained on rotation,
publication syncs the directory (a post-commit sync error is a warning), TIFF
uses LZW, and minimum crop rounding is tolerated. Crop settings persist on
mouse release; text edits are coalesced. The last-page record is owned by the
worker and directory discovery runs outside the GUI thread. The old
`PageSequence` abstraction is removed. Closing during an error dialog is
remembered. No new document-management feature.

## Existing scanning workspace

The dedicated Qt 6 Widgets frontend implements full-platen preview, single
persistent crop, independent mode resolutions, physical/GUI scan buttons,
automatic saving and display, rotation, last-page deletion with number rediscovery,
settings and cancellation. No automatic acquisition on startup or configuration.

The initial viewport is sized for the portrait platen, including a one-time
adjustment of saved non-maximized window geometry from earlier versions.
Subsequent window and splitter geometry is remembered. Preferences contain
number width, JPEG quality and binary threshold. All three resolutions default
to 300 dpi; existing saved values remain intact. Manual 90° left/right rotations (two quarter-turns for 180°) update only the eligible last saved page, without a scan or a
number change. The preview remains in physical platen orientation.

The right panel contains scan/output settings, Cancel and save recovery.
Zoom, manual rotation, preview acquisition, scan modes, deletion and Settings
are in the top toolbar. A new successful preview resets the crop to the full
platen; final scans reuse the selected area. When idle, the footer shows crop
dimensions for a preview or file metadata for a page. No cached-view switches,
full-area reset button, status bar or next-number/next-file controls.
A small translucent spinner indicates activity through progressive delivery,
saving and backend release; the footer shows the operation and row progress. Errors are shown in dialogs. The file number is rediscovered from the output directory
before every final scan, including changes made outside the application.

## Validation

- **0.1.22 — 30 November 2026:** Release build and all three CTest suites
  passed (23.53 s) with the `interruptible-restart` simulation backend.
  GUI checks cover the absence of the view switches and Full area control,
  full-platen reset after each successful preview, live selection dimensions,
  crop persistence on release and reuse for final scans, cancellation before
  and during preview delivery, and failed preview recovery with the previous
  crop and page intact. A final full-area scan verifies the reset geometry.
  Existing save, rotation, deletion, progressive display and shutdown tests
  pass. Linux Mint visual and physical validation pending.

- **0.1.21 — 30 November 2026:** Preview and the three scan-mode SVGs
  have identical rendered outer bounds at 40 and 96 pixels. The eye is
  uniformly scaled without distortion, and the embedded PNG fallback is
  regenerated. Release build and all three CTest suites passed (23.37 s)
  with the `interruptible-restart` simulation backend. Linux Mint appearance
  confirmed by the owner (screenshot); native SVG engine not independently verified.

- **0.1.20 — 30 November 2026:** Release build and all three CTest suites
  passed (23.19 s) with the `interruptible-restart` simulation backend.
  GUI checks cover the new preview action, its Ready/busy interlock,
  unnumbered progressive preview, absence of the old controls and a manual
  half-turn via two quarter-turns. The eye SVG was rendered at 40 and 96
  pixels; the embedded PNG fallback is generated from it. Native SVG and
  Linux Mint layout remain to be checked. The owner subsequently confirmed
  the toolbar appearance and requested matching acquisition icon proportions.

- **0.1.19 — 30 November 2026:** The approved Fit SVG rendered at 40 and
  96 pixels without clipping; the original frame is unchanged and the PNG
  fallback regenerated. Release build and all three CTest suites passed
  (23.45 s) with the `interruptible-restart` simulation backend. Native SVG
  rendering was not independently verified. The owner subsequently confirmed
  the Fit appearance on Linux Mint.

- **0.1.18 — 30 November 2026:** Both recolored magnifier SVGs rendered at
  40 and 96 pixels with identical alpha masks; PNG fallbacks regenerated.
  Release build and all three CTest suites passed (23.30 s) with the
  `interruptible-restart` simulation backend. Native SVG rendering was not
  independently verified. The owner subsequently confirmed the updated
  magnifier appearance on Linux Mint.

- **0.1.17 — 30 November 2026:** Four recolored SVGs rendered at 40 and
  96 pixels with identical alpha masks to the previous artwork; PNG fallbacks
  regenerated. Release build and all three CTest suites passed (23.47 s)
  with the `interruptible-restart` simulation backend. Native SVG rendering
  was not independently verified. The owner subsequently confirmed the
  emerald and brown palette on Linux Mint.

- **0.1.16 — 30 November 2026:** The three supplied SVGs rendered at 40 and
  96 pixels with unchanged height and wider unclipped artwork; PNG fallbacks
  regenerated. Release build and all three CTest suites passed (23.30 s)
  using the `interruptible-restart` simulation backend. No command logic
  changes. The owner subsequently confirmed the wider scan icons on Linux Mint.
  Native SVG rendering was not independently verified.

- **0.1.15 — 30 November 2026:** Replacement SVG rendered at 40 and 96
  pixels; PNG fallback regenerated and transparency checked. Release build
  and all three CTest suites passed (23.06 s) with the simulation backend.
  No command logic changes. Native SVG rendering and target Linux Mint
  appearance remain to be checked.

- **0.1.14 — 30 November 2026:** Release build with GCC 14.2 / Qt 6.8.2
  on Debian 13 using the `interruptible-restart` simulation backend. All
  three CTest suites passed (23.21 s, seventeen isolated integration
  executable runs, `QT_IMAGEIO_MAXALLOC=128`). GUI assertions check all
  four zoom actions on an empty startup view, after cancellation without
  pixels, on acquired preview and page images, and after deleting the page
  while a cached preview remains available. Linux Mint visual check pending.

- **0.1.13 — 30 November 2026:** All seven replacement SVGs parsed and rendered
  successfully at 40 and 96 pixels; resource paths and PNG transparency
  checked. No executable code changes relative to 0.1.12. The Qt build and
  integration suites were not rerun for this artwork-only update. Linux Mint
  startup toolbar appearance was subsequently shown by the owner, who
  reported that zoom actions remained active in the empty view (fixed in 0.1.14).

- **0.1.12 — 30 November 2026:** Release build and all three CTest suites
  passed with the `interruptible-restart` simulation backend (23.74 s,
  seventeen isolated integration executable runs, `QT_IMAGEIO_MAXALLOC=128`).
  The toolbar test checks the new 40-pixel size and normal/disabled icons.
  Target Linux Mint appearance at this size remains to be checked.

- **0.1.11 — 30 November 2026:** Release build with GCC 14.2 / Qt 6.8.2
  on Debian 13 x86-64 with the `interruptible-restart` simulation backend.
  Two complete CTest runs passed (three suites and seventeen isolated
  integration executable runs per suite; final run 24.22 s with
  `QT_IMAGEIO_MAXALLOC=128`). The GUI checks twelve actual toolbar action
  widgets, order/separators, icon rendering in normal/disabled modes,
  tooltips, absence of duplicate legacy buttons, zoom/fit/100% operations
  on a cached preview and command interlocks during extended backend return.
  Existing scan, rotation, deletion, preferences, save recovery and
  cancellation scenarios pass through the new controls. The test environment
  lacks the Qt 6 SVG plugin, so the embedded PNG fallback is exercised;
  native SVG rendering was not tested separately. The owner confirmed the
  toolbar appearance on Linux Mint with a screenshot showing a cached crop
  preview and requested larger icons. Full physical workflow validation of
  0.1.10 and 0.1.11 has not been separately reported. No driver changes.

- **0.1.10 — 30 November 2026:** Release build with GCC 14.2 / Qt 6.8.2
  on Debian 13 x86-64 using the `interruptible-restart` simulation backend.
  Both complete CTest runs passed (three suites and seventeen isolated
  integration executable runs per suite; final run 24.25 s with
  `QT_IMAGEIO_MAXALLOC=128`). The GUI tests verify the centered, mouse-transparent
  spinner, changing rendered animation frames during gated acquisition and
  simulated extended return, active saving, timer shutdown at idle, and
  cancellation with exact cached-view restoration. The partial-image comparison
  excludes spinner pixels. The existing preview, error, save/retry, physical
  button simulation, numbering, rotation and signal-shutdown tests passed.
  Physical appearance and GUI repaint cost on Linux Mint remain unverified.
  No driver files changed.

- **0.1.9 — 30 November 2026:** Release build with GCC 14.2 / Qt 6.8.2
  on Debian 13 x86-64, rebuilt `interruptible-restart` simulation backend.
  Both complete CTest runs passed (three suites, seventeen isolated integration
  executable runs per suite); final run 23.44 s with `QT_IMAGEIO_MAXALLOC=128`.
  The header-only size check avoids decoding a large page. Qt 6.4 itself was
  not available for this follow-up. New GUI tests hold the reported busy
  status in the test executable only, proving that successful page/preview
  return retains the command interlock without overlay or button polling.
  A progressive quarter-turn scan exercises literal percent placeholders in
  the filename/progress/metadata. SIGINT, SIGTERM and SIGHUP (including repeat
  delivery) cancel a gated partial scan and close without publication.
  An additional run of the actual application executable received SIGTERM
  during simulated acquisition, exited zero, recorded `CANCEL_RESTED` and
  published no page. The owner subsequently confirmed that the targeted 0.1.9
  physical checks passed on Linux Mint on 30 November 2026. No additional log
  was supplied. No driver files changed.

- **Interruptible-restart backend — 30 November 2026:** the owner reported
  successful targeted physical XSane checks of the new driver revision.
  XSane showed its own standard cancellation dialog; the dedicated frontend
  continues to suppress voluntary cancellation dialogs. No new log supplied.

- **0.1.8 — 30 November 2026:** Release build with GCC 14.2 / Qt 6.8.2
  on Debian 13 x86-64; all three CTest suites passed (22.14 s total),
  including twelve isolated simulation executable runs with the rebuilt
  `progressive-sane-read` backend. Synthetic display tests cover RGB, Gray,
  packed mono, snapshot isolation, bounded size and matching orientation for
  every rotation policy. The GUI prefix-gate tests prove visible partial
  delivery before EOF, normal saving, cancellation with exact cached-view
  restoration, unnumbered live preview, and injected I/O failure after partial
  delivery with no file publication. The existing workflow scenarios passed.
  The owner confirmed the targeted physical GUI checks on Linux Mint on
  30 November 2026. No separate GUI timing benchmark or long-session test
  was supplied; the driver was not modified.

- **Progressive backend physical evidence — 30 November 2026:** the supplied
  `scanner-progressive(1).log` confirms 12 successful acquisitions and one
  cancelled acquisition, all with HOME/rest, under `progressive-sane-read`;
  scanimage, XSane, Skanlite and the unchanged frontend 0.1.7 were used.
  Color 600 dpi took 19.338 s, Color 1200 dpi 101.536 s, Black&White 1200 dpi
  54.828 s, and Color 300 dpi with this frontend 11.007 s. The recorded
  acquisition phase at 300 dpi remains about 3.796 s. These are backend cycle
  timings, not GUI render/save timings or a controlled paired benchmark.
  The owner subsequently confirmed the live GUI checks with 0.1.8.


- **0.1.7 — 30 November 2026:** Release build with GCC 14.2 / Qt 6.8.2
  on Debian 13 x86-64 and both CTest suites passed using the isolated
  `frontend-busy-status` simulation backend (ten executable runs).
  New scenarios cover startup with simulated power off or no registered
  backend, main window hidden until opening succeeds, error acknowledgment,
  nonzero exit request and no page publication. Successful startup checks
  that no connection control or cached image is present. Existing power-off/on
  recovery, cancellation, button and close-during-work tests passed.
  The incompatible-driver and busy-status-read-failure paths were not separately
  fault-injected. The owner confirmed the targeted physical startup checks
  on Linux Mint on 30 November 2026.

- **Scripted-button GUI test correction — 30 November 2026:** deletion
  runs on the worker; directory discovery can observe the removed file before
  the queued `removed` signal restores the GUI to Ready. The test now waits
  for number reuse, file absence and re-enabled scan controls together, then
  checks that deletion is disabled. No fixed delay or application change.
  On Debian 13 x86-64 (GCC 14.2, Qt 6.8.2, isolated libsane and the
  `frontend-busy-status` simulation backend), the original test reproduced
  `Unexpected controls after deletion` once in eight runs. All 16 repeated
  scripted-button runs passed after the correction, and both CTest suites
  passed, including all eight simulation integration scenarios. The targeted
  repetitions used isolated settings, output and simulation state directories,
  with up to four test processes in parallel. No physical test was needed;
  application version remains 0.1.6.

- **Physical validation of 0.1.6 — 30 November 2026:** the owner reported
  that the targeted Linux Mint campaign passed, including normal acquisition,
  display and saving, numbering and alternating rotation, mid-scan cancellation
  without a saved page or consumed number, disabled controls during return,
  automatic re-enabling without a cancellation dialog, physical-button restart,
  scanner-off error guidance, recovery after power-on, and crop/zoom/pan.
  The supplied `scanner-validation-0.1.6.log` confirms the backend revision
  `opticbook4800-scan 2026-11-29 frontend-busy-status` and six successful Color
  acquisitions (two at 100 dpi and four at 300 dpi), one mid-image cancellation
  and one expected scanner-unavailable refusal. All seven started acquisitions
  reached `HOME_IDLE_OBSERVED` and the corresponding rested state. Cancellation
  completed in 1.647 s; the next acquisition succeeded. After power-on the same
  frontend process (PID 5194) acquired another image successfully. No unexpected
  ERROR, WARN or `UNCERTAIN` was found in the dated campaign entries. Successful
  acquisitions took 9.206–11.018 s including return and finalization, with
  calibration reuse on the last scan. UI behavior, button origin and file
  handling are owner-reported, not independently recorded in the driver log.
  The log contains older trials; these counts exclude them. This is targeted
  physical validation of the current frontend and its busy interlock, not a
  new full driver qualification or a long-session test.

- 0.1.6: GCC 14.2 / Qt 6.8.2 release build passed; Clang 17 syntax-only
  checks with `-Wdocumentation` passed for all nine C++ translation units.
  Both CTest suites passed on the initial and final successful runs. One
  intermediate run failed the scripted-button test at the immediate control
  assertion after file deletion. The test waited for the filesystem result,
  not the queued GUI completion signal. Three targeted runs on the 0.1.5
  baseline passed. No test logic was changed in the comment-only release;
  the subsequent correction and physical validation are recorded above.

- 0.1.5: GCC 14.2, Qt 6.8.2, Debian 13 x86-64. Release build and both
  CTest suites passed (page tests and eight simulation integration runs).
  Tests cover deletion and cached-image rotation after external replacement,
  missing and non-regular targets, permission preservation, no-replace
  publication and number reuse. No new physical tests; driver unchanged.

- 0.1.4: GCC 14.2, Qt 6.8.2, Debian 13 x86-64. Release build and CTest
  passed (page tests and isolated simulation integration, eight executable
  runs). Integration covers normal scans, physical button scripts, in-flight
  cancel/restart, injected I/O fault, power-off/on recovery, and close during
  acquisition/save. The driver API contract test passed, including busy
  status before, during and after worker release and absence of sensor reads.
  TIFF compression, permissions, external replacement refusal and crop
  persistence were exercised offline. The targeted physical checks were
  subsequently completed with 0.1.6 as described above.

- The owner reported successful physical use of 0.1.0 on Linux Mint, including
  preview, crop adjustment and image files saved to disk. 0.1.1 added editable
  resolution presets, cached view indicators and automatic number discovery.
- 0.1.2 built with GCC 14.2, Qt 6.8.2 and Debian 13 x86-64 libsane packages
  extracted into an isolated directory. Page tests and all three integration
  runs passed using the actual driver simulation, revision
  `opticbook4800-scan 2026-11-29 exception-diagnostics`, through libsane and Qt's
  offscreen platform. No driver changes.
- New tests cover preference acceptance/cancellation, default resolutions,
  manual rotation and inverse rotation, unchanged number and window size,
  refusal of an externally replaced file and preservation on encoding error.
  JPEG and TIFF encoder round trips passed. The offscreen portrait viewport
  measured 467 x 659 pixels in a 796 x 760 window; exact geometry depends on
  screen size, window manager, font and theme.

## Next priorities

Check toolbar appearance and command availability on Linux Mint, including
the spinner through preparation, live receipt, saving and backend release
if not yet validated. Continue
frontend development based on physical usage feedback. Validate remaining
ordinary workflow and long scanning sessions as needed. No full driver
validation campaign is needed unless a relevant problem arises.

Current limits: single deletion/rotation target in the current sequence and
session; no advanced image processing or document management. Retry uses the
original path; discard is explicit. Atomic new-file publication requires
no-replace rename or hard links. Manual replacement and deletion use the
recorded last-page path; external edits during a scanning session are unsupported. Directory discovery runs on the worker immediately before acquisition. Very large or slow network folders, high-resolution
manual rotation memory use, other distributions and long physical sessions
remain unverified.
