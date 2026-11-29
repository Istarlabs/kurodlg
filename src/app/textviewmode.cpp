// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/console.h"
#include "app/modes.h"
#include "app/options.h"
#include "progress/progresscontroller.h"

#include <KLocalizedString>

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QQmlEngine>
#include <QSocketNotifier>

#include <array>
#include <unistd.h>

namespace Kurodlg::App
{
    using Progress::ProgressController;

    int runTextView(const QCommandLineParser& parser, const WindowOptions& options)
    {
        // Declared before the engine, so it outlives the window that points at it.
        ProgressController controller(ProgressController::Mode::TextView, parser.value(Option::Textbox), 100);
        controller.setTitle(windowTitle(options));
        controller.setInitialSize(options.width, options.height);
        controller.setHeader(options.header);

        if (const QString fileName = parser.value(Option::File); !fileName.isEmpty())
        {
            QFile file(fileName);

            if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            {
                err() << i18n("Cannot read \"%1\": %2", fileName, file.errorString()) << Qt::endl;
                return 2;
            }

            controller.appendRaw(QString::fromLocal8Bit(file.readAll()));
            controller.setFinished();
        }
        else
        {
            // stdin stays open while the producing command runs, so the text has to arrive through the
            // event loop rather than a blocking read - otherwise the window never repaints.
            auto* notifier = new QSocketNotifier(STDIN_FILENO, QSocketNotifier::Read, &controller);

            QObject::connect(notifier, &QSocketNotifier::activated, &controller,
                             [notifier, &controller]
                             {
                                 std::array<char, 4096> buffer{};

                                 if (const ssize_t count = ::read(STDIN_FILENO, buffer.data(), buffer.size());
                                     count > 0)
                                 {
                                     controller.appendRaw(QString::fromLocal8Bit(buffer.data(), count));
                                     return;
                                 }

                                 notifier->setEnabled(false);
                                 controller.setFinished();
                             });
        }

        QQmlEngine engine;

        if (openWindow(engine, u"ProgressWindow"_s, &controller, options) == nullptr)
        {
            return 2;
        }

        return QApplication::exec() == 0 && !controller.wasCancelled() ? 0 : 1;
    }
} // namespace Kurodlg::App
