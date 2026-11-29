// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/window.h"

class QCommandLineParser;

/// What kurodlg can be asked to do, one function per mode; main() picks one by the options set. Each returns the
/// program's exit code: 0 done, 1 cancelled, 2 could not do it (the reason on stderr).
namespace Kurodlg::App
{
    /// `--form` and `--file forms.toml`: a form, whose values are printed as `NAME=value` lines.
    int runForm(const QCommandLineParser& parser, WindowOptions options);

    /// `--file forms.toml --configure`: the window that edits the file's profiles.
    int runConfigure(const QCommandLineParser& parser, const WindowOptions& options);

    /// `--textbox`: a window with the text arriving on stdin, or from `--file`.
    int runTextView(const QCommandLineParser& parser, const WindowOptions& options);

    /// The caller's half of `--progress`: start the dialog detached, wait for it to appear on the bus,
    /// print `<service> <path>` and get out of the way.
    int runProgressLauncher();

    /// The dialog half of `--progress`, run as `--progress-server <service>` by the launcher.
    int runProgressServer(const QCommandLineParser& parser, const WindowOptions& options);

    /// `--about`: the KDE About page, filled from the KAboutData main() sets up.
    int runAbout(const WindowOptions& options);

    /// `--passivepopup TEXT [TIMEOUT]`, as kdialog has it: a notification without a window.
    int runPassivePopup(const QCommandLineParser& parser, const WindowOptions& options);
} // namespace Kurodlg::App
