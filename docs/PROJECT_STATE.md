# Project state — OpticBook 4800 Book Scan

Read this first when resuming development. [Requirements](REQUIREMENTS.md)
records expected behavior; [Architecture](ARCHITECTURE.md) explains ownership
and safety; [Development](DEVELOPMENT.md) covers tests; [Packaging](PACKAGING.md)
covers distribution. Git retains the detailed development and audit history.

## Scope and current implementation

Application version **0.1.68**, packaging revision **0.1.68-2**. Dedicated
Linux x86-64 frontend using C++17, Qt 6 Widgets (minimum 6.4), CMake and libsane.
No KDE dependency or direct USB. The separate backend owns hardware safety.
`scan-busy` is required; progressive delivery, adaptive thresholding, presence,
cycle outcome and standby depend on compatible backend capabilities. Both
`Lineart` and legacy `Black & White` names are supported.

Implemented: persistent crop/preferences and window layout; last-page startup
restoration; progressive preview and acquisition; page zoom/pan; mode-specific
DPI; tonal adjustments; automatic naming and parity-based rotation; cached-pixel
manual rotation; eligible-page deletion; PNG/JPEG/optional TIFF; safe publication,
save recovery and orderly cancellation/close. The backend release indication is
software activity, not a physical HOME or health guarantee. Numbered publication
never replaces an existing entry. Use a dedicated output directory; no concurrent
external editing of eligible files. No OCR, PDF assembly or gallery.

## Validation evidence

Evidence is scoped to the builds and scenarios tested, not certification of every
hardware/desktop/filesystem combination. Earlier detailed results remain in Git.

### Software and simulation

| Evidence | Result / limits |
| --- | --- |
| Independent 0.1.58 audit | No critical/high defects in scope; GCC 13/Clang 18, Qt 6.4.2, eight suites and ASan/UBSan passed. 400-page simulated session produced all 370 expected files, contiguous numbering, no unreadable/partial files, stable descriptor/thread counts. 650 randomized operations included 323 accepted cancellations, none published. TSan with uninstrumented Qt inconclusive. |
| 0.1.61–0.1.62 | 60 CTest entries passed on Mint and Debian 13 (GCC 14.2/Qt 6.8.2); two-worker execution, repeated GUI/storage races and staged installs passed. Earlier sanitizer campaign passed 59 actual tests; leak detection unavailable under ptrace. |
| Independent 0.1.66 review, 7 December 2026 | Ubuntu 24.04/GCC 13.3/Qt 6.4.2: 15 offline tests passed, 47 simulation scenarios skipped. No restoration defects found; ASan/UBSan clean with leak detection off; 1600-byte Qt PNG writer leak on forced write-failure with detection on. |
| 0.1.67 | Debian 13/Qt 6.8.2: 15 offline tests passed, 47 simulations skipped. Restore-record migration, gray/mono/JPEG restoration and invalid-decode warning covered. |
| Independent 0.1.68 prepublication audit, 7 December 2026 | All 63 CTest entries passed (15 offline, 48 simulation setup/scenarios), with Qt 6.4 and the system SANE loader. Auditor matched final hardware backend build ID to XSane Lineart test. |

Current tests include defensive SANE responses, storage failure and publication,
restoration, rotation, modal interactions, standby, cancellation, buttons and
shutdown. See Development for isolated scenario execution. The About cleanup
removes only the duplicate copyright label; the creator row and legal metadata
remain. Current hosted CI runs offline scenarios without driver simulation until
the reviewed driver export is configured.

### Targeted physical evidence

- Mint: normal scans, progressive display, rotation, minimum crops, cancellation/
  restart and shutdown. Exact half-inch geometry can round to 149 pixels at 300 dpi.
- 3 December 2026 tonal checks: full/cropped Color/Gray, gamma endpoints, 600-dpi
  saturation and adaptive packed B&W. Reference-cover comparison after registration
  and local averaging: median color ΔE76 1.18, gray absolute ΔL* 0.42. Not exact
  equivalence for every setting; no instrumented physical timing benchmark.
- 4 December 2026: standby arm/disarm, pre-standby scan, disappearance, wake
  without unintended scan, resumed acquisition, close arm and firmware expiry;
  cold direct scan/close/reopen and Settings preview with preserved crop.
  Not every button or disconnect timing was exercised.
- 7 December 2026: owner confirmed 0.1.66 last-page restoration on NTFS/FUSE in
  normal book scanning. Owner reported physical 0.1.68 smoke; backend log shows
  two successful Book Scan acquisitions (first request truncated, second binary
  300 dpi) and XSane binary 100 dpi, GOOD/SCAN_RESTED. Log does not identify
  threshold variant or frontend version; independent audit matched Lineart build ID.
- 7–8 December 2026: package 0.1.68-1 passed native Mint install/reinstall/purge
  and normal/cancelled acquisition; representative 300-dpi color scans on Mint
  22.3, Debian 13, Ubuntu 26.04.1, Fedora 45 and Tumbleweed in VirtualBox.
  DEB fresh installs; RPM installations and driver-only upgrades; driver pre1-2
  permitted ordinary desktop use without dedicated group enrollment.
- 8 December 2026: owner reports successful native Mint 22.3 upgrade of both
  CI-built Ubuntu 24.04 packages (Book Scan `0.1.68-2~ubuntu24.04`, driver
  `0.1.0~pre1-3~ubuntu24.04`) from 0.1.68-1 / pre1-1. APT log confirms upgrade
  and obsolete udev conffile removal. Book scanning resumed successfully;
  owner praises last-page restoration, zoom/resizing, progressive display and
  correct alternating rotation on resume. A 400-page book is in progress;
  exact Build IDs, final endurance result and post-upgrade lock statistics are
  not supplied. This is native use, not a completed new qualification matrix.

### Package CI

Seven x86-64 targets: Debian 12/13, Ubuntu 24.04/26.04, Fedora 44/45 and
Tumbleweed. Run #3 (`cffc720`, 8 December) passed all four DEB targets; Fedora
RPM installs failed on private DSO dependencies and Tumbleweed failed six GUI
checks. Follow-up explicitly static private targets, CI dependency guard,
Tumbleweed fonts, CI-only unsigned Fedora reinstall and shorter artifact names.
Owner reports all three corrected targets passed. Missing fonts were a working
hypothesis, not independently established. The aggregate result spans runs;
there is no claim of one final all-target run on one commit. CI branch builds remain manual
while private; public main pushes/PRs are automatic. Simulation cross-check and
paired fresh-install CI still pending. The manual **Prepare release** workflow
requires the reviewed driver simulation and all seven targets, then creates
a tag derived from the changelog on the tested commit and a draft release.
Collector tests run before the matrix; all nine uploaded asset digests must
match. The installed frontend version is checked against native package
metadata. Public releases require `main`; enable immutability before public
publication, after clearing private test runs, drafts/releases and access
configuration.
Private CI may select an internal simulation driver using `CI_DRIVER_REPOSITORY`,
`CI_DRIVER_REF` and a read-only token; public CI uses the distribution driver
only. Rebuild from reviewed sources before public release. Hosted validation
and RPM signing remain pending.

### AppImage portability investigation (private only)

The native package and release workflows remain unchanged. A temporary
**Test AppImage portability** workflow builds a Debian 12 x86-64 prototype
with Qt 6 and plugins bundled, and deliberately leaves libsane, the scanner
backend, libusb and the system C/C++ runtime on the host. It checks the
actual bundle, version, and offscreen startup with native libsane and
bundled Qt in fresh Debian 12, Ubuntu 26.04, Fedora 45 and Arch containers.
No physical scanner, real backend, desktop Wayland/X11 session or acquisition
is exercised. The fixed linuxdeploy binary digest is checked; the fixed Qt
plugin download hash is recorded (not independently verified here). Tool
versions, source commit, image and checksum are captured. No new release is
created; the artifact is experimental and must not be distributed publicly.
The first hosted attempt (`ec973c1`) compiled and staged the application but
stopped at the Qt plugin's argument parser: its pinned 2025-02-13 release
accepts `--appdir`, not `--exclude-library`. The probe now invokes it without
that unsupported option, removes any excluded host libraries it copied, and
retains the exclusion list for linuxdeploy and the final extracted-image
check. The next hosted run successfully built the AppImage but the final
check falsely matched the documentation directory `usr/share/doc/libsystemd0`.
The check now limits library patterns to regular files and symlinks, retaining
license documentation and independently rejecting `sane.d` at any path.
The next hosted build passed the host-library check but lacked the offscreen
Qt platform plugin. The pinned Qt deployer now explicitly requests it through
`EXTRA_PLATFORM_PLUGINS=libqoffscreen.so`. Required X11/offscreen and JPEG/TIFF
plugins are checked in the build environment, staged AppDir and extracted
image, reporting all missing entries together. Native Wayland support is not
qualified by this probe. Hosted run at `6e556ce` completed the image build
and all payload checks. The same image passed the Arch Linux offscreen smoke
check as an unprivileged user, with host libsane and bundled Qt/offscreen
confirmed by loader traces. Debian 12 and Ubuntu 26.04 stopped at the version
check because `libOpenGL.so.0` was missing; Fedora 45 stopped before launch
because `runuser` was missing. All four image checksums passed. The smoke
setup now installs `libopengl0` on Debian/Ubuntu and `util-linux` plus
`libglvnd-opengl` on Fedora; it also explicitly supplies host HarfBuzz on
Debian/Ubuntu and X11 session/ICE libraries on both families, identified
from the deployment log's system-library exclusions. No change to the image
build or test assertions. These dependency changes still need hosted
validation. If successful, exercise the image with the existing native
driver on Mint before deciding whether to adopt it; review
redistributed library licenses/source obligations and Qt security update
maintenance before publication. Remove the temporary workflow and script
when the investigation is concluded.

## Performance and known limits

Earlier isolated simulation, full-platen color, process peak RSS:

| Scenario | Peak RSS |
| --- | ---: |
| 300 dpi, no rotation | 76 MiB |
| 600 dpi, no rotation | 229 MiB |
| 1200 dpi, no rotation | 847 MiB |
| 1200 dpi, previous page retained, 90° rotation | 1,259 MiB |

A full RGB frame at 1200 dpi is about 410 MiB; overlapping physical backend
buffer may raise peak to about 1.7 GiB (estimated, not measured). Allow roughly
2 GiB available memory plus system headroom. Synthetic PNG encoding/sync:
600 dpi about 3.1 s/64 MB; 1200 dpi about 14.7 s/256 MB; viewport 700 × 900,
1–9 ms render. Content and storage influence results. Independent 0.1.66
restoration (10,200 × 14,040 color, Qt 6.4.2): PNG 0.74 s/562 MiB, JPEG
0.98 s/562 MiB, TIFF 1.3 s/568 MiB; restoration plus 90° replacement peaked at
1,109 MiB. Separate GUI test displayed at 536 ms, max event-loop interval 9 ms.
Decoder scratch memory is not bounded by the image allocation limit.

Physical timing, USB presence polling cost and high-resolution memory still
lack instrumented measurements. Filesystem support for atomic no-replace is
required; network/removable and case-insensitive cases not fully qualified.
Use normal scanning feedback for practical regressions, not redundant tests.

## Before publication

- Finish normal book scanning and record any relevant regressions; acceptance
  of exact final published binaries remains separate from earlier evidence.
- Complete paired install checks, reviewed-driver simulation, hosted draft-release validation,
  package lint/signing and distribution-specific user installation guide.
- Public repositories: `egofree71/opticbook4800-book-scan` and
  `egofree71/opticbook4800-sane`. Private `opticbook4800-linux` research tree
  and history must stay private. Both future public repos remain private until
  explicitly approved; check frontend history as well as final trees.
- Verify contact `opticbook4800.linux@gmail.com`, links, license/REUSE and
  clean build. Independent 7 December review passed REUSE before attribution
  update; preliminary 91-file scan found no obvious secrets. Owner confirms
  project-specific icons; grant only rights held. These are not legal clearance.
- README illustration: one optimized WebP at `docs/images/book-scan-manuscript.webp`,
  900 × 900, displayed centered at 600 px; keep original outside repo. Confirm
  provenance, whether reconstruction or actual capture, and asset license metadata
  before publication (current REUSE scope does not cover this image).

No source or behavior changed by this documentation consolidation.
