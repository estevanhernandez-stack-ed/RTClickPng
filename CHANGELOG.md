# Changelog

All notable changes to Right Click PNG. Format: [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Versioning: [SemVer](https://semver.org/).

## [0.1.3.0] — 2026-12-08

### Added

- **A reminder in the right-click submenu.** *Show in main menu…* is the last item in
  the Right Click to PNG submenu. It appears only while Windows keeps the app inside
  **App extensions**, and it opens Settings > Personalization > Context menu, where one
  switch puts the app back in the main menu. It reads the Windows preference and never
  changes it.
- **A notice in the Settings window** for the same situation, with an **Open Windows
  menu settings** button and a *Remind me in the right-click menu* toggle.
- **A third setting, `showMainMenuReminder`** (default on). A settings file without it
  reads as on.

### Changed

- **Troubleshooting for the new Windows menu.** The README now starts with App
  extensions. *Show more options* is off by default on current Windows, Shift +
  right-click still opens the classic menu, and the `{86ca1aa0-…}` registry tweak no
  longer changes anything once the new menu is live.
- **Privacy disclosure** covers the third setting and the read of Windows' context menu
  preference.

## [0.1.2.0] — 2026-10-13

**Shipped to Microsoft Store on 2026-10-14** —
<https://apps.microsoft.com/detail/9PKKLK6R5WFL>

### Changed

- **One context-menu entry with the app icon, in both menus.** The verbs now
  live in a single **Right Click to PNG** submenu. In the classic *Show more
  options* menu they used to appear as loose, iconless items with other apps'
  entries between them (#2). The settings verb is now just **Settings…**.
- **The menu icon is the app's glyph on a transparent background.** It used
  the Store tile's navy square, which read as a dark blot at 16 px.

### Fixed

- **Converting a mixed selection could overwrite an original.** Selecting a
  `.jpg` with other images and choosing *Convert to JPEG* (or a `.png` with
  *Convert to PNG*) sent that file onto its own path: re-encoded in place, or an
  "already exists. Overwrite?" prompt about the original itself. Files already
  in the target format are now skipped, and the engine refuses to write a file
  onto itself under any overwrite setting.

- **Settings no longer writes a log on every launch.** 0.1.1.0 wrote a startup
  trace to `%LOCALAPPDATA%\RTClickPng.Settings.crash.log` each time the
  settings app opened, outside the package folder, so uninstall left it behind.
  The settings app now writes a log only when it fails (error type and message,
  never file contents), to `settings-crash.log` beside `settings.json` in the
  package's `LocalState` folder. The legacy file is deleted the first time the
  updated settings app runs.

- **The menu extension could be unloaded while still in use.** It told Windows
  it was safe to unload as long as nothing had locked it, ignoring the menu and
  submenu objects Explorer was still holding. It now counts every live object.

### Updating

If the Store reports that the update failed, restart File Explorer (or sign out
and back in) and retry. Windows cannot replace the menu extension while it is
loaded; restarting Explorer releases it.

## [0.1.1.0] — 2026-04-22

**Shipped to Microsoft Store on 2026-04-22** —
<https://apps.microsoft.com/detail/9PKKLK6R5WFL>

First public release. Feature-complete for the v1 scope. Microsoft Store ID
`9PKKLK6R5WFL`; idea to Store-certified in approximately 24 hours.

The 4-part MSIX Identity.Version reflects Microsoft Store submission mechanics,
not product change — 0.1.0.0 was consumed in the submission queue during
DisplayName-reservation + uniqueness troubleshooting, and 0.1.0.1 failed the
Store policy that requires a revision digit of 0 (`X.Y.Z.0`). 0.1.1.0 is the
first build that actually shipped.

### Added

- **Convert to PNG** right-click verb on `.webp`, `.avif`, `.heic`, `.heif`,
  `.jpg`, `.jpeg`, `.bmp`, `.tif`, `.tiff`, `.gif` (first frame). Writes a
  `.png` next to the source file; original is never modified.
- **Convert to JPEG** right-click verb (opt-in via Settings) on the same
  formats plus `.png`. Same file-next-to-source behavior.
- **Copy as PNG** — puts PNG-encoded bytes on the clipboard in `CF_DIB`,
  `CF_DIBV5`, and raw `PNG` formats. Pastes into Teams, Slack, Discord,
  Figma, Photoshop, Outlook, Word, PowerPoint, OneNote, Paint, Snipping Tool.
- **Copy as JPEG** (opt-in) — same clipboard flow.
- **Batch selection** — multi-file right-click runs the verb against every
  supported file in the selection, with a single summary toast on completion.
- **Windows toast notifications** confirm each operation; failures produce
  a separate error toast.
- **Branded WPF Settings window** launched from the Start menu tile or via
  `Right Click PNG → settings…` verb on any supported image. Dark title bar,
  two toggles: *Show JPEG variants*, *Confirm before overwriting*.
- **ICC color profile preservation** when the source has one and the target
  clipboard/file format supports it.
- **EXIF metadata strip** with orientation applied to pixel data so rotation
  isn't lost.

### Product commitments

- **Offline-only.** No network calls of any kind. No telemetry, no crash
  reports, no update checks, no analytics.
- **No account.** Install and use, that's the entire surface.
- **Original files never modified.** Every verb produces a *new* file or a
  clipboard payload.

### Limitations

- **x64 only.** ARM64 native binaries deferred to a later release; x64 runs
  under emulation on ARM64 Windows with a performance hit.
- **GIF is first-frame only.** No animated-PNG output.
- **No pre-set size cap on source files.** Very large sources (multi-hundred
  MB) will consume corresponding memory during decode.

### Known issues

- Sideload installation requires Windows 11 Developer Mode and
  `Add-AppxPackage -AllowUnsigned`. Microsoft Store install will be the
  preferred path once certification passes.
