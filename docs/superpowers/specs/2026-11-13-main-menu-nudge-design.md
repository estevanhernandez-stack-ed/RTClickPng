# Windows demoted us to "App extensions": a way back to the main menu

**Date:** 2026-11-13 · **Approved:** 2026-11-21 · **Detection check run:** 2026-12-08 (passed) · **Ships in:** 0.1.3.0, on its own, ahead of the overwrite prompt

## Why

Windows 11 shipped a customizable right-click menu in KB5127936 (optional, 2026-10-28; reported to reach everyone with the November 2026 update, as a gradual rollout). Third-party app commands no longer appear in the main menu by default. They sit in an **App extensions** submenu until the user turns each app on under **Settings > Personalization > Context menu**.

Confirmed on Dunder (build 26320.9876) on 2026-11-13: with our toggle off, the path to a conversion is **App extensions > Right Click to PNG > Convert to PNG**. With it on, we are back in the main menu.

The whole product is "right-click, convert". After the update a new user installs the app, right-clicks an image, and sees nothing of ours at the top level. An existing user sees the entry disappear. Neither is told why. Microsoft has published no developer guidance, and nothing in the manifests on Dunder suggests a way to ask for main-menu placement (see Constraints).

## Goals

- A user who finds us inside App extensions is told, right there, that one switch puts us back in the main menu, and is taken to that switch.
- A user who opens our Settings app while we are demoted sees the same step with a button.
- A user reading the Store listing, the README or the site before or after installing learns where the entry lives and how to promote it.
- Users on Windows builds without the new menu see no change at all.

## Non-goals

- A second entry point outside the context menu (an "Open with" handler). Held in reserve; see Approaches.
- The overwrite prompt (Replace / Keep both / Cancel). It moves from 0.1.3.0 to 0.1.4.0.
- Any change to the five existing commands, their order, or their CLSIDs.

## Anti-goals

- **We never write Windows' context menu preference ourselves.** The user owns that switch.
- No nagging. The reminder can be turned off for good, and it never appears when it isn't needed or when we can't tell.
- No runtime network call, no telemetry, nothing that modifies an original file. Opening a Windows Settings page is a local shell launch.

## Constraints

**What Windows does, as observed on Dunder.** None of this is documented by Microsoft; treat every key as subject to change.

| Fact | Where |
|---|---|
| Per-user, per-app switch | `HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\ContextMenu\Preferences\extensions\<PackageFamilyName>\Enabled` (DWORD, `1` = main menu, `0` = submenu) |
| Apps Windows turns on by default | `HKCU\...\Explorer\ContextMenu\DefaultState\extensions\<PackageFamilyName>\Enabled`. Only `Microsoft.MicrosoftOfficeHub` (Ask Copilot) is listed. Its manifest declares the verb with the same `desktop5:ItemType` / `desktop5:Verb` markup everyone uses, so default-on looks like a Microsoft-side list. This is an inference, not a Microsoft statement. |
| Machine defaults | `HKLM\...\Explorer\ContextMenu\Preferences\ShowExtensions\DefaultEnabled = 1` (the App extensions submenu is on), `ShowMore\DefaultEnabled = 0` (the classic "Show more options" entry is off by default), `ShowCustomizeMenu\DefaultEnabled = 1` |
| Per-user overrides of those | `HKCU\...\Explorer\ContextMenu\Preferences\<Name>\Enabled`, seen for `ShowMore` |
| Evidence the new menu has run for this user | The whole `HKCU\...\Explorer\ContextMenu` key is absent on a fresh profile and is created by the first right-click, with `DefaultState\extensions` and `Preferences\CustomizeMenuTipSessionCount` (step 0 results, below). The `HKLM` defaults above exist before that, so they are not evidence. |
| Deep link | `ms-settings:personalization-contextmenu` opens Settings on Personalization > Context menu. Verified on Dunder by reading the page that opened. `ms-settings:personalization-contextmenu-extensions` also exists and landed on the same page. |

**Product commitments** (`CLAUDE.md`): no runtime network; originals never modified; any change to what the app writes locally is disclosed in `PRIVACY.md`, the README Privacy section, and `626labs.dev/privacy.html` together. Reading the registry is not a write. The new settings field below is, so the three-place disclosure applies.

**Shell extension rules:** it runs in Explorer's surrogate host, so everything stays thin and `noexcept`. CLSIDs are permanent ABI.

**Package Family Name:** hardcoded in `src/Shared/Paths.cs` and `src/ShellExtension/SettingsReader.cpp`. This work must not add a third copy.

## Approaches

**A. Tell them in our app and our listing.** The Settings app detects demotion and offers a button to the Windows page; the same step goes in the Store listing, README and site. No shell extension change. Rejected as the whole answer: existing users never open the Settings app, so the people losing the entry are the ones this misses.

**B. A, plus a reminder inside our own flyout. Chosen by Este, 2026-11-13.** A sixth item, visible only while we are demoted, opens the Windows page directly. It meets users in the one place they already are. Costs one new permanent CLSID and one registry read when the menu opens.

**C. A second door that skips the menu.** Register as an "Open with" handler for image types. Survives anything Microsoft does to app extensions, but it puts us in Open with and default-app pickers for every image type and covers only one action. Held unless B proves not enough.

**Ruled out:** setting `Enabled = 1` ourselves. It overrides a choice Windows gave the user, invites Store trouble, and rests on an undocumented key.

## Design

### Step 0: settle the detection signal before building on it

The reminder is only correct if we can tell three situations apart: this Windows has no new menu; it has the new menu and we are in the submenu; it has the new menu and we are in the main menu. The rollout is gradual, so a machine may carry the registry defaults before the new menu is live for that user.

Check on a second machine (NoteKneser) and, if it already has the new menu, on a fresh local user profile on either machine:

1. A machine or profile where the new menu is not live: which of the keys in Constraints exist.
2. A profile where the new menu is live and nothing has been customized: which keys exist, in particular whether `Preferences\extensions\<our PFN>` exists yet and whether `CustomizeMenuTipSessionCount` does.
3. Toggling us on and off in Settings: the value transitions, and whether the next menu open reflects it without restarting Explorer.
4. From the packaged processes (the surrogate host and the Settings app): that reads of these keys return the real values, and that launching the `ms-settings:` link works from each.
5. With the classic-menu tweak applied (`HKCU\Software\Classes\CLSID\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\InprocServer32`, see README Troubleshooting): whether Windows still honors it now, and what the user sees.

**This is a gate, run before the decision tables are written.** The interactive parts (right-clicking, toggling in Windows Settings, a second machine) are Este's; the registry reads are scripted so each check is "run the script, do one thing, run it again". Results are recorded in this document, then the rule is written once. They may change the rule below; the states and the fail-closed principle do not change.

**Machines.** No machine without the new menu is available. Check 1 is therefore not run on hardware: the "no new menu" case is covered by the decision-table tests alone (Este's call, 2026-11-13). Check 2 needs a profile where the new menu is live and nothing has been customized. NoteKneser serves if it is in that state; otherwise a throwaway local user on Dunder, created only with Este's go-ahead.

**Acceptance bar.** The signal for "new menu present" passes if it is present on a profile where the new menu is live and nothing has been customized. Its absence on a Windows build without the new menu cannot be observed here, so that half rests on two things: the signal must be a per-user value written by the running menu (not a machine-wide default installed with the update), and the fail-closed tests. The gradual-rollout false positive in Risks stays open on that basis.

**Fallback if nothing passes (Este's decision, 2026-11-13).** 0.1.3.0 ships the Settings app notice and the words (README, Store listing, site, privacy) and nothing else. No new CLSID is registered, `SubCommandOrder.h` stays at five, and `showMainMenuReminder` is not added. In that case the notice is shown from the weaker evidence available in the Settings app, where a wrong guess costs one ignorable line and not a permanent menu item. The reminder item follows in a later release once the signal is solid. The CLSID above stays reserved for it.

### Step 0 results (2026-12-08)

Run by Este on Dunder, build 26320.10022 (26H2), in a throwaway standard-user account (`rtclick-test`) that had never signed in. The app was the developer-signed 0.1.2.2 already installed on the machine, registered for the account with `Add-AppxPackage -RegisterByFamilyName`. The account, its profile and the check scripts were removed afterward.

| Check | Result |
|---|---|
| 1. No new menu | Not run, as agreed. Covered by the decision-table tests. |
| 2. New menu live, nothing customized | **Before the first right-click, `HKCU\...\Explorer\ContextMenu` does not exist at all**, while every `HKLM` default is already there. The first right-click showed Customize menu and App extensions, with us inside App extensions and not in the main menu. That one menu open created `DefaultState\extensions` (empty) and `Preferences\CustomizeMenuTipSessionCount`. `Preferences\extensions\<our PFN>` did not exist yet. |
| 3. Toggling | Turning us on wrote `Preferences\extensions\<our PFN>\Enabled = 1`, and the next menu open had us in the main menu with nothing restarted. Turning us off wrote `Enabled = 0` and put us back in App extensions. Opening the Customize page also wrote `CustomizeMenuTipDismissed = 1`. |
| 4. Reads and the deep link from the packaged processes | **Passed for the shell extension, 2026-12-08** (plan Task 1). A throwaway build was installed and the parent verb was activated out of process, the way Explorer does it. From inside `DllHost.exe` the extension read our `Enabled` (0), the tip counter (11), the machine `ShowExtensions\DefaultEnabled` (1), opened the `DefaultState` key, and got "not found" (error 2) for the absent per-user `ShowExtensions` value. All matched a direct read. `ShellExecuteW` on `ms-settings:personalization-contextmenu` returned success and Settings was on Personalization > Context menu. The Settings app side is checked when its notice is built. |
| 4b. Does the Windows switch survive package changes | With the switch **off**: it stayed `0` through an uninstall, an in-place update to a higher version, a removal and a reinstall. The **on** state is still to be tested (plan Task 7). |
| 5. Classic-menu tweak | **Windows no longer honors it.** The tweak key was written to the account (confirmed afterward by reading its registry hive: `InprocServer32` with an empty default value), Explorer was restarted, and the menu was unchanged: still the new menu, with App extensions. |

**Verdict: the signal passes the acceptance bar, so the full approach B ships.** The per-user keys are written by the running menu and are absent on a profile where the menu has not run, even with the machine-wide defaults installed. That is the distinction the bar asked for.

What the results changed:

- **"New menu present" is settled** (rule below).
- **The classic-menu tweak leaves the rule.** A user who applied it before the update now has the new menu like everyone else, so treating the tweak key as "not applicable" would hide the reminder from people who need it. Detection no longer reads that key.
- **Never toggled means demoted.** Our `Preferences` value is absent until the user first flips the switch, and absent was observed as "inside App extensions".
- `CustomizeMenuTipSessionCount` read 5 right after the first right-click, so it is not a count of menu opens. Only its existence is used.

Still unobserved: the value Windows writes when the App extensions submenu is turned off (`ExtensionsHidden`). `Preferences\ShowExtensions\Enabled = 0` is inferred from the `ShowMore` pattern (`HKLM ...\ShowMore\DefaultEnabled` pairs with `HKCU ...\ShowMore\Enabled`). On build 26320.10022 the Personalization > Context menu page has no switch for it at the top level: the page lists Send to, Print, Create shortcut, Copy as path, Rotate image, an App extensions entry that opens the per-app list, Arrange primary actions inline, cloud storage actions, Show "Customize menu", Show more options, and Move Properties. A by-hand pass on 2026-12-08 did find one: Windows labels it "Show app extensions submenu". It was not flipped, so the value it writes is still the inferred one. The state stays in the rule because it is cheap and fails closed; the by-hand session in the plan checks the per-app page for a switch.

### Placement states

One decision, computed the same way in C++ and C#:

| State | Meaning | Rule (after step 0) |
|---|---|---|
| `NotApplicable` | No new menu, or we can't tell | The new-menu evidence is absent, or any read fails or returns something unexpected |
| `InMainMenu` | Nothing to do | New menu present and our `Preferences` value is `1`, or it is absent and `DefaultState` lists us as `1` |
| `Demoted` | We are inside App extensions | New menu present, extensions submenu on, and our value is `0` or absent |
| `ExtensionsHidden` | The user turned the App extensions submenu off; we are not in the menu at all | New menu present, we are not `InMainMenu`, and the submenu is off: `Preferences\ShowExtensions\Enabled = 0`, or that value is absent and `HKLM`'s `ShowExtensions\DefaultEnabled = 0`. The per-user value is still to be observed. |

**"New menu present"** means any one of these exists under `HKCU\...\Explorer\ContextMenu`: the `DefaultState` key, the `Preferences\CustomizeMenuTipSessionCount` value, or our own `Preferences\extensions\<PFN>\Enabled` value. All three are written only by the running menu or its Customize page. Any one is enough, so the rule survives Microsoft retiring the tip counter. The bare `ContextMenu` key is not used: it is the widest name of the four, and nothing here shows what older builds kept there. **Fail closed:** anything unexpected resolves to `NotApplicable`, which shows nothing.

One consequence, accepted: on the very first right-click after the update the keys may not exist yet, so the reminder can be missing that once. Likewise a user who opens our Settings app before right-clicking anything sees no notice.

The rule is pure logic over a handful of optional integers, kept separate from the registry reads so both test runners can cover the table without touching the registry.

**The classic menu.** Since 0.1.2.0 the same flyout is served in the classic menu, and the shell extension can't tell which menu is hosting it. So while we are `Demoted`, the reminder also appears when someone opens the classic menu with Shift + right-click. That is accepted: it is still true, and still useful. The registry tweak that used to force the classic menu everywhere no longer works once the new menu is live (step 0, check 5), so it plays no part in detection: those users are in App extensions like everyone else and get the reminder.

### Shell extension: the reminder item

- New command `ShowInMainMenuCommand`, new permanent CLSID **`99F24677-4996-4DAC-B7C9-F80C51A5A3B6`** (minted 2026-11-13).
- Registered the way `CLAUDE.md` requires for a new command: a `com:Class` in the manifest's `SurrogateServer`, a `SubCommand` entry, a case in `MakeSubCommand`, and a `dllmain.cpp` factory branch.
- **Title:** `Show in main menu…`
- **Position:** last, after `Settings…`. The conversion commands stay where muscle memory expects them. `SubCommandOrder.h` becomes six entries.
- **GetState:** visible only when the parent's gate passes, the placement state is `Demoted`, and the reminder setting (below) is on. Otherwise hidden.
- **Invoke:** shell-launch `ms-settings:personalization-contextmenu`. Fire and forget, no message box on failure.
- Placement detection lives in its own small unit beside `SettingsReader`, with the registry reads apart from the decision table.
- The Package Family Name moves to one C++ constant shared by `SettingsReader.cpp` and the new unit, so the count of hardcoded copies stays at two (C# and C++).

`ExtensionsHidden` needs no menu behavior: in that state we are not in the menu.

### Settings: one new toggle

A third field in `settings.json`, `showMainMenuReminder`, default `true`. `SettingsSchema.cs`, `SettingsService`, and the hand-rolled reader in `SettingsReader.cpp` all learn it. A missing field reads as `true`, so existing settings files need no migration.

### Settings app: the notice

- A notice between the header rule and the toggles, shown only in `Demoted` or `ExtensionsHidden`.
  - `Demoted`: **Windows moved Right Click to PNG into App extensions.** Turn it on under App extensions to bring it back to the main right-click menu.
  - `ExtensionsHidden`: **Windows is hiding app extensions.** Turn on the App extensions submenu, or turn on Right Click to PNG, to see it in the right-click menu.
  - One button: **Open Windows menu settings**, launching the same deep link.
  - In `Demoted`, a toggle row under it: **Remind me in the right-click menu**, bound to `showMainMenuReminder`.
- State is re-read when the window regains focus, so the notice clears when the user comes back from Windows Settings.
- No first-run flag and no stored "seen" state. The Store's Open button launches this window, so the notice is the first-run experience for as long as it applies.
- The window is fixed at 520 x 360 today and must grow to fit the notice. Styling follows the existing window (colors, toggle style, type).
- Registry access stays out of the Engine. The Native AOT Engine references `Shared`; whatever goes into `Shared` must not pull registry code into the Engine's publish.

### Words everywhere else

- **`README.md`:** a short note under "What it does" on where the entry appears on current Windows. Troubleshooting gets a new first entry, "It's inside App extensions", with the promote step. The classic-menu entry is corrected: "Show more options" is now off by default, Shift + right-click still opens the classic menu, and the registry tweak that forced the classic menu no longer does anything on current Windows, so "check for the tweak first" stops being the first move for a missing-verbs report.
- **Store listing:** one line in the description and the What's new text for 0.1.3.0. Reviewer copy in `docs/release/v0.1.3.0.md` explains the new item and that it opens a Windows Settings page. Check screenshot `01-right-click-menu.png` against the new default menu and decide then whether to recapture.
- **626labs.dev:** file an issue for the privacy section change and any product copy. Another agent makes site changes.
- **Privacy, three places together:** `PRIVACY.md`, the README Privacy section, and the site's `privacy-rtclickpng` section change "two settings toggles" to three, and say that the app reads Windows' context menu preference to decide whether to show the reminder and never changes it.
- **`CHANGELOG.md`, `CLAUDE.md`** (CLSID gotcha gains the sixth command; "Verbs missing" reports now start with App extensions), **`docs/spec.md`** and **`src/ShellExtension/README.md`** (CLSID table), **`docs/ms-store-submission-playbook.md`** (a new trap entry for this change), **`BACKLOG.md`** if anything is deferred.
- **Version:** 0.1.3.0 in the four places `CLAUDE.md` lists.

## Error handling

Every new shell extension method is `noexcept` and returns an HRESULT. A failed registry open or read, a wrong value type, or a missing key resolves to `NotApplicable`. A failed shell launch is silent. In the Settings app, detection failure hides the notice and is not logged as a crash.

## Testing

- **C++ runner:** `SubCommandOrder` pinned at six entries with the reminder last; the placement decision table, including every fail-closed row. The `FileFilter` matrix stays green.
- **xUnit:** the same decision table for the C# side; `settings.json` round-trip with the new field, and a file without the field reading as `true`.
- **Manual, on a dev install** (Dunder currently has a developer-signed 0.1.2.2; replace it):
  - Demoted: the item appears last in our flyout inside App extensions; invoking it opens Personalization > Context menu.
  - Turn us on in Windows: we are in the main menu and the item is gone.
  - Reminder toggle off: the item is gone while still demoted; the Settings notice remains.
  - App extensions submenu off: the Settings notice shows the `ExtensionsHidden` text.
  - Settings notice clears after returning from Windows Settings.
  - A machine or profile without the new menu: not available, covered by the decision-table tests.
  - Shift + right-click while demoted: the classic menu's flyout carries the item too.
  - The notice stays brand-dark like the rest of the window under both the light and dark system themes; nothing system-themed leaks in (a default button template, for example).
- **Upgrade path with a signed `.msix`,** as in the 0.1.2.0 design: install 0.1.2.0, turn us on in Windows, update to 0.1.3.0 in place, and confirm the Windows switch survives the update and the item does not appear.

## Risks

- **Undocumented keys.** If Microsoft renames them, the reminder and the notice quietly stop appearing. The README, listing and site copy still carry the step. Accepted.
- **Gradual rollout false positive.** A reminder shown to someone who doesn't need it. Step 0 showed the evidence keys are written by the running menu, not installed with the update, which is the best available answer. It could not be checked on a Windows build without the new menu, so this stays open; fail closed covers the rest.
- **Microsoft ships a supported way** to request placement or to query state. Revisit the detection then.

## Left to the builder

File and class layout beyond what is named above, the notice's exact layout and sizing, how the window grows, where the C# detection lives so long as the Engine stays free of registry code, and test names.
