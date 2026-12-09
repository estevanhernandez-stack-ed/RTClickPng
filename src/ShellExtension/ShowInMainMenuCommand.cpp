#include "pch.h"
#include <shellapi.h>   // pch.h defines WIN32_LEAN_AND_MEAN
#include "ShowInMainMenuCommand.h"
#include "FileFilter.h"
#include "SettingsReader.h"
#include "MenuPlacement.h"
#include "MenuPlacementReader.h"

namespace rtclick {

IFACEMETHODIMP ShowInMainMenuCommand::GetTitle(IShellItemArray*, LPWSTR* title) noexcept
{
    return SHStrDupW(L"Show in main menu…", title);
}

IFACEMETHODIMP ShowInMainMenuCommand::GetState(IShellItemArray* items, BOOL, EXPCMDSTATE* state) noexcept
{
    const bool show = ShouldShowReminder(CurrentMenuPlacement(),
                                         SettingsReader::Read().showMainMenuReminder,
                                         FileFilter::ShouldShowParent(GetSelectionPaths(items)));
    *state = show ? ECS_ENABLED : ECS_HIDDEN;
    return S_OK;
}

IFACEMETHODIMP ShowInMainMenuCommand::Invoke(IShellItemArray*, IBindCtx*) noexcept
{
    // Proven from inside DllHost.exe.  The Ex form with SEE_MASK_FLAG_NO_UI so a launch failure (Settings
    // blocked by policy, say) never puts an error box up from Explorer's host.  SEE_MASK_NOASYNC because the
    // surrogate may go away soon after this returns, and an async launch could be cut off.  Fire and forget:
    // a failure here has nowhere useful to go.
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
    sei.lpVerb = L"open";
    sei.lpFile = L"ms-settings:personalization-contextmenu";
    sei.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&sei);
    return S_OK;
}

} // namespace rtclick
