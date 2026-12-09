// Minimal-runtime unit tests for rtclick::FileFilter.  Uses plain asserts + a lightweight
// TEST macro so we don't drag gtest or Catch2 into the toolchain.  Exit code = test failures count.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <shobjidl_core.h>
#include <shlobj_core.h>
#include <cassert>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>
#include <optional>
#include <atomic>
#include <filesystem>

#include "SubCommandOrder.h"
#include "MenuPlacement.h"
#include "MenuPlacementReader.h"
#include "SettingsJson.h"

// rtclick::FileFilter uses the shell extension's pch symbols — we only pull in what we need.
namespace rtclick {
    class FileFilter {
    public:
        static bool AllSupported(const std::vector<std::wstring>& paths) noexcept;
        static bool IsSupportedExtension(std::wstring_view path) noexcept;
        static bool IsPngExtension(std::wstring_view path) noexcept;
        static bool IsJpegExtension(std::wstring_view path) noexcept;
        static bool ShouldShowConvertToPng(const std::vector<std::wstring>& paths) noexcept;
        static bool ShouldShowCopyAsPng(const std::vector<std::wstring>& paths) noexcept;
        static bool ShouldShowConvertToJpeg(const std::vector<std::wstring>& paths, bool jpeg) noexcept;
        static bool ShouldShowCopyAsJpeg(const std::vector<std::wstring>& paths, bool jpeg) noexcept;
        static bool ShouldShowParent(const std::vector<std::wstring>& paths) noexcept;
        static bool ConvertsOntoItself(std::wstring_view source, std::wstring_view targetExt) noexcept;
    };
}

static int g_fail = 0;
static int g_total = 0;

#define TEST(cond, name) do { \
    ++g_total; \
    if (!(cond)) { ++g_fail; std::fprintf(stderr, "FAIL: %s (line %d)\n", name, __LINE__); } \
    else         { std::fprintf(stdout, "  ok: %s\n", name); } \
} while (0)

// The built ShellExtension.dll, located relative to this exe
// (tests/ShellExtension.Tests/bin/Release -> src/ShellExtension/bin/<Config>).  Empty if not built.
static std::wstring FindShellExtensionDll()
{
    wchar_t buf[MAX_PATH];
    auto n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n == MAX_PATH) return {};
    auto repo = std::filesystem::path(std::wstring(buf, n)).parent_path() / L"../../../..";
    for (auto config : { L"Release", L"Debug" })
    {
        auto dll = repo / L"src/ShellExtension/bin" / config / L"ShellExtension.dll";
        std::error_code ec;
        if (std::filesystem::exists(dll, ec)) return std::filesystem::weakly_canonical(dll, ec).wstring();
    }
    return {};
}

// Real shell selection over files created in %TEMP% (FileFilter only looks at extensions, so
// zero-byte files are enough).  Caller releases.  Null on failure.
static IShellItemArray* MakeSelection(const std::vector<std::wstring>& names)
{
    wchar_t tmp[MAX_PATH];
    if (!GetTempPathW(MAX_PATH, tmp)) return nullptr;
    auto dir = std::filesystem::path(tmp) / L"rtclick-selection-test";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    std::vector<PIDLIST_ABSOLUTE> pidls;
    for (const auto& name : names)
    {
        auto file = dir / name;
        if (HANDLE h = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            h != INVALID_HANDLE_VALUE) CloseHandle(h);
        PIDLIST_ABSOLUTE pidl = nullptr;
        if (SUCCEEDED(SHParseDisplayName(file.c_str(), nullptr, &pidl, 0, nullptr))) pidls.push_back(pidl);
    }
    IShellItemArray* array = nullptr;
    if (pidls.size() == names.size())
    {
        std::vector<PCIDLIST_ABSOLUTE> constPidls(pidls.begin(), pidls.end());
        SHCreateShellItemArrayFromIDLists(static_cast<UINT>(constPidls.size()), constPidls.data(), &array);
    }
    for (auto p : pidls) CoTaskMemFree(p);
    return array;
}

// Visible titles of the parent's submenu for a selection, in order.
static std::vector<std::wstring> VisibleSubcommands(IExplorerCommand* parent, IShellItemArray* selection)
{
    std::vector<std::wstring> titles;
    IEnumExplorerCommand* e = nullptr;
    if (FAILED(parent->EnumSubCommands(&e)) || !e) return titles;
    IExplorerCommand* child = nullptr;
    ULONG fetched = 0;
    while (e->Next(1, &child, &fetched) == S_OK && fetched == 1)
    {
        EXPCMDSTATE state = ECS_HIDDEN;
        LPWSTR title = nullptr;
        if (SUCCEEDED(child->GetState(selection, FALSE, &state)) && state == ECS_ENABLED
            && SUCCEEDED(child->GetTitle(selection, &title)) && title)
        {
            titles.emplace_back(title);
        }
        if (title) CoTaskMemFree(title);
        child->Release();
    }
    e->Release();
    return titles;
}

static bool Contains(const std::vector<std::wstring>& v, const wchar_t* s)
{
    for (const auto& x : v) if (x == s) return true;
    return false;
}

int wmain()
{
    using rtclick::FileFilter;

    // --- IsSupportedExtension ---
    TEST(FileFilter::IsSupportedExtension(L"foo.webp"),       "webp supported");
    TEST(FileFilter::IsSupportedExtension(L"foo.WebP"),       "WebP case-insensitive");
    TEST(FileFilter::IsSupportedExtension(L"foo.AVIF"),       "AVIF case-insensitive");
    TEST(FileFilter::IsSupportedExtension(L"foo.Heic"),       "Heic case-insensitive");
    TEST(FileFilter::IsSupportedExtension(L"foo.jpg"),        "jpg supported");
    TEST(FileFilter::IsSupportedExtension(L"foo.jpeg"),       "jpeg supported");
    TEST(FileFilter::IsSupportedExtension(L"foo.png"),        "png supported");
    TEST(FileFilter::IsSupportedExtension(L"foo.bmp"),        "bmp supported");
    TEST(FileFilter::IsSupportedExtension(L"foo.tiff"),       "tiff supported");
    TEST(FileFilter::IsSupportedExtension(L"foo.gif"),        "gif supported");
    TEST(!FileFilter::IsSupportedExtension(L"foo.txt"),       "txt not supported");
    TEST(!FileFilter::IsSupportedExtension(L"foo.exe"),       "exe not supported");
    TEST(!FileFilter::IsSupportedExtension(L"foo"),           "no extension not supported");
    TEST(!FileFilter::IsSupportedExtension(L""),              "empty path not supported");

    // --- IsPngExtension / IsJpegExtension ---
    TEST(FileFilter::IsPngExtension(L"x.PNG"),                "IsPng case-insensitive");
    TEST(!FileFilter::IsPngExtension(L"x.jpg"),               "IsPng rejects jpg");
    TEST(FileFilter::IsJpegExtension(L"x.JPG"),               "IsJpeg accepts jpg");
    TEST(FileFilter::IsJpegExtension(L"x.JPEG"),              "IsJpeg accepts jpeg");
    TEST(!FileFilter::IsJpegExtension(L"x.png"),              "IsJpeg rejects png");

    // --- AllSupported ---
    TEST(FileFilter::AllSupported({L"a.webp", L"b.heic"}),                 "mixed supported = true");
    TEST(!FileFilter::AllSupported({L"a.webp", L"b.txt"}),                 "one unsupported = false");
    TEST(!FileFilter::AllSupported({}),                                    "empty selection = false");

    // --- ShouldShowConvertToPng ---
    TEST(FileFilter::ShouldShowConvertToPng({L"a.webp"}),                  "ConvertPng: webp single = show");
    TEST(!FileFilter::ShouldShowConvertToPng({L"a.png"}),                  "ConvertPng: png single = hide");
    TEST(!FileFilter::ShouldShowConvertToPng({L"a.png", L"b.png"}),        "ConvertPng: all-png multi = hide");
    TEST(FileFilter::ShouldShowConvertToPng({L"a.webp", L"b.webp"}),       "ConvertPng: webp multi = show");
    TEST(FileFilter::ShouldShowConvertToPng({L"a.png", L"b.webp"}),        "ConvertPng: mixed with webp = show");
    TEST(!FileFilter::ShouldShowConvertToPng({L"a.webp", L"b.txt"}),       "ConvertPng: mixed with unsupported = hide");
    TEST(!FileFilter::ShouldShowConvertToPng({}),                          "ConvertPng: empty = hide");

    // --- ShouldShowCopyAsPng ---
    TEST(FileFilter::ShouldShowCopyAsPng({L"a.webp"}),                     "CopyPng: webp single = show");
    TEST(FileFilter::ShouldShowCopyAsPng({L"a.png"}),                      "CopyPng: png single = show (workflow win)");
    TEST(!FileFilter::ShouldShowCopyAsPng({L"a.webp", L"b.webp"}),         "CopyPng: multi = hide");
    TEST(!FileFilter::ShouldShowCopyAsPng({L"a.txt"}),                     "CopyPng: unsupported = hide");
    TEST(!FileFilter::ShouldShowCopyAsPng({}),                             "CopyPng: empty = hide");

    // --- ShouldShowConvertToJpeg (jpeg toggle off) ---
    TEST(!FileFilter::ShouldShowConvertToJpeg({L"a.webp"}, false),         "ConvertJpeg toggle-off: hide always");
    TEST(!FileFilter::ShouldShowConvertToJpeg({L"a.png"}, false),          "ConvertJpeg toggle-off: hide always");

    // --- ShouldShowConvertToJpeg (jpeg toggle on) ---
    TEST(FileFilter::ShouldShowConvertToJpeg({L"a.webp"}, true),           "ConvertJpeg: webp single show");
    TEST(FileFilter::ShouldShowConvertToJpeg({L"a.png"}, true),            "ConvertJpeg: png single show");
    TEST(!FileFilter::ShouldShowConvertToJpeg({L"a.jpg"}, true),           "ConvertJpeg: jpg single hide");
    TEST(!FileFilter::ShouldShowConvertToJpeg({L"a.jpg", L"b.jpeg"}, true),"ConvertJpeg: all-jpeg multi hide");
    TEST(FileFilter::ShouldShowConvertToJpeg({L"a.jpg", L"b.png"}, true),  "ConvertJpeg: mixed show");

    // --- ShouldShowCopyAsJpeg ---
    TEST(!FileFilter::ShouldShowCopyAsJpeg({L"a.webp"}, false),            "CopyJpeg toggle-off: hide");
    TEST(FileFilter::ShouldShowCopyAsJpeg({L"a.webp"}, true),              "CopyJpeg toggle-on single: show");
    TEST(FileFilter::ShouldShowCopyAsJpeg({L"a.jpg"}, true),               "CopyJpeg on jpg source: show");
    TEST(!FileFilter::ShouldShowCopyAsJpeg({L"a.webp", L"b.webp"}, true),  "CopyJpeg multi: hide");

    // --- ShouldShowParent ---
    TEST(FileFilter::ShouldShowParent({L"a.webp"}),                        "Parent: webp single = show");
    TEST(FileFilter::ShouldShowParent({L"a.png"}),                         "Parent: png single = show");
    TEST(FileFilter::ShouldShowParent({L"a.webp", L"b.heic"}),             "Parent: supported multi = show");
    TEST(!FileFilter::ShouldShowParent({L"a.webp", L"notes.txt"}),         "Parent: mixed with unsupported = hide");
    TEST(!FileFilter::ShouldShowParent({L"a.txt"}),                        "Parent: unsupported = hide");
    TEST(!FileFilter::ShouldShowParent({}),                                "Parent: empty = hide");

    // --- Parent never opens an empty flyout: visible whenever any child is ---
    {
        const std::vector<std::vector<std::wstring>> selections = {
            {L"a.webp"}, {L"a.png"}, {L"a.jpg"}, {L"a.gif"},
            {L"a.webp", L"b.webp"}, {L"a.png", L"b.png"}, {L"a.jpg", L"b.jpeg"},
            {L"a.webp", L"b.txt"}, {L"a.txt"}, {},
        };
        for (const auto& sel : selections)
        {
            for (bool jpeg : {false, true})
            {
                bool anyChild = FileFilter::ShouldShowConvertToPng(sel)
                             || FileFilter::ShouldShowCopyAsPng(sel)
                             || FileFilter::ShouldShowConvertToJpeg(sel, jpeg)
                             || FileFilter::ShouldShowCopyAsJpeg(sel, jpeg);
                if (anyChild)
                    TEST(FileFilter::ShouldShowParent(sel), "Parent visible whenever a child is");
            }
        }
    }

    // --- ConvertsOntoItself: batch items already in the target format are skipped, never rewritten ---
    TEST(FileFilter::ConvertsOntoItself(L"C:\\x\\a.png", L".png"),         "Self: png -> .png");
    TEST(FileFilter::ConvertsOntoItself(L"C:\\x\\a.PNG", L".png"),         "Self: PNG -> .png (case-insensitive)");
    TEST(FileFilter::ConvertsOntoItself(L"C:\\x\\a.jpg", L".jpg"),         "Self: jpg -> .jpg");
    TEST(!FileFilter::ConvertsOntoItself(L"C:\\x\\a.jpeg", L".jpg"),       "Self: jpeg -> .jpg writes a new a.jpg");
    TEST(!FileFilter::ConvertsOntoItself(L"C:\\x\\a.webp", L".png"),       "Self: webp -> .png");
    TEST(!FileFilter::ConvertsOntoItself(L"C:\\x\\a.png.webp", L".png"),   "Self: only the last extension counts");
    TEST(!FileFilter::ConvertsOntoItself(L"C:\\x\\noext", L".png"),        "Self: no extension");

    // --- Menu placement: the same 18-row table runs in tests/Engine.Tests/MenuPlacementRuleTests.cs ---
    {
        using rtclick::DecideMenuPlacement;
        using rtclick::ShouldShowReminder;
        using rtclick::MenuPlacement;
        TEST(DecideMenuPlacement({ .showExtensionsMachine = 1 }) == MenuPlacement::NotApplicable,
             "Placement: row 1 machine defaults alone are not evidence");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .ourPreference = 0,
                                   .showExtensionsMachine = 1, .readFailed = true }) == MenuPlacement::NotApplicable,
             "Placement: row 2 a failed read beats everything");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .showExtensionsMachine = 1 }) == MenuPlacement::Demoted,
             "Placement: row 3 DefaultState key alone is evidence");
        TEST(DecideMenuPlacement({ .tipSessionCount = 5, .showExtensionsMachine = 1 }) == MenuPlacement::Demoted,
             "Placement: row 4 tip counter alone, never toggled means demoted");
        TEST(DecideMenuPlacement({ .tipSessionCount = 0, .showExtensionsMachine = 1 }) == MenuPlacement::Demoted,
             "Placement: row 5 counter existence counts, its value does not");
        TEST(DecideMenuPlacement({ .ourPreference = 0, .showExtensionsMachine = 1 }) == MenuPlacement::Demoted,
             "Placement: row 6 our own value alone is evidence");
        TEST(DecideMenuPlacement({ .ourPreference = 1, .showExtensionsUser = 0, .showExtensionsMachine = 1 }) == MenuPlacement::InMainMenu,
             "Placement: row 7 promoted wins over a hidden submenu");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .ourPreference = 1,
                                   .showExtensionsMachine = 1 }) == MenuPlacement::InMainMenu,
             "Placement: row 8 the ordinary promoted case");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .ourDefaultState = 1,
                                   .showExtensionsMachine = 1 }) == MenuPlacement::InMainMenu,
             "Placement: row 9 Windows turned us on by default");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .ourPreference = 0, .ourDefaultState = 1,
                                   .showExtensionsMachine = 1 }) == MenuPlacement::Demoted,
             "Placement: row 10 user turned off a default-on app");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .showExtensionsUser = 0,
                                   .showExtensionsMachine = 1 }) == MenuPlacement::ExtensionsHidden,
             "Placement: row 11 user hid the submenu");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .ourPreference = 0,
                                   .showExtensionsMachine = 0 }) == MenuPlacement::ExtensionsHidden,
             "Placement: row 12 machine default hides it, no user override");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .showExtensionsUser = 1,
                                   .showExtensionsMachine = 0 }) == MenuPlacement::Demoted,
             "Placement: row 13 user override wins over the machine default");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5 }) == MenuPlacement::Demoted,
             "Placement: row 14 no submenu value anywhere, default is on");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .ourPreference = 2,
                                   .showExtensionsMachine = 1 }) == MenuPlacement::NotApplicable,
             "Placement: row 15 unexpected preference value");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .ourDefaultState = 5,
                                   .showExtensionsMachine = 1 }) == MenuPlacement::NotApplicable,
             "Placement: row 16 unexpected default-state value");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5, .showExtensionsUser = 7,
                                   .showExtensionsMachine = 1 }) == MenuPlacement::NotApplicable,
             "Placement: row 17 unexpected user submenu value");
        TEST(DecideMenuPlacement({ .defaultStateKeyExists = true, .tipSessionCount = 5,
                                   .showExtensionsMachine = 3 }) == MenuPlacement::NotApplicable,
             "Placement: row 18 unexpected machine submenu value");

        TEST(ShouldShowReminder(MenuPlacement::Demoted, true, true),            "Reminder: demoted, on, parent visible = show");
        TEST(!ShouldShowReminder(MenuPlacement::Demoted, false, true),          "Reminder: setting off = hide");
        TEST(!ShouldShowReminder(MenuPlacement::Demoted, true, false),          "Reminder: parent hidden = hide");
        TEST(!ShouldShowReminder(MenuPlacement::InMainMenu, true, true),        "Reminder: in main menu = hide");
        TEST(!ShouldShowReminder(MenuPlacement::ExtensionsHidden, true, true),  "Reminder: extensions hidden = hide");
        TEST(!ShouldShowReminder(MenuPlacement::NotApplicable, true, true),     "Reminder: not applicable = hide");
    }

    // --- Menu placement reader: a scratch registry tree under HKCU\Software\RTClickPngTests\<pid> ---
    {
        using rtclick::ReadMenuPlacementInputs;
        using rtclick::DecideMenuPlacement;
        using rtclick::MenuPlacement;
        const std::wstring parent = L"Software\\RTClickPngTests";
        const std::wstring key = parent + L"\\" + std::to_wstring(GetCurrentProcessId());
        const wchar_t* pkg = L"Test.Pkg_abc";
        auto setDword = [&](const std::wstring& sub, const wchar_t* name, DWORD v) {
            HKEY h{};
            auto full = key + L"\\" + sub;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, full.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &h, nullptr) == ERROR_SUCCESS)
            {
                RegSetValueExW(h, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof(v));
                RegCloseKey(h);
            }
        };
        auto setSz = [&](const std::wstring& sub, const wchar_t* name, const wchar_t* v) {
            HKEY h{};
            auto full = key + L"\\" + sub;
            if (RegCreateKeyExW(HKEY_CURRENT_USER, full.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &h, nullptr) == ERROR_SUCCESS)
            {
                RegSetValueExW(h, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(v),
                               static_cast<DWORD>((wcslen(v) + 1) * sizeof(wchar_t)));
                RegCloseKey(h);
            }
        };
        const std::wstring ourPref = std::wstring(L"Preferences\\extensions\\") + pkg;

        RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());   // leftover from a killed earlier run

        // Nothing written yet
        auto in0 = ReadMenuPlacementInputs(HKEY_CURRENT_USER, HKEY_CURRENT_USER, key.c_str(), pkg);
        TEST(!in0.readFailed && !in0.defaultStateKeyExists && !in0.tipSessionCount && !in0.ourPreference
             && !in0.ourDefaultState && !in0.showExtensionsUser && !in0.showExtensionsMachine,
             "Reader: missing tree = everything absent, not a failure");

        setDword(L"DefaultState", nullptr, 0);   // creates the key; also writes an unnamed value, harmless
        setDword(L"Preferences", L"CustomizeMenuTipSessionCount", 5);
        setDword(ourPref, L"Enabled", 0);
        setDword(L"Preferences\\ShowExtensions", L"Enabled", 1);
        setDword(L"Preferences\\ShowExtensions", L"DefaultEnabled", 1);
        auto in1 = ReadMenuPlacementInputs(HKEY_CURRENT_USER, HKEY_CURRENT_USER, key.c_str(), pkg);
        TEST(in1.defaultStateKeyExists,                    "Reader: DefaultState key seen");
        TEST(in1.tipSessionCount == 5u,                    "Reader: tip counter read");
        TEST(in1.ourPreference == 0u,                      "Reader: our Enabled read");
        TEST(!in1.ourDefaultState,                         "Reader: our DefaultState absent");
        TEST(in1.showExtensionsUser == 1u && in1.showExtensionsMachine == 1u, "Reader: ShowExtensions user and machine read");
        TEST(DecideMenuPlacement(in1) == MenuPlacement::Demoted, "Reader: scratch tree decides Demoted");

        setSz(ourPref, L"Enabled", L"1");
        auto in2 = ReadMenuPlacementInputs(HKEY_CURRENT_USER, HKEY_CURRENT_USER, key.c_str(), pkg);
        TEST(in2.readFailed,                               "Reader: wrong value type = readFailed");
        TEST(DecideMenuPlacement(in2) == MenuPlacement::NotApplicable, "Reader: wrong type decides NotApplicable");

        // A package family name far past the 512-character path buffers must fail closed, not end the process.
        // The key, "\Preferences\extensions\\" and 600 characters already exceed 512, so the join truncates.
        const std::wstring longPkg(600, L'a');
        auto in3 = ReadMenuPlacementInputs(HKEY_CURRENT_USER, HKEY_CURRENT_USER, key.c_str(), longPkg.c_str());
        TEST(in3.readFailed,                               "Reader: path too long = readFailed, process survives");
        TEST(DecideMenuPlacement(in3) == MenuPlacement::NotApplicable, "Reader: path too long decides NotApplicable");

        RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
        RegDeleteKeyW(HKEY_CURRENT_USER, parent.c_str());   // fails harmlessly if another run still uses it
    }

    // --- Submenu order (spec: flat, Show in main menu last, no separator) ---
    {
        using rtclick::SubCommand;
        using rtclick::kSubCommandOrder;
        TEST(kSubCommandOrder.size() == 6,                                 "Order: six subcommands");
        TEST(kSubCommandOrder[0] == SubCommand::ConvertToPng,              "Order: 1 Convert to PNG");
        TEST(kSubCommandOrder[1] == SubCommand::CopyAsPng,                 "Order: 2 Copy as PNG");
        TEST(kSubCommandOrder[2] == SubCommand::ConvertToJpeg,             "Order: 3 Convert to JPEG");
        TEST(kSubCommandOrder[3] == SubCommand::CopyAsJpeg,                "Order: 4 Copy as JPEG");
        TEST(kSubCommandOrder[4] == SubCommand::Settings,                  "Order: 5 Settings");
        TEST(kSubCommandOrder[5] == SubCommand::ShowInMainMenu,            "Order: 6 Show in main menu last");
    }

    // --- DLL lifetime: DllCanUnloadNow must refuse while any COM object it served is alive ---
    // Loads the real built DLL.  dllhost calls CoFreeUnusedLibraries; unloading under a live
    // command or enumerator crashes the surrogate and the menu entry vanishes.
    {
        auto dll = FindShellExtensionDll();
        if (dll.empty())
        {
            std::printf("  SKIP: ShellExtension.dll not built; DLL lifetime tests not run\n");
        }
        else
        {
            // Parent verb, {582E2707-2A81-491E-986F-145208BF87D2}.
            constexpr GUID kParentClsid =
                { 0x582E2707, 0x2A81, 0x491E, { 0x98, 0x6F, 0x14, 0x52, 0x08, 0xBF, 0x87, 0xD2 } };
            using GetClassObjectFn = HRESULT (WINAPI*)(REFCLSID, REFIID, void**);
            using CanUnloadNowFn = HRESULT (WINAPI*)();

            HRESULT coInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            HMODULE dllModule = LoadLibraryW(dll.c_str());
            TEST(dllModule != nullptr, "Lifetime: ShellExtension.dll loads");
            if (dllModule)
            {
                auto getClassObject = reinterpret_cast<GetClassObjectFn>(
                    reinterpret_cast<void*>(GetProcAddress(dllModule, "DllGetClassObject")));
                auto canUnloadNow = reinterpret_cast<CanUnloadNowFn>(
                    reinterpret_cast<void*>(GetProcAddress(dllModule, "DllCanUnloadNow")));

                IClassFactory* factory = nullptr;
                IExplorerCommand* parent = nullptr;
                if (getClassObject && canUnloadNow
                    && SUCCEEDED(getClassObject(kParentClsid, IID_IClassFactory, reinterpret_cast<void**>(&factory))))
                {
                    factory->CreateInstance(nullptr, IID_IExplorerCommand, reinterpret_cast<void**>(&parent));
                    factory->Release();
                }
                TEST(parent != nullptr, "Lifetime: parent command instantiates");

                // --- Submenu through the real DLL with real shell selections ---
                if (parent)
                {
                    if (auto* twoPng = MakeSelection({L"a.png", L"b.png"}))
                    {
                        auto shown = VisibleSubcommands(parent, twoPng);
                        TEST(!Contains(shown, L"Copy as PNG"),    "Submenu: two .png = no Copy as PNG");
                        TEST(!Contains(shown, L"Convert to PNG"), "Submenu: two .png = no Convert to PNG");
                        TEST(Contains(shown, L"Settings…"),       "Submenu: two .png = Settings…");
                        twoPng->Release();
                    }
                    else TEST(false, "Submenu: build two-.png selection");

                    if (auto* onePng = MakeSelection({L"a.png"}))
                    {
                        auto shown = VisibleSubcommands(parent, onePng);
                        TEST(Contains(shown, L"Copy as PNG"),     "Submenu: one .png = Copy as PNG");
                        onePng->Release();
                    }
                    else TEST(false, "Submenu: build one-.png selection");
                }

                if (parent)
                {
                    TEST(canUnloadNow() == S_FALSE, "Lifetime: refuses unload while the parent command is alive");

                    IEnumExplorerCommand* subcommands = nullptr;
                    parent->EnumSubCommands(&subcommands);
                    parent->Release();
                    TEST(subcommands != nullptr, "Lifetime: parent serves a subcommand enumerator");
                    if (subcommands)
                    {
                        TEST(canUnloadNow() == S_FALSE, "Lifetime: refuses unload while the enumerator is alive");

                        // IEnumXxx contract on the submenu enumerator (six items).
                        IExplorerCommand* two[2] = {};
                        TEST(subcommands->Next(2, two, nullptr) == E_INVALIDARG,
                             "Enum: Next with celt>1 and no fetched pointer = E_INVALIDARG");
                        subcommands->Reset();
                        TEST(subcommands->Skip(6) == S_OK, "Enum: exact Skip over all six = S_OK");
                        TEST(subcommands->Skip(1) == S_FALSE, "Enum: Skip past the end = S_FALSE");
                        subcommands->Reset();
                        ULONG fetched = 0;
                        TEST(subcommands->Next(2, two, &fetched) == S_OK && fetched == 2,
                             "Enum: Next(2) after Reset fetches two");
                        for (auto* c : two) if (c) c->Release();

                        subcommands->Release();
                    }
                    TEST(canUnloadNow() == S_OK, "Lifetime: allows unload once every object is released");
                }
                FreeLibrary(dllModule);
            }
            if (SUCCEEDED(coInit)) CoUninitialize();
        }
    }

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

    std::printf("\n%d / %d passed\n", g_total - g_fail, g_total);
    return g_fail;
}
