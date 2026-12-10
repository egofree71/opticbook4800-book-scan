# Validation and known limits

These results describe tested versions and scenarios, not certification of
all combinations of hardware, desktop environments and filesystems.

## Software tests

The independent review of application version 0.1.68 passed all 63 CTest
entries with Qt 6.4 and the system SANE loader: 15 independent tests, one
simulation preparation step and 47 integration scenarios. The suite covers
SANE response validation, storage failure and publication, page restoration,
rotation, modal interactions, standby, cancellation, buttons and shutdown.
Earlier integration tests also ran on Qt 6.8.2. See
[Development](DEVELOPMENT.md) for reproduction and isolation instructions.

An earlier 0.1.58 audit exercised a 400-page simulated session (370 expected
files, all readable, with contiguous numbering and stable thread/descriptor
counts) and 650 randomized operations including 323 accepted cancellations,
none of which published a file. Earlier ASan/UBSan campaigns passed in scope;
a forced PNG write failure with leak detection enabled exposed a 1600-byte Qt
PNG writer leak in the 0.1.66 review. ThreadSanitizer with uninstrumented Qt
was inconclusive. These are historical software results, not new measurements
of the current binaries.

## Physical scanning

Representative physical tests covered normal acquisition, progressive display,
rotation, minimum crops, cancellation and restart, shutdown, standby/wake,
and preview with a preserved crop. Not all button or disconnect timings were
exercised. Last-page restoration was also tested during normal scanning on
NTFS/FUSE. A half-inch crop can round to 149 pixels at 300 dpi.

Color/Gray tonal tests covered full and cropped areas, gamma endpoints,
600-dpi saturation and adaptive packed B&W. In a reference-cover comparison
with the Windows software, after registration and local averaging, median
color ΔE76 was 1.18 and gray absolute ΔL* was 0.42. This is not a claim of
colorimetric equivalence for every setting.

Earlier native packages enabled representative physical scans on Mint 22.3,
Debian 13, Ubuntu 26.04.1, Fedora 45 and openSUSE Tumbleweed (including USB
passthrough in virtual machines). The reference Debian 12 DEB and Fedora 44
RPM packaging strategy passed the seven-target CI matrix. The corresponding
Book Scan 0.1.68-3 DEB and driver pre1-4 DEB were installed together on Mint
22.3 Live and a successful physical scan was reported. The exact mode,
resolution and package hashes for that last test were not recorded.
These results do not constitute physical acceptance of newer release binaries.

## Memory and performance

Earlier isolated simulation, full-platen color, process peak RSS:

| Scenario | Peak RSS |
| --- | ---: |
| 300 dpi, no rotation | 76 MiB |
| 600 dpi, no rotation | 229 MiB |
| 1200 dpi, no rotation | 847 MiB |
| 1200 dpi, previous page retained, 90° rotation | 1,259 MiB |

A full RGB frame at 1200 dpi is about 410 MiB. Overlapping physical backend
buffers may raise peak usage to about 1.7 GiB (estimated, not measured).
Allow roughly 2 GiB available memory plus system headroom. Synthetic PNG
encoding/sync took about 3.1 s/64 MB at 600 dpi and 14.7 s/256 MB at
1200 dpi; viewport 700 × 900, render 1–9 ms. Content and storage influence
these results.

An earlier restoration benchmark (0.1.66, 10,200 × 14,040 color, Qt 6.4.2)
measured PNG 0.74 s/562 MiB, JPEG 0.98 s/562 MiB and TIFF 1.3 s/568 MiB;
restoration plus 90° replacement peaked at 1,109 MiB. A separate GUI test
displayed at 536 ms with a maximum event-loop interval of 9 ms. Decoder
scratch memory is not bounded by the image allocation limit.

Physical timing, USB presence polling cost and high-resolution memory are
not instrumented. Atomic no-replace publication requires filesystem support;
network/removable and case-insensitive filesystems are not fully qualified.
