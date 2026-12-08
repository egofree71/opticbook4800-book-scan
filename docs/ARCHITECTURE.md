# Architecture

Book Scan is a dedicated Linux desktop application using C++17, Qt 6 Widgets,
CMake and libsane. It has no KDE dependency or direct USB access. The backend
owns all hardware operations, mechanical safety and recovery.

This document describes the boundaries and invariants contributors must preserve.
See [Requirements](REQUIREMENTS.md) for visible behavior and settings,
[Development](DEVELOPMENT.md) for algorithms and testing, and
[Project state](PROJECT_STATE.md) for validation evidence and limits.

## Components

```mermaid
flowchart TD
    UI[MainWindow: session controller] -->|serialized requests| W[Worker: QThread]
    W -->|results and immutable snapshots| UI
    UI --> V[ImageView]
    W --> L[LiveImage: progressive sampling]
    UI -->|completed preview correction| L
    UI --> D[Dialog content]
    UI --> Q[QSettings]
    W --> S[Scanner: SANE adapter]
    W --> P[Page: image and file operations]
    W --> T[Tone: pixel correction]
    S --> B[Installed SANE backend]
    B --> H[Physical scanner]
    P --> F[Output filesystem]
```

| Component | Responsibility |
| --- | --- |
| `src/sane/Scanner` | Own one SANE handle; typed options by name; acquisition, frame validation, cancellation, presence and standby adapter. |
| `src/session/Tone` | Pure C++17 tonal correction, independent of hardware and UI. |
| `src/session/Page` | Image ownership transfer, rotation, filename discovery, safe publication and bounded decoding. |
| `src/ui/Worker` | Own Scanner on a QThread; execute blocking work and own the eligible saved page and pending save. |
| `src/ui/MainWindow` | GUI-thread session controller; command eligibility, dialogs, settings, scheduling and shutdown. |
| `ImageView`, `LiveImage` | Display, coordinate mapping, bounded progressive sampling and corrected preview generation. |
| `SettingsDialog`, `FormatSettingsDialog`, `AboutDialog` | Populate caller-owned dialogs; stage edits locally, with no access to the worker or persistent settings. |
| `Appearance`, `ActivitySpinner`, `FooterLabel` | Embedded theme and icons, bounded animation repaint, single-line metadata/progress rendering. |

### SANE boundary

- Open `opticbook4800` directly with `sane_open`, without enumerating other
  backends. This also works if the installed backend is omitted from `dll.conf`.
  Opening `INVAL` means unavailable; other opening or compatibility errors are terminal.
- Derive platen bounds from descriptors and explicitly set geometry, mode and
  resolution for each request. Preview is full-platen Color at 100 dpi.
- Choose advertised `Lineart` before legacy `Black & White`. UI mode and
  stored preferences do not depend on the backend's spelling.
- Discover adaptive capability even if its Boolean descriptor is inactive in
  Color. For binary acquisition, set mode, then optional `adaptive-threshold`,
  then `threshold` only when manual is effective. Absence permits manual
  fallback; malformed descriptors or failed writes do not. Color and preview
  never write binary options. Reject unexpected option adjustments or frames.
- `scan-busy` is required; optional `last-cycle-failed`, `scanner-connection`
  and `standby-arm` / `standby-disarm` extend the contract. Standby actions are
  size-zero SANE BUTTON SETs with null values, never GETs.

## Concurrency and lifetime

All SANE calls run on the worker thread except asynchronous `sane_cancel`
(SANE 1.06 §4.3.11). Handle lifetime is guarded against cancellation.
A cancellation flag also covers queued requests; the GUI repeats cancellation
at the poll interval across the start boundary. No cancelled image is committed.
After EOF or failure the frontend calls `sane_cancel` (SANE 1.06 §4.4).
There is no scan queue. A per-user lock prevents multiple application instances.

Startup immediately displays a synthetic black platen at nominal bounds
(215.9 × 297.18 mm, rounded to SANE fixed point). The worker restores one saved
page if eligible, then opens the backend asynchronously. Absence is retried
approximately every 2.5 seconds outside dialogs. Actual bounds constrain the
crop on opening. Offline selection, resolution and output edits remain possible
once restoration settles; acquisition requires availability.

Shutdown rejects active dialogs and waits asynchronously for active work.
Only worker completion permits final closure; terminal errors exit nonzero.
Before Qt starts threads, SIGINT, SIGTERM and SIGHUP are blocked and delivered
through Linux `signalfd` and `QSocketNotifier` to the same deferred close path
(or dismiss either startup error dialog). SaveFailed always requires retry or
explicit discard. Non-save errors during explicit exit are logged; automatic
terminal errors require acknowledgment. Forced termination and power loss
cannot be intercepted.

### Operation state and command eligibility

The nine exclusive states belong to MainWindow on the GUI thread.
`updateControls()` determines widget eligibility; operation entry points
recheck their guards. Modal and close flags are additional interlocks.

| State | Commands / transition |
| --- | --- |
| Restoring | Decode one saved page; defer close, then Ready and open backend. |
| Ready | Edit settings/crop; eligible file commands; scan/Preview/Settings only when available. Idle and sensor polling. |
| Scanning | Cancel/Esc until requested. Preview, failure or cancel → Returning; final frame → Saving. |
| Saving | No commands or cancellation of publication. Commit → Returning; failure → SaveFailed. |
| SaveFailed | Retry frozen save or explicitly discard; presence-only idle polls may continue. |
| Returning | No scan/file commands; wait for software release and optional outcome. |
| Removing | Delete eligible page; update view only on success; then Ready. |
| Rotating | Replace eligible page; update view only on success; then Ready. |
| Stopping | Terminal opening/status failure; acknowledge and shut down, never reopen. |

```mermaid
stateDiagram-v2
    [*] --> Restoring
    Restoring --> Ready
    Ready --> Scanning
    Ready --> Rotating
    Rotating --> Ready
    Ready --> Removing
    Removing --> Ready
    Scanning --> Returning: preview / cancel / failure
    Scanning --> Saving: complete final frame
    Saving --> Returning: committed
    Saving --> SaveFailed: write failure
    SaveFailed --> Saving: retry
    SaveFailed --> Returning: discard
    Returning --> Ready: software release
    Returning --> Stopping: status query failure
    Ready --> Stopping: terminal open failure
    Stopping --> [*]
```

The diagram summarizes operation policy, not all close paths. View navigation
is separately derived: preview always fits; navigation is suspended during
Scanning, Saving and interrupted Returning. Ordinary Returning allows page
navigation. The spinner covers active work but stops during the save decision.

### Orthogonal flags and dialog lifecycle

| Flags / records | Invariant |
| --- | --- |
| `sessionOpened_`, `scannerAvailable_` | First opening and current presence are distinct. Absence does not invalidate file commands. |
| `modalOpen_`, `activeDialog_` | MainWindow owns modal admission and tracks the dialog with QPointer. |
| `settingsAfterPreview_` | One deferred Settings request; reserve modal interlock before queuing opening. Close wins. |
| `closing_`, `explicitClose_`, shutdown flags | Reject dialogs; queue shutdown exactly once from Ready/Stopping; wait for completion. |
| Preview/cancellation/return flags | Discard late-cancelled pixels; defer errors until release; interrupted return locks navigation. |
| Poll pending/discard flags | At most one queued open/idle/busy poll; discard obsolete panel results. |
| Panel continuity and error flags | Drain retained presses; track error logging separately from acknowledgment. |
| Page eligibility, committed view, pending pixels, raw preview | Distinct ownership; changing sequence invalidates eligibility, not necessarily display. |
| `applyingSettings_` | Suppress persistence and invalidation while restoring the complete snapshot. |

**Dialogs.** MainWindow parents and tracks every dialog. Settings, Format,
folder selection and overwrite confirmation use synchronous `exec()`; About
and operation warnings use asynchronous `open()`. `beginDialog` reserves the
interlock before content creation; `endDialog` clears it before applying
accepted values or servicing close. Rejection never commits edits or overwrite
approval. About is parent-owned, delete-on-close, and never scans.

**Physical buttons.** Poll sensors approximately every 220 ms in Ready, at most
one queued panel poll. The backend owns endpoint caching and stale-event draining.
Suspend sensor polling during dialogs and discard any result overlapping them,
even if received after dismissal. The backend drains retained events after a gap
exceeding 3000 ms between successful refreshes. Resume no earlier than 3100 ms
after completion of the last requested sensor poll. GUI commands and presence/
standby polling need not wait; an early physical press may need repeating.

**Polling errors.** Log once per error episode; defer display while a dialog
is active. Suppress an identical acknowledged error until a successful sensor
poll or a different error. Presence-only success cannot establish sensor recovery.

**Backend release.** After every acquisition outcome (including a saved page
or explicit discard), enter Returning. Query only `scan-busy` until false,
then optional `last-cycle-failed`. Software release is not a HOME reading or
health check. Status-read failure is terminal; never reopen or re-enable commands
on that failure. Recoverable acquisition errors preserve the session and prior
view. A late failed cycle can leave a valid published page intact but suppresses
standby arming for that idle episode. Ordinary cancellation is not a failed
cycle; pre-start refusal/cancellation must not replay an old outcome. No extra
scan, USB poll or fixed return delay is issued.

### Standby and availability

One serialized idle poll handles presence, `StandbyPolicy` and eligible buttons.
Older backends lacking connection status use open-handle behavior, not periodic
SANE discovery; without standby support they do not arm automatically.

- Arm once after five minutes of observed material inactivity; software activity
  does not reset the timestamp. Firmware owns its countdown. A confirmed arm is
  only a UI hint, not proof of physical standby.
- Retry only DEVICE_BUSY, once after 30 seconds. Release or attachment change
  cancels stale retries. Other refusals end the episode; report via footer/log.
- On open or new attachment, disarm best-effort; the backend also disarms before
  motion. Current cold initialization can arm without a scan; older drivers may refuse.
- Absence disables acquisition and panel polling, not eligible file operations.
  Wake does not request a scan. The backend handles residual events.
- Normal close checks presence and release, requests idempotent arm where allowed,
  never repeats a permanent refusal or accelerates a pending retry, then closes
  SANE. No host wake, direct USB, daemon or extra worker is needed.

## Images and files

### Acquisition and presentation

1. Prepare the destination and freeze request settings, crop, number and angle.
2. Validate frame dimensions, format, depth, stride, total bytes and explicit EOF.
   Read into one aligned owned buffer and transfer it to QImage. Preserve RGB888,
   Gray8 and packed MSB-first mono1 layouts.
3. A synchronous row observer may modify only newly completed rows; no reference
   escapes the call. Apply the snapshotted Tone LUT once to final RGB/gray rows,
   never binary pixels or padding.
4. LiveImage samples a display-only RGB32 image (maximum 1200 pixels per axis),
   with neutral gray for missing rows. Publish immutable oriented snapshots no
   more often than every 100 ms, with one queued snapshot outstanding (atomic, nonblocking GUI acknowledgment).
   A slow GUI
   drops updates rather than blocking the worker; no mutable frame is shared.
5. Final and live orientation agree; preview remains unrotated. Progress counts
   delivered rows (0–99% before EOF), not carriage position. On failure/cancel,
   restore the preceding cached view, crop and navigation state. Commit only on save.

### Crop, preview and tone

ImageView maps display coordinates to physical millimeters. The same 12.7 mm
minimum applies to editing, restored geometry and request validation. Constrain
undersized intersecting crops inside the platen; invalid/empty crops use full area.
Persist crop on mouse release; the full-area action does not scan.

Only real preview pixels populate `rawPreview_`. The 100-dpi raw source remains
uncorrected while displayed. Live preview corrects only received sample pixels;
completion generates a separate corrected copy. Settings samples the current
crop (at most 200 × 220 pixels per comparison; green channel approximates gray).
On OK, refresh the displayed preview from its original without accumulation.
Saved pages are never reprocessed. If Settings needs a preview, use the same
serialized acquisition and release path, then open the dialog; recoverable error
or cancellation (including detected absence after the request) allows a sample-free
dialog. Shutdown takes precedence.

Page view supports zoom/pan; crop view does not, including direct navigation calls.
Scrollbars share the image transform, resolve both axes together and update with
signals blocked. Transient acquisition leaves the cached transform unchanged;
visible-source painting requires no additional image buffer. The viewport initially fits a
portrait platen; window/splitter geometry persists. See Requirements for UI
behavior and Development for the tonal formula. The last page is retained for
rotation and save-discard fallback. Raw preview is discarded on switching to
page view. 180° rotation can be in-place; 90° may require another image.

### Publication and file ownership

Worker owns one `LastPage`; GUI holds display metadata and eligibility only.
Discover the smallest free positive number in the exact output series from names,
not contents (including extension aliases, case and varying digit widths).
Literal names require confirmation for an existing regular target. Best-effort
access checks do not reserve the path. Numbered mode never replaces a file.
The prepared path, angle and encoder settings remain fixed through retry/discard.

Encode to a short independent temporary name in the destination directory,
retaining the first write failure. Synchronize and publish via Linux
`renameat2(RENAME_NOREPLACE)` or hard-link fallback; fail if neither works.
Explicit approved replacement and manual rotation use atomic replacement,
preserving mode bits. New files use 0666 masked by the startup umask. A missing
approved replacement target revokes approval; retries become no-replace only.
Clean temporary files on ordinary failures. A directory-sync failure after
publication warns rather than retries: the page is already committed. This is
not a power-loss journal.

Manual rotation encodes cached pixels with current encoder settings; retain the
old image/file until success. Delete uses only the recorded eligible path, even
from preview. An already absent deletion target counts as success; genuine
failure retains eligibility. Refuse non-regular targets and missing rotation
targets. Output changes invalidate eligibility without inferring a replacement.
External edits between sessions are supported; do not edit eligible files while
open. Path checks are not a security boundary against concurrent external changes.

### Startup session restoration

After successful publication Worker sends one `lastSavedPage` QVariantMap to
MainWindow: absolute file/directory paths, prefix, format and accepted physical
crop before rotation. Synchronize preferences and record, including publication
with directory-sync warning. Rotation leaves it unchanged; successful deletion
clears it. No counter, directory search or page history; settings-write failure
is logged (no cross-file transaction).

At startup compare the restored output triplet and valid crop. Decode one
matching recorded regular file off-thread, opening without following a final
symlink and checking the descriptor. Limits: 600 MiB at four bytes per pixel,
20,000 pixels per dimension; Qt allocation limit accommodates 1200 dpi, but
scratch/total process memory is not bounded by this limit. Path, not filesystem
identity, identifies the page. Ignore obsolete identity/encoder fields and remove
on successful migration only; do not re-emit a current record.

Success establishes eligibility and restores accepted crop and Page view via
implicit sharing. Failure leaves the normal platen/crop; an existing undecodable
file logs a warning, not a dialog. Scanner opening follows either branch, without
acquisition. Actual bounds constrain the crop. A restored JPEG begins with decoded
pixels; rotation may introduce another compression generation. The original
uncompressed acquisition cannot be recovered after exit.
