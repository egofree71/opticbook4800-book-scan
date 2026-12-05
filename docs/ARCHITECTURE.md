# Architecture

C++17, Qt 6 Widgets, CMake, libsane. There is no KDE dependency and no
hardware-specific USB access in the frontend. The installed backend owns
all hardware operations and scanner recovery.

## Components

- `src/sane/Scanner`: a single SANE session, opened directly with
  `sane_open("opticbook4800", ...)`. The SANE dll loader initializes only that
  backend instead of enumerating all configured backends. This dedicated
  application can open the installed backend even if omitted from `dll.conf`.
  `INVAL` from opening means unavailable (including a missing library); other
  statuses and compatibility failures remain errors. Options resolved by name,
  typed access, single-frame RGB8,
  Gray8 and packed MSB-first mono1 decoding. The platen bounds come from
  the option descriptors. Preview is a full-platen Color 100 dpi request;
  each scan reapplies its explicit mode, geometry and resolution. The worker
  reports adaptive B&W capability at opening, including when its Boolean
  descriptor is inactive in Color mode. For every binary scan, set mode first,
  then the optional `adaptive-threshold` Boolean and finally `threshold` only
  if manual is effective. Option absence permits manual fallback; a malformed
  descriptor or failed write is an error. Color and preview never set binary
  options. Unexpected option adjustments or frame layouts fail explicitly.
  The backend standby capability uses the size-zero SANE BUTTON actions
  `standby-arm` and `standby-disarm` (SET with a null value), with no GET, and
  read-only `scanner-connection` (zero means absent). Older backends fall
  back to the previous open-handle behavior (no periodic SANE discovery)
  and do not arm automatically. On open and new attachment Worker requests
  explicit disarm when supported, logging failures without blocking the UI.
- `src/session/Tone`: pure C++17 tonal curve (brightness, contrast, gamma
  composed into a single 256-entry LUT, then optional RGB saturation).
  Brightness uses the full 8-bit scale; contrast pivots at 128 and saturates
  at the range endpoints. Gamma uses a one-level input floor only when
  non-neutral, and the composed curve rounds at the end. Saturation uses
  HSL lightness and a common gamut-limited gain, preserving hue up to
  quantization. A neutral curve is a no-op; the application defaults are
  separate from the neutral settings. The worker snapshots settings at request submission and
  applies the curve once to each completed final RGB8/Gray8 row, before
  progressive sampling. No hardware options or binary processing change.
- `src/session/Page`: ownership transfer to QImage, rotation, file naming,
  destination resolution and atomic no-replace publication. The worker
  resolves the output path before acquisition and fixes it until save or
  discard. Number discovery examines names, not image contents. The worker
  owns one `LastPage` record; the GUI keeps display metadata and eligibility
  only. Output changes invalidate the worker target, never infer one from files.
- `src/ui/Worker`: owns Scanner on a QThread; performs acquisition, rotation,
  saving, manual rotation and deletion off the graphical thread. `MainWindow` serializes
  work, coordinates user commands and physical buttons, and owns QSettings.
  `ImageView` paints a QImage directly and maps the selection between
  display coordinates and millimeters. At startup MainWindow supplies a
  black synthetic QImage with the 100-dpi geometry to the same ImageView
  selection path; rawPreview_ remains null until a real scan, and
  platenDisplayed_ indicates either kind of platen. The window uses the platen portrait
  ratio for its initial viewport, and stores subsequent user geometry and
  splitter position. The two main forms share a font-dependent label width;
  layout version 3 widens the output panel and migrates the saved window once.
  The Settings dialog uses a QListWidget category selector and
  QStackedWidget pages, keeping all edits local until OK. Switching pages
  preserves pending edits; global Restore Defaults is also staged. A Settings
  request without a currently displayed real platen preview starts the existing
  serialized preview workflow, even after a final scan, then opens the modal
  dialog after backend release. A recoverable
  failure, cancellation or detected scanner absence opens Settings without a sample (after acknowledgment
  of any error); shutdown takes precedence over the deferred dialog.
  The fixed top `QToolBar` uses 40-logical-pixel icons and owns twelve primary `QAction` objects for zoom, manual
  quarter-turns, preview acquisition, scan modes, deletion and preferences,
  plus the right-aligned About action. About is enabled in Ready regardless
  of scanner availability and uses the same modal interlock and deferred
  close path; it performs no acquisition. `updateControls()` remains the single
  source of their eligibility. The supplied SVG artwork and raster fallbacks
  are embedded through Qt resources. The right panel contains scan/output
  settings, conditional Cancel and save recovery. `updateControls()` shows
  Cancel only in Scanning, updates its label while cancellation is pending,
  and enables a window-local Esc shortcut only when the button is enabled.
  The compact directory chooser uses the
  same embedded SVG/PNG icon loader as the toolbar. The three mode labels share
  the Scan resolution (dpi) group title. The application icon is embedded and
  applied at startup by `Appearance`. No cached-view switches; the preview context menu offers full-area selection. `ActivitySpinner` is a 64-logical-pixel
  transparent child centered over the image, with 12 rounded segments and
  its own GUI-thread timer (83 ms interval, stopped while hidden). The timer
  requests only the small widget's repaint; it neither copies the image nor
  schedules a worker operation. The footer shows the operation name and
  received-row progress during acquisition.
  Operation errors use asynchronous modal dialogs.

## Concurrency and lifetime

All SANE calls are serialized on the worker thread except `sane_cancel`,
which is asynchronous under SANE 1.06 §4.3.11. Handle lifetime is guarded
against concurrent cancellation. A cancellation flag also covers queued
requests. While cancellation is pending, the GUI repeats the request at the
poll interval to cover the start boundary; no cancelled image is committed.
After EOF (or failure) the frontend calls `sane_cancel` as required by
SANE 1.06 §4.4. Shutdown waits asynchronously for work to finish and closes
the handle on the worker thread before the window exits. The main window
opens immediately with the selectable synthetic black platen at nominal
OpticBook 4800 bounds (215.9 × 297.18 mm rounded to SANE fixed point).
The worker opens SANE asynchronously. Until first successful opening,
`sessionOpened_` is false, `scannerAvailable_` is false and scan, preview
and toolbar Settings are disabled. Direct backend opening is retried approximately every
2.5 seconds, outside modal dialogs; there is no startup wait dialog. On
success actual SANE bounds replace the nominal display bounds if different,
and the latest selection is constrained to them. Scan resolution, crop and
output controls remain editable offline; toolbar Settings requires scanner
availability. Actual option support is checked before acquisition.
After opening, the existing attachment polling, disarm and idle policy
are unchanged. Other opening failures remain terminal after acknowledgment;
an error arriving during an offline dialog is deferred until it closes.
The controller emits an exit request only after SANE shutdown (nonzero for
terminal errors). The application does not rely on Qt's automatic last-window
exit. Before Qt starts any
threads, SIGINT, SIGTERM and SIGHUP are blocked and routed through a Linux
`signalfd` and `QSocketNotifier` to the existing deferred close path. This
keeps SANE cleanup on its owner thread and preserves the unsaved-page policy.
Before MainWindow exists, the same notifier dismisses either startup error
dialog; neither branch has a SANE session. The footer indicates deferred
closure while saving, returning, removing or rotating.
`beginDialog`/`endDialog` retain the shared modal interlock and track a
`QPointer<QDialog>` for explicit close. Rejecting a dialog runs its normal
completion path; staged changes and overwrite consent are not committed.
The queued Settings reservation has no dialog yet and observes the close flag.
Non-save errors during explicit exit are logged instead of opening another
modal; automatic terminal errors still require acknowledgment. A save failure
always retains the pending page until retry or explicit discard.
Forced termination (SIGKILL) and power loss cannot be intercepted.

The controller has stopping, ready, scanning, returning, saving,
save-failed, removing and rotating states. Stopping is terminal, not a
reconnectable offline state. Ready permits offline editing, independently of
scanner availability. No scan queue. Physical button sensors are
polled approximately every 220 ms while ready, with at most one queued poll.
The backend owns its endpoint caching, stale-event draining and HOME return.
The GUI suspends sensor polling while a dialog is active and discards any
in-flight result that overlapped the dialog, even if it arrives after dismissal.
On the current backend, a gap exceeding 3000 ms between successful sensor
refreshes triggers a stale-event drain. After a short dialog, sensor polling
therefore resumes no earlier than 3100 ms after completion of the last
requested sensor poll (a conservative bound); ordinary GUI commands and
presence/standby polling are not delayed. A press made before the drain may
need to be repeated. No new backend option or hardware command is required.
Polling-error logging and acknowledgment are tracked separately: a persistent
error first encountered during a dialog can be shown later, but identical
acknowledged errors remain suppressed until a successful sensor poll or a
different error. Presence-only success cannot establish sensor recovery.
After a cancelled or failed acquisition, a completed preview, successful save,
or explicit discard after save failure, the GUI enters Returning, querying
only `scan-busy` until false. The spinner remains visible throughout Scanning,
Saving and Returning, independently of the first live snapshot or EOF. A
successful return has no extra message: scan and file commands remain disabled,
while the image is visible and view navigation is available. On save failure,
the spinner stops while the user decides whether to retry or discard; either
choice resumes the existing interlock. A release indication is software worker
activity, not a direct HOME sensor reading. It then re-enables controls (or displays the
failure); status query failure closes the application after error acknowledgment
rather than re-enabling commands or reconnecting. Recoverable acquisition
errors retain the open session and preceding committed view. `scan-busy` is a software
activity indicator, not a health check. No extra scan or USB poll is issued.

### Standby and availability

Availability is orthogonal to the operation state. The same serialized
idle poll queries attachment identity via SANE, applies `StandbyPolicy`
and, only when present and listening, polls the four buttons. No direct
USB or new worker/thread/timer service. The policy uses steady-clock
timestamps and issues an arm request once after five minutes of observed
material inactivity. There is no live timer inspection: the remembered
successful arm is only a UI hint. The policy is unconditional with a
compatible backend; no user setting or preference-driven disarm. Admission
in the backend disarms before movement. Only DEVICE_BUSY (before material
changes) is retried: one arm retry after 30 s. Backend release and attachment
changes cancel stale retries. Non-busy refusals are terminal for that episode.
Automatic failures use a nonmodal footer notice and a warning log, not a
scan-error dialog. Software interactions and panel polling do not
reset the timestamp. Opening and a changed USB attachment request
explicit best-effort disarm. With standby-cold-init, exact cold HOME
can arm through stationary E1 without acquiring; the earlier
standby-audit backend may refuse cold arm until a scan.

While absent, the GUI shows a right-aligned notice in the same full-width
footer row as the left-aligned image metadata. Text remains single-line,
with elision and a full-text tooltip if space is limited. Probable standby
is indicated only when an arm was confirmed; USB absence alone does not
prove the cause, so the notice remains conditional.
Scan, preview and toolbar Settings require availability. Crop, output
controls, page navigation, rotation and removal retain the existing operation
and eligibility checks.
Button polling is suspended while absent and the backend handles residual
events on reattachment. No preview or scan is triggered by a wake during
an existing session. When closing normally, the worker checks presence and
software release before requesting idempotent arm;
it does not repeat a permanent arm refusal or accelerate an arm retry,
then closes SANE regardless of operation failure. Unsafe or unknown
controller states remain subject to the backend's refusal. No host wake
operation is attempted.
Crop coordinates are persisted on mouse release, independently of other
settings. The frontend shares a 12.7 mm minimum for both crop dimensions
across mouse editing, preference restoration and SANE request validation.
An intersecting undersized stored crop is expanded in place where possible,
then shifted inside the platen; an empty intersection defaults to full area.
Startup shows the synthetic black platen without acquiring; explicit and
Settings-triggered full-platen previews preserve the selection. Only
real acquired pixels populate rawPreview_. The platen context action selects the entire platen and
persists the crop without acquiring pixels. Failed or cancelled previews
leave the previous selection and source intact. The preview footer shows
live selection dimensions; final pages show file metadata. Preview always
uses automatic fit, including on resize. `ImageView` rejects navigation in
crop mode (including direct zoom calls, wheel and all pan gestures);
`MainWindow::updateControls()` disables the four navigation actions without
blocking ready-state crop edits. In page mode, two child `QScrollBar` widgets
share the existing image transform. `updateViewport()` resolves bar visibility
on both axes (including space consumed by the other bar); `syncScrollBars()`
clamps offsets and updates ranges, page steps and values with signals blocked.
The paint path clips to the drawable area and retains visible-source rendering;
no extra image buffer is introduced. Transient acquisition hides the bars
without changing the cached page transform. Text changes are coalesced.
Directory discovery runs on the worker.
The GUI ignores poll results when its state no longer permits a new action,
including while a folder, preferences or error dialog is open.
A per-user lock prevents concurrent instances of this application.

## Images and files

The frame reader compares dimensions with the configured SANE parameters
and validates stride, total byte count and EOF.
It reads into one aligned, owned buffer and transfers that buffer to QImage.
RGB888 and Gray8 avoid four-byte RGB expansion; mono1 remains packed.
An optional synchronous row observer runs on the acquisition thread, only
with completed rows and no reference escaping that call. The worker may
modify only the newly completed row before publication; row padding and
layout are unchanged. `LiveImage`
creates a display-only RGB32 sample, at most 1200 pixels on either axis;
unreceived rows are neutral gray. It samples each destination row once.
The worker publishes immutable oriented snapshots no more often than every 100 ms
with one queued snapshot outstanding (GUI acknowledgment is atomic and
nonblocking). The GUI never reads the mutable full-resolution frame. A slow
GUI drops intermediate updates rather than blocking the worker. No full-frame
copy is made for progressive display; bounded thumbnail copies and rotations
may occur. Final and live orientation use the same resolved angle, computed once from
the prepared page number and policy;
preview always stays in scanner orientation. The complete frame still requires
exact byte count and explicit EOF. The temporary fitted view is separate from
the prior cached image, crop and zoom/pan state. On failure/cancellation it
is cleared, restoring the cached view; on success the complete oriented image
is displayed, then committed as last page only after successful saving.
Progress is based on delivered rows (0–99% before EOF), not carriage position.
Alternating 180° rotation swaps pixels in place; 90° rotation can allocate
another image. ImageView holds the displayed image. MainWindow retains the original RGB8
full-platen preview while displayed (100 dpi, approximately 3 MB of pixels).
For progressive preview, the worker applies the committed Color ToneCurve only
to sampled display pixels, leaving the raw frame and the unreceived-row placeholder
unchanged. A separate corrected image is generated from the raw frame on completion.
Settings uses the same immutable source,
sampling the current crop at at most 200 × 220 pixels for each comparison;
for grayscale the green channel approximates the hardware grayscale. These
small samples and the bounded 100-dpi preview correction run on the GUI thread.
On OK, only a currently displayed preview is refreshed from the original; a
saved page remains unchanged. No corrections accumulate across edits. The same
ToneCurve handles comparisons, the completed preview and final acquisitions. The 1–2 December image
studies support retaining these independent manual corrections in the frontend;
no proprietary tonal mapping or smoothing is required. Adaptive B&W
thresholding belongs exclusively to the backend. The GUI stores its desired
method independently of the manual threshold and of backend capability;
older drivers use manual without losing the desired method. Both choices
are snapshotted with each request, including physical-button scans. There is
no duplicate GUI kernel or adaptive preview. The raw preview is discarded when
switching to the page view. The last saved page is retained for rotation and the existing
save-discard fallback. The previous view remains available during acquisition
for cancellation and error recovery. High-resolution memory and redraw performance
must be checked on the target hardware.

Before each final acquisition, the worker collects occupied positive numbers
for the exact destination folder, prefix and selected format into a set, then
selects the smallest missing number starting at one. Matching directory entries
are counted regardless of number width or extension case, including JPEG and
TIFF aliases. Sparse or oversized numbers do not hide lower gaps. No counter
is persisted; external deletions between acquisitions are discovered automatically.
Automatic numbering uses a minimum width of four digits; disabling it uses
the literal name and the format extension. The GUI validates and confirms
an existing regular destination before queuing a scan. The worker checks
the destination again, including a best-effort write/search permission check
and a filesystem lookup of the final name; a new destination is still
published without replacement. This does not reserve the destination.
An approved replacement uses the existing atomic replacement path and preserves
permission bits. No inode identity guarantee is added to the dedicated-folder
policy. Alternating rotation is disabled without a page number. Save retries
retain the prepared path, orientation and encoding settings. If the approved
target is observed missing during replacement, the worker reports the
failure and revokes approval; subsequent retries cannot replace a new entry.

The writer encodes into a short, independent temporary name in the destination
directory. Unbuffered encoding preserves the first write failure and device
diagnostic even if the encoder reports a generic error. It flushes and
synchronizes the file, and publishes with Linux `renameat2(RENAME_NOREPLACE)` or a
hard-link fallback. Either primitive rejects a concurrently created target.
If neither is supported, saving fails rather than using an unsafe rename.
The temporary file is cleaned up on ordinary failures. This is atomic
publication, not a full power-loss recovery journal. The file and directory
are synchronized; failure to sync the directory after publication produces
a warning rather than a retry (the file is already committed). New file mode
is 0666 masked by the startup umask; rotation preserves existing mode bits.
TIFF uses the persisted Qt compression choice (0 = none, 1 = LZW). The
modal format settings are independent of the raw preview and staged until OK.
JPEG quality uses the same slider/spin-box layout as the tonal controls.
The TIFF checkbox maps directly onto the existing 0/1 compression setting.

Manual rotation keeps the original page in memory until the rotated image has
been encoded and published. The worker retains the path, format, JPEG quality and TIFF compression
of the eligible saved file. The output directory is dedicated to the scanning
session; deletion and rotation operate on this recorded path without comparing
inode, timestamp or contents. Non-regular targets are refused; a missing
rotation target is refused, while a missing deletion target is already removed.
Replacement is atomic and encoded from the cached acquisition, including for
JPEG, so repeated rotations do not accumulate JPEG recompression losses. The
number and automatic rotation settings do not change. External deletion between
scans is supported; replacing or editing the eligible file during a session is
not supported. A modified or replaced regular file at the eligible path can
be deleted or overwritten by these explicit commands.
