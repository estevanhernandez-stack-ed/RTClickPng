#pragma once
#include <cstdint>
#include <optional>

// Where Windows 11 put this app's right-click verb: the main menu, or the "App extensions"
// submenu.  Pure decision logic over values the caller has already read from the registry.
// No COM or Windows dependencies, so the C++ test runner can pin the rule.  The same rule,
// in the same order, lives in src/Shared/MenuPlacement.cs; one 18-row table pins both.
namespace rtclick {

enum class MenuPlacement { NotApplicable, InMainMenu, Demoted, ExtensionsHidden };

struct MenuPlacementInputs
{
    bool defaultStateKeyExists{false};                  // HKCU ...\ContextMenu\DefaultState
    std::optional<std::uint32_t> tipSessionCount;       // HKCU Preferences\CustomizeMenuTipSessionCount
    std::optional<std::uint32_t> ourPreference;         // HKCU Preferences\extensions\<PFN>\Enabled
    std::optional<std::uint32_t> ourDefaultState;       // HKCU DefaultState\extensions\<PFN>\Enabled
    std::optional<std::uint32_t> showExtensionsUser;    // HKCU Preferences\ShowExtensions\Enabled
    std::optional<std::uint32_t> showExtensionsMachine; // HKLM Preferences\ShowExtensions\DefaultEnabled
    bool readFailed{false};
};

namespace detail {
constexpr bool IsFlag(const std::optional<std::uint32_t>& v) noexcept
{
    return !v.has_value() || *v == 0 || *v == 1;
}
} // namespace detail

constexpr MenuPlacement DecideMenuPlacement(const MenuPlacementInputs& in) noexcept
{
    if (in.readFailed) return MenuPlacement::NotApplicable;

    const bool newMenuPresent = in.defaultStateKeyExists || in.tipSessionCount.has_value()
                             || in.ourPreference.has_value();
    if (!newMenuPresent) return MenuPlacement::NotApplicable;

    if (!detail::IsFlag(in.ourPreference) || !detail::IsFlag(in.ourDefaultState)
        || !detail::IsFlag(in.showExtensionsUser) || !detail::IsFlag(in.showExtensionsMachine))
        return MenuPlacement::NotApplicable;

    if (in.ourPreference == 1u || (!in.ourPreference.has_value() && in.ourDefaultState == 1u))
        return MenuPlacement::InMainMenu;

    const bool submenuOn = in.showExtensionsUser.has_value()    ? *in.showExtensionsUser == 1u
                         : in.showExtensionsMachine.has_value() ? *in.showExtensionsMachine == 1u
                                                                : true;
    return submenuOn ? MenuPlacement::Demoted : MenuPlacement::ExtensionsHidden;
}

constexpr bool ShouldShowReminder(MenuPlacement placement, bool reminderSettingOn, bool parentVisible) noexcept
{
    return placement == MenuPlacement::Demoted && reminderSettingOn && parentVisible;
}

} // namespace rtclick
