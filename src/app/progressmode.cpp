// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/console.h"
#include "app/modes.h"
#include "app/options.h"
#include "progress/progresscontroller.h"
#include "progress/progressjob.h"
#include "progressdialogadaptor.h"

#include <KLocalizedString>
#include <KUiServerV2JobTracker>

#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QElapsedTimer>
#include <QProcess>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QThread>

#include <unistd.h>

namespace Kurodlg::App
{
    using Progress::ProgressController;
    using Progress::ProgressJob;

    namespace
    {
        constexpr auto ServicePrefix = "net.kurokyuu.kurodlg-"_L1;
        constexpr auto ObjectPath = "/ProgressDialog"_L1;

        /// The child has to be up on the bus before the handle is printed, or a caller that acts on that
        /// line immediately talks to a name that does not exist yet.
        constexpr int RegistrationTimeoutMs = 15000;
    } // namespace

    /// This process owns the window and answers on the bus until the caller closes it. The name it answers under is
    /// handed down by the launcher rather than derived here - see runProgressLauncher().
    int runProgressServer(const QCommandLineParser& parser, const WindowOptions& options)
    {
        const QStringList arguments = parser.positionalArguments();
        bool ok = false;
        const int totalSteps = arguments.isEmpty() ? 100 : arguments.first().toInt(&ok);

        // Declared before the engine, so it outlives the window that points at it.
        ProgressController controller(ProgressController::Mode::Progress, parser.value(Option::Progress),
                                      ok ? totalSteps : 100);
        controller.setTitle(windowTitle(options));
        controller.setInitialSize(options.width, options.height);
        controller.setHeader(options.header);
        controller.setDetailsVisible(parser.isSet(Option::Details));

        const bool asJob = parser.isSet(Option::Job);

        // A job's progress is drawn on the task icon by Plasma itself, so the Unity signal would only draw it twice.
        controller.setLauncher(asJob                            ? QString()
                                   : options.launcher.isEmpty() ? QString(DesktopEntry)
                                                                : options.launcher);

        new ProgressDialogAdaptor(&controller);

        QDBusConnection bus = QDBusConnection::sessionBus();

        if (const QString service = parser.value(Option::ProgressServer);
            !bus.registerService(service) || !bus.registerObject(ObjectPath, &controller))
        {
            err() << i18n("Cannot register \"%1\" on the session bus", service) << Qt::endl;
            return 2;
        }

        if (asJob)
        {
            // The tracker before the job, so the job is gone first and the tracker sees it go.
            KUiServerV2JobTracker tracker;
            ProgressJob job(&controller);

            // Whose task and notification the job belongs to: the program that started it, with --launcher.
            if (!options.launcher.isEmpty())
            {
                QString launcher = options.launcher;
                launcher.remove(QRegularExpression(u"\\.desktop$"_s));
                job.setProperty("desktopFileName", launcher);
            }

            tracker.registerJob(&job);
            job.start();
            return QApplication::exec();
        }

        QQmlEngine engine;

        if (openWindow(engine, u"ProgressWindow"_s, &controller, options) == nullptr)
        {
            return 2;
        }

        return QApplication::exec();
    }

    int runProgressLauncher()
    {
        // The name cannot be derived from the dialog's process id: QProcess::startDetached forks twice
        // and the id it reports is not the one the surviving process ends up with. So the launcher
        // picks the name and hands it down. Its own id is unique for as long as it matters, because it
        // stays alive until the dialog has claimed the name.
        const QString service = ServicePrefix + QString::number(::getpid());

        QStringList arguments = QCoreApplication::arguments().mid(1);
        arguments.prepend(service);
        arguments.prepend(Option::argument(Option::ProgressServer));

        // The detached dialog inherits stdout and stderr, and it outlives this process by design - so
        // in `handle=$(kurodlg --progress …)` it would hold the command substitution's pipe open and
        // the calling shell would wait for an EOF that never comes. Only the member overload of
        // startDetached can redirect, which is why this is not the static one.
        QProcess dialogProcess;
        dialogProcess.setProgram(QCoreApplication::applicationFilePath());
        dialogProcess.setArguments(arguments);
        dialogProcess.setStandardOutputFile(QProcess::nullDevice());
        dialogProcess.setStandardErrorFile(QProcess::nullDevice());

        if (!dialogProcess.startDetached())
        {
            err() << i18n("Cannot start the progress dialog") << Qt::endl;
            err().flush();
            return 2;
        }

        // Polled rather than watched: a QDBusServiceWatcher only reports the transition, so a dialog
        // that registers before the match rule is in place would never be noticed.
        const QDBusConnectionInterface* bus = QDBusConnection::sessionBus().interface();
        QElapsedTimer waited;
        waited.start();

        while (waited.elapsed() < RegistrationTimeoutMs)
        {
            if (bus && bus->isServiceRegistered(service))
            {
                out() << service << u' ' << ObjectPath << Qt::endl;
                out().flush();
                return 0;
            }

            QThread::msleep(20);
        }

        err() << i18n("The progress dialog did not come up on the session bus") << Qt::endl;
        err().flush();
        return 2;
    }
} // namespace Kurodlg::App
