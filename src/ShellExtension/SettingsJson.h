#pragma once
#include <string>
#include <string_view>

namespace rtclick {

/// <summary>
/// Hand-rolled JSON scan for <c>"name": true</c> / <c>"name": false</c>.  The settings schema
/// has only a few bool fields; dropping in a full JSON parser would multiply binary size and
/// cost for no upside.  Returns <paramref name="defaultValue"/> on any parse failure.
/// Pure (no Windows dependencies) so the C++ test runner can reach it.
/// </summary>
inline bool ReadJsonBool(const std::string& json, std::string_view name, bool defaultValue) noexcept
{
    // Search for "name"
    std::string needle = "\"";
    needle += name;
    needle += "\"";
    auto keyPos = json.find(needle);
    if (keyPos == std::string::npos) return defaultValue;

    // Skip key + whitespace + ':' + whitespace
    auto pos = keyPos + needle.size();
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n' || json[pos] == '\r')) ++pos;
    if (pos >= json.size() || json[pos] != ':') return defaultValue;
    ++pos;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\n' || json[pos] == '\r')) ++pos;

    if (pos + 4 <= json.size() && json.compare(pos, 4, "true") == 0) return true;
    if (pos + 5 <= json.size() && json.compare(pos, 5, "false") == 0) return false;
    return defaultValue;
}

} // namespace rtclick
