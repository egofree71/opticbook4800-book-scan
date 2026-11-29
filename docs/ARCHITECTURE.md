# Architecture

C++17, Qt 6 Widgets, CMake, libsane. There is no KDE dependency and no
hardware-specific USB access in the frontend. The installed backend owns
all hardware operations and scanner recovery.

## Components

- `src/sane/Scanner`: a single SANE session. Device discovery restricted to
  `opticbook4800`, options resolved by name, typed access, single-frame RGB8,
  Gray8 and packed MSB-first mono1 decoding. The platen bounds come from
  the option descriptors. Preview is a full-platen Color 100 dpi request;
  each scan reapplies its explicit mode, geometry and resolution. Unexpected
  option adjustments or frame layouts fail explicitly.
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
  display coordinates and millimeters. The window uses the platen portrait
  ratio for its initial viewport, and stores subsequent user geometry and
  splitter position. Preferences stage infrequently used settings until OK.
  View controls sit in the right panel. A centered child-widget overlay
  displays indeterminate activity without replacing the image; operation
  errors use asynchronous modal dialogs.

## Concurrency and lifetime

All SANE calls are serialized on the worker thread except `sane_cancel`,
which is asynchronous under SANE 1.06 §4.3.11. Handle lifetime is guarded
against concurrent cancellation. A cancellation flag also covers queued
requests. While cancellation is pending, the GUI repeats the request at the
poll interval to cover the start boundary; no cancelled image is committed.
After EOF (or failure) the frontend calls `sane_cancel` as required by
SANE 1.06 §4.4. Shutdown waits asynchronously for work to finish and closes
the handle on the worker thread before the window exits.

The controller has disconnected, connecting, ready, scanning, returning, saving,
save-failed, removing and rotating states. No scan queue. Physical button sensors are
polled approximately every 220 ms while ready, with at most one queued poll.
The backend owns its endpoint caching, stale-event draining and HOME return.
After a cancelled or failed acquisition, the GUI enters Returning, querying
only `scan-busy` until false. It then re-enables controls (or displays the
failure); status query failure requires reconnection. `scan-busy` is a software
activity indicator, not a health check. No extra scan or USB poll is issued.
Crop coordinates are persisted on mouse release, independently of other
settings; text changes are coalesced. Directory discovery runs on the worker.
The GUI ignores poll results when its state no longer permits a new action,
including while a folder, preferences or error dialog is open.
A per-user lock prevents concurrent instances of this application.

## Images and files

The frame reader compares dimensions with the configured SANE parameters
and validates stride, total byte count and EOF.
It reads into one aligned, owned buffer and transfers that buffer to QImage.
RGB888 and Gray8 avoid four-byte RGB expansion; mono1 remains packed.
Alternating 180° rotation swaps pixels in place; 90° rotation can allocate
another image. The previous page and a small preview may remain in memory
while a new page is acquired. High-resolution memory and redraw performance
must be checked on the target hardware.

The writer encodes into a temporary file in the destination directory,
flushes it, and publishes with Linux `renameat2(RENAME_NOREPLACE)` or a
hard-link fallback. Either primitive rejects a concurrently created target.
If neither is supported, saving fails rather than using an unsafe rename.
The temporary file is cleaned up on ordinary failures. This is atomic
publication, not a full power-loss recovery journal. The file and directory
are synchronized; failure to sync the directory after publication produces
a warning rather than a retry (the file is already committed). New file mode
is 0666 masked by the startup umask; rotation preserves existing mode bits.
TIFF uses LZW compression.

Manual rotation keeps the original page in memory until the rotated image has
been encoded and published. The worker retains the identity (device, inode,
size, modification timestamp), format and quality of the saved file. It checks
the target before encoding and again before atomic replacement; a missing,
changed or replaced target is refused. This is not a compare-and-swap filesystem
operation: concurrent external edits of that file during replacement are not
supported. The replacement is encoded from the cached acquisition, including
for JPEG, so repeated rotations do not accumulate JPEG recompression losses.
The number and automatic rotation settings do not change. Deletion checks
the same file identity before unlinking; neither operation supports concurrent
external edits.
