// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QLatin1StringView>
#include <QString>
#include <QStringList>

#include <optional>

namespace Kurodlg::Form
{
    enum class FieldType
    {
        Invalid,
        Text,
        Password,
        Int,
        Check,
        Combo,
        File,
        Dir,
        Date,
    };

    /// One `--field NAME:TYPE:Label[:Default[:Extra]]` argument, parsed.
    struct FieldSpec
    {
        QString name;
        FieldType type = FieldType::Invalid;
        QString label;
        QString defaultValue;

        // combobox
        QStringList choices;

        // spinbox (integer)
        int minimum = 0;
        int maximum = 100;
        int number = 0;

        // checkbox
        bool checked = false;

        /// Returns a spec whose type is Invalid when `spec` does not parse; `error` then carries the
        /// message meant for stderr.
        static FieldSpec parse(const QString& spec, QString* error);
    };

    FieldType fieldTypeFromName(const QString& name);

    /// The name fieldTypeFromName() reads back; "text" for Invalid.
    QString fieldTypeName(FieldType type);

    /// Every type's name, in the order of FieldType, for a picker.
    QStringList fieldTypeNames();

    /// How a check field prints its state.
    inline constexpr QLatin1StringView CheckedText("on");
    inline constexpr QLatin1StringView UncheckedText("off");

    /// `on`, `true` and `1` are ticked, `off`, `false` and `0` are not; nullopt for anything else.
    std::optional<bool> checkedFromText(QStringView text);
} // namespace Kurodlg::Form
