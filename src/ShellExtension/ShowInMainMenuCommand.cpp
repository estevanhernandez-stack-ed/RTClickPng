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
    // Proven from inside DllHost.exe.  Fire and forget: a failure here has nowhere useful to go.
    ShellExecuteW(nullptr, L"open", L"ms-settings:personalization-contextmenu", nullptr, nullptr, SW_SHOWNORMAL);
    return S_OK;
}

} // namespace rtclick
