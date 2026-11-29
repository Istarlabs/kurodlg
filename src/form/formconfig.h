// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "form/fieldspec.h"
#include "form/presetspec.h"

#include <QByteArray>
#include <QList>
#include <QString>

#include <utility>

namespace Kurodlg::Form
{
    /// One profile of a `--file forms.toml`: what `--form`, its `--field`s and `--preset`s and the window
    /// options would otherwise say on the command line.
    struct FormConfig
    {
        QString form;
        QString title;
        QString icon;
        QString size;
        QList<FieldSpec> fields;
        QList<PresetSpec> presets;

        /// Reads the profile `profile` - a dotted table path such as `dolphin.audio` - out of the TOML
        /// `text`. An empty `profile` means the only one the file holds. False with `error` set, naming
        /// `source` and the line, when the file or the profile does not fit.
        static bool parse(const QByteArray& text, const QString& source, const QString& profile, FormConfig* config,
                          QString* error);

        /// Every profile of the TOML `text`, under its dotted name - "" for fields at the top level, which comes
        /// first. No profile at all is not an error here. False with `error` set on the first one that does not fit.
        static bool parseAll(const QByteArray& text, const QString& source,
                             QList<std::pair<QString, FormConfig>>* profiles, QString* error);
    };
} // namespace Kurodlg::Form
