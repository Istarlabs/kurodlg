// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "form/formconfig.h"

#include "form/formkeys.h"

#include <KLocalizedString>

#include <QDate>
#include <QDir>

// Built with exceptions, unlike the rest (see CMakeLists.txt): the distribution's libtomlplusplus only
// has the throwing parse().
#include <toml++/toml.hpp>

#include <algorithm>
#include <string_view>

using namespace Qt::StringLiterals;

namespace Kurodlg::Form
{
    namespace
    {
        QString fromToml(std::string_view text)
        {
            return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
        }

        /// A scalar as the form spells it, or a null QString for an array, a table or a time.
        QString textOf(const toml::node& node)
        {
            switch (node.type())
            {
                case toml::node_type::string:
                    return fromToml(node.as_string()->get());
                case toml::node_type::integer:
                    return QString::number(node.as_integer()->get());
                case toml::node_type::floating_point:
                    return QString::number(node.as_floating_point()->get());
                case toml::node_type::boolean:
                    return node.as_boolean()->get() ? QString(CheckedText) : QString(UncheckedText);
                case toml::node_type::date:
                {
                    const toml::date date = node.as_date()->get();
                    return QDate(date.year, date.month, date.day).toString(Qt::ISODate);
                }
                default:
                    return {};
            }
        }

        /// Collects every table that has a `field` key, under its dotted path; the root table is "".
        /// Recursive on purpose: toml++ refuses nesting deeper than 256 levels, so the depth is bounded.
        // NOLINTNEXTLINE(misc-no-recursion)
        void findProfiles(const toml::table& table, const QString& path,
                          QList<std::pair<QString, const toml::table*>>* found)
        {
            if (table.contains(Key::toml(Key::FieldTable)))
            {
                found->append({path, &table});
            }

            for (const auto& [key, node] : table)
            {
                if (const toml::table* child = node.as_table())
                {
                    const QString name = fromToml(key.str());
                    findProfiles(*child, path.isEmpty() ? name : path + u'.' + name, found);
                }
            }
        }

        class Reader
        {
        public:
            Reader(QString source, QString* error) : m_source(std::move(source)), m_error(error)
            {
            }

            [[nodiscard]] bool fail(const toml::node& node, const QString& message) const
            {
                *m_error = i18n("%1, line %2: %3", m_source, node.source().begin.line, message);
                return false;
            }

            /// Every key of `entry` must be one of `known`, so a misspelt `defualt` is reported rather than ignored.
            /// A table is let through when `tablesToo` is set: under a profile, it is a profile nested in it.
            [[nodiscard]] bool onlyKnownKeys(const toml::table& entry, std::initializer_list<QLatin1StringView> known,
                                             const bool tablesToo = false) const
            {
                for (const auto& [key, node] : entry)
                {
                    const bool isKnown = std::ranges::any_of(known, [&key](const QLatin1StringView candidate)
                                                             { return Key::toml(candidate) == key.str(); });

                    if (!isKnown && !(tablesToo && node.is_table()))
                    {
                        return fail(node, i18n("unknown key \"%1\"", fromToml(key.str())));
                    }
                }
                return true;
            }

            /// The string under `key` into `target`, which a missing key leaves as it is; false when it is not text.
            [[nodiscard]] bool readString(const toml::table& table, const QLatin1StringView key, QString* target) const
            {
                const toml::node* node = table.get(Key::toml(key));

                if (node == nullptr)
                {
                    return true;
                }

                if (!node->is_string())
                {
                    return fail(*node, i18n("\"%1\" must be a string", QString(key)));
                }

                *target = fromToml(node->as_string()->get());
                return true;
            }

            /// As readString(), for a whole number.
            [[nodiscard]] bool readInt(const toml::table& table, const QLatin1StringView key, int* target) const
            {
                const toml::node* node = table.get(Key::toml(key));

                if (node == nullptr)
                {
                    return true;
                }

                if (!node->is_integer())
                {
                    return fail(*node, i18n("\"%1\" must be a whole number", QString(key)));
                }

                *target = static_cast<int>(node->as_integer()->get());
                return true;
            }

            [[nodiscard]] bool readField(const toml::node& node, FieldSpec* field) const
            {
                const toml::table* entry = node.as_table();

                if (entry == nullptr)
                {
                    return fail(node, i18n("a field must be a table"));
                }

                if (!onlyKnownKeys(*entry,
                                   {Key::Name, Key::Type, Key::Label, Key::Default, Key::Choices, Key::Min, Key::Max}))
                {
                    return false;
                }

                QString typeName;

                if (!readString(*entry, Key::Name, &field->name) || !readString(*entry, Key::Type, &typeName) ||
                    !readString(*entry, Key::Label, &field->label))
                {
                    return false;
                }

                if (field->name.isEmpty())
                {
                    return fail(node, i18n("a field needs a name, it is what the value is printed under"));
                }

                const FieldType type = fieldTypeFromName(typeName);

                if (type == FieldType::Invalid)
                {
                    return fail(node,
                                i18n("field \"%1\": unknown type \"%2\". Known: text, pass, int, check, combo, file, "
                                     "dir, date",
                                     field->name, typeName));
                }

                if (field->label.isEmpty())
                {
                    field->label = field->name;
                }

                if (const toml::node* value = entry->get(Key::toml(Key::Default)))
                {
                    field->defaultValue = textOf(*value);

                    if (field->defaultValue.isNull())
                    {
                        return fail(*value, i18n("field \"%1\": the default must be a single value", field->name));
                    }
                }

                if (!readTypeSpecific(*entry, type, field))
                {
                    return false;
                }

                field->type = type;
                return true;
            }

            [[nodiscard]] bool readChoices(const toml::table& entry, FieldSpec* field) const
            {
                const toml::array* choices = entry.get_as<toml::array>(Key::toml(Key::Choices));

                if (choices == nullptr || choices->empty())
                {
                    return fail(entry, i18n("field \"%1\": a combo needs a list of choices", field->name));
                }

                for (const toml::node& choice : *choices)
                {
                    const QString text = textOf(choice);

                    if (text.isEmpty())
                    {
                        return fail(choice, i18n("field \"%1\": a choice must be a single value", field->name));
                    }

                    field->choices.append(text);
                }

                if (field->defaultValue.isEmpty())
                {
                    field->defaultValue = field->choices.first();
                }
                else if (!field->choices.contains(field->defaultValue))
                {
                    return fail(entry,
                                i18n("field \"%1\": the default \"%2\" is not one of the choices", field->name,
                                     field->defaultValue));
                }

                return true;
            }

            /// What FieldSpec::parse() derives from Default and Extra, from the keys of `entry` instead.
            [[nodiscard]] bool readTypeSpecific(const toml::table& entry, FieldType type, FieldSpec* field) const
            {
                switch (type)
                {
                    case FieldType::Combo:
                        return readChoices(entry, field);
                    case FieldType::Int:
                    {
                        if (!readInt(entry, Key::Min, &field->minimum) || !readInt(entry, Key::Max, &field->maximum))
                        {
                            return false;
                        }

                        if (field->minimum > field->maximum)
                        {
                            return fail(entry, i18n("field \"%1\": min is larger than max", field->name));
                        }

                        bool ok = false;
                        const int value = field->defaultValue.toInt(&ok);
                        field->number = ok ? qBound(field->minimum, value, field->maximum) : field->minimum;
                        break;
                    }
                    case FieldType::Check:
                        field->checked = checkedFromText(field->defaultValue).value_or(false);
                        break;
                    case FieldType::File:
                    case FieldType::Dir:
                        // ponytail: only a leading ~/, no $VARIABLES - the shell is not there to expand them.
                        if (field->defaultValue == "~"_L1 || field->defaultValue.startsWith("~/"_L1))
                        {
                            field->defaultValue = QDir::homePath() + field->defaultValue.mid(1);
                        }
                        break;
                    default:
                        break;
                }

                return true;
            }

            [[nodiscard]] bool readPreset(const toml::node& node, PresetSpec* preset) const
            {
                const toml::table* entry = node.as_table();

                if (entry == nullptr)
                {
                    return fail(node, i18n("a preset must be a table"));
                }

                if (!onlyKnownKeys(*entry, {Key::Field, Key::Choice, Key::Values}) ||
                    !readString(*entry, Key::Field, &preset->field) ||
                    !readString(*entry, Key::Choice, &preset->choice))
                {
                    return false;
                }

                const toml::table* values = entry->get_as<toml::table>(Key::toml(Key::Values));

                if (preset->field.isEmpty() || preset->choice.isEmpty() || values == nullptr)
                {
                    return fail(node, i18n("a preset needs field, choice and values = { NAME = VALUE, ... }"));
                }

                for (const auto& [key, value] : *values)
                {
                    const QString text = textOf(value);

                    if (text.isNull())
                    {
                        return fail(
                            value,
                            i18n("preset \"%1\": \"%2\" must be a single value", preset->choice, fromToml(key.str())));
                    }

                    preset->values.append({fromToml(key.str()), text});
                }
                return true;
            }

            [[nodiscard]] bool readProfile(const toml::table& profile, FormConfig* config) const
            {
                if (!onlyKnownKeys(profile,
                                   {Key::Form, Key::Title, Key::Icon, Key::Size, Key::FieldTable, Key::PresetTable},
                                   true) ||
                    !readString(profile, Key::Form, &config->form) ||
                    !readString(profile, Key::Title, &config->title) ||
                    !readString(profile, Key::Icon, &config->icon) || !readString(profile, Key::Size, &config->size))
                {
                    return false;
                }

                const toml::array* fields = profile.get_as<toml::array>(Key::toml(Key::FieldTable));

                if (fields == nullptr || fields->empty())
                {
                    return fail(profile, i18n("\"field\" must be a list of tables, [[field]]"));
                }

                for (const toml::node& node : *fields)
                {
                    FieldSpec field;

                    if (!readField(node, &field))
                    {
                        return false;
                    }

                    config->fields.append(field);
                }

                if (const toml::node* presets = profile.get(Key::toml(Key::PresetTable)))
                {
                    if (!presets->is_array())
                    {
                        return fail(*presets, i18n("\"preset\" must be a list of tables, [[preset]]"));
                    }

                    for (const toml::node& node : *presets->as_array())
                    {
                        PresetSpec preset;

                        if (!readPreset(node, &preset))
                        {
                            return false;
                        }

                        config->presets.append(preset);
                    }
                }

                return true;
            }

        private:
            QString m_source;
            QString* m_error;
        };
    } // namespace

    bool FormConfig::parseAll(const QByteArray& text, const QString& source,
                              QList<std::pair<QString, FormConfig>>* profiles, QString* error)
    {
        toml::table root;

        try
        {
            root = toml::parse(std::string_view(text.constData(), text.size()));
        }
        catch (const toml::parse_error& failure)
        {
            *error = i18n("%1, line %2: %3", source, failure.source().begin.line, fromToml(failure.description()));
            return false;
        }

        QList<std::pair<QString, const toml::table*>> tables;
        findProfiles(root, QString(), &tables);

        const Reader reader(source, error);

        for (const auto& [name, table] : tables)
        {
            FormConfig config;

            if (!reader.readProfile(*table, &config))
            {
                return false;
            }

            profiles->append({name, config});
        }

        return true;
    }

    bool FormConfig::parse(const QByteArray& text, const QString& source, const QString& profile, FormConfig* config,
                           QString* error)
    {
        QList<std::pair<QString, FormConfig>> profiles;

        if (!parseAll(text, source, &profiles, error))
        {
            return false;
        }

        QStringList names;

        for (const auto& [name, _] : profiles)
        {
            names.append(name.isEmpty() ? u"\"\""_s : name);
        }

        if (profiles.isEmpty())
        {
            *error = i18n("%1 holds no form: a profile is a table with [[field]] entries", source);
            return false;
        }

        if (profile.isEmpty() && profiles.size() > 1)
        {
            *error = i18n("%1 holds several profiles, pick one with --profile: %2", source, names.join(u", "_s));
            return false;
        }

        const auto found = profile.isEmpty()
            ? profiles.begin()
            : std::ranges::find_if(profiles, [&profile](const auto& entry) { return entry.first == profile; });

        if (found == profiles.end())
        {
            *error = i18n("%1 has no profile \"%2\". It has: %3", source, profile, names.join(u", "_s));
            return false;
        }

        *config = found->second;
        return true;
    }
} // namespace Kurodlg::Form
