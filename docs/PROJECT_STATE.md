# Project state

## Version 0.1.1 — initial physical feedback

The dedicated Qt 6 Widgets frontend implements full-platen preview, single
persistent crop, independent mode resolutions, physical/GUI scan buttons,
automatic saving and display, rotation, last-page deletion with rollback,
settings and cancellation. No automatic acquisition on startup or configuration.

Version 0.1.1 reduces the default window width and image padding, uses a
neutral view background, identifies the selected cached image view, provides
editable resolution presets, and discovers the next number from existing
image filenames rather than a persisted global counter. Manual numbering
and non-overwrite protection remain available.

## Validation

- The owner reported successful physical use of 0.1.0 on Linux Mint, including
  preview, crop adjustment and image files saved to disk. Screenshots confirmed
  the layout and exposed a prefix-change numbering issue. Not all physical
  features have been individually confirmed.
- 0.1.1 built with GCC 14.2, Qt 6.8.2 and Debian 13 x86-64 libsane packages
  extracted into an isolated directory.
- Page tests and all three simulation integration runs passed, including
  exact-prefix number discovery, mixed extensions and number widths, overflow,
  cached view switching, custom 325 dpi scan, prefix/folder changes, deletion,
  retry and cancellation. Integration used the actual driver simulation,
  revision `opticbook4800-scan 2026-11-29 exception-diagnostics`, through libsane
  and Qt's offscreen platform. No driver changes.

## Next priorities

1. Check the revised layout, resolution controls and numbering on Linux Mint.
2. Validate physical buttons, cancellation and high-resolution memory/encoding
   as needed; review thread lifetime and output reliability before sustained use.

Current limits: single deletion target in the current sequence and session;
no advanced image processing or document management. Retry uses the original
path; discard is explicit. Atomic publication requires no-replace rename or hard
links. Directory discovery runs on output setting changes in the GUI thread and
is intended for ordinary local output folders; very large or slow network
folders have not been performance-tested. Portability to other distributions
and long physical sessions remain unverified.
