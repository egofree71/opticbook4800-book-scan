# Functional requirements

## Scope

Scan books efficiently with the Plustek OpticBook 4800. Book Pavilion is an
ergonomic reference, not a clone target. Produce individual image files only;
no gallery, document projects, PDF, OCR, email, automatic cropping, deskew or
multiselection. Broader post-processing belongs in external tools such as
ScanTailor. The initial interface is English; localization and multi-level undo
are deferred. The backend owns hardware operations and adaptive binary processing.

This is the behavioral contract; [Architecture](ARCHITECTURE.md) explains its
implementation and [Development](DEVELOPMENT.md) its tests and tonal formulas.

## Workflow

### Startup and connection

- Show a selectable synthetic black platen with the stored crop. Restore only
  the last saved page, off the GUI thread, if its record matches the absolute
  output folder, prefix and format and the file is a decodable regular image.
  Restore its accepted acquisition crop, not the last edited preview crop.
  Otherwise retain the normal platen and stored crop. No new scan or directory
  search to restore a page.
- Open the dedicated backend asynchronously; retry absence without a dialog.
  Genuine opening or compatibility errors are terminal after acknowledgment.
  Use nominal bounds until actual SANE bounds are known. Keep resolution, crop
  and output editing and eligible page commands available offline. Acquisition,
  Preview and toolbar Settings require availability. No manual connect button.
- Recoverable acquisition failures retain the session, crop, settings and
  preceding view, including after a scanner switched off at rest. If activity
  cannot be verified after acquisition, report the error and close; restart
  only when the scanner is safe.

### Acquisition and image view

- Independent integer resolutions of 100–1200 dpi for Color, Grayscale and
  Black and white; presets 100, 200, 300 and 600; default 300.
- Preview (explicit or required by Settings) is full-platen Color at 100 dpi,
  unrotated and always fitted; no file or number consumed. Maintain one editable
  rectangle of at least 12.7 mm per axis in scanner coordinates. Expand undersized
  stored crops inside the platen; invalid geometry defaults to full area.
  Persist the crop across acquisitions and restarts. Failed/cancelled previews
  leave the old view and selection. The full-area context action requires no scan.
- Each physical or GUI scan-mode action acquires the selected area using that
  mode's resolution. Display incoming pixels in fit mode and final orientation.
  Never publish a partial or cancelled frame. Commit the last page only after save;
  restore the prior view on acquisition failure or cancellation.
- The viewport initially favors a portrait full platen; fit landscape images
  without widening the window. Remember window/splitter geometry. Zoom and pan
  only in page view; preview left-drag edits crop. No cached-view switch: acquire
  another preview to edit the crop after a final scan. Show scrollbars only on
  overflowing axes, synchronize them with panning/zoom, clamp to image bounds
  and center fitting axes. Hide bars in Fit, preview, empty and transient views.

### Interface

- Twelve primary toolbar actions: zoom in/out, Fit, 100%, two quarter-turns,
  Preview, three scan modes, Delete and Settings. About is right-aligned, available
  in Ready even offline; show application icon, version, creator, license,
  disclaimer, contact and project/technology links. No duplicate creator footer.
- Right panel: aligned scan-resolution and output forms; editable folder with
  compact accessible chooser icon; conditional format gear, Cancel and save
  recovery. Use tooltips and a recognizable scanner icon for window/launcher.
  Keep footer typography/colour consistent with form labels and align it with
  the visible first toolbar icon.
- Cancel scan and window-local Esc are available only during acquisition
  (including preparation and preview); disable and show Cancelling… after
  request. Hide Cancel during saving and return.
- Idle footer shows selection dimensions in mm or literal filename, mode,
  pixels, DPI and file size. During scan show operation, filename when known,
  and received-row progress. Sizes: decimal KB below 1 MB, otherwise MB with
  one decimal. Preserve underscores and other visible filename characters.
  No permanent operation log. Single-line footer with elision/tooltips and
  right-aligned absence/standby notice.
- Center a translucent indeterminate spinner over the image throughout active
  preparation/acquisition/saving/cancellation/return and other active work;
  stop when idle or awaiting retry/discard. Suspend navigation during acquisition,
  saving and interrupted return. Show deferred closure in the footer.

### Settings and formats

| Setting | Range / default |
| --- | --- |
| Color gamma / brightness / contrast / saturation | 1.20 / +15 / +35 / 0 |
| Gray gamma / brightness / contrast | 2.00 / 0 / 0 |
| Gamma | 0.01–4.00 in hundredths; neutral 1.00 |
| Brightness, contrast, saturation | −100 to +100; neutral 0 |
| B&W method | Automatic when supported; otherwise Manual |
| Manual threshold | 0–255; default 129 |
| Output | PNG by default; JPEG and optional TIFF |
| JPEG quality | 95% default, linked slider/percentage field |
| TIFF compression | Lossless LZW on by default |

Neutral tonal settings are byte-exact identity. Apply Color/Gray adjustments
before progressive display and saving, never to binary output. No automatic
levels, smoothing, bleed-through reduction or separate B&W brightness control.
Reset obsolete tonal preferences once, then preserve new settings.

The binary page uses vertically arranged Automatic/Manual radio buttons and a
synchronized threshold slider/field (disabled in Automatic without losing its
value). Preserve the desired method even if unsupported; retain legacy manual
non-default thresholds. Restore Defaults resets the threshold and selects
Automatic with a supporting backend. No duplicate adaptive kernel or preview.

Settings reuses only a real displayed platen preview; otherwise request a fresh
preview through the main window, preserving crop, and wait for backend release.
Recoverable error (after acknowledgment), cancellation or detected absence
after the request permits a sample-free dialog. Settings is unavailable without scanner availability. Use a category list
and stacked pages; no repeated headings, aligned single-line labels and stable
threshold layout. Comparison shows Original/Adjusted or an acquisition hint;
its panel fills remaining height and aligns with the category list bottom.
Use small samples of the uncorrected preview and current crop (green approximates
gray). All changes including global Restore Defaults are staged until OK.
Acceptance refreshes only the displayed preview from its original, without
acquisition or cumulative correction. A saved page/file is never reprocessed.
No acquisition or button action while a dialog is open; discard retained presses
and overlapping polling results. Format settings are separate modal controls,
never request a preview, and are disabled for PNG.

### Numbering and file operations

- Require an existing destination directory; use a prefix or literal filename.
  Numbered output chooses the smallest unused positive number before every
  final acquisition, minimum four digits. Count matching names regardless of
  width or extension case, with jpg/jpeg and tif/tiff aliases. Formats have
  independent sequences. Reuse gaps, including external deletion between scans.
  No manual counter override, next-number field or next-file label.
- Automatic rotation: none, 90° clockwise/counterclockwise, or 180° on actual
  even/odd file numbers, including after restart. No separate parity toggle;
  changing policy affects future acquisitions. Literal mode uses selected
  extension and disallows alternating rotation.
- Check access and prepared filename before acquisition without reserving it.
  Never overwrite in numbered mode. Literal replacement requires explicit
  approval of an existing regular file, then complete acquisition and encoding.
  If the approved target is observed missing at publication, revoke approval;
  retries may only publish without replacing an entry.
- Freeze path, number, orientation and encoder settings through acquisition
  and save retry. Failed/cancelled acquisition consumes no number. On save
  failure retain oriented pixels, block new commands, report cause and allow
  retry at the same path or explicit discard. Closing never silently discards.
- Manual quarter-turns apply only to the last eligible page in page view.
  Replace atomically from cached pixels, using current JPEG/TIFF settings;
  preserve number, format, crop and automatic policy. Keep prior file/view on
  ordinary failure. Refuse missing or non-regular rotation targets.
- Delete permanently removes only the recorded eligible page, even in preview.
  An already absent target counts as success; genuine failure retains eligibility.
  Clear view and resume record on success, not crop/settings. Rediscover the
  next free number on the next acquisition. Do not infer targets from directory
  contents or restore an earlier page after deletion.
- Changing folder, prefix, numbering or format invalidates eligibility without
  automatically changing the displayed image. Persist one coherent last-save
  record (absolute path, series, physical crop) only after successful publication;
  rotation leaves it unchanged and successful removal clears it. Failed or
  cancelled acquisitions and failed saves do not change it.
- Use a dedicated output folder. Allow external retouching between sessions,
  but not while the eligible file is open in Book Scan: cached pixels may
  overwrite those edits. Non-regular targets, including symlinks, are refused.

### Recovery, persistence and standby

- After acquisition, interlock scan/file commands and ignore physical buttons
  until backend worker release. No cancellation popup, queued scan, or fixed
  return delay. A successful return needs no extra message.
- Operation errors use dismissible dialogs. Defer polling errors during dialogs;
  suppress identical acknowledged errors until successful sensor polling or a
  different error. Log non-save errors during explicit exit.
- SIGINT, SIGTERM and SIGHUP follow orderly cancellation/close, reject staged
  dialogs and preserve retry/discard. Both startup error dialogs also dismiss.
- Persist output, crop, rotation, acquisition preferences and window geometry
  via QSettings; never persist a stale numbering counter.
- With a compatible backend, arm standby after five minutes of material
  inactivity and on normal close, without restarting an existing arm. Firmware
  owns the final five minutes. Disarm on opening/new attachment where supported;
  backend disarms before movement. Recognized cold HOME may arm without a scan.
  Retry busy refusals only within bounds; report automatic failures nonmodally.
  No user setting, host wake, daemon or direct USB. Absence disables scan,
  Preview and Settings, not eligible page/file commands; use a truthful footer
  indication. First connection or wake does not start acquisition or alter crop.
