// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/console.h"
#include "app/modes.h"
#include "app/options.h"
#include "app/window.h"

#include <istar/kirigami/aboutdata.h>
#include <istar/kirigami/application.h>

#include <KAboutData>
#include <KCrash>
#include <KLocalizedString>

#include <QApplication>
#include <QCommandLineParser>

using namespace Qt::StringLiterals;

namespace App = Kurodlg::App;
namespace Option = Kurodlg::Option;

int main(int argc, char* argv[])
{
    // Not const, although clang-tidy offers it: the only reason it can be is that exec() and quit()
    // are static. The object this names is the running event loop, and it changes throughout.
    // NOLINTNEXTLINE(misc-const-correctness)
    QApplication application(argc, argv);

    KLocalizedString::setApplicationDomain(QByteArrayLiteral("kurodlg"));
    Istar::Kirigami::setupQuickStyle();

    // The author, the homepage and the bug address come with it.
    KAboutData about = Istar::Kirigami::aboutData({
        .componentName = u"kurodlg"_s,
        .displayName = i18n("kurodlg"),
        .version = QStringLiteral(KURODLG_VERSION),
        .shortDescription = i18n("Dialogs for shell scripts and service menus: a progress window with a details area, "
                                 "a multi-field form, a window that shows a command's output, and notifications."),
        .licence = KAboutLicense::GPL_V3,
        .repository = u"kurodlg"_s,
        .copyrightStatement = i18n("© 2026 Pascal Klose"),
    });
    about.setLicense(KAboutLicense::GPL_V3, KAboutLicense::OrLaterVersions);

    // What the window announces itself as (the Wayland app_id), and therefore the desktop entry the
    // panel looks the task up under. Without it there is no task for a progress bar to sit on.
    about.setDesktopFileName(QString(App::DesktopEntry));

    // Sets the application name, display name, version and desktop file name in one go.
    KAboutData::setApplicationData(about);
    KCrash::initialize();

    // --help, --version, --author and --license, and the description above.
    QCommandLineParser parser;
    about.setupCommandLine(&parser);

    parser.addOptions({
        {Option::Progress, i18n("Show a progress window and print \"<service> <path>\" to drive it over D-Bus."),
         i18n("text")},
        {Option::Form, i18n("Show a form built from the --field arguments."), i18n("text")},
        {Option::Field, i18n("A form field, NAME:TYPE:Label[:Default[:Extra]]. Repeatable."), i18n("spec")},
        {Option::Preset,
         i18n("Picking CHOICE in the combo FIELD sets the named fields, FIELD:CHOICE:NAME=VALUE[:NAME=VALUE...]. "
              "Repeatable."),
         i18n("spec")},
        {Option::Textbox, i18n("Show a window with the text arriving on stdin."), i18n("text")},
        {Option::File,
         i18n("With --textbox: read the text from this file instead of stdin. Otherwise: show the form a TOML "
              "file describes."),
         i18n("path")},
        {Option::Profile,
         i18n("With --file: the profile to show, for example dolphin.audio. Needed when the file holds "
              "several."),
         i18n("name")},
        {Option::Configure, i18n("With --file: edit the file's profiles in a window. The file need not exist yet.")},
        {Option::Title, i18n("Window title."), i18n("text")},
        {Option::Header, i18n("A heading shown inside the dialog, above the label."), i18n("text")},
        {Option::Icon, i18n("Window icon, by icon theme name."), i18n("name")},
        {Option::Size, i18n("Window size, for example 640x420."), i18n("WxH")},
        {Option::Details, i18n("Start with the details area expanded.")},
        {Option::Launcher, i18n("Show the progress on this desktop entry's task icon instead of kurodlg's."),
         i18n("name")},
        {Option::About, i18n("Show the About page: version, authors, licence and where to report bugs.")},
        {Option::Job, i18n("With --progress: no window, show the progress as a Plasma job notification instead.")},
        {Option::PassivePopup,
         i18n("Show a notification with this text; an optional TIMEOUT in seconds closes it earlier."), i18n("text")},
    });

    // Internal: how the launcher tells the detached dialog which bus name to claim.
    QCommandLineOption serverOption(Option::ProgressServer, QString(), u"service"_s);
    serverOption.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(serverOption);

    parser.addPositionalArgument(
        u"number"_s,
        i18n("With --progress: the steps the bar counts to, default 100. With --passivepopup: the timeout."),
        u"[number]"_s);

    parser.process(application);
    about.processCommandLine(&parser);

    App::WindowOptions options;
    options.title = parser.value(Option::Title);
    options.header = parser.value(Option::Header);
    options.icon = parser.value(Option::Icon);
    options.launcher = parser.value(Option::Launcher);

    if (parser.isSet(Option::Size) && !App::readSize(parser.value(Option::Size), &options))
    {
        App::err() << i18n("--size takes WIDTHxHEIGHT, for example 640x420") << Qt::endl;
        return 2;
    }

    if (parser.isSet(Option::Configure))
    {
        return App::runConfigure(parser, options);
    }

    if (parser.isSet(Option::Form) || (parser.isSet(Option::File) && !parser.isSet(Option::Textbox)))
    {
        return App::runForm(parser, options);
    }

    if (parser.isSet(Option::Textbox))
    {
        return App::runTextView(parser, options);
    }

    if (parser.isSet(Option::About))
    {
        return App::runAbout(options);
    }

    if (parser.isSet(Option::PassivePopup))
    {
        return App::runPassivePopup(parser, options);
    }

    if (parser.isSet(Option::ProgressServer))
    {
        return App::runProgressServer(parser, options);
    }

    if (parser.isSet(Option::Progress))
    {
        return App::runProgressLauncher();
    }

    parser.showHelp();
    return 0;
}
