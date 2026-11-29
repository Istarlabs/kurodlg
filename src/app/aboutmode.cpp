// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/modes.h"

#include <QApplication>
#include <QQmlEngine>
#include <QQuickWindow>

namespace Kurodlg::App
{
    int runAbout(const WindowOptions& options)
    {
        QQmlEngine engine;
        QQuickWindow* window = openWindow(engine, u"AboutWindow"_s, nullptr, options);

        if (window == nullptr)
        {
            return 2;
        }

        if (!options.title.isEmpty())
        {
            window->setTitle(options.title);
        }

        return QApplication::exec();
    }
} // namespace Kurodlg::App
