#pragma once
#include <windows.h>
#include "MenuPlacement.h"

// Reads the registry values that say where Windows 11 put this app's right-click verb.  Read-only:
// no writes, no key creation, no handles left open.  The decision itself lives in MenuPlacement.h.
namespace rtclick {

/// <summary>
/// Fill MenuPlacementInputs from <paramref name="userRoot"/> and <paramref name="machineRoot"/>,
/// under <paramref name="contextMenuKey"/> (the Explorer\ContextMenu path, no leading backslash).
/// A missing key or value is absent.  Any other failure, a wrong value type included, sets readFailed.
/// </summary>
MenuPlacementInputs ReadMenuPlacementInputs(HKEY userRoot, HKEY machineRoot,
                                            const wchar_t* contextMenuKey,
                                            const wchar_t* packageFamilyName) noexcept;

/// <summary>Placement on this machine, right now: HKCU, HKLM, the real Windows key, our package family name.</summary>
MenuPlacement CurrentMenuPlacement() noexcept;

} // namespace rtclick
