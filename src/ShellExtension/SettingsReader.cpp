#include "pch.h"
#include "SettingsReader.h"
#include "SettingsJson.h"
#include "PackageIdentity.h"

namespace rtclick {

namespace {
    /// <summary>
    /// Resolve %LOCALAPPDATA%\Packages\&lt;PFN&gt;\LocalState\settings.json.  The package family name
    /// comes from PackageIdentity.h, which is kept in lockstep with src/Shared/Paths.cs.
    /// </summary>
    std::wstring SettingsJsonPath() noexcept
    {
        PWSTR localAppData = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData)) || !localAppData)
        {
            return {};
        }
        std::wstring path = localAppData;
        CoTaskMemFree(localAppData);
        path += L"\\Packages\\";
        path += kPackageFamilyName;
        path += L"\\LocalState\\settings.json";
        return path;
    }

    std::optional<std::string> ReadFileUtf8(const std::wstring& path) noexcept
    {
        auto h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return std::nullopt;
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(h, &size) || size.QuadPart > 64 * 1024 || size.QuadPart < 0)
        {
            CloseHandle(h);
            return std::nullopt;
        }
        std::string buf(static_cast<size_t>(size.QuadPart), '\0');
        DWORD read = 0;
        if (!ReadFile(h, buf.data(), static_cast<DWORD>(buf.size()), &read, nullptr) || read != buf.size())
        {
            CloseHandle(h);
            return std::nullopt;
        }
        CloseHandle(h);
        return buf;
    }
}

Settings SettingsReader::Read() noexcept
{
    Settings s{};
    auto path = SettingsJsonPath();
    if (path.empty()) return s;
    auto json = ReadFileUtf8(path);
    if (!json) return s;
    s.showJpegVariants       = ReadJsonBool(*json, "showJpegVariants",       false);
    s.confirmBeforeOverwrite = ReadJsonBool(*json, "confirmBeforeOverwrite", true);
    s.showMainMenuReminder   = ReadJsonBool(*json, "showMainMenuReminder",   true);
    return s;
}

} // namespace rtclick
