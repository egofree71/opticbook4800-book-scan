# Project state — OpticBook 4800 Book Scan

Read this first when resuming development. [Requirements](REQUIREMENTS.md)
records expected behavior; [Architecture](ARCHITECTURE.md) explains ownership
and safety; [Development](DEVELOPMENT.md) covers tests; [Packaging](PACKAGING.md)
covers distribution. Git retains the detailed development and audit history.

## Scope and current implementation

Application version **0.1.68**, packaging revision **0.1.68-3**. Dedicated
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

The earlier 0.1.63 direct smoke exercised both legacy and updated simulated
backends through a SANE 1.4.0 loader, including a complete image followed by
an injected return failure. Later full 0.1.68 CTest supersedes the earlier
incomplete GUI runs.

Current tests include defensive SANE responses, storage failure and publication,
restoration, rotation, modal interactions, standby, cancellation, buttons and
shutdown. See Development for isolated scenario execution. The About cleanup
removes only the duplicate copyright label; the creator row and legal metadata
remain. CI supports optional reviewed driver simulation; independent packaging
and release preparation do not require a driver checkout.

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

The candidate `0.1.68-3` builds a Debian 12 DEB and Fedora 44 RPM and
installs the exact same reference bytes on Debian 13, Ubuntu 24.04/26.04,
Fedora 45 and Tumbleweed. Source tests run on both reference builds and
separately on Debian 13 and Tumbleweed. RPM Qt dependencies now allow
Fedora/openSUSE naming alternatives; DEB t64 Provides compatibility and
RPM cross-installation passed **Linux packages #23** on 9 December 2026
(commit `5f4920b`, 8m 12s, owner screenshot: all seven jobs successful).
No application C++ or scanning behavior changed. Local release collector
tests (9), shell/YAML syntax and mocked seven-target host orchestration
passed. Actual native builds and runtime checks were subsequently
exercised by the hosted run.
`Prepare release #1` stopped because it required a manually configured
driver SHA; #2 stopped with HTTP 404 while querying the default distribution
driver repository (owner screenshots). Release preparation now runs the
independent Book Scan tests and full native package matrix without any
driver checkout, API query, release, or private token. The collector checks
the Book Scan commit and package identities/digests and verifies four draft
assets (two packages, SHA256SUMS, source-commit). The obsolete automatic
selection script and its tests are removed. The 47 driver integration
scenarios plus setup are unchanged and remain available in manually dispatched
Linux packages runs using an exact driver SHA, or locally. Full integration
is a separate qualification step before first public publication and for
changes to the SANE contract or related frontend behavior. Local collector
tests (9), shell/YAML syntax and mocked private release validation without
driver settings pass; the scenario manifest still lists 8 offline GUI and
47 integration scenarios. **Prepare release #3** succeeded on 9 December
2026 (commit `0a55c3a`, 8m 37s, owner screenshot): validation, two reference
builds, five cross-installations and draft-release job all passed for
`v0.1.68-3`. This validates the independent hosted release path, not the
optional driver simulation or public release path. No private test draft may
be published publicly. See Packaging for optional private simulation and
public transition.

Earlier per-distribution packages passed the initial and corrected RPM
runs (owner report); these results do not qualify the new binaries. The
owner's Mint 22.3 APT output on 9 December confirms upgrading the driver
from `0.1.0~pre1-3~ubuntu24.04` to `0.1.0~pre1-4~deb12`, both vendor rules
present, no old `/etc` rules, and scanner discovery without sudo. Book Scan
was initially `0.1.68-2~ubuntu24.04`. After Prepare release #3, the owner
supplied `dpkg -l` showing both packages installed (`ii`): Book Scan
`0.1.68-3~deb12` and driver `0.1.0~pre1-4~deb12`, and confirmed successful
physical scanning on Mint Live 22.3. This accepts the installed mutualized
DEB pair for the reported use. Exact acquisition settings, button coverage,
HOME logs, ACL/group details and artifact hashes were not supplied; do not
infer an exhaustive qualification. Mutualized RPM physical acceptance,
Wayland and final public artifact acceptance remain open.

### Closed AppImage investigation (not distributed)

The Debian 12 prototype bundles Qt but uses host SANE, libusb and C/C++
runtime. Owner reported offscreen smoke success on Debian 12, Ubuntu 26.04,
Fedora 45 and Arch and startup on Mint. Independent 9 December audit
reports loading the actual backend from Ubuntu 24.04 in a scanner-free
container. No physical scan from the image was reported. The audit found
missing license texts/source provision, no native Wayland plugin, and no
backend in the original CI smoke. Do not publish the prototype. Native
mutualization passed CI and physical DEB scanning and is the chosen
distribution strategy. The AppImage probe workflow and script are removed
from main; Git preserves the experiment. Do not reopen it without a concrete
need. No parallel distribution infrastructure is maintained.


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
- Complete representative physical RPM acceptance (paired driver/frontend),
  a targeted Wayland desktop check, and separate full driver integration
  qualification on reviewed commits. Complete applicable package lint and
  distribution-specific user installation instructions. Hosted private draft
  preparation and physical DEB scanning passed; public artifact acceptance
  remains separate. Signing/update repositories are deferred.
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
