# Right Click PNG

[![Microsoft Store](https://img.shields.io/badge/Microsoft%20Store-install-0078d4?logo=microsoft&logoColor=white)](https://apps.microsoft.com/detail/9PKKLK6R5WFL)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)
[![Windows 11](https://img.shields.io/badge/Windows%2011-x64-blue)](https://apps.microsoft.com/detail/9PKKLK6R5WFL)

> Convert images to PNG from the right-click menu. No network calls, no detours.

You right-click a `.webp` or `.avif` or `.heic` on a web page, save it, and Windows
hands you a file half the apps you use don't understand. **Right Click PNG** adds
*Convert to PNG* and *Copy as PNG* to the File Explorer context menu so the round-trip
through an online converter stops happening. Paste works too — into Teams, Slack,
Discord, Figma, Photoshop, Paint, Word.

All decoding happens locally. The app never makes a network call.

## Install

**Microsoft Store (recommended):** <https://apps.microsoft.com/detail/9PKKLK6R5WFL>

The Store install auto-updates and handles uninstall cleanly. Works on Windows 11 x64
(build 22621+).

**Sideload (developers, pre-Store testing):** the current MSIX is attached to the
[latest GitHub release](https://github.com/estevanhernandez-stack-ed/RTClickPng/releases/latest);
install with `Add-AppxPackage -AllowUnsigned` under Windows 11 Developer Mode.

**From source:** build instructions below. Source at
<https://github.com/estevanhernandez-stack-ed/RTClickPng>.

## What it does

| You right-click… | You see |
| --- | --- |
| `.webp` / `.avif` / `.heic` / `.heif` / `.jpg` / `.bmp` / `.tif` / `.gif` | **Right Click to PNG →** *Convert to PNG*, *Copy as PNG*, *Settings…* |
| `.png` | **Right Click to PNG →** *Copy as PNG* (workflow win — one-click paste), *Settings…* |
| A supported image with *Show JPEG variants* turned on | The submenu adds *Convert to JPEG* and *Copy as JPEG*, before *Settings…* |
| Multiple files selected | *Convert to PNG* for the batch and *Settings…*; *Copy as PNG* hides (single-select only) |
| A file whose extension isn't in the list | No entry from us. Silent. |

Both the modern and the classic (*Show more options*) menu show a single **Right Click to PNG**
entry with the app icon; the verbs live in its submenu.

On current Windows 11, that entry sits inside **App extensions** until you turn the app
on at **Settings > Personalization > Context menu**. The submenu's *Show in main menu…*
item, shown only while the app is inside App extensions, opens that page.

Convert writes the output **next to the source**, same base name, new extension.
Copy loads the clipboard in three formats (`CF_DIBV5`, `CF_DIB`, registered `PNG`)
so transparency and ICC profiles survive the hop into modern editors.

## How it works

Three pieces, one MSIX package:

| Piece | Lives in | Role |
| --- | --- | --- |
| **Engine** (.NET 9 AOT, ~1 MB) | `src/Engine/` | Standalone CLI that does the decode + encode. Called by the shell extension per-invocation. |
| **Shell Extension** (C++/WinRT DLL) | `src/ShellExtension/` | Implements `IExplorerCommand`. Decides what verbs to show, what to name them, what to do on click. Hosted by `dllhost.exe` via the modern Win11 context menu. |
| **MSIX Package** (wapproj) | `src/Package/` | Signs + packages the above, registers COM classes + file-type associations via the app manifest. |

Decoding is done by bundled native libraries: **libwebp, libavif (dav1d), libheif (libde265),
libspng, libjpeg-turbo**. Licenses documented in [`docs/licenses.md`](docs/licenses.md).

## Privacy

Right Click PNG makes **zero network calls**. Decoders run locally against bytes you
already have on disk. Nothing leaves your machine. The app writes two local files: your
three settings toggles at `%LOCALAPPDATA%\Packages\626LabsLLC.RightClicktoPNG_wz1chhb2h2v4a\LocalState\settings.json`,
and, only if the settings app fails, a crash log (error type and message only, never file
contents) at `settings-crash.log` in the same folder, so uninstall removes both. To decide
whether to show the *Show in main menu…* reminder, the app reads Windows' context menu
preference (registry values under
`HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\ContextMenu`, and one machine
default under the same path in `HKLM`). It only reads them and never changes them. Opening
the Windows Settings page from the reminder is a local launch, not a network call. See
[`PRIVACY.md`](PRIVACY.md) for the full disclosure. You can verify the no-network claim
with:

```powershell
# Install the app, then while actively using it:
procmon.exe   # filter on Operation = TCP Connect, Process = RTClickPng.Engine.exe
# Expect: no events.
```

Or read the source. Look in `src/Engine/Interop/` — the P/Invoke bindings. There are
no HTTP bindings because there's no HTTP.

## Build from source

### Prerequisites

- **Windows 11 22H2 or newer**
- **Visual Studio 2022 Build Tools 17.14+** with:
  - *Desktop development with C++* workload (v143 toolset)
  - *Universal Windows Platform build tools* workload (for the wapproj DesktopBridge targets)
- **.NET 9 SDK** (9.0.x)
- **PowerShell 7+** (`pwsh`)
- **Git**

### Steps

```powershell
# 1. Fetch the native decoder DLLs (30-60 min first time; vcpkg builds them from source)
./build/fetch-native.ps1

# 2. Verify CRT consistency across the 14 native DLLs
./build/verify-crt.ps1

# 3. Run tests (69 xUnit + 132 C++ as of v0.1.3). Build the shell extension first:
#    the C++ runner loads ShellExtension.dll for its lifetime and submenu tests.
dotnet test tests/Engine.Tests/ -c Release
msbuild src/ShellExtension/ShellExtension.vcxproj /p:Configuration=Release /p:Platform=x64
msbuild tests/ShellExtension.Tests/ShellExtension.Tests.vcxproj /p:Configuration=Release /p:Platform=x64
./tests/ShellExtension.Tests/bin/Release/ShellExtensionTests.exe

# 4. Create a dev signing cert (one-time, elevated PowerShell)
./build/create-dev-cert.ps1

# 5. Build the MSIX (outside a VS Developer shell, put vswhere on PATH first)
$env:PATH = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer;$env:PATH"
msbuild src/Package/Package.wapproj /p:Configuration=Release /p:Platform=x64 /p:AppxBundle=Never

# 6. Install the loose layout (no signature needed; Developer Mode on).
#    To test a real signed .msix instead, add /p:AppxPackageSigningEnabled=true
#    /p:PackageCertificateKeyFile=RTClickPng_TemporaryKey.pfx to step 5 and
#    Add-AppxPackage the .msix from src/Package/AppPackages/.
Add-AppxPackage -Register src/Package/bin/x64/Release/AppxManifest.xml

# 7. Restart Explorer to pick up the new shell-extension registration
taskkill /f /im explorer.exe; Start-Process explorer.exe
```

All of this mirrors what the CI pipeline runs — see [`.github/workflows/build.yml`](.github/workflows/build.yml).

## Settings

Open the branded WPF Settings window from the Start menu tile, or from the
right-click menu on any supported image via **Right Click to PNG → Settings…**.
Three toggles (*Show JPEG variants*, *Confirm before overwriting*, *Remind me in the
right-click menu*) persist to a JSON file the shell extension reads on every right-click:

```text
%LOCALAPPDATA%\Packages\626LabsLLC.RightClicktoPNG_wz1chhb2h2v4a\LocalState\settings.json
```

While Windows keeps the app inside App extensions, the Settings window also shows a
notice with an **Open Windows menu settings** button, which opens the same Windows page
as *Show in main menu…*.

Hand-editing the file works too — schema and default values documented in
[`docs/SETTINGS.md`](docs/SETTINGS.md).

## Troubleshooting

### "It's inside App extensions."

On current Windows 11, third-party context-menu entries start out inside an **App
extensions** submenu instead of the main right-click menu. Right Click PNG is there too,
until you turn it on:

1. Open **Settings > Personalization > Context menu**, or right-click an image and choose
   *App extensions > Right Click to PNG > Show in main menu…*, which opens that page.
2. Under **App extensions**, turn on **Right Click to PNG**.

Takes effect on the next right-click, no restart. The *Show in main menu…* item goes away
once the app is in the main menu. To stop seeing it sooner, turn off *Remind me in the
right-click menu* in the Settings window.

### "I don't see any Right Click PNG verbs when I right-click an image."

First look inside **App extensions** (previous entry). If the app isn't there either:

- **Show more options** is off by default on current Windows. **Shift + right-click**
  still opens the classic menu, where the app shows the same single entry.
- The registry tweak that forced the classic menu (`{86ca1aa0-…}`) no longer changes
  anything once the new Windows menu is live, so it is not the first thing to check.

**Older Windows builds only.** On a build without the new menu, a machine can still be
defaulting to the classic "Show more options" menu through that tweak. To check and
remove it:

```powershell
$key = 'HKCU:\Software\Classes\CLSID\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}'
if (Test-Path $key) {
    Remove-Item $key -Recurse -Force
    Stop-Process -Name explorer -Force
    'Classic-menu tweak removed; Explorer restarted. Right-click any image to confirm.'
} else {
    'No classic-menu tweak present, different issue, please open a bug.'
}
```

That registry key is commonly planted by PowerToys' "Classic Context Menus" toggle,
by Win10→Win11 migration tools, or by any "make Windows 11 look like Windows 10"
tweak.

### "Convert to PNG doesn't show on a `.png` file."

That's by design — converting a PNG to itself is a no-op. Copy as PNG does still
appear on `.png` sources because the workflow (paste without opening the file) is
still useful.

### "I don't see Convert to JPEG / Copy as JPEG verbs."

They're off by default. Open the Settings window (Start menu → Right Click PNG, or
right-click any supported image → **Right Click to PNG → Settings…**) and toggle
*Show JPEG variants* on. Takes effect on the next right-click, no reboot.

### "The Store says the update failed."

Windows can't replace the menu extension while it's loaded. Restart File Explorer
(or sign out and back in), then retry the update from the Store's Downloads page:

```powershell
taskkill /f /im explorer.exe; Start-Process explorer.exe
```

## Architecture brief

Engine and shell extension are split across process boundaries on purpose:

- **Explorer loads the shell extension as a DLL**. If the shell extension crashed
  Explorer, Explorer would be sad. So the shell extension stays minimal: read
  selection, read settings, maybe launch the engine, handle the toast.
- **The engine is a separate exe**. It decodes + encodes + writes the output file
  or streams PNG bytes on stdout. When the engine crashes (or hits a malformed file,
  or runs out of memory), the shell extension sees a non-zero exit code and reports
  an error toast. Explorer never notices.

Communication is stdio: command-line args in, exit codes + stderr + stdout bytes out.
For the Copy verb, the engine writes a 4-byte big-endian length prefix then raw PNG bytes
on stdout; the shell extension decodes that into the three clipboard formats via WIC.

See [`docs/spec.md`](docs/spec.md) for the full technical breakdown.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licenses

- **This app**: MIT (see [LICENSE](LICENSE)).
- **Bundled decoders**: mixed BSD + LGPL (libheif). Full breakdown + compliance
  reasoning in [`docs/licenses.md`](docs/licenses.md). LGPL components (libheif,
  libde265) are shipped as standalone DLLs; users can replace them by unpacking
  the MSIX, substituting the DLL, and re-signing — per LGPL-3.0 §4.
