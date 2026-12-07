# Functional requirements

## Scope

Scan books efficiently on the OpticBook 4800. Book Pavilion is an ergonomic
reference, not a clone target. Only individual image files are produced.
No gallery, multipage documents, PDF, OCR, email, automatic cropping,
deskew or multiselection. Only manual tonal adjustments are included for
color and grayscale; broader post-processing is left to external applications
such as ScanTailor.

The backend provides adaptive B&W thresholding; the frontend selects the
method without processing binary pixels. Automatic levels,
bleed-through reduction and advanced B&W preview are deferred and are not
first-release requirements. Do not add a separate B&W brightness control.

## Workflow

- At startup, show the black full-platen surface with the restored editable crop,
  then restore the last saved page if its record matches the current absolute
  output folder, prefix and format and the file is a decodable regular image.
  Load only this one image off the GUI thread, with no new acquisition or directory
  search. Restore its accepted physical acquisition crop, not the last edited
  preview crop. Allow the usual page controls even without a scanner. Otherwise
  retain the normal black platen and stored crop. Open the dedicated SANE backend directly
  in the worker, without enumerating unrelated backends; retry absence without
  a modal prompt. Disable acquisition
  and toolbar Settings until opening succeeds, while keeping selection, scan
  resolution and output controls available. Use nominal platen bounds until the actual SANE bounds are known.
  Genuine opening or compatibility errors remain terminal after acknowledgment.
  There is no manual connection or reconnection control.
- Keep the session open after a recoverable acquisition error, including a
  scanner switched off at rest. Allow scanning after power-on without losing
  the crop, settings or preceding committed view. If backend activity cannot be verified
  after any acquisition, show an error and close the application;
  restart only when the scanner is safe to use.
- Expose independent 100–1200 dpi resolutions for color, grayscale and
  black-and-white, plus the backend's automatic/manual binary threshold. Provide
  presets of 100, 200, 300 and 600 dpi and allow entering any integer
  within the full supported range.
- Preview on explicit request or automatically when Settings needs a real
  preview: color, 100 dpi, full platen, no file and no number consumed. All
  previews preserve the single movable/resizable rectangle. Each dimension is at least 12.7 mm (half an
  inch), independent of preview size or scan resolution. Enlarge an undersized
  stored rectangle just enough to meet the minimum, shifting it inside the
  platen if needed. Preserve the selection in scanner coordinates
  between final scans and restarts; an interrupted preview preserves the old
  selection and display. Acquire a new preview to edit the crop after a final scan.
  No cached-view switches. Provide a platen context action (including the
  initial black surface) to select the
  entire platen without acquiring a new image.
- Each manual or physical mode button acquires the selected area using its
  own resolution. Display incoming pixels during acquisition, for both preview
  and final scans, in fit mode and final orientation. Never publish a partial
  frame. The last acquired page is committed after successful saving. Restore
  the previous cached view on cancellation or acquisition failure.
- Optimize the initial window and viewport for a portrait full-platen image.
  Fit landscape images inside the same viewport without widening the window.
  Keep manual window resizing and remember the window and splitter geometry.
- Keep the twelve primary actions in a top icon toolbar: zoom in/out, fit,
  actual size, two manual quarter-turns, preview, three scan modes, deletion
  and Image settings. Add a right-aligned About action, available in Ready
  even offline, with the application icon, version, author, copyright, license, contact email
  and public project/technology links.
  Use tooltips and preserve the existing command interlocks. Keep scan/output
  settings, cancellation and save recovery in the right panel. Show Cancel scan
  only during acquisition, including preview and preparation. Esc invokes the
  same cancellation when enabled; show disabled Cancelling… until the
  acquisition result arrives. Hide the button during saving and backend
  release. Label the
  three resolution controls Color, Grayscale and Black and white under a
  shared Scan resolution (dpi) heading. Align both main forms, widen the
  panel without sacrificing preview space where possible, and align the
  footer text with the visible first toolbar icon. Match the footer
  typography and colour to the right-panel labels. Use a recognizable scanner icon for
  the application window and desktop launcher.
- Zoom and pan only in page view. Disable all four zoom actions in preview
  and empty views. The preview always fits the entire platen, with no wheel
  zoom or image panning; left drag edits the selection. The preview remains
  unrotated, independent of output rotation. In page view, provide scroll bars
  only on overflowing axes, synchronized with zoom and mouse panning. Clamp
  panning to the image bounds and center any axis that fits. Hide scroll bars
  for Fit, preview, empty and transient acquisition views. Editing preferences never triggers an additional scan or changes an already
  acquired page; opening Settings may acquire the preview described below.
- Output settings: existing destination directory, prefix or literal filename,
  optional automatic numbering (four digits minimum), PNG/JPEG/optional TIFF, rotation. The destination
  chooser uses a compact, accessible folder icon beside the editable path.
  A gear beside Format opens a modal for JPEG quality (linked slider and percentage field, 95% default) or
  TIFF compression (lossless LZW checkbox, checked by default); disable it for PNG.
  These settings must not request a preview. Keep the binary threshold mode
  in Black and white. Use two vertically arranged,
  mutually exclusive radio buttons, Automatic and Manual. Automatic is the
  default when supported and is disabled when the backend lacks the option. Manual has a synchronized slider and numeric field
  (0–255, default 129); disable both in automatic mode without losing the value.
  Discover the optional backend capability by name, retain the desired method
  and provide manual fallback when absent. Preserve legacy stored values,
  retaining manual mode for legacy non-default thresholds. Restore Defaults
  resets the threshold and, with a supporting backend, selects automatic.
  Color and Grayscale have independent
  gamma (0.01–4.00, hundredths), brightness and contrast (-100–100); Color also has
  saturation (-100–100). Use compatible adjustment scales and defaults:
  Color 1.20 / +15 / +35 / 0, Grayscale 2.00 / 0 / 0. Gamma 1.00 and all
  other adjustments 0 preserve the input exactly. Reset only legacy tonal
  preferences silently once because their semantics changed; retain
  subsequent settings. No automatic levels or smoothing.
  Apply adjustments to final acquisitions before progressive display and saving,
  never to binary output. Apply committed Color adjustments to received pixels of
  the progressive full-platen preview and to the completed image. Keep its uncorrected
  source in memory; Settings uses a small sample of that source and the current
  crop, with grayscale approximated by the green channel. Reuse only the
  currently displayed platen preview. Toolbar Settings is available only
  while the scanner is available. If a saved page or empty view is displayed,
  opening Settings requests a fresh full-platen Color preview through the main
  window, preserving the existing crop, and opens the dialog only after backend
  release. On cancellation or recoverable failure (after error acknowledgment),
  allow Settings without a sample. No separate Settings preview action or
  persisted preview source. The Settings dialog shows a category list on
  the left and the selected page on the right, without repeated headings.
  Keep form labels on one line with a shared field alignment and comfortable
  horizontal spacing, without shifting the threshold controls when switching modes.
  The tonal comparison displays only the Original and Adjusted captions when
  a sample is available, or an acquisition hint otherwise. Its panel fills the
  remaining height and aligns with the bottom of the category list on both tonal
  pages, including when the dialog is resized. Apply changes only on
  acceptance, and provide a global restore-defaults action. Acceptance refreshes
  a currently displayed platen preview from its uncorrected source without a
  new acquisition; Cancel leaves committed adjustments unchanged. A saved page and its file must never be reprocessed; a successful automatic
  preview replaces the displayed page without changing the saved file.
  No acquisition or button-triggered action while the dialog is open.
  Discard retained panel presses and results from in-flight polling that
  overlaps any modal dialog before accepting new button-triggered actions.
- Before each final acquisition, discover
  the lowest unoccupied positive number for the exact prefix and selected format
  across number widths and extension case. PNG, JPEG and TIFF have independent
  sequences; jpg/jpeg and tif/tiff are equivalent. Start at one if there are
  no matches for that format. Switching back resumes its sequence. No manual
  override, next-number field or next-file label. Fill gaps in ascending order,
  including gaps created by external deletion between scans. The selected number is fixed for
  the acquisition and any save retry. When numbering is disabled, use the
  literal name and selected extension, require approval before replacing an
  existing regular file, and do not apply even/odd rotation.
- Rotation options: none, clockwise 90°, counterclockwise 90°, 180° for even
  or odd output numbers. Alternating rotation follows the actual file number,
  not a separate toggle. Persist the policy across restarts; rediscover the actual
  number before each scan. Changing the rotation affects future acquisitions.
- Manual rotations of 90° left/right (two quarter-turns for 180°) apply only to the last saved
  page eligible in the current sequence, when its page view is active.
  Update that file atomically using the cached acquired pixels; preserve the
  next number, file format and automatic rotation policy. Use the current
  JPEG quality or TIFF compression for both fresh and restored pages.
  Leave the scanner crop unchanged. Retain the previous image and
  file on ordinary errors. Treat the output directory as dedicated to the
  scanning session; external deletion between scans and retouching between
  application sessions are supported. Both fresh and restored pages use the
  recorded path and cached pixels. Refuse non-regular targets and missing
  rotation targets. Do not edit the eligible file externally while the
  application is open; rotation can overwrite such edits.
- Never overwrite an existing file in numbered mode. In literal-name mode,
  replace only an explicitly approved regular file, after a complete successful
  acquisition and encoding. If the approved target is observed missing during
  publication, revoke the approval and allow only a no-replace retry.
  Manual rotation is an explicit replacement of the
  eligible page only. An acquisition cancellation or failure consumes no number.
- Delete (physical or GUI) permanently removes the last successfully saved
  eligible page by its recorded path (even while a preview is displayed) and clears
  the display and resume record only on successful removal (including an already
  absent target, whether freshly acquired or restored).
  Preserve eligibility for genuine removal failures. The next
  scan rediscovers the lowest free number in the selected format, reusing the
  deleted number unless a lower gap exists. Rotation follows the actual number. Preserve the crop and scan settings.
- Only the most recent file from the current output sequence and running session,
  including the single verified page restored at startup, is eligible for deletion.
  Changing the folder, prefix, numbering or format clears that target without
  automatically switching the image. Do not infer deletion targets from directory
  contents. Persist one coherent last-save record after successful publication,
  including the absolute path, series and physical crop. Rotation leaves it unchanged. Failed or
  cancelled acquisitions and failed saves do not change it. Successful removal
  clears it. No projects, history, new controls or backend changes.
- Check destination access and the prepared filename before final acquisition,
  as a best-effort check without reserving the path. Save failure: retain the
  oriented image in memory, block new acquisitions, report the observed cause,
  offer retry at the same path or explicit discard. No number is consumed.
- Keep zoom and manual rotation controls in the toolbar.
  The idle footer shows live selection dimensions in millimeters for a preview,
  or image metadata (literal filename, mode, pixel dimensions, DPI and file size) for a saved page; during acquisition show the operation
  name, literal filename when known, and received-row progress. Display sizes
  in decimal KB below 1 MB and MB with one decimal otherwise. Preserve visible
  filename characters, including underscores. Do not show a permanent operation log.
  Show a small translucent indeterminate spinner centered over the image
  throughout preparation, acquisition, saving, cancellation and backend
  release, as well as during other active operations. Stop it when idle or
  when waiting for a save retry/discard decision. Suspend view navigation during acquisition, saving and interrupted return.
  Show a dismissible dialog for operation errors. Defer polling errors while
  another dialog is active; report persistent errors when eligible. Suppress
  repeated acknowledged polling errors until a successful sensor poll or a
  different error. During explicit shutdown log non-save errors rather than
  requiring another acknowledgment. Indicate a deferred close in the footer
  while the current operation settles.
- After any acquisition, disable scan and file commands and ignore physical
  buttons until the backend worker is no longer busy. A successful return
  needs no extra message besides the existing spinner. No cancellation popup, queued scan or
  fixed return delay.
- Handle SIGINT, SIGTERM and SIGHUP through orderly cancellation and shutdown,
  rejecting active dialogs without committing staged edits or overwrite
  approval, and preserving the explicit save retry/discard policy. The two
  startup error dialogs must also dismiss on these signals.
- Store output, rotation, crop, acquisition settings and window geometry
  using QSettings. Start with PNG and 300 dpi per mode; derive the next number
  from the files rather than persisting a stale global counter. Restore
  invalid or non-finite crop geometry as the full platen.
- Automatic standby with a compatible backend, no user setting; arm
  after five minutes of material inactivity and immediately on normal
  close, without restarting an existing arm or attempting to wake an absent scanner.
  Firmware owns the final five minutes. No host wake, daemon, or direct USB.
  The backend disarms before acquisition. The frontend also explicitly
  disarms on open and a new attachment if supported. Exact cold HOME can
  arm without an acquisition with the standby-cold-init backend.
  Retry only busy refusals within bounded limits; automatic failures
  must not block the GUI with a modal dialog. With USB absent disable scan,
  preview and toolbar Settings while keeping image/file
  operations available, show a truthful standby/missing indication on the
  right of the single-line footer (metadata on the left), and wait for return
  without starting an acquisition. Startup absence uses
  the same main window and footer; first connection enables acquisition without
  changing the crop or starting a preview.

The interface is initially in English. Localization, automatic image
adjustments and multi-level undo are not
part of this version. These can be revisited after physical usage feedback.
