using RTClickPng.Shared;
using Xunit;

namespace RTClickPng.Engine.Tests;

// The same 18-row table runs in tests/ShellExtension.Tests/FileFilterTests.cpp against
// rtclick::DecideMenuPlacement. Change a row in both places or not at all.
public class MenuPlacementRuleTests
{
    [Theory]
    [InlineData(false, null, null, null, null, 1, false, MenuPlacement.NotApplicable)]   // 1 machine defaults alone are not evidence
    [InlineData(true, 5, 0, null, null, 1, true, MenuPlacement.NotApplicable)]           // 2 a failed read beats everything
    [InlineData(true, null, null, null, null, 1, false, MenuPlacement.Demoted)]          // 3 DefaultState key alone is evidence
    [InlineData(false, 5, null, null, null, 1, false, MenuPlacement.Demoted)]            // 4 tip counter alone, never toggled
    [InlineData(false, 0, null, null, null, 1, false, MenuPlacement.Demoted)]            // 5 counter existence counts, its value does not
    [InlineData(false, null, 0, null, null, 1, false, MenuPlacement.Demoted)]            // 6 our own value alone is evidence
    [InlineData(false, null, 1, null, 0, 1, false, MenuPlacement.InMainMenu)]            // 7 promoted wins over a hidden submenu
    [InlineData(true, 5, 1, null, null, 1, false, MenuPlacement.InMainMenu)]             // 8 the ordinary promoted case
    [InlineData(true, null, null, 1, null, 1, false, MenuPlacement.InMainMenu)]          // 9 Windows turned us on by default
    [InlineData(true, null, 0, 1, null, 1, false, MenuPlacement.Demoted)]                // 10 user turned off a default-on app
    [InlineData(true, 5, null, null, 0, 1, false, MenuPlacement.ExtensionsHidden)]       // 11 user hid the submenu
    [InlineData(true, 5, 0, null, null, 0, false, MenuPlacement.ExtensionsHidden)]       // 12 machine default hides it
    [InlineData(true, 5, null, null, 1, 0, false, MenuPlacement.Demoted)]                // 13 user override beats machine default
    [InlineData(true, 5, null, null, null, null, false, MenuPlacement.Demoted)]          // 14 no submenu value, default is on
    [InlineData(true, 5, 2, null, null, 1, false, MenuPlacement.NotApplicable)]          // 15 unexpected value
    [InlineData(true, 5, null, 5, null, 1, false, MenuPlacement.NotApplicable)]          // 16 unexpected value
    [InlineData(true, 5, null, null, 7, 1, false, MenuPlacement.NotApplicable)]          // 17 unexpected value
    [InlineData(true, 5, null, null, null, 3, false, MenuPlacement.NotApplicable)]       // 18 unexpected value
    public void Decide_matches_the_placement_table(
        bool key, int? tip, int? pref, int? def, int? extUser, int? extMachine, bool failed,
        MenuPlacement expected)
    {
        var inputs = new MenuPlacementInputs(key, tip, pref, def, extUser, extMachine, failed);
        Assert.Equal(expected, MenuPlacementRule.Decide(inputs));
    }
}
