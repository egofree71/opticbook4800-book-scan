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
  each scan reapplies its explicit mode, geometry and resolution. Binary mode
  selects the advertised `Lineart` name or the legacy `Black & White` name;
  the UI and stored mode remain independent of the SANE string. The worker
  reports adaptive B&W capability at opening, including when its Boolean
  descriptor is inactive in Color mode. For every binary scan, set mode first,
  then the optional `adaptive-threshold` Boolean and finally `threshold` only
  if manual is effective. Option absence permits manual fallback; a malformed
  descriptor or failed write is an error. Color and preview never set binary
  options. Unexpected option adjustments or frame layouts fail explicitly.
  The backend standby capability uses the size-zero SANE BUTTON actions
  `standby-arm` and `standby-disarm` (SET with a null value), with no GET, and
  read-only `scanner-connection` (zero means absent). Older backends fall
  back to open-handle behavior (no periodic SANE discovery)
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
  `Page` also provides regular-file checks and bounded decoding for
  startup restoration.
- `src/ui/Worker`: owns Scanner on a QThread; performs acquisition, rotation,
  saving, manual rotation and deletion off the graphical thread.
- `src/ui/MainWindow`: GUI-thread session controller. Serializes work, coordinates
  user commands and physical buttons, owns QSettings and the operation state.
  It creates and tracks each dialog, authorizes its opening, commits accepted
  values and refreshes the main window. The dialog content components below do
  not access its state, worker or persistent settings.
- `src/ui/ImageView` paints a QImage directly and maps the selection between
  display coordinates and millimeters. `LiveImage` builds the bounded
  progressive snapshot and provides the shared corrected copy of a complete
  preview. At startup MainWindow supplies a
  black synthetic QImage with the 100-dpi geometry to the same ImageView
  selection path; rawPreview_ remains null until a real scan, and
  platenDisplayed_ indicates either kind of platen. The window uses the platen portrait
  ratio for its initial viewport, and stores subsequent user geometry and
  splitter position. The two main forms share a font-dependent label width.
- `src/ui/SettingsDialog` builds the content of the tracked QDialog from
  a snapshot of tone/threshold settings, adaptive capability and the real
  preview (if available), including physical crop/bounds. Its private
  TonePage creates the bounded comparison views and edits only local values.
  The Settings dialog uses a QListWidget category selector and
  QStackedWidget pages, keeping all edits local until OK. Switching pages
  preserves pending edits; global Restore Defaults is also staged. A Settings
  request without a currently displayed real platen preview starts the existing
  serialized preview workflow, even after a final scan, then opens the modal
  dialog after backend release. A recoverable
  failure, cancellation or detected scanner absence opens Settings without a sample (after acknowledgment
  of any error); shutdown takes precedence over the deferred dialog.
- `src/ui/FormatSettingsDialog` stages the current encoder's JPEG quality or
  TIFF compression in the caller's dialog; `src/ui/AboutDialog` populates the
  project information, license, links and close button. Settings and Format
  execute on the stack; About is parent-owned and opened asynchronously with
  delete-on-close. MainWindow retains all interlock and completion handling.
- The main window owns the fixed top `QToolBar` and right-hand command
  controls. The toolbar uses 40-logical-pixel icons and owns twelve primary `QAction` objects for zoom, manual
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
  the Scan resolution (dpi) group title. `Appearance` applies the embedded
  theme and application icon at startup, registers the toolbar resources
  and shares the SVG/PNG fallback and dialog slider/value controls.
  No cached-view switches; the preview context menu offers full-area selection. `ActivitySpinner` is a 64-logical-pixel
  transparent child centered over the image, with 12 rounded segments and
  its own GUI-thread timer (83 ms interval, stopped while hidden). The timer
  requests only the small widget's repaint; it neither copies the image nor
  schedules a worker operation. `FooterLabel` handles single-line elision,
  hover text and unclipped descenders; MainWindow provides the operation name and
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
If the saved series matches, the worker first restores the one recorded page
asynchronously; otherwise the platen remains. The worker then opens SANE
asynchronously. Until first successful opening,
`sessionOpened_` is false, `scannerAvailable_` is false and scan, preview
and toolbar Settings are disabled. Direct backend opening is retried approximately every
2.5 seconds, outside modal dialogs; there is no startup wait dialog. On
success actual SANE bounds replace the nominal display bounds if different,
and the latest selection is constrained to them. Scan resolution, crop and
output controls remain editable offline once any startup restoration has
settled; toolbar Settings requires scanner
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

### Operation state and command eligibility

The eight exclusive states are owned by MainWindow on the GUI thread;
`updateControls()` is the source of widget eligibility and operation entry
points recheck their guards. The table lists session-changing commands, not
every detail of the view. A dialog or a close request disables ordinary
Ready commands even when the base state remains Ready.

| State | Session-changing commands | Worker and transition |
| --- | --- | --- |
| Restoring | None; defer close until completion. | Decode the single matching saved page, then Ready and normal scanner opening. |
| Ready | Resolution/output/crop editing, folder/About and JPEG/TIFF settings for the selected format; scan, Preview and Image settings only when available; delete eligible page, rotate only if its page view is shown. | Idle presence/standby and eligible sensor polling; startup retries before the first opening. |
| Scanning | Cancel/Esc once, until cancellation or close is requested. | Prepare destination, acquire and deliver progress. Complete preview or failure/cancel enters Returning; complete final frame enters Saving. |
| Saving | None; no cancellation of publication. | Commit enters Returning; failure retains pending pixels in SaveFailed. |
| SaveFailed | Retry the frozen acquisition or explicitly discard (after error dialog). No new scan or file command. | Retry enters Saving, discard enters Returning; presence-only idle polls may continue. |
| Returning | None. | Query scan-busy until false, then optional cycle outcome and Ready; status-read failure enters Stopping. |
| Removing | None. | Delete the eligible file, then Ready; update the view only on success. |
| Rotating | None. | Replace the eligible file from cached pixels, then Ready; update the view only on success. |
| Stopping | None. | Terminal opening/status failure; acknowledge and shut down; never reopen. |

View navigation is separately derived from a cached page and interaction
eligibility. It is suspended in Scanning, Saving and interrupted Returning;
preview mode always fits and never permits zoom or pan. Crop editing and
the full-area action require Ready without a modal/close interlock. The
spinner covers active work and shutdown, but not the decision in SaveFailed.

### Orthogonal flags and dialog lifecycle

| Flags | Invariant |
| --- | --- |
| `sessionOpened_`, `scannerAvailable_` | First opening and current presence are distinct. Missing presence does not invalidate page/file commands. |
| `modalOpen_`, `activeDialog_` | Set by beginDialog before populating the extracted content; QPointer tracks the real dialog. endDialog clears the interlock before applying accepted values or servicing close. |
| `settingsAfterPreview_` | Request at most one automatic preview; once Ready and no error dialog remains, reserve the modal interlock with no dialog pointer, then open via a zero-delay queued callback. A close request wins. |
| `closing_`, `explicitClose_`, `shutdownStarted_`, `shutdownComplete_` | Defer close during work; explicit exit rejects active dialogs and suppresses new non-save warnings. Only Ready/Stopping queues shutdown, exactly once; only worker completion permits the final close event. SaveFailed requires retry or discard. |
| `previewRequest_`, `cancelRequested_`, `interruptedReturn_`, `returnError_` | Distinguish preview and final result; late cancellation discards pixels, repeats across sane_start and defers errors until backend release. Interrupted return locks navigation. |
| `pollPending_`, `panelPollPending_`, `discardPanelResult_` | At most one queued open/idle/busy poll; distinguish sensor polling from presence. Mark overlapping sensor results obsolete when opening a dialog. |
| `panelContinuityLost_`, `lastPanelPoll_` | Require the stale-event drain before listening again after a dialog; time the gap from completion of the last requested sensor poll. |
| `lastPollError_`, `pollErrorShown_` | Log once per error episode and acknowledge separately; presence-only success cannot clear a sensor error. |
| `lastPageEligible_`, `platenDisplayed_`, `page_`, `pending_`, `rawPreview_` | GUI eligibility, committed view and unsaved pixels are separate; worker owns the eligible path. Output-sequence changes invalidate eligibility, not necessarily the displayed page. |
| `applyingSettings_` | Suppress persistence and output invalidation while restoring the complete settings snapshot. |

MainWindow creates dialogs with itself as parent. Settings, Format, folder
selection and overwrite confirmation retain their synchronous `exec()`;
About and operation warnings retain asynchronous `open()`. A queued Settings
reservation is not itself a dialog; close during that reservation prevents
its opening. The extracted components neither call these entry points nor
apply edits. No scan queue. Physical button sensors are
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
only software status: `scan-busy` until false, then optional `last-cycle-failed`.
The spinner remains visible throughout Scanning,
Saving and Returning, independently of the first live snapshot or EOF. A
successful return has no extra message: scan and file commands remain disabled,
while the image is visible and view navigation is available. On save failure,
the spinner stops while the user decides whether to retry or discard; either
choice resumes the existing interlock. A release indication is software worker
activity, not a direct HOME sensor reading. It then re-enables controls (or displays the
failure); status query failure closes the application after error acknowledgment
rather than re-enabling commands or reconnecting. Recoverable acquisition
errors retain the open session and preceding committed view. `scan-busy` is a software
activity indicator, not a health check. A failed completed cycle can be
reported even after successful EOF and page publication, without invalidating
the page; the idle policy does not arm after that error. Ordinary cancellation
is not a failed cycle. Backends without the optional status retain the previous
behavior. No extra scan or USB poll is issued.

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
explicit best-effort disarm. The current backend can arm from recognized cold HOME without acquiring;
older standby-capable backends may refuse cold arm until a scan.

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
Startup shows the synthetic black platen or the verified saved page without
acquiring; explicit and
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
ToneCurve handles comparisons, the completed preview and final acquisitions. Independent reference comparisons support the manual correction scales;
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
permission bits. Fresh and restored pages use the same dedicated-folder policy.
Alternating rotation is disabled without a page number. Save retries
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
been encoded and published. The worker retains the path and format of the eligible saved file. Manual
rotation uses the current JPEG quality or TIFF compression, passed by the GUI
when the rotation is requested, for fresh and restored pages alike. Both use the path-based
policy: non-regular targets and missing rotation targets are refused, while
an already absent deletion target is removed logically. Replacement is atomic
and encoded from cached pixels, avoiding repeated decode/re-encode during a
session. The number and automatic rotation settings do not change. Do not edit
or replace eligible files externally while the application is open.

### Startup session restoration

After publication, Worker sends MainWindow one `lastSavedPage` QVariantMap
for QSettings. It contains the absolute file and directory paths, prefix,
format and accepted physical scan rectangle (before image rotation). The path
identifies the page; filesystem metadata is deliberately not persisted.
The accepted scan request is frozen on successful acquisition and kept through
save retries; Scanner rejects backend-adjusted options and reapplies the same
SANE fixed-point conversion. Preview and later crop edits never change this
record. MainWindow synchronizes current preferences and the record after each
successful save, including publication with a directory-sync warning. Successful
deletion clears the record. Rotation does not change the record.
No counter or prior-page list is persisted. A settings write error is logged;
there is no cross-file transaction or recovery journal.

At construction, the GUI restores its normal settings and nominal crop, then
compares the output triplet with the record. A matching valid crop queues one
worker decode in `Restoring`, disabling commands but leaving the event loop
responsive. The reader opens the recorded path without following a final-component
symlink and checks that the open descriptor refers to a regular file. External
retouches between sessions and filesystem metadata changes do not prevent
restoration; obsolete identity and encoder fields are ignored and removed on
success. An already current record is not re-emitted. The decode is limited to
600 MiB at four bytes per pixel and 20,000 pixels per dimension; the Qt reader
allocation limit is raised to accommodate full-platen 1200-dpi images. The
image is passed by implicit sharing to the GUI; no separate full-resolution
preview is made. Decoder scratch allocations and total process memory are not
bounded by the image limit. Full-platen startup and rotation memory measurements
are recorded in PROJECT_STATE.md. On success, Worker establishes the eligible
target, MainWindow restores the acquisition crop and ordinary Page view.
On failure it retains the normal platen/crop;
a failed decode of an existing file logs a warning without a dialog.
Scanner opening follows this one startup operation; neither branch scans.
Changing output during the session invalidates the worker target but does not
replace the display or record. Actual scanner bounds still constrain the crop.

Both fresh and restored targets use the existing regular-file checks before
unlink or replacement. Rotation uses cached pixels, not a new disk decode.
The application does not monitor external changes; edits while it is open can
be overwritten by rotation. These checks are not a security boundary against
concurrent external file operations.
Restored JPEGs necessarily start from decoded disk pixels; no additional JPEG
loss occurs merely on opening, but manual rotation re-encodes those pixels.
The original in-memory uncompressed acquisition cannot be recovered after exit.
