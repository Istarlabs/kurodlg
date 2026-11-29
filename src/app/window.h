// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QLatin1StringView>
#include <QString>

class QObject;
class QQmlEngine;
class QQuickWindow;

namespace Kurodlg::App
{
    using namespace Qt::StringLiterals;

    /// The desktop entry this program is installed under. The panel needs it twice: to match the
    /// window to a task at all, and to find that task again when the progress signal names it.
    inline constexpr auto DesktopEntry = "kurodlg"_L1;

    /// What the command line says about the window, whichever mode opens it.
    struct WindowOptions
    {
        QString title;
        QString header;
        QString icon;
        QString launcher;
        int width = 0;
        int height = 0;
    };

    /// `--size 640x420`. An unparsable value is an error rather than a silently ignored argument,
    /// because the whole point of passing it is that the default size was wrong.
    bool readSize(const QString& value, WindowOptions* options);

    /// `--title`, or the application's name without one.
    QString windowTitle(const WindowOptions& options);

    /// Loads the window `type` of the QML module with `controller` as its `controller` property - none for a window
    /// without one - and applies what the command line said about the window. Null, with the reason on stderr,
    /// when it did not load.
    QQuickWindow* openWindow(QQmlEngine& engine, const QString& type, QObject* controller,
                             const WindowOptions& options);
} // namespace Kurodlg::App
