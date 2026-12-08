#include "pch.h"
#include "MenuPlacementReader.h"
#include "PackageIdentity.h"

namespace rtclick {

namespace {
    constexpr wchar_t kContextMenuKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\ContextMenu";

    /// Format "<base>\<tail>" into a fixed buffer.  False if it does not fit; no allocation, so noexcept holds.
    /// _TRUNCATE makes an overflow return -1.  Plain swprintf_s would call the CRT invalid-parameter handler,
    /// which ends the host process.
    template <size_t N>
    bool JoinPath(wchar_t (&out)[N], const wchar_t* base, const wchar_t* tail) noexcept
    {
        return _snwprintf_s(out, N, _TRUNCATE, L"%ls\\%ls", base, tail) > 0;
    }

    /// Same, with the package family name in the middle: "<base>\<before><pfn><after>".
    template <size_t N>
    bool JoinPathWithPackage(wchar_t (&out)[N], const wchar_t* base, const wchar_t* before,
                             const wchar_t* pfn, const wchar_t* after) noexcept
    {
        return _snwprintf_s(out, N, _TRUNCATE, L"%ls\\%ls%ls%ls", base, before, pfn, after) > 0;
    }

    /// Read one DWORD.  Absent leaves <paramref name="out"/> empty; any other error sets <paramref name="failed"/>.
    void ReadDword(HKEY root, const wchar_t* subKey, const wchar_t* value,
                   std::optional<std::uint32_t>& out, bool& failed) noexcept
    {
        DWORD data = 0;
        DWORD size = sizeof(data);
        const LSTATUS rc = RegGetValueW(root, subKey, value, RRF_RT_REG_DWORD, nullptr, &data, &size);
        if (rc == ERROR_SUCCESS)                                   out = data;
        else if (rc == ERROR_FILE_NOT_FOUND || rc == ERROR_PATH_NOT_FOUND) out.reset();
        else                                                       failed = true;
    }

    /// Does the key exist?  Absent is false; any other error sets <paramref name="failed"/>.
    bool KeyExists(HKEY root, const wchar_t* subKey, bool& failed) noexcept
    {
        HKEY h{};
        const LSTATUS rc = RegOpenKeyExW(root, subKey, 0, KEY_READ, &h);
        if (rc == ERROR_SUCCESS) { RegCloseKey(h); return true; }
        if (rc != ERROR_FILE_NOT_FOUND && rc != ERROR_PATH_NOT_FOUND) failed = true;
        return false;
    }
}

MenuPlacementInputs ReadMenuPlacementInputs(HKEY userRoot, HKEY machineRoot,
                                            const wchar_t* contextMenuKey,
                                            const wchar_t* packageFamilyName) noexcept
{
    MenuPlacementInputs in{};
    if (!contextMenuKey || !packageFamilyName) { in.readFailed = true; return in; }

    wchar_t defaultState[512], tip[512], ourPref[512], ourDefault[512], showUser[512], showMachine[512];
    if (!JoinPath(defaultState, contextMenuKey, L"DefaultState")
        || !JoinPath(tip, contextMenuKey, L"Preferences")
        || !JoinPathWithPackage(ourPref, contextMenuKey, L"Preferences\\extensions\\", packageFamilyName, L"")
        || !JoinPathWithPackage(ourDefault, contextMenuKey, L"DefaultState\\extensions\\", packageFamilyName, L"")
        || !JoinPath(showUser, contextMenuKey, L"Preferences\\ShowExtensions")
        || !JoinPath(showMachine, contextMenuKey, L"Preferences\\ShowExtensions"))
    {
        in.readFailed = true;   // path too long (truncated): fail closed
        return in;
    }

    in.defaultStateKeyExists = KeyExists(userRoot, defaultState, in.readFailed);
    ReadDword(userRoot,    tip,         L"CustomizeMenuTipSessionCount", in.tipSessionCount,       in.readFailed);
    ReadDword(userRoot,    ourPref,     L"Enabled",                      in.ourPreference,         in.readFailed);
    ReadDword(userRoot,    ourDefault,  L"Enabled",                      in.ourDefaultState,       in.readFailed);
    ReadDword(userRoot,    showUser,    L"Enabled",                      in.showExtensionsUser,    in.readFailed);
    ReadDword(machineRoot, showMachine, L"DefaultEnabled",               in.showExtensionsMachine, in.readFailed);
    return in;
}

MenuPlacement CurrentMenuPlacement() noexcept
{
    return DecideMenuPlacement(
        ReadMenuPlacementInputs(HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE, kContextMenuKey, kPackageFamilyName));
}

} // namespace rtclick
