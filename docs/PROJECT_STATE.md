# Project state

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
to 300 dpi; existing saved values remain intact. Manual 90° left/right and
180° rotations update only the eligible last saved page, without a scan or a
number change. The preview remains in physical platen orientation.

View controls now sit in the right panel. Only image metadata remains below
the image; the status bar and next-number/next-file controls are removed.
An indeterminate central overlay indicates active operations; errors are
shown in dialogs. The file number is rediscovered from the output directory
before every final scan, including changes made outside the application.

## Validation

- 0.1.6: GCC 14.2 / Qt 6.8.2 release build passed; Clang 17 syntax-only
  checks with `-Wdocumentation` passed for all nine C++ translation units.
  Both CTest suites passed on the initial and final successful runs. One
  intermediate run failed the scripted-button test at the immediate control
  assertion after file deletion. The unchanged test waits for the filesystem
  result, not the queued GUI completion signal; this is a suspected timing
  race in the test. Three targeted runs on the 0.1.5 baseline passed. No
  test logic was changed in this comment-only release. No physical testing.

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
  persistence were exercised offline. Physical validation remains pending.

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

1. Install the matching driver and check physical mid-scan cancellation,
   automatic re-enabling of commands, physical button restart and scanner-off
   error guidance on Mint. No full driver validation campaign is needed.
2. Verify the remaining ordinary physical workflow as needed.

Current limits: single deletion/rotation target in the current sequence and
session; no advanced image processing or document management. Retry uses the
original path; discard is explicit. Atomic new-file publication requires
no-replace rename or hard links. Manual replacement and deletion use the
recorded last-page path; external edits during a scanning session are unsupported. Directory discovery runs on the worker immediately before acquisition. Very large or slow network folders, high-resolution
manual rotation memory use, other distributions and long physical sessions
remain unverified.
