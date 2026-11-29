// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QLatin1StringView>
#include <QString>

/// The command line's option names, each spelt once: main() declares and reads them, and the
/// `--configure` preview starts another kurodlg with them.
namespace Kurodlg::Option
{
    using namespace Qt::StringLiterals;

    inline constexpr auto Progress = "progress"_L1;
    inline constexpr auto Form = "form"_L1;
    inline constexpr auto Field = "field"_L1;
    inline constexpr auto Preset = "preset"_L1;
    inline constexpr auto Textbox = "textbox"_L1;
    inline constexpr auto File = "file"_L1;
    inline constexpr auto Profile = "profile"_L1;
    inline constexpr auto Configure = "configure"_L1;
    inline constexpr auto Title = "title"_L1;
    inline constexpr auto Header = "header"_L1;
    inline constexpr auto Icon = "icon"_L1;
    inline constexpr auto Size = "size"_L1;
    inline constexpr auto Details = "details"_L1;
    inline constexpr auto Launcher = "launcher"_L1;
    inline constexpr auto About = "about"_L1;
    inline constexpr auto Job = "job"_L1;
    inline constexpr auto PassivePopup = "passivepopup"_L1;
    inline constexpr auto ProgressServer = "progress-server"_L1;

    /// `--name`, as an argument list spells the option.
    inline QString argument(const QLatin1StringView name)
    {
        return u"--"_s + name;
    }
} // namespace Kurodlg::Option
