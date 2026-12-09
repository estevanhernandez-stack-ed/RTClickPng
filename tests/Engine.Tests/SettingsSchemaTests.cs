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

    private static SettingsSchema Lenient(string json) =>
        SettingsSchema.ParseLenient(Encoding.UTF8.GetBytes(json));

    [Fact]
    public void Lenient_non_bool_reminder_keeps_the_other_fields()
    {
        var s = Lenient("{\"showJpegVariants\":true,\"confirmBeforeOverwrite\":false,\"showMainMenuReminder\":\"no\"}");

        Assert.True(s.ShowJpegVariants);
        Assert.False(s.ConfirmBeforeOverwrite);
        Assert.True(s.ShowMainMenuReminder);
    }

    [Fact]
    public void Lenient_non_bool_jpeg_reads_as_default_and_keeps_the_others()
    {
        var s = Lenient("{\"showJpegVariants\":1,\"confirmBeforeOverwrite\":false,\"showMainMenuReminder\":false}");

        Assert.False(s.ShowJpegVariants);
        Assert.False(s.ConfirmBeforeOverwrite);
        Assert.False(s.ShowMainMenuReminder);
    }

    [Fact]
    public void Lenient_missing_reminder_reads_as_on()
    {
        var s = Lenient("{\"schemaVersion\":1,\"showJpegVariants\":true,\"confirmBeforeOverwrite\":false}");

        Assert.True(s.ShowMainMenuReminder);
        Assert.True(s.ShowJpegVariants);
        Assert.False(s.ConfirmBeforeOverwrite);
    }

    [Fact]
    public void Lenient_all_three_valid_fields_read_back()
    {
        var s = Lenient("{\"showJpegVariants\":true,\"confirmBeforeOverwrite\":false,\"showMainMenuReminder\":false}");

        Assert.True(s.ShowJpegVariants);
        Assert.False(s.ConfirmBeforeOverwrite);
        Assert.False(s.ShowMainMenuReminder);
    }

    [Fact]
    public void Lenient_null_values_read_as_each_fields_default()
    {
        var s = Lenient("{\"showJpegVariants\":null,\"confirmBeforeOverwrite\":null,\"showMainMenuReminder\":null}");

        Assert.False(s.ShowJpegVariants);
        Assert.True(s.ConfirmBeforeOverwrite);
        Assert.True(s.ShowMainMenuReminder);
    }

    [Theory]
    [InlineData("this is not json")]
    [InlineData("")]
    [InlineData("[true,false]")]
    public void Lenient_unusable_input_gives_defaults(string json)
    {
        var s = Lenient(json);
        var d = SettingsSchema.Defaults();

        Assert.Equal(d.SchemaVersion, s.SchemaVersion);
        Assert.Equal(d.ShowJpegVariants, s.ShowJpegVariants);
        Assert.Equal(d.ConfirmBeforeOverwrite, s.ConfirmBeforeOverwrite);
        Assert.Equal(d.ShowMainMenuReminder, s.ShowMainMenuReminder);
    }

    [Fact]
    public void Lenient_skips_a_leading_utf8_bom()
    {
        var body = Encoding.UTF8.GetBytes("{\"showJpegVariants\":true,\"showMainMenuReminder\":false}");
        var withBom = new byte[] { 0xEF, 0xBB, 0xBF }.Concat(body).ToArray();

        var s = SettingsSchema.ParseLenient(withBom);

        Assert.True(s.ShowJpegVariants);
        Assert.False(s.ShowMainMenuReminder);
    }

    [Fact]
    public void Lenient_reads_back_what_the_source_generated_context_writes()
    {
        var original = new SettingsSchema
        {
            ShowJpegVariants = true,
            ConfirmBeforeOverwrite = false,
            ShowMainMenuReminder = false,
        };
        var bytes = JsonSerializer.SerializeToUtf8Bytes(original, SettingsJsonContext.Default.SettingsSchema);

        var back = SettingsSchema.ParseLenient(bytes);

        Assert.True(back.ShowJpegVariants);
        Assert.False(back.ConfirmBeforeOverwrite);
        Assert.False(back.ShowMainMenuReminder);
    }
}
