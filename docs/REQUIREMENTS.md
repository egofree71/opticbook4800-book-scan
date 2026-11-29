# Functional requirements

## Scope

Scan books efficiently on the OpticBook 4800. Book Pavilion is an ergonomic
reference, not a clone target. Only individual image files are produced.
No gallery, multipage documents, PDF, OCR, email, automatic cropping,
deskew, multiselection or image enhancement in the first version.
Post-processing is left to external applications such as ScanTailor.

## Workflow

- Open the scanner without automatically acquiring an image. A failed open
  permits an explicit connection retry.
- Expose independent 100–1200 dpi resolutions for color, grayscale and
  black-and-white, plus the backend's 0–255 binary threshold. Provide
  common resolution presets and allow entering any integer within that range.
- Preview explicitly: color, 100 dpi, full platen, no file and no number
  consumed. Keep one movable/resizable rectangle in scanner coordinates,
  including across new previews and restarts. The user may reset it to the
  full platen. Return to cached preview or the last page without scanning
  again, using clearly marked view controls.
- Each manual or physical mode button acquires the selected area using its
  own resolution. The last acquired page is displayed after successful saving.
- Optimize the initial window and viewport for a portrait full-platen image.
  Fit landscape images inside the same viewport without widening the window.
  Keep manual window resizing and remember the window and splitter geometry.
- Zoom and pan in both views. The preview remains unrotated, independent of
  output rotation. No scan or processing is triggered by adjusting settings.
- Output settings: existing destination directory, prefix, minimum number
  width, next number, PNG/JPEG/optional TIFF, JPEG quality, rotation.
  Keep the number width, JPEG quality and binary threshold in Preferences;
  apply changes only on acceptance, and provide a restore-defaults action.
  No acquisition or button-triggered action while the dialog is open.
- On startup and when folder, prefix, number width or format changes, discover
  the highest existing numeric suffix for the exact prefix across PNG, JPEG
  and TIFF extensions (case-insensitive) and number widths. Start at one if
  there are no matches. Allow manual override for filling a gap. Do not reuse
  gaps automatically or silently renumber at acquisition time.
- Rotation options: none, clockwise 90°, counterclockwise 90°, 180° for even
  or odd output numbers. Alternating rotation follows the actual file number,
  not a separate toggle. Changing the rotation affects future acquisitions.
- Manual rotations of 90° left/right or 180° apply only to the last saved
  page eligible in the current sequence, when its page view is active.
  Update that file atomically using the cached acquired pixels; preserve the
  next number, original encoding settings and automatic rotation policy.
  Leave the preview and scanner crop unchanged. Refuse externally modified
  or replaced files; retain the previous image and file on ordinary errors.
  Concurrent external edits are unsupported.
- Never overwrite an existing file when publishing a new acquisition. Manual
  rotation is an explicit replacement of the eligible page only. Advance the number only after successful
  file publication. An acquisition cancellation or failure consumes no number.
- Delete (physical or GUI) permanently removes the last successfully saved
  eligible page, clears its display, and restores that page's number only on
  successful removal. The next scan uses the same orientation if the rotation
  setting has not changed. Preserve the crop and scan settings.
- Initial implementation: only the most recent file from the current output
  sequence and running session is eligible for deletion. Changing the folder,
  prefix, digit count, format or next number clears that target. Do not infer
  deletion targets from existing files in a directory or after restart.
- Save failure: retain the oriented image in memory, block new acquisitions,
  offer retry at the same path or explicit discard. No number is consumed.
- Store output, rotation, crop, acquisition settings and window geometry
  using QSettings. Start with PNG and 300 dpi per mode; derive the next number
  from the files rather than persisting a stale global counter.

The interface is initially in English. Localization, additional image
adjustments and multi-level undo are not
part of this version. These can be revisited after physical usage feedback.
