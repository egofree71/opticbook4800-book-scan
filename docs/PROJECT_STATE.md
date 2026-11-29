# Project state

## Version 0.1.0 — initial development delivery

A dedicated Qt 6 Widgets frontend is implemented. The core workflow is
available: full-platen preview, single persistent crop, independent mode
resolutions, physical/GUI scan buttons, automatic saving and display,
rotation, last-page deletion with rollback, settings and cancellation.
There is no automatic acquisition on opening or configuring the application.

## Validation

- Built with GCC 14.2, Qt 6.8.2 and Debian 13 x86-64 libsane packages.
  Dependencies were extracted to an isolated directory due to a system-package
  version conflict in the development environment.
- Page tests passed, including PNG, JPEG, TIFF, rotation of RGB/gray/mono,
  sequence rollback, and non-overwrite collision checks.
- Scanner and GUI integration checks passed against the actual driver built
  in simulation, revision `opticbook4800-scan 2026-11-29 exception-diagnostics`,
  through the standard libsane loader. GUI checks used Qt's offscreen platform.
- No physical acquisition or physical button test was performed with this
  frontend. No changes were made to the driver.

## Next priorities

1. Build and exercise the initial application on the owner's Linux Mint
   environment with the installed driver.
2. Review actual window layout, selection handling, button workflow and
   cancellation based on feedback.
3. Check high-resolution memory/encoding and responsiveness, then review
   thread lifetime and output reliability before sustained book scanning.

Current limits: single deletion target in the current sequence and session;
no automatic number discovery, advanced image processing or document
management. Retry uses the original path; discard is explicit. Atomic file
publication requires support for no-replace rename or hard links. The full
physical workflow and portability to other distributions remain unverified.
