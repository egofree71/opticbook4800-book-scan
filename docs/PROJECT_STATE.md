# Project state — OpticBook 4800 Book Scan

**Version 0.1.66 — path-based session restoration; qualification pending.**

Version 0.1.66 removes persisted filesystem identity checks from the startup
restoration introduced in 0.1.65. NTFS/FUSE can update ctime after publication;
metadata changes and external retouching between sessions must not prevent
restoration. The recorded absolute path, output series and physical crop are
retained. Matching output preferences and a readable regular image are still
required. Fresh and restored pages share the existing path-based rotation and
deletion rules. Manual rotation uses cached pixels and current encoder settings;
no file monitoring or repeated decoding is introduced. Current preferences are
synchronized with the resume record after successful publication. Legacy
identity and encoder fields are ignored and removed upon successful restoration.
No extra scan, directory discovery, project manager or SANE backend change.
Numbering and alternating rotation are unchanged. Offline and simulation
regression coverage has been updated. Debian 13, GCC 14.2 and Qt 6.8.2:
Release build and all 15 non-simulation CTest tests passed, including
`gui_offline.restore-page` and `page_tests`. The supplied simulation backend
built, but `simulation.resume-session` could not start: the supplied driver
lacks the required `scan-busy` option (confirmed by `scanner_smoke`).
Matching-driver simulation and physical NTFS restoration remain to be verified.

Version 0.1.64 removes 400 dpi from the preset list for all three scan modes.
The editable range remains 100–1200 dpi, including 400 dpi and previously
saved custom values; the default remains 300 dpi. The GUI regression test
now checks the new preset list and explicitly exercises custom 400 dpi.
The change is UI-only; no acquisition or backend policy changes. The Qt
build and GUI test remain to be run on Mint (Qt6/SANE development dependencies
are unavailable in the delivery environment).

Version 0.1.63 consumes the optional backend `last-cycle-failed` outcome
after worker release. It retains a valid complete/saved image, shows the
existing I/O guidance if the cycle failed, and suppresses automatic and
close arming until a new idle episode (scan or attachment). Old compatible
backends retain their previous behavior. A normal cancellation does not
trigger the new warning, and a request refused or cancelled before a
successful start does not re-report an earlier outcome. Window destruction hides the window before its
members are destroyed, so focus-out signals cannot access destroyed
settings. The TIFF dialog test skips when the optional encoder is absent.

**Offline verification of 0.1.63:** GCC 14.2 strict builds and direct tests
of the Scanner adapter/defensive responses and standby policy pass.
The SANE smoke test passes with both the original and publication-cleanup
simulation libraries through a locally built SANE 1.4.0 loader. An injected
return failure delivered the complete image and reported the new outcome on
the updated backend; absence of the option on the earlier backend was
compatible. The Qt GUI late-cycle-error and destroy-visible scenarios and TIFF skip are added but
the full Qt build/CTest could not be executed in that environment.
On Mint, the Qt build succeeded and 60 of 62 CTest entries passed, including
TIFF. The two new scenarios failed: destroy-visible at its focus/edit fixture,
and late-cycle-error without the expected warning. The simulation preparation
had reused an existing library (potentially from the preceding backend).
Preparation now rebuilds it each time, and the destruction fixture explicitly
activates the window and waits for editor focus. These test-only changes still
require a Mint rerun; the failure causes have not been confirmed dynamically.
Run the full suite before final physical qualification.

Licensing metadata (6 December 2026): copyright for original sources, tests
and scripts is centralized in `REUSE.toml`; per-file GPL-3.0-or-later
identifiers and existing asset annotations remain. No behavior or version
change.

Read this file for the current project status. The [requirements](REQUIREMENTS.md)
are the functional contract; [architecture](ARCHITECTURE.md) records ownership,
concurrency and safety invariants; [development](DEVELOPMENT.md) covers builds
and tests. Git retains implementation history.

## Scope and current implementation

Dedicated Linux frontend, C++17, Qt 6 Widgets (minimum 6.4), CMake and direct
libsane. No KDE, direct hardware access, gallery, PDF assembly or OCR.
The separate OpticBook 4800 backend owns all physical operations. The minimum
compatible backend exposes `scan-busy`; progressive delivery requires the
corresponding streaming capability, automatic B&W the `adaptive-threshold`
option, and presence/standby the optional backend controls. The current
reference driver supports cold standby initialization. Older compatible
backends can lack optional features without losing ordinary manual scanning.

`Scanner` serializes SANE, `Worker` performs blocking work off the GUI thread,
`Page`/`Tone` handle image and file operations, and `MainWindow` coordinates
session state, dialogs and settings. Presentation components do not own
session policy. The application supports persistent selection and settings,
progressive acquisition display, automatic saving/numbering, rotation,
physical buttons, last-page deletion, retries and orderly cancellation.
The pending image remains available after a failed save. Numbered publication
is atomic and cannot replace an existing entry; the dedicated-folder policy
assumes no concurrent external editing or replacement of the eligible file.
Restored pages use the same path-based policy as fresh pages.
The backend release status is not a physical-health or HOME guarantee.

## Validation evidence

The following evidence describes the relevant tested paths, not certification
of every scanner, filesystem, distribution or configuration. Historical tests
remain useful for unchanged mechanisms; they do not constitute a final
physical qualification of this version.

### Software and simulation

- Independent review of the earlier implementation (0.1.58) found no critical
  or high-severity defects. Release builds with GCC 13 and Clang 18, Qt 6.4.2,
  and eight suites passed; ASan/UBSan with leak detection reported no issues.
  A 400-page simulated GUI session produced all 370 expected files (including
  deletion and rotation operations), with contiguous numbering, no unreadable
  or partial files, and constant descriptor/thread counts. In 650 randomized
  operations, 323 accepted cancellations published no page. TSan with
  uninstrumented Qt was inconclusive.
- The consolidated suite has seven standalone tests and 54 named scenarios
  (seven offline and 47 with the real simulation backend), plus one preparation
  fixture. It covers 31 defensive SANE error cases, recovery on the same handle,
  publication and storage failures, persistence, modal interactions, progressive
  display, standby, button events, cancellation and closing. The 0.1.61 baseline
  passed all 60 CTest entries on Linux Mint on repeat; an earlier run failed
  while removing the destination-error fixture. Both this fixture and the
  missing approved literal target now use a bounded test-only scan-start
  barrier, not a production timing change.
- Version 0.1.62 built with CMake on Debian 13 (GCC 14.2, Qt 6.8.2) using
  the unchanged simulation backend. All 60 CTest entries passed with two
  workers as an ordinary user, including the storage permission cases.
  Both corrected scenarios passed three additional CTest repetitions; the
  full GUI scenario also passed three direct isolated invocations during
  the integration validation. Default and custom staged CMake installs
  contained the four expected artifacts and reported the correct version.
- The prior 0.1.61 Release and frontend ASan/UBSan campaigns passed all 59
  actual tests with GCC 14.2 and Qt 6.8.2, including two concurrent scenario
  workers. Leak detection was unavailable under ptrace. Qt 6.2 and the latest
  sources with Qt 6.4 have not been qualified. Native desktop behavior is
  subject to the final physical workflow checks.

### Targeted physical evidence

Earlier checks on Linux Mint with the real scanner established:

- Progressive display, normal page acquisitions, rotation, cancellation/restart
  and orderly shutdown. Minimum-size crops and full-area selection were
  exercised; exact half-inch geometry can round to 149 pixels at 300 dpi.
- Full-platen and cropped color/grayscale scans, manual gamma endpoints,
  600-dpi saturation adjustment, and packed 1-bit adaptive output. The targeted
  tonal comparison against the reference cover (3 December 2026) supported
  compatible rendering: median color ΔE76 1.18 and gray absolute ΔL* 0.42
  after registration and local averaging. This is not exact equivalence across
  every document or setting. No instrumented physical timing benchmark was recorded.
- Main standby/wake workflow (4 December 2026): idle arm/disarm, scanning in
  pre-standby, automatic USB disappearance, wake without unintended acquisition,
  successful resumed acquisition, close arm and later firmware expiry. The cold
  initialization workflow included direct scanning without startup preview,
  cold close without movement/lamp, reopen disarm and Settings preview with
  preserved crop. These targeted checks do not cover every button or disconnect
  timing, and preceded the final application integration.

## Performance and known limits

Measured process peak RSS in the earlier isolated simulation, using full-platen
color frames (not physical scanner timings):

| Scenario | Peak RSS |
| --- | ---: |
| 300 dpi, no rotation | 76 MiB |
| 600 dpi, no rotation | 229 MiB |
| 1200 dpi, no rotation | 847 MiB |
| 1200 dpi, previous page retained and 90° rotation | 1,259 MiB |

A 1200-dpi full RGB frame is about 410 MiB. An additional driver buffer may
coexist with rotation during physical return; the corresponding peak is estimated
at about 1.7 GiB, not measured. Allow approximately 2 GiB of free memory for
this workflow (with additional system headroom). In the same synthetic benchmark,
600-dpi color PNG encoding and synchronization took about 3.1 s and 64 MB per
page; at 1200 dpi about 14.7 s and 256 MB. Contents, compression and storage
strongly influence these figures. A 700 × 900 simulated viewport rendered in
1–9 ms through 1200 dpi; physical responsiveness and long sessions remain to be
qualified. These measurements predate the current test-only/documentation update
and are not a benchmark of the latest physical implementation.

- The USB presence polling cost is unmeasured on hardware. No optimization of
  the validated standby or button policy has been undertaken without evidence.
- Some filesystems may lack atomic no-replace publication support. Case-insensitive
  filenames and network/removable filesystems have not been fully qualified.
- Numbering deliberately fills gaps; Delete is permanent. The application is not
  a document manager and cannot track external edits to eligible files.
- Broader post-processing, translation and additional scanner models are outside
  the current scope. Any optimization of physical travel or backend memory must
  be considered separately with the driver's mechanical safety requirements.

## Before publication

The repository remains private. Complete the final targeted physical validation
of the application/driver interaction, then scan a complete book in normal use.
Record results and address any relevant regressions before deciding to publish.
Confirm the actual installation and supported Qt versions as appropriate;
update this document with the evidence rather than inferring successful tests.

The agreed public names are `egofree71/opticbook4800-book-scan` (application) and
`egofree71/opticbook4800-sane` (driver). The intended contact address
`opticbook4800.linux@gmail.com` must be created and checked before publication.
Verify the complete Git history for confidential or proprietary material, not
only the current tree. The separate private driver research repository must not
be published as-is. Review final screenshots, public links and release version
when the qualification is complete. No public release has been authorized.
