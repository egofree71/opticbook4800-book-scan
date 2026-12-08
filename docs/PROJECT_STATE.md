# Project state — OpticBook 4800 Book Scan

**README illustration:** add the supplied illuminated-manuscript image to the
README, centered at 600 pixels of display width. The single documentation
asset is `docs/images/book-scan-manuscript.webp`, resized to 900 × 900
pixels and compressed as WebP (quality 85) from the supplied original PNG.
Keep the source PNG and intermediate copies outside the repository.
Before public release, confirm the image provenance and applicable
license, record the asset metadata, and clarify whether this is an actual
application screenshot or an illustrative reconstruction. No application or
package behavior changed.

**Hosted package CI (8 December 2026, run #3, `cffc720`):** all four DEB
jobs passed, including unit/offline GUI tests and installed-package checks.
Both Fedora RPM builds succeeded but installation failed on generated
requirements for private `page_core` and `scanner_ui` shared libraries.
Tumbleweed failed six GUI scenarios; the visible failure is the footer
underscore rendering check. The follow-up explicitly makes all three
private CMake targets static, checks RPM requirements, installs DejaVu
fonts and fontconfig in the Tumbleweed build/test container (font absence
is a hypothesis, not yet confirmed), allows unsigned CI-only RPM
reinstallation on Fedora after checksum verification, and shortens artifact
names. No GUI assertion or application source changed. Retest the three
RPM targets on the new commit; no hardware validation implied. Qt, RPM
and Docker execution are unavailable locally. See [PACKAGING.md](PACKAGING.md).

**About dialog (8 December 2026):** remove the redundant copyright footer;
retain the creator row, license link, disclaimer and all other dialog content.
Copyright notices in the repository remain unchanged. The existing GUI smoke
check now expects exactly one creator-name label and no copyright footer.
No scanning or packaging change; offline GUI execution passed on the four DEB targets in hosted run #3.

**GitHub Actions package CI (8 December 2026, implementation candidate):**
`.github/workflows/packages.yml` and `tools/ci_packages.sh` define seven
x86-64 native package targets (Debian 12/13, Ubuntu 24.04/26.04, Fedora
44/45, Tumbleweed). Manual dispatch only while private; automatic on main
pushes/PRs when public. Run CTest unit and offline GUI scenarios, build the
native package, then install it in a fresh runtime-only container and check
its desktop files, version, offscreen startup, reinstall/removal/reinstall.
The Debian 13 job validates AppStream 1.x metadata. Optional simulation
requires an exact reviewed `opticbook4800-sane` commit, not the private
research tree; configure `CI_DRIVER_REF` after export (read-only token
`CI_DRIVER_READ_TOKEN` only while that repository is private). Artifacts
contain a target-suffixed package, checksum, source and image/compiler
records. Local shell/YAML and mocked host orchestration checks only; Qt,
Docker and native packaging unavailable here. Cross-project
simulation, paired install, release signing and physical acceptance remain
pending. See [PACKAGING.md](PACKAGING.md). No application/recipe change.

**Multidistribution packaging acceptance (8 December 2026, owner report):**
Book Scan `0.1.68-1` and driver `0.1.0~pre1-2` completed real representative
color 300-dpi scans on Linux Mint 22.3, Debian 13, Ubuntu 26.04.1 LTS,
Fedora 45 and openSUSE Tumbleweed (VirtualBox x86-64, USB passthrough).
The DEB installations were fresh; Fedora/openSUSE had previously installed
both RPMs and then upgraded the driver. The new driver permissions required
no dedicated scanner group enrollment. This is representative desktop
acceptance, not complete qualification on every system. RPM validation is
no longer pending for that baseline.

**Post-audit packaging candidate (`0.1.68-2`):** add AppStream metainfo and
search keywords, use standard distribution RPM CMake macros. New metainfo
text uses the permissive FSFAP license for catalog redistribution (recorded
in REUSE, Debian and RPM notices); application source remains GPL-3.0-or-later,
application version and all scanning/UI behavior unchanged. Keep the driver
as Recommends, because manual compatible driver installations are supported;
the driver package itself now rejects older packaged Book Scan versions.
XML parsing, desktop launchable ID/name, version, license metadata, REUSE
TOML parsing and CMake/RPM install references checked offline. CMake configure
attempt blocked by missing Qt6 development dependencies. Hosted DEB builds, AppStream validation and offline CTest have now passed
(see run #3 above); RPM acceptance of the new candidate remains pending. Next: CI with unit/offline GUI tests and driver simulation,
distribution-specific packages and paired install smoke tests. The frontend
repository stays private until reviewed and ready; the separate public driver
will come from the reviewed `opticbook4800-sane` export.

**Distribution packaging (7 December 2026):** Book Scan 0.1.68 amd64 DEB
(`0.1.68-1`) built and inspected on Mint. APT installation, desktop launch,
physical acquisition, reinstall, purge, reinstall, final normal and cancelled
acquisition succeeded (owner reports). Purge removed the executable; Bash's
cached command path initially remained. Cinnamon temporarily showed a gear
icon despite correct desktop/icon files and GTK cache refresh; restarting
Cinnamon resolved it. No artwork or package workaround is needed now.
See [PACKAGING.md](PACKAGING.md). `rpm/opticbook4800-book-scan.spec` and
`tools/build_rpm.sh` prepare native binary builds for Fedora/openSUSE with
the same CMake installation payload, distribution-specific Qt plugin
requirements and desktop-file validation. RPM builds/transactions and multidistribution acceptance were subsequently
completed (see above); release automation remains pending. No changes
to frontend source, artwork or application version.

**Independent prepublication audit and follow-up (7 December 2026):**
The auditor built Book Scan 0.1.68 with Qt 6.4 and the real system SANE
loader. All 63 CTest cases passed (15 offline, 48 simulation setup/scenarios).
The independent audit matched the final hardware backend build ID to the
XSane physical test and confirmed legacy/new mode negotiation. The owner
confirms all icons were created for Book Scan, without
reuse of a third-party icon library. REUSE artwork attribution now matches
the rest of the project; grant only rights held, without asserting individual
copyrightability. The audit's pre-change REUSE lint passed. No frontend
source, asset, application version or scanner behavior changed in this
follow-up. Next: packaging and separate reviewed public exports, with
clean release testing and multidistribution installation checks.

**Version 0.1.68 — SANE mode-name compatibility.**

Book Scan selects `Lineart` from the backend's advertised mode list, falling
back to `Black & White` on older OpticBook 4800 backends. The UI mode, saved
settings, buttons, frame contract, threshold and acquisition policy do not
change. Install this frontend before upgrading to the Lineart-only backend.
Offline: strict C++17 build of the existing wrapped Scanner adapter test
passed, including standard-only, legacy-only, both names (standard preferred),
and unavailable binary mode (no SET/start). The scanner smoke executable
passed with the previous and new simulated backend DSOs through a test-only
direct SANE symbol bridge, covering all three modes, manual/adaptive BW,
preview, cancellation, buttons and standby. No system SANE loader or Qt6 GUI
build/CTest was available here. Owner reports completing the installed
physical smoke tests on 7 December 2026. Backend log records two successful
Book Scan acquisitions (first request truncated, second binary 300 dpi)
and a subsequent XSane binary 100-dpi acquisition, all GOOD/SCAN_RESTED.
The log does not identify the threshold variant or the frontend version,
and exact installed backend build-id comparison was not supplied by the
owner. The independent audit subsequently matched the Lineart build ID
and performed the complete Qt CTest run (above).

Initial publication screening found 91 files, expected source SPDX
identifiers and matching GPL texts. No obvious secret pattern or private
research file was identified in this snapshot. Graphical asset provenance
and REUSE lint have since been addressed as above; actual public history
and release-tree checks remain open.
See DEVELOPMENT.md.
The previous restoration qualification limits remain unchanged.


Version 0.1.67 implements the small follow-up items from the independent
7 December 2026 review of 0.1.66: migrate obsolete resume fields only when
present, log failed decodes of existing files without a dialog, distinguish
the settings-application flag from the startup restoration state, and extend
lossless grayscale/monochrome and JPEG restoration tests. No change to the
page identity, cached-pixel rotation, acquisition, numbering or scanner policy.

The path-based restoration introduced in 0.1.66 replaces the original
filesystem identity checks: NTFS/FUSE can update ctime after publication.
Metadata changes and external retouching between sessions must not prevent
restoration. The recorded absolute path, output series and physical crop are
retained. Matching output preferences and a readable regular image are still
required. Fresh and restored pages share the existing path-based rotation and
deletion rules. Manual rotation uses cached pixels and current encoder settings;
no file monitoring or repeated decoding is introduced. Current preferences are
synchronized with the resume record after successful publication. Legacy
identity and encoder fields are ignored and removed upon successful restoration.
No extra scan, directory discovery, project manager or SANE backend change.
Numbering and alternating rotation are unchanged. For 0.1.66, the Debian 13
GCC 14.2 / Qt 6.8.2 Release build and all 15 non-simulation CTest tests passed.
The supplied simulation driver lacks the required `scan-busy` option, so the
matching-driver simulation remains pending. Physical startup restoration on
NTFS/FUSE was confirmed on 0.1.66 (see targeted physical evidence below).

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
  workers. Leak detection was unavailable under ptrace. Qt 6.2 is outside the
  supported range. Native desktop behavior is subject to the final physical
  workflow checks.
- Independent targeted review of 0.1.66 (7 December 2026): Ubuntu 24.04,
  GCC 13.3, Qt 6.4.2; clean Release build, all 15 offline tests passed, 47
  simulation scenarios skipped. ASan/UBSan found no errors with leak detection
  disabled; with it enabled, only `page_tests` reported 1,600 bytes in Qt's
  PNG writer on the forced write-failure path, not in restoration code.
  The reviewer found no actual defects in the audited scope. Additional
  experiments confirmed crop precision, alternative path spellings, orderly
  close during full-platen restoration, responsive startup and rotation
  with preserved resolution. These qualify the reviewed version offline on
  Qt 6.4.2, not the matching-driver simulation.
- Version 0.1.67: Debian 13, GCC 14.2, Qt 6.8.2. Release build succeeded;
  the existing `QApplication::setActiveWindow` call in the GUI destruction
  test emits a deprecation warning on Qt 6.8.2. As an ordinary user, CTest
  passed all 15 offline tests (62 registered, 47 simulation scenarios skipped).
  New coverage verifies migration-only resume-record emission and grayscale/
  monochrome restoration in PNG, TIFF and JPEG (including lossless pixel and
  format preservation and DPI). The invalid-image fixture produced the new
  diagnostic warning without a dialog. The matching-driver simulation and
  physical verification of 0.1.67 have not been executed.

### Targeted physical evidence

On 7 December 2026, the owner confirmed successful 0.1.66 startup restoration
in normal book scanning on Linux Mint with output on a Windows NTFS partition
mounted through FUSE. This is a functional confirmation, not a comprehensive
physical test matrix or a validation of the subsequent 0.1.67 build.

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

Independent 0.1.66 restoration measurements (synthetic 10,200 × 14,040 color
images, Ubuntu 24.04 / Qt 6.4.2; no physical acquisition): PNG 0.74 s / 562 MiB,
JPEG 0.98 s / 562 MiB, TIFF 1.3 s / 568 MiB peak RSS. Restoration followed by
90-degree rotation and replacement peaked at 1,109 MiB in each format. A
separate GUI test showed the page after 536 ms and a maximum event-loop
interval of 9 ms. Decoder scratch storage is not strictly bounded by the image
allocation limit. These measurements apply to the reviewed build and fixtures.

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
