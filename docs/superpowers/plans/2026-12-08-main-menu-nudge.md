# Main Menu Nudge Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** When Windows has demoted Right Click to PNG into the App extensions submenu, tell the user in our flyout and in our Settings app, and take them to the Windows switch that puts us back in the main menu.

**Architecture:** One placement decision (`NotApplicable` / `InMainMenu` / `Demoted` / `ExtensionsHidden`) is computed from a handful of optional registry integers by a pure function, written twice (a COM-free C++ header and a class in `Shared`) and pinned by the same table in both test runners. Registry reads live apart from the rule: a small C++ reader in the shell extension and a C# reader in the Settings app. A sixth subcommand, `ShowInMainMenuCommand`, appears last in the flyout only while `Demoted` and only while a new settings field, `showMainMenuReminder`, is on. The Settings window gains a notice with a button to the same Windows page.

**Tech Stack:** C++20 / WRL (`ShellExtension.vcxproj`, v143, `/W4 /WX`), hand-rolled C++ `TEST` runner, .NET 9 (`Shared`, WPF `Settings`), xUnit (`Engine.Tests`), MSIX manifest.

**Spec:** `docs/superpowers/specs/2026-11-13-main-menu-nudge-design.md`. Read its "Step 0 results" and "Placement states" sections before any task.

## Global Constraints

- **We never write Windows' context menu preference.** Every registry access in this work is a read.
- No runtime network call. Originals are never modified. Opening `ms-settings:` is a local shell launch.
- New CLSID, permanent ABI: `99F24677-4996-4DAC-B7C9-F80C51A5A3B6`. The six existing `com:Class` entries stay registered; never remove or renumber one.
- Command title: `Show in main menu…` (U+2026, the same character `Settings…` uses). Position: last, after `Settings…`.
- Deep link, everywhere: `ms-settings:personalization-contextmenu`.
- Settings field: `showMainMenuReminder`, default `true`, missing reads as `true`. No schema version bump, no migration.
- Package Family Name `626LabsLLC.RightClicktoPNG_wz1chhb2h2v4a` stays hardcoded in exactly two places: `src/Shared/Paths.cs` and one C++ constant.
- Every new shell-extension method is `noexcept` and returns an HRESULT. Warnings are errors. No message box on any failure path.
- Fail closed: a failed read, a wrong value type, or a value outside `{0, 1}` resolves to `NotApplicable`, which shows nothing.
- `InvariantGlobalization` stays per-project. No registry code in `Engine` or `Shared`.
- Any change to what the app writes locally is disclosed in `PRIVACY.md`, the README Privacy section, and the site's `privacy-rtclickpng` section together (Task 6).
- Version `0.1.3.0`, in the four places `CLAUDE.md` lists, bumped once in Task 6. No GitHub Release until the Store update is live.
- Work on branch `feat/main-menu-nudge`, cut from `main`. The first commit carries the spec and this plan. Conventional commits.
- MSBuild: `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\amd64\MSBuild.exe` (written `$msbuild` below). Building the package needs `vswhere.exe` on PATH: prepend `${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer`.

Test commands, used throughout:

```powershell
dotnet test tests/Engine.Tests/ -c Release
& $msbuild src/ShellExtension/ShellExtension.vcxproj /p:Configuration=Release /p:Platform=x64 /v:minimal
& $msbuild tests/ShellExtension.Tests/ShellExtension.Tests.vcxproj /p:Configuration=Release /p:Platform=x64 /v:minimal
./tests/ShellExtension.Tests/bin/Release/ShellExtensionTests.exe
```

Dev install, used by Tasks 1, 4, 5 and 7:

```powershell
$env:PATH = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer;$env:PATH"
& $msbuild src/Package/Package.wapproj /p:Configuration=Release /p:Platform=x64 /p:AppxBundle=Never /v:minimal
Add-AppxPackage -Register src/Package/bin/x64/Release/AppxManifest.xml
taskkill /f /im explorer.exe; Start-Process explorer.exe
```

## Review Focus

1. **A registry value of the wrong type** (our `Enabled` stored as a string, or a DWORD of 2). The user expects nothing odd to appear. Task 4 pins the reader against a scratch key (wrong type sets `readFailed`); Task 2 pins the rule (out-of-range value gives `NotApplicable`).
2. **A `settings.json` written by 0.1.2.0, or hand-edited** (`"showMainMenuReminder": "no"`). The user expects the reminder on, and their other two toggles untouched. Task 3 pins both readers.
3. **The very first right-click after the Windows update, or our Settings app opened before any right-click.** The evidence keys do not exist yet. The user expects no error and no half-drawn notice. Task 2 pins the all-absent row as `NotApplicable`.
4. **The user flips the Windows switch while our Settings window is open.** They expect the notice to be gone when they come back. Task 5 re-reads on `Activated` and checks it by hand.
5. **The `ms-settings:` launch is blocked** (a managed PC that hides Settings pages). The user expects nothing to happen: no dialog, and Explorer's host keeps running. Task 4 ignores the launch result inside a `noexcept` method; Task 5 swallows the exception. Both are checked in review, not by a test (a test would open Settings on CI).

---

### Task 1: Close the last unknowns on the installed machine (gate, no committed code)

The spec's step 0 left three things unobserved. All three are checked on Este's own profile on Dunder. Este's profile currently has us turned **off** (`Preferences\extensions\<PFN>\Enabled = 0`), so it is already `Demoted`.

**Files:**
- Modify: `docs/superpowers/specs/2026-11-13-main-menu-nudge-design.md` (results table and the "Still unobserved" paragraph)
- Scratch only, never committed: `src/ShellExtension/ConvertToPngCommand.cpp`

**Produces:** three recorded facts that Tasks 2, 4 and 5 depend on: the per-user value for "App extensions submenu off"; whether a promoted app stays in the main menu while the submenu is off; which launch call works from the surrogate host.

- [ ] **Step 1: Record what Windows writes when the App extensions submenu is turned off**

Capture, flip, capture. Este flips the switch for the App extensions submenu itself at Settings > Personalization > Context menu (not our per-app switch).

```powershell
reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\ContextMenu\Preferences" /s
```

Expected by inference: a new `Preferences\ShowExtensions\Enabled = 0x0`. Right-click an image and note what is there: no App extensions entry, and no Right Click to PNG anywhere.

- [ ] **Step 2: With the submenu still off, turn our per-app switch on and right-click again**

Record whether Right Click to PNG is in the main menu. The rule in Task 2 assumes yes (`InMainMenu` wins over a hidden submenu). Then restore both switches to how they were.

- [ ] **Step 3: Prove reads and the launch from inside the surrogate host**

On a throwaway branch `spike/menu-placement-probe`, make two temporary edits to `OpenSettingsCommand` in `src/ShellExtension/ConvertToPngCommand.cpp`: `GetTitle` returns `Settings… [pref=<n>]` where `<n>` is the DWORD read with `RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ContextMenu\\Preferences\\extensions\\626LabsLLC.RightClicktoPNG_wz1chhb2h2v4a", L"Enabled", RRF_RT_REG_DWORD, ...)` or `none`; `Invoke` calls `ShellExecuteW(nullptr, L"open", L"ms-settings:personalization-contextmenu", nullptr, nullptr, SW_SHOWNORMAL)` (`#include <shellapi.h>`: `pch.h` defines `WIN32_LEAN_AND_MEAN`).

Remove the installed developer-signed 0.1.2.2 first (this deletes its `settings.json`, two toggles, nothing else), then run the dev install block:

```powershell
Get-AppxPackage 626LabsLLC.RightClicktoPNG | Remove-AppxPackage
reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\ContextMenu\Preferences\extensions\626LabsLLC.RightClicktoPNG_wz1chhb2h2v4a"
```

Record whether Windows' `Enabled` value survived the uninstall. Then right-click an image.

Expected: the flyout item reads `Settings… [pref=0]`, matching `reg query`, and clicking it opens Settings on Personalization > Context menu. If `ShellExecuteW` does nothing from the host, try `CreateProcessW` on `explorer.exe ms-settings:personalization-contextmenu` and record which worked.

- [ ] **Step 4: Record results and decide**

Write the three results into the spec's step 0 table (check 4 row, plus two new rows) and delete the "Still unobserved" paragraph. Discard the spike: `git checkout main -- src/ShellExtension/ConvertToPngCommand.cpp` and delete the branch.

**Gate.** If the read returns nothing from the host, or neither launch call works: stop and tell Este. The spec's fallback applies: no CLSID and no setting, so Tasks 3 and 4 and the reminder row in Task 5 are dropped, and 0.1.3.0 is the notice and the words. If step 1 shows a different key or value name, use the observed one in Tasks 4 and 5; the rule's inputs do not change. If step 2 shows a promoted app disappears with the submenu off, Task 2 checks the hidden submenu before `InMainMenu`, and row 7 expects `ExtensionsHidden`.

- [ ] **Step 5: Commit** (on a new `feat/main-menu-nudge`, cut from `main`)

```powershell
git switch -c feat/main-menu-nudge
git add docs/superpowers/specs/2026-11-13-main-menu-nudge-design.md docs/superpowers/plans/2026-12-08-main-menu-nudge.md
git commit -m "docs(spec): main menu nudge design, detection results, plan"
```

---

### Task 2: The placement rule, written twice, pinned by one table

**Files:**
- Create: `src/ShellExtension/MenuPlacement.h` (no Windows or COM includes; `<optional>` and `<cstdint>` only)
- Create: `src/Shared/MenuPlacement.cs`
- Modify: `src/ShellExtension/ShellExtension.vcxproj` (`ClInclude`)
- Test: `tests/ShellExtension.Tests/FileFilterTests.cpp`, `tests/Engine.Tests/MenuPlacementRuleTests.cs` (new)

**Interfaces (Produces):**

```cpp
namespace rtclick {
enum class MenuPlacement { NotApplicable, InMainMenu, Demoted, ExtensionsHidden };
struct MenuPlacementInputs {
    bool defaultStateKeyExists{false};                 // HKCU ...\ContextMenu\DefaultState
    std::optional<std::uint32_t> tipSessionCount;      // HKCU Preferences\CustomizeMenuTipSessionCount
    std::optional<std::uint32_t> ourPreference;        // HKCU Preferences\extensions\<PFN>\Enabled
    std::optional<std::uint32_t> ourDefaultState;      // HKCU DefaultState\extensions\<PFN>\Enabled
    std::optional<std::uint32_t> showExtensionsUser;   // HKCU Preferences\ShowExtensions\Enabled
    std::optional<std::uint32_t> showExtensionsMachine;// HKLM Preferences\ShowExtensions\DefaultEnabled
    bool readFailed{false};
};
constexpr MenuPlacement DecideMenuPlacement(const MenuPlacementInputs& in) noexcept;
constexpr bool ShouldShowReminder(MenuPlacement placement, bool reminderSettingOn, bool parentVisible) noexcept;
}
```

```csharp
namespace RTClickPng.Shared;
public enum MenuPlacement { NotApplicable, InMainMenu, Demoted, ExtensionsHidden }
public readonly record struct MenuPlacementInputs(
    bool DefaultStateKeyExists, int? TipSessionCount, int? OurPreference, int? OurDefaultState,
    int? ShowExtensionsUser, int? ShowExtensionsMachine, bool ReadFailed);
public static class MenuPlacementRule { public static MenuPlacement Decide(in MenuPlacementInputs i); }
```

**The rule, in order** (identical in both languages):

1. `readFailed` gives `NotApplicable`.
2. New menu present = `defaultStateKeyExists` or `tipSessionCount` has a value (any value) or `ourPreference` has a value. If not present, `NotApplicable`.
3. If any of `ourPreference`, `ourDefaultState`, `showExtensionsUser`, `showExtensionsMachine` has a value other than 0 or 1, `NotApplicable`.
4. `ourPreference == 1`, or `ourPreference` absent and `ourDefaultState == 1`, gives `InMainMenu`.
5. Submenu on = `showExtensionsUser` if present, else `showExtensionsMachine` if present, else on. On gives `Demoted`, off gives `ExtensionsHidden`.

`ShouldShowReminder` is true only for `Demoted` with both booleans true.

**The table** (`-` is absent; columns are the struct fields in order, then the expected state):

| # | key | tip | pref | default | extUser | extMachine | failed | Expected | Why |
|---|---|---|---|---|---|---|---|---|---|
| 1 | no | - | - | - | - | 1 | no | NotApplicable | Machine defaults alone are not evidence (fresh profile, or no new menu) |
| 2 | yes | 5 | 0 | - | - | 1 | **yes** | NotApplicable | A failed read beats everything |
| 3 | yes | - | - | - | - | 1 | no | Demoted | `DefaultState` key alone is evidence |
| 4 | no | 5 | - | - | - | 1 | no | Demoted | Tip counter alone; never toggled means demoted |
| 5 | no | 0 | - | - | - | 1 | no | Demoted | Counter existence counts, its value does not |
| 6 | no | - | 0 | - | - | 1 | no | Demoted | Our own value alone is evidence |
| 7 | no | - | 1 | - | 0 | 1 | no | InMainMenu | Promoted wins over a hidden submenu |
| 8 | yes | 5 | 1 | - | - | 1 | no | InMainMenu | The ordinary promoted case |
| 9 | yes | - | - | 1 | - | 1 | no | InMainMenu | Windows turned us on by default |
| 10 | yes | - | 0 | 1 | - | 1 | no | Demoted | User turned off a default-on app |
| 11 | yes | 5 | - | - | 0 | 1 | no | ExtensionsHidden | User hid the submenu |
| 12 | yes | 5 | 0 | - | - | 0 | no | ExtensionsHidden | Machine default hides it, no user override |
| 13 | yes | 5 | - | - | 1 | 0 | no | Demoted | User override wins over the machine default |
| 14 | yes | 5 | - | - | - | - | no | Demoted | No submenu value anywhere: Windows' default is on |
| 15 | yes | 5 | 2 | - | - | 1 | no | NotApplicable | Unexpected value |
| 16 | yes | 5 | - | 5 | - | 1 | no | NotApplicable | Unexpected value |
| 17 | yes | 5 | - | - | 7 | 1 | no | NotApplicable | Unexpected value |
| 18 | yes | 5 | - | - | - | 3 | no | NotApplicable | Unexpected value |

- [ ] **Step 1: Write the failing C++ tests**

In `FileFilterTests.cpp`, add `#include "MenuPlacement.h"` beside `SubCommandOrder.h`, and one `TEST` per table row before the `--- Submenu order ---` block, named `"Placement: row N <Why>"`, built with designated initializers (fields in declaration order; add `using` declarations for the `rtclick` names as the file does for `FileFilter`):

```cpp
    TEST(DecideMenuPlacement({ .showExtensionsMachine = 1 }) == MenuPlacement::NotApplicable,
         "Placement: row 1 machine defaults alone are not evidence");
    TEST(DecideMenuPlacement({ .tipSessionCount = 5, .ourPreference = 1, .showExtensionsUser = 0,
                               .showExtensionsMachine = 1 }) == MenuPlacement::InMainMenu,
         "Placement: row 7 promoted wins over a hidden submenu");
```

Then the reminder predicate:

```cpp
    TEST(ShouldShowReminder(MenuPlacement::Demoted, true, true),            "Reminder: demoted, on, parent visible = show");
    TEST(!ShouldShowReminder(MenuPlacement::Demoted, false, true),          "Reminder: setting off = hide");
    TEST(!ShouldShowReminder(MenuPlacement::Demoted, true, false),          "Reminder: parent hidden = hide");
    TEST(!ShouldShowReminder(MenuPlacement::InMainMenu, true, true),        "Reminder: in main menu = hide");
    TEST(!ShouldShowReminder(MenuPlacement::ExtensionsHidden, true, true),  "Reminder: extensions hidden = hide");
    TEST(!ShouldShowReminder(MenuPlacement::NotApplicable, true, true),     "Reminder: not applicable = hide");
```

- [ ] **Step 2: Write the failing xUnit tests**

`tests/Engine.Tests/MenuPlacementRuleTests.cs`: one `[Theory]` `Decide_matches_the_placement_table(bool key, int? tip, int? pref, int? def, int? extUser, int? extMachine, bool failed, MenuPlacement expected)` with the same 18 rows as `[InlineData]`, in the same order.

- [ ] **Step 3: Run both to verify they fail**

Expected: C++ fails with `cannot open include file 'MenuPlacement.h'`; `dotnet test` fails to compile on `MenuPlacementRule`.

- [ ] **Step 4: Implement `MenuPlacement.h` and `MenuPlacement.cs`** from the five-step rule above.

- [ ] **Step 5: Run both to verify they pass**

Expected: C++ runner prints `ok:` for 24 new lines and exits 0; xUnit shows 18 new passing cases.

- [ ] **Step 6: Commit**

```powershell
git add src/ShellExtension/MenuPlacement.h src/ShellExtension/ShellExtension.vcxproj src/Shared/MenuPlacement.cs tests/
git commit -m "feat: menu placement rule in C++ and C#, pinned by one table"
```

---

### Task 3: The `showMainMenuReminder` setting, both readers

**Files:**
- Create: `src/ShellExtension/SettingsJson.h` (pure: `<string>`, `<string_view>`)
- Create: `src/ShellExtension/PackageIdentity.h`
- Modify: `src/ShellExtension/SettingsReader.h`, `src/ShellExtension/SettingsReader.cpp`, `src/ShellExtension/ShellExtension.vcxproj`
- Modify: `src/Shared/SettingsSchema.cs`, `docs/SETTINGS.md`
- Test: `tests/ShellExtension.Tests/FileFilterTests.cpp`, `tests/Engine.Tests/SettingsSchemaTests.cs` (new)

**Interfaces (Produces):**
- `inline bool rtclick::ReadJsonBool(const std::string& json, std::string_view name, bool defaultValue) noexcept` in `SettingsJson.h`. This is today's `ReadBoolField`, moved out of `SettingsReader.cpp`'s anonymous namespace unchanged so the test runner can reach it.
- `inline constexpr wchar_t rtclick::kPackageFamilyName[] = L"626LabsLLC.RightClicktoPNG_wz1chhb2h2v4a";` in `PackageIdentity.h`. `SettingsReader.cpp` builds its path from it; the literal at `SettingsReader.cpp:46` goes away.
- `rtclick::Settings` gains `bool showMainMenuReminder{true};`, filled by `SettingsReader::Read()`.
- `SettingsSchema` gains `public bool ShowMainMenuReminder { get; set; } = true;` (serialized as `showMainMenuReminder`).

- [ ] **Step 1: Write the failing C++ tests** (`#include "SettingsJson.h"`)

```cpp
    // --- showMainMenuReminder: the C++ reader against what the C# writer produces ---
    {
        using rtclick::ReadJsonBool;
        const std::string v012 = "{\r\n  \"schemaVersion\": 1,\r\n  \"showJpegVariants\": true,\r\n  \"confirmBeforeOverwrite\": false\r\n}";
        const std::string v013off = "{\r\n  \"schemaVersion\": 1,\r\n  \"showJpegVariants\": false,\r\n  \"confirmBeforeOverwrite\": true,\r\n  \"showMainMenuReminder\": false\r\n}";
        TEST(ReadJsonBool(v012, "showMainMenuReminder", true),            "Settings: 0.1.2.0 file without the field reads as true");
        TEST(ReadJsonBool(v012, "showJpegVariants", false),               "Settings: 0.1.2.0 file keeps showJpegVariants");
        TEST(!ReadJsonBool(v012, "confirmBeforeOverwrite", true),         "Settings: 0.1.2.0 file keeps confirmBeforeOverwrite");
        TEST(!ReadJsonBool(v013off, "showMainMenuReminder", true),        "Settings: reminder false reads false");
        TEST(ReadJsonBool("{\"showMainMenuReminder\": \"no\"}", "showMainMenuReminder", true), "Settings: non-bool reads as the default");
        TEST(ReadJsonBool("", "showMainMenuReminder", true),              "Settings: empty file reads as the default");
        TEST(ReadJsonBool("{\"showMainMenuReminder\"", "showMainMenuReminder", true), "Settings: truncated file reads as the default");
    }
```

- [ ] **Step 2: Write the failing xUnit tests** in `SettingsSchemaTests.cs`, all through `SettingsJsonContext.Default.SettingsSchema`:
  - `Defaults_have_the_reminder_on`: `SettingsSchema.Defaults().ShowMainMenuReminder` is `true`.
  - `A_0_1_2_file_without_the_field_reads_the_reminder_as_on`: deserialize `{"schemaVersion":1,"showJpegVariants":true,"confirmBeforeOverwrite":false}`; reminder `true`, `ShowJpegVariants` `true`, `ConfirmBeforeOverwrite` `false`.
  - `Reminder_off_round_trips`: serialize with `ShowMainMenuReminder = false`; the UTF-8 text contains `"showMainMenuReminder": false`; deserializing gives `false`.

- [ ] **Step 3: Run both to verify they fail** (missing header; missing property).

- [ ] **Step 4: Implement** the four interface changes. Add the field to the example and the table in `docs/SETTINGS.md`: "When `true`, the right-click submenu shows *Show in main menu…* while Windows keeps the app inside App extensions."

- [ ] **Step 5: Run both to verify they pass.** Also build `ShellExtension.vcxproj`: it must still compile with zero warnings.

- [ ] **Step 6: Commit**

```powershell
git add src/ShellExtension src/Shared/SettingsSchema.cs docs/SETTINGS.md tests/
git commit -m "feat: showMainMenuReminder setting, default on, read by both sides"
```

---

### Task 4: The reminder item in the flyout

**Files:**
- Create: `src/ShellExtension/MenuPlacementReader.h`, `src/ShellExtension/MenuPlacementReader.cpp`
- Create: `src/ShellExtension/ShowInMainMenuCommand.h`, `src/ShellExtension/ShowInMainMenuCommand.cpp`
- Modify: `src/ShellExtension/SubCommandOrder.h`, `ParentCommand.cpp` (`MakeSubCommand`), `dllmain.cpp`, `ShellExtension.vcxproj`
- Modify: `src/Package/Package.appxmanifest` (seventh `com:Class`; the comment says "Seven COM classes")
- Modify: `tests/ShellExtension.Tests/ShellExtension.Tests.vcxproj` (compile `MenuPlacementReader.cpp` into the test exe, the way `FileFilter.cpp` is)
- Modify: `docs/spec.md`, `src/ShellExtension/README.md` (CLSID table and file list), `CLAUDE.md` (CLSID gotcha: six commands)
- Test: `tests/ShellExtension.Tests/FileFilterTests.cpp`

**Interfaces:**
- Consumes: `MenuPlacementInputs`, `DecideMenuPlacement`, `ShouldShowReminder` (Task 2); `Settings::showMainMenuReminder`, `kPackageFamilyName` (Task 3); `FileFilter::ShouldShowParent`; the launch call recorded in Task 1.
- Produces:

```cpp
// MenuPlacementReader.h
MenuPlacementInputs ReadMenuPlacementInputs(HKEY userRoot, HKEY machineRoot,
                                            const wchar_t* contextMenuKey,
                                            const wchar_t* packageFamilyName) noexcept;
MenuPlacement CurrentMenuPlacement() noexcept;   // HKCU, HKLM, the real key, kPackageFamilyName

// ShowInMainMenuCommand.h
constexpr GUID CLSID_ShowInMainMenuCommand =
    { 0x99F24677, 0x4996, 0x4DAC, { 0xB7, 0xC9, 0xF8, 0x0C, 0x51, 0xA5, 0xA3, 0xB6 } };
class ShowInMainMenuCommand : public ExplorerCommandBase<ShowInMainMenuCommand> { /* GetTitle, GetState, Invoke */ };
```

- `SubCommand` gains `ShowInMainMenu`, last; `kSubCommandOrder` becomes `std::array<SubCommand, 6>`.

**Reader contract.** The real key is `Software\Microsoft\Windows\CurrentVersion\Explorer\ContextMenu`, with the sub-paths named in the `MenuPlacementInputs` comments. Key existence by `RegOpenKeyExW(..., KEY_READ)`; values by `RegGetValueW` with `RRF_RT_REG_DWORD`. `ERROR_FILE_NOT_FOUND` and `ERROR_PATH_NOT_FOUND` mean absent. Any other failure, including a wrong value type, sets `readFailed`. No writes, no key creation, no handles left open.

**Command contract.** `GetTitle`: `Show in main menu…`. `GetState`: `ECS_ENABLED` when `ShouldShowReminder(CurrentMenuPlacement(), SettingsReader::Read().showMainMenuReminder, FileFilter::ShouldShowParent(paths))`, otherwise `ECS_HIDDEN`. `Invoke`: the launch call that worked in Task 1 on `ms-settings:personalization-contextmenu`, result ignored, returns `S_OK`.

- [ ] **Step 1: Write the failing tests**

Update the order block: size 6, and `kSubCommandOrder[5] == SubCommand::ShowInMainMenu` named `"Order: 6 Show in main menu last"`; rename `"Order: 5 Settings last"` to `"Order: 5 Settings"`. In the DLL block, `Skip(5)` becomes `Skip(6)` named `"Enum: exact Skip over all six = S_OK"`.

Add a reader block. It builds a scratch tree under `HKEY_CURRENT_USER\Software\RTClickPngTests\<process id>`, passes `HKEY_CURRENT_USER` for both roots and `L"Software\\RTClickPngTests\\<pid>"` as `contextMenuKey` with package name `L"Test.Pkg_abc"`, and deletes the tree with `RegDeleteTreeW` at the end:

```cpp
    // Nothing written yet
    auto in0 = ReadMenuPlacementInputs(HKEY_CURRENT_USER, HKEY_CURRENT_USER, key, L"Test.Pkg_abc");
    TEST(!in0.readFailed && !in0.defaultStateKeyExists && !in0.tipSessionCount && !in0.ourPreference,
         "Reader: missing tree = everything absent, not a failure");
    // After writing DefaultState (key), Preferences\CustomizeMenuTipSessionCount=5,
    // Preferences\extensions\Test.Pkg_abc\Enabled=0, Preferences\ShowExtensions\Enabled=1 and DefaultEnabled=1
    TEST(in1.defaultStateKeyExists,                    "Reader: DefaultState key seen");
    TEST(in1.tipSessionCount == 5u,                    "Reader: tip counter read");
    TEST(in1.ourPreference == 0u,                      "Reader: our Enabled read");
    TEST(!in1.ourDefaultState,                         "Reader: our DefaultState absent");
    TEST(in1.showExtensionsUser == 1u && in1.showExtensionsMachine == 1u, "Reader: ShowExtensions user and machine read");
    TEST(DecideMenuPlacement(in1) == MenuPlacement::Demoted, "Reader: scratch tree decides Demoted");
    // After rewriting our Enabled as REG_SZ "1"
    TEST(in2.readFailed,                               "Reader: wrong value type = readFailed");
    TEST(DecideMenuPlacement(in2) == MenuPlacement::NotApplicable, "Reader: wrong type decides NotApplicable");
```

Do **not** assert through the real DLL whether `Show in main menu…` is visible: that depends on the machine's own registry and would differ between Dunder and CI.

- [ ] **Step 2: Run to verify they fail** (missing header, array size mismatch).

- [ ] **Step 3: Implement** the reader, the command, the enum entry, the `MakeSubCommand` case, the `dllmain.cpp` factory branch, and the manifest entry:

```xml
              <com:Class Id="99F24677-4996-4DAC-B7C9-F80C51A5A3B6"
                         Path="ShellExtension\ShellExtension.dll" ThreadingModel="STA" />
```

- [ ] **Step 4: Run the C++ suite.** Expected: exit 0, no `SKIP:` line, the new `Reader:` and `Order:` lines `ok`. Confirm afterward that `HKCU\Software\RTClickPngTests` is gone.

- [ ] **Step 5: Verify in the real menu.** Dev install block, then on Este's profile (currently demoted): right-click an image, open App extensions > Right Click to PNG. `Show in main menu…` is last; clicking it opens Personalization > Context menu. Turn us on there; the next right-click has us in the main menu and the item is gone. Turn us off again; the item is back. Shift + right-click while demoted: the classic flyout carries it too. Open `Package.appxmanifest` in the registered layout and confirm seven `com:Class` entries.

- [ ] **Step 6: Update the CLSID docs.** `docs/spec.md` (the `EnumSubCommands` row and command list gain the sixth command), `src/ShellExtension/README.md` (table row `ShowInMainMenu | {99F24677-4996-4DAC-B7C9-F80C51A5A3B6} | Submenu item 6, "Show in main menu…", only while demoted`, plus the new files), `CLAUDE.md` ("the six commands are its submenu").

- [ ] **Step 7: Commit**

```powershell
git add src tests docs/spec.md CLAUDE.md
git commit -m "feat(shell): Show in main menu reminder while Windows keeps us in App extensions"
```

---

### Task 5: The Settings app notice

**Files:**
- Create: `src/Settings/Services/MenuPlacementReader.cs`
- Modify: `src/Settings/MainWindow.xaml`, `src/Settings/MainWindow.xaml.cs`

**Interfaces:**
- Consumes: `MenuPlacement`, `MenuPlacementInputs`, `MenuPlacementRule.Decide` (Task 2); `SettingsSchema.ShowMainMenuReminder` (Task 3); `Paths.PackageFamilyName`.
- Produces: `public static MenuPlacement RTClickPng.Settings.Services.MenuPlacementReader.Current()`. Same paths and the same absent/failed mapping as the C++ reader: a missing key or value is absent; a value whose kind is not `RegistryValueKind.DWord`, or any exception, sets `ReadFailed`. `Microsoft.Win32.Registry`, read-only opens.

**Window changes.** Decisions the design left open, fixed here:

- The window stops being a fixed 520 x 360: `Width="520"`, `SizeToContent="Height"`, `MinHeight="360"`, still `ResizeMode="NoResize"`. With no notice it looks as it does today.
- A new grid row between the gradient rule and the toggles holds `NoticePanel` (a `Border`, `Visibility="Collapsed"` by default) containing `NoticeTitle`, `NoticeBody`, `OpenMenuSettingsButton` and `ReminderRow` (label plus `ReminderToggle`, a `CheckBox` in the existing `ToggleSwitch` style).
- `OpenMenuSettingsButton` gets its own `ControlTemplate` (the window has no button today, and the default template is system-themed). Use only colors already in the file: `#17D4FA` fill, `#0F1F31` text, `#E6EBF3` and `#8E9BAD` for the notice text.
- Copy, exact:

| State | `NoticeTitle` | `NoticeBody` | `ReminderRow` |
|---|---|---|---|
| `Demoted` | Windows moved Right Click to PNG into App extensions. | Turn it on under App extensions to bring it back to the main right-click menu. | visible |
| `ExtensionsHidden` | Windows is hiding app extensions. | Turn on the App extensions submenu, or turn on Right Click to PNG, to see it in the right-click menu. | collapsed |
| `InMainMenu`, `NotApplicable` | (panel collapsed) | | |

  Button: `Open Windows menu settings`. Toggle label: `Remind me in the right-click menu`.

- Code-behind: `private void RefreshPlacement()` sets the panel from `MenuPlacementReader.Current()`; any exception collapses the panel and is **not** passed to `App.LogFailure`. It runs in the constructor after the toggles load and on the window's `Activated` event. `OnOpenMenuSettingsClicked` runs `Process.Start(new ProcessStartInfo("ms-settings:personalization-contextmenu") { UseShellExecute = true })` inside a try/catch that does nothing. `OnReminderToggled` follows `OnShowJpegToggled` (guard on `_loaded`, set `_current.ShowMainMenuReminder`, `_service.Write(_current)`). `ReminderToggle.IsChecked` loads with the other two toggles.

- [ ] **Step 1: Implement the reader, the XAML and the code-behind** as above. There is no test project for the WPF app; the rule it calls is pinned in Task 2.

- [ ] **Step 2: Build and run the full suites.** `dotnet build src/Settings/Settings.csproj -c Release -r win-x64` with zero warnings; `dotnet test` still green.

- [ ] **Step 3: Verify by hand on the dev install** (dev install block first):
  - Demoted: the notice shows the `Demoted` copy, the button opens Personalization > Context menu, the window is taller and nothing is clipped.
  - Turn us on in Windows, click back on our window: the notice is gone without restarting the app. Turn us off: it returns on the next activation.
  - Reminder toggle off: `settings.json` gains `"showMainMenuReminder": false`, the flyout item is gone on the next right-click, the notice stays.
  - App extensions submenu off in Windows: the `ExtensionsHidden` copy, no reminder row.
  - Windows in light mode and in dark mode: the notice and button stay brand-dark; no system-themed chrome.
  - The Store "Open" path: launch from the Start tile; the window opens (the `InvariantGlobalization` trap in `CLAUDE.md` is why this is checked on a packaged install and not from `dotnet run`).

- [ ] **Step 4: Commit**

```powershell
git add src/Settings
git commit -m "feat(settings): notice and shortcut when Windows keeps the app in App extensions"
```

---

### Task 6: Words, privacy, version, release copy

**Files:**
- Modify: `README.md`, `PRIVACY.md`, `CHANGELOG.md`, `CLAUDE.md`, `docs/ms-store-submission-playbook.md`, `Directory.Build.props`, `src/Package/Package.appxmanifest`
- Create: `docs/release/v0.1.3.0.md` (same sections as `docs/release/v0.1.2.0.md`)
- Outside this repo: a PR on `626Labs-LLC/626Labs-LLC.github.io` for the privacy text; an issue there for any product-page copy

- [ ] **Step 1: README.** Under "What it does", after the both-menus paragraph: on current Windows 11 the entry sits inside **App extensions** until you turn the app on at Settings > Personalization > Context menu, and the submenu's *Show in main menu…* takes you there. Troubleshooting gets a new **first** entry, "It's inside App extensions", with that step. Rewrite the "I don't see any Right Click PNG verbs" entry: "Show more options" is off by default now, Shift + right-click still opens the classic menu, and the `{86ca1aa0-…}` registry tweak no longer changes anything once the new menu is live, so its script moves to a short note for older builds. Update the Settings section (three toggles) and the test counts in the build steps to the numbers the suites now print.

- [ ] **Step 2: Privacy, three places together.** `PRIVACY.md` (new effective date) and the README Privacy section change "two settings toggles" to three, and add: the app reads Windows' context menu preference to decide whether to show the reminder, and never changes it. Open the matching PR for `privacy-rtclickpng` on the site repo (local clone `626labs-hub\`); do not merge it ahead of the Store submission.

- [ ] **Step 3: CHANGELOG, CLAUDE.md, playbook.** `CHANGELOG.md`: a `[0.1.3.0]` entry (Added: the reminder item, the Settings notice, the `showMainMenuReminder` setting; Changed: troubleshooting for the new Windows menu). `CLAUDE.md`: the "Verbs missing" gotcha now starts with App extensions and says the classic-menu tweak is inert on current Windows; the version example moves to `0.1.3.0`. Playbook: a trap entry, "Windows demotes third-party verbs to App extensions by default (Nov 2026)", with the keys and the fact that they are undocumented.

- [ ] **Step 4: Version.** `0.1.3.0` in `Version`, `AssemblyVersion`, `FileVersion` (`Directory.Build.props`) and `Identity.Version` (`Package.appxmanifest`).

- [ ] **Step 5: Release copy.** `docs/release/v0.1.3.0.md`: the Store description line, What's new text, and reviewer notes saying the new menu item opens a Windows Settings page, reads one Windows preference, writes nothing outside the app's own settings file, and makes no network call. Compare `01-right-click-menu.png` with the menu as it looks now and note in the file whether it needs recapturing.

- [ ] **Step 6: Verify and commit.** `git grep -n "two settings toggles"` returns nothing; `git grep -n "0\.1\.2\.0" -- Directory.Build.props src/Package/Package.appxmanifest` returns nothing; both suites pass.

```powershell
git add -A
git commit -m "docs: App extensions guidance, privacy disclosure, 0.1.3.0"
```

---

### Task 7: Full verification on the real package

No code. Results go in `docs/release/v0.1.3.0.md` under a "Verification" heading.

- [ ] **Step 1: Both suites from clean**, with the commands at the top. Expected: xUnit all passing, C++ runner exit 0 with no `SKIP:` line.

- [ ] **Step 2: The spec's manual matrix on the dev install**, every line of "Testing > Manual" in the spec, including the five existing commands on `.webp`, `.png` and a multi-selection (nothing about them may have changed).

- [ ] **Step 3: Upgrade path with signed packages** (as in `docs/superpowers/specs/2026-10-11-classic-menu-parent-design.md`, Testing): remove the dev install; install a signed 0.1.2.0 `.msix` built from `main`; turn us **on** in Windows; install the signed 0.1.3.0 `.msix` over it. Record: whether the Windows switch is still on afterward, whether the item is absent (it must be, we are in the main menu), and whether the update needed an Explorer restart. Repeat with the switch **off**: after the update the item appears.

  If the Windows switch does not survive an update, stop and tell Este before submitting: every Store update would demote users again, which changes what the listing and the What's new text must say.

- [ ] **Step 4: Commit the verification notes.** Then hand back to Este for the Store submission (`docs/ms-store-submission-playbook.md`). The GitHub Release waits until the update is live.
