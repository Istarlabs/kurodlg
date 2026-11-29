// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/window.h"

#include "app/console.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>

#include <QGuiApplication>
#include <QIcon>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QRegularExpression>

namespace Kurodlg::App
{
    bool readSize(const QString& value, WindowOptions* options)
    {
        static const QRegularExpression pattern(u"^(\\d+)[xX](\\d+)$"_s);
        const QRegularExpressionMatch match = pattern.match(value);

        if (!match.hasMatch())
        {
            return false;
        }

        options->width = match.captured(1).toInt();
        options->height = match.captured(2).toInt();
        return true;
    }

    QString windowTitle(const WindowOptions& options)
    {
        return options.title.isEmpty() ? QGuiApplication::applicationDisplayName() : options.title;
    }

    QQuickWindow* openWindow(QQmlEngine& engine, const QString& type, QObject* controller, const WindowOptions& options)
    {
        auto* localization = new KLocalizedQmlContext(&engine);
        engine.rootContext()->setContextObject(localization);
        QQmlEngine::setContextForObject(localization, engine.rootContext());

        QVariantMap properties;

        if (controller != nullptr)
        {
            properties.insert(u"controller"_s, QVariant::fromValue(controller));
        }

        QQmlComponent component(&engine, "net.kurokyuu.kurodlg", type, QQmlComponent::PreferSynchronous);
        auto* window = qobject_cast<QQuickWindow*>(component.createWithInitialProperties(properties));

        if (window == nullptr)
        {
            err() << i18n("Cannot load the %1 window: %2", type, component.errorString()) << Qt::endl;
            return nullptr;
        }

        // Owned by the engine, so it goes down with it.
        window->QObject::setParent(&engine);

        if (!options.icon.isEmpty())
        {
            window->setIcon(QIcon::fromTheme(options.icon));
        }

        return window;
    }
} // namespace Kurodlg::App
