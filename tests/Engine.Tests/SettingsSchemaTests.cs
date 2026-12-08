using System.Text;
using System.Text.Json;
using RTClickPng.Shared;
using Xunit;

namespace RTClickPng.Engine.Tests;

/// <summary>
/// The settings file is written by the Settings app and read by the C++ shell extension with a
/// hand-rolled scan.  These pin the C# side of the showMainMenuReminder field.
/// </summary>
public class SettingsSchemaTests
{
    [Fact]
    public void Defaults_have_the_reminder_on()
    {
        Assert.True(SettingsSchema.Defaults().ShowMainMenuReminder);
    }

    [Fact]
    public void A_0_1_2_file_without_the_field_reads_the_reminder_as_on()
    {
        const string json = "{\"schemaVersion\":1,\"showJpegVariants\":true,\"confirmBeforeOverwrite\":false}";
        var s = JsonSerializer.Deserialize(json, SettingsJsonContext.Default.SettingsSchema);

        Assert.NotNull(s);
        Assert.True(s.ShowMainMenuReminder);
        Assert.True(s.ShowJpegVariants);
        Assert.False(s.ConfirmBeforeOverwrite);
    }

    [Fact]
    public void Reminder_off_round_trips()
    {
        var bytes = JsonSerializer.SerializeToUtf8Bytes(
            new SettingsSchema { ShowMainMenuReminder = false },
            SettingsJsonContext.Default.SettingsSchema);

        Assert.Contains("\"showMainMenuReminder\": false", Encoding.UTF8.GetString(bytes));

        var back = JsonSerializer.Deserialize(bytes, SettingsJsonContext.Default.SettingsSchema);
        Assert.NotNull(back);
        Assert.False(back.ShowMainMenuReminder);
    }
}
