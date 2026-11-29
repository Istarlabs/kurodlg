// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QLatin1StringView>

#include <string_view>

/// The keys of a `--file forms.toml`, shared by the reader (formconfig.cpp) and the writer (configcontroller.cpp)
/// so the two cannot drift apart. The window's tree uses the same keys, except for its two lists.
namespace Kurodlg::Form::Key
{
    using namespace Qt::StringLiterals;

    // A profile
    inline constexpr auto Form = "form"_L1;
    inline constexpr auto Title = "title"_L1;
    inline constexpr auto Icon = "icon"_L1;
    inline constexpr auto Size = "size"_L1;
    /// The `[[field]]` array of tables.
    inline constexpr auto FieldTable = "field"_L1;
    /// The `[[preset]]` array of tables.
    inline constexpr auto PresetTable = "preset"_L1;

    // A field
    inline constexpr auto Name = "name"_L1;
    inline constexpr auto Type = "type"_L1;
    inline constexpr auto Label = "label"_L1;
    inline constexpr auto Default = "default"_L1;
    inline constexpr auto Choices = "choices"_L1;
    inline constexpr auto Min = "min"_L1;
    inline constexpr auto Max = "max"_L1;

    // A preset
    inline constexpr auto Field = "field"_L1;
    inline constexpr auto Choice = "choice"_L1;
    inline constexpr auto Values = "values"_L1;

    // Only in the window's tree (ConfigController): a profile's lists, and one preset value.
    inline constexpr auto Fields = "fields"_L1;
    inline constexpr auto Presets = "presets"_L1;
    inline constexpr auto Value = "value"_L1;

    /// toml++ looks keys up by std::string_view.
    constexpr std::string_view toml(const QLatin1StringView key)
    {
        return {key.data(), static_cast<std::size_t>(key.size())};
    }
} // namespace Kurodlg::Form::Key
