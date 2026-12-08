#pragma once
#include "ExplorerCommandBase.h"

namespace rtclick {

// ShowInMainMenu -> reminder item, visible only while Windows keeps us in "App extensions" and the
// user's reminder setting is on.  Opens Settings > Personalization > Context menu.
// CLSID is ABI and matches Package.appxmanifest <com:Class Id="...">; never renumber.
constexpr GUID CLSID_ShowInMainMenuCommand =
    { 0x99F24677, 0x4996, 0x4DAC, { 0xB7, 0xC9, 0xF8, 0x0C, 0x51, 0xA5, 0xA3, 0xB6 } };

class ShowInMainMenuCommand : public ExplorerCommandBase<ShowInMainMenuCommand>
{
public:
    IFACEMETHODIMP GetTitle(IShellItemArray*, LPWSTR* title) noexcept override;
    IFACEMETHODIMP GetState(IShellItemArray*, BOOL okToBeSlow, EXPCMDSTATE* state) noexcept override;
    IFACEMETHODIMP Invoke(IShellItemArray* items, IBindCtx*) noexcept override;
};

} // namespace rtclick
