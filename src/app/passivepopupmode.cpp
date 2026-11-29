// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/console.h"
#include "app/modes.h"
#include "app/options.h"

#include <KLocalizedString>
#include <KNotification>

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

namespace Kurodlg::App
{
    /// The process stays until the notification is gone, so `kurodlg --passivepopup … &` is how a script goes on
    /// meanwhile.
    int runPassivePopup(const QCommandLineParser& parser, const WindowOptions& options)
    {
        const QStringList arguments = parser.positionalArguments();
        bool ok = false;
        const int timeout = arguments.isEmpty() ? 0 : arguments.first().toInt(&ok);

        if (!arguments.isEmpty() && (!ok || timeout < 0))
        {
            err() << i18n("--passivepopup takes its timeout in seconds, for example 5") << Qt::endl;
            return 2;
        }

        KNotification* notification =
            KNotification::event(KNotification::Notification, windowTitle(options), parser.value(Option::PassivePopup),
                                 options.icon.isEmpty() ? u"dialog-information"_s : options.icon);

        QObject::connect(notification, &KNotification::closed, &QCoreApplication::quit);

        if (timeout > 0)
        {
            QTimer::singleShot(std::chrono::seconds(timeout), notification, &KNotification::close);
        }

        return QApplication::exec();
    }
} // namespace Kurodlg::App
