using System.Text.Json;
using System.Text.Json.Serialization;

namespace RTClickPng.Shared;

/// <summary>
/// User settings persisted to <c>%LOCALAPPDATA%\Packages\&lt;PFN&gt;\LocalState\settings.json</c>.
/// Read per-invocation by the Shell Extension and Engine; written by the Settings UI.
/// </summary>
public sealed class SettingsSchema
{
    /// <summary>Schema version. Bump on breaking field changes. v1 is the only version today.</summary>
    public int SchemaVersion { get; set; } = 1;

    /// <summary>Show JPEG Convert/Copy verbs alongside the PNG ones. Default: false (PNG-only out of the box).</summary>
    public bool ShowJpegVariants { get; set; } = false;

    /// <summary>
    /// Prompt before overwriting an existing target file. Default: true (safer for casual users).
    /// When false, the Engine silently overwrites; when true, the Shell Extension shows a confirmation dialog.
    /// </summary>
    public bool ConfirmBeforeOverwrite { get; set; } = true;

    /// <summary>
    /// When true, the right-click submenu shows "Show in main menu…" while Windows keeps the app
    /// inside App extensions. Default: true. A file written before this field existed reads as true.
    /// </summary>
    public bool ShowMainMenuReminder { get; set; } = true;

    public static SettingsSchema Defaults() => new();

    /// <summary>
    /// Reads settings one field at a time, so a hand-edited value of the wrong type costs only that field.
    /// A missing or wrongly typed field keeps its default. Unparseable input, or a root that is not an
    /// object, gives <see cref="Defaults"/>. Uses <see cref="JsonDocument"/>, so it is safe under Native AOT.
    /// </summary>
    public static SettingsSchema ParseLenient(ReadOnlySpan<byte> utf8Json)
    {
        if (utf8Json.Length >= 3 && utf8Json[0] == 0xEF && utf8Json[1] == 0xBB && utf8Json[2] == 0xBF)
            utf8Json = utf8Json[3..];

        var result = Defaults();
        try
        {
            using var doc = JsonDocument.Parse(utf8Json.ToArray());
            var root = doc.RootElement;
            if (root.ValueKind != JsonValueKind.Object) return result;

            if (root.TryGetProperty("schemaVersion", out var v)
                && v.ValueKind == JsonValueKind.Number && v.TryGetInt32(out var version))
                result.SchemaVersion = version;
            if (TryGetBool(root, "showJpegVariants", out var jpeg)) result.ShowJpegVariants = jpeg;
            if (TryGetBool(root, "confirmBeforeOverwrite", out var confirm)) result.ConfirmBeforeOverwrite = confirm;
            if (TryGetBool(root, "showMainMenuReminder", out var reminder)) result.ShowMainMenuReminder = reminder;
            return result;
        }
        catch (JsonException)
        {
            return Defaults();
        }
    }

    private static bool TryGetBool(JsonElement root, string name, out bool value)
    {
        value = false;
        if (!root.TryGetProperty(name, out var e)) return false;
        if (e.ValueKind != JsonValueKind.True && e.ValueKind != JsonValueKind.False) return false;
        value = e.GetBoolean();
        return true;
    }
}

/// <summary>
/// AOT-safe source-generated JSON context for <see cref="SettingsSchema"/>.
/// Required because reflection-based serialization is trimmed away by Native AOT.
/// </summary>
[JsonSourceGenerationOptions(
    WriteIndented = true,
    DefaultIgnoreCondition = JsonIgnoreCondition.Never,
    PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase)]
[JsonSerializable(typeof(SettingsSchema))]
public partial class SettingsJsonContext : JsonSerializerContext;
