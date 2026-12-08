using System;
using Microsoft.Win32;
using RTClickPng.Shared;

namespace RTClickPng.Settings.Services;

/// <summary>
/// Reads the Windows 11 context-menu registry state and asks <see cref="MenuPlacementRule"/> where
/// this app's verb landed. Mirrors src/ShellExtension/MenuPlacementReader.cpp: same key, same five
/// values, same roots. Read-only. A missing key or value is absent; a value that is not a DWORD, or
/// any exception, fails closed to NotApplicable.
/// </summary>
public static class MenuPlacementReader
{
    private const string ContextMenuKey = @"Software\Microsoft\Windows\CurrentVersion\Explorer\ContextMenu";

    public static MenuPlacement Current()
    {
        try
        {
            return MenuPlacementRule.Decide(ReadInputs());
        }
        catch
        {
            return MenuPlacement.NotApplicable;
        }
    }

    private static MenuPlacementInputs ReadInputs()
    {
        bool failed = false;
        string pfn = Paths.PackageFamilyName;

        bool defaultStateExists = KeyExists(Registry.CurrentUser, ContextMenuKey + @"\DefaultState", ref failed);
        int? tip = ReadDword(Registry.CurrentUser, ContextMenuKey + @"\Preferences", "CustomizeMenuTipSessionCount", ref failed);
        int? ourPref = ReadDword(Registry.CurrentUser, ContextMenuKey + @"\Preferences\extensions\" + pfn, "Enabled", ref failed);
        int? ourDefault = ReadDword(Registry.CurrentUser, ContextMenuKey + @"\DefaultState\extensions\" + pfn, "Enabled", ref failed);
        int? showUser = ReadDword(Registry.CurrentUser, ContextMenuKey + @"\Preferences\ShowExtensions", "Enabled", ref failed);
        int? showMachine = ReadDword(Registry.LocalMachine, ContextMenuKey + @"\Preferences\ShowExtensions", "DefaultEnabled", ref failed);

        return new MenuPlacementInputs(defaultStateExists, tip, ourPref, ourDefault, showUser, showMachine, failed);
    }

    private static bool KeyExists(RegistryKey root, string subKey, ref bool failed)
    {
        try
        {
            using var key = root.OpenSubKey(subKey, writable: false);
            return key is not null;
        }
        catch
        {
            failed = true;
            return false;
        }
    }

    private static int? ReadDword(RegistryKey root, string subKey, string name, ref bool failed)
    {
        try
        {
            using var key = root.OpenSubKey(subKey, writable: false);
            if (key is null) return null;

            object? value = key.GetValue(name, null, RegistryValueOptions.DoNotExpandEnvironmentNames);
            if (value is null) return null;

            if (key.GetValueKind(name) != RegistryValueKind.DWord || value is not int dword)
            {
                failed = true;
                return null;
            }
            return dword;
        }
        catch
        {
            failed = true;
            return null;
        }
    }
}
