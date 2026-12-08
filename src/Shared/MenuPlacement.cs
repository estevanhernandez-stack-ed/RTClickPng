namespace RTClickPng.Shared;

/// <summary>
/// Where Windows 11 put this app's right-click verb: the main menu, or the "App extensions"
/// submenu. Pure decision logic over values the caller has already read; no registry access.
/// The same rule, in the same order, lives in src/ShellExtension/MenuPlacement.h, and one
/// 18-row table pins both.
/// </summary>
public enum MenuPlacement { NotApplicable, InMainMenu, Demoted, ExtensionsHidden }

public readonly record struct MenuPlacementInputs(
    bool DefaultStateKeyExists, int? TipSessionCount, int? OurPreference, int? OurDefaultState,
    int? ShowExtensionsUser, int? ShowExtensionsMachine, bool ReadFailed);

public static class MenuPlacementRule
{
    public static MenuPlacement Decide(in MenuPlacementInputs i)
    {
        if (i.ReadFailed) return MenuPlacement.NotApplicable;

        bool newMenuPresent = i.DefaultStateKeyExists || i.TipSessionCount.HasValue || i.OurPreference.HasValue;
        if (!newMenuPresent) return MenuPlacement.NotApplicable;

        if (!IsFlag(i.OurPreference) || !IsFlag(i.OurDefaultState)
            || !IsFlag(i.ShowExtensionsUser) || !IsFlag(i.ShowExtensionsMachine))
            return MenuPlacement.NotApplicable;

        if (i.OurPreference == 1 || (!i.OurPreference.HasValue && i.OurDefaultState == 1))
            return MenuPlacement.InMainMenu;

        bool submenuOn = i.ShowExtensionsUser.HasValue    ? i.ShowExtensionsUser == 1
                       : i.ShowExtensionsMachine.HasValue ? i.ShowExtensionsMachine == 1
                                                          : true;
        return submenuOn ? MenuPlacement.Demoted : MenuPlacement.ExtensionsHidden;
    }

    private static bool IsFlag(int? v) => v is null or 0 or 1;
}
