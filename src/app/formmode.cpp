// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/console.h"
#include "app/modes.h"
#include "app/options.h"
#include "configure/configcontroller.h"
#include "form/fieldspec.h"
#include "form/formconfig.h"
#include "form/formcontroller.h"
#include "form/presetspec.h"

#include <KLocalizedString>

#include <QApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QQmlEngine>
#include <QQuickWindow>

namespace Kurodlg::App
{
    using namespace Form;

    namespace
    {
        /// `--file forms.toml [--profile NAME]`: the profile's form, or an empty one without --file.
        bool readFormConfig(const QCommandLineParser& parser, FormConfig* config)
        {
            const QString fileName = parser.value(Option::File);

            if (fileName.isEmpty())
            {
                return true;
            }

            QFile file(fileName);

            if (!file.open(QIODevice::ReadOnly))
            {
                err() << i18n("Cannot read \"%1\": %2", fileName, file.errorString()) << Qt::endl;
                return false;
            }

            if (QString error;
                !FormConfig::parse(file.readAll(), fileName, parser.value(Option::Profile), config, &error))
            {
                err() << error << Qt::endl;
                return false;
            }

            return true;
        }
    } // namespace

    int runForm(const QCommandLineParser& parser, WindowOptions options)
    {
        FormConfig config;

        if (!readFormConfig(parser, &config))
        {
            return 2;
        }

        // The command line wins over the profile; its --field and --preset come after the profile's.
        if (options.title.isEmpty())
        {
            options.title = config.title;
        }

        if (options.icon.isEmpty())
        {
            options.icon = config.icon;
        }

        if (options.width == 0 && !config.size.isEmpty() && !readSize(config.size, &options))
        {
            err() << i18n("size takes WIDTHxHEIGHT, for example 640x420") << Qt::endl;
            return 2;
        }

        QList<FieldSpec> fields = config.fields;

        for (const QString& spec : parser.values(Option::Field))
        {
            QString error;
            const FieldSpec field = FieldSpec::parse(spec, &error);

            if (field.type == FieldType::Invalid)
            {
                err() << error << Qt::endl;
                return 2;
            }

            fields.append(field);
        }

        if (fields.isEmpty())
        {
            err() << i18n("--form needs at least one --field NAME:TYPE:Label[:Default[:Extra]]") << Qt::endl;
            return 2;
        }

        QList<PresetSpec> presets = config.presets;

        for (const QString& spec : parser.values(Option::Preset))
        {
            QString error;
            const PresetSpec preset = PresetSpec::parse(spec, &error);

            if (preset.field.isEmpty())
            {
                err() << error << Qt::endl;
                return 2;
            }

            presets.append(preset);
        }

        if (QString error; !resolvePresets(&presets, fields, &error))
        {
            err() << error << Qt::endl;
            return 2;
        }

        // Declared before the engine, so it outlives the window that points at it.
        FormController controller(parser.isSet(Option::Form) ? parser.value(Option::Form) : config.form, fields,
                                  presets);
        QQmlEngine engine;
        QQuickWindow* window = openWindow(engine, u"FormWindow"_s, &controller, options);

        if (window == nullptr)
        {
            return 2;
        }

        window->setTitle(windowTitle(options));

        if (options.width > 0 && options.height > 0)
        {
            window->resize(options.width, options.height);
        }

        QApplication::exec();

        if (!controller.accepted())
        {
            return 1;
        }

        const QStringList lines = controller.lines();

        for (const QString& line : lines)
        {
            out() << line << Qt::endl;
        }

        return 0;
    }

    int runConfigure(const QCommandLineParser& parser, const WindowOptions& options)
    {
        const QString fileName = parser.value(Option::File);

        if (fileName.isEmpty())
        {
            err() << i18n("--configure needs the file to edit: --file PATH") << Qt::endl;
            return 2;
        }

        // Declared before the engine, so it outlives the window that points at it.
        Configure::ConfigController controller(fileName);

        if (QString error; !controller.load(&error))
        {
            err() << error << Qt::endl;
            return 2;
        }

        QQmlEngine engine;
        QQuickWindow* window = openWindow(engine, u"ConfigureWindow"_s, &controller, options);

        if (window == nullptr)
        {
            return 2;
        }

        if (!options.title.isEmpty())
        {
            window->setTitle(options.title);
        }

        if (options.width > 0 && options.height > 0)
        {
            window->resize(options.width, options.height);
        }

        return QApplication::exec();
    }
} // namespace Kurodlg::App
