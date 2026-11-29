// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "configure/configcontroller.h"

#include "app/options.h"
#include "form/formconfig.h"
#include "form/formkeys.h"
#include "form/presetspec.h"

#include <KLocalizedString>

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSValue>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryFile>

#include <functional>

using namespace Qt::StringLiterals;

namespace Kurodlg::Configure
{
    // The editor works on the form's own types and keys.
    using namespace Form;

    namespace
    {
        /// Separates the steps of a path such as "0.fields.2.label".
        constexpr QChar PathSeparator = u'.';

        /// Separates the parts of a nested profile's name, "dolphin.audio" - and of a TOML table path.
        constexpr QChar ProfileSeparator = u'.';

        constexpr auto BackupSuffix = ".bak"_L1;

        constexpr int DefaultMinimum = 0;
        constexpr int DefaultMaximum = 100;

        QStringList splitPath(const QString& path)
        {
            return path.isEmpty() ? QStringList() : path.split(PathSeparator);
        }

        /// A value from QML arrives as a QJSValue when it is a JS object or array.
        QVariant plain(const QVariant& value)
        {
            return value.canConvert<QJSValue>() ? value.value<QJSValue>().toVariant() : value;
        }

        QString text(const QVariantMap& map, const QLatin1StringView key)
        {
            return map.value(key).toString();
        }

        /// Calls `change` on the node `path` names inside `node`, writing the changed copies back on the way up.
        /// Recursive on purpose: the depth is the path's length, at most five.
        // NOLINTNEXTLINE(misc-no-recursion)
        bool modifyAt(QVariant& node, QStringList path, const std::function<bool(QVariant&)>& change)
        {
            if (path.isEmpty())
            {
                return change(node);
            }

            const QString key = path.takeFirst();

            if (node.typeId() == QMetaType::QVariantList)
            {
                QVariantList list = node.toList();
                bool ok = false;
                const int index = key.toInt(&ok);

                if (!ok || index < 0 || index >= list.size() || !modifyAt(list[index], path, change))
                {
                    return false;
                }

                node = list;
                return true;
            }

            if (node.typeId() == QMetaType::QVariantMap)
            {
                QVariantMap map = node.toMap();

                if (!map.contains(key) || !modifyAt(map[key], path, change))
                {
                    return false;
                }

                node = map;
                return true;
            }

            return false;
        }

        QVariantMap emptyField()
        {
            return {
                {Key::Name, QString()},         {Key::Type, fieldTypeName(FieldType::Text)},
                {Key::Label, QString()},        {Key::Default, QString()},
                {Key::Choices, QVariantList()}, {Key::Min, DefaultMinimum},
                {Key::Max, DefaultMaximum},
            };
        }

        QVariantMap emptyPreset()
        {
            return {
                {Key::Field, QString()},
                {Key::Choice, QString()},
                {Key::Values, QVariantList()},
            };
        }

        QVariantMap emptyPresetValue()
        {
            return {
                {Key::Name, QString()},
                {Key::Value, QString()},
            };
        }

        QVariantMap emptyProfile(const QString& name)
        {
            return {
                {Key::Name, name},
                {Key::Form, QString()},
                {Key::Title, QString()},
                {Key::Icon, QString()},
                {Key::Size, QString()},
                {Key::Fields, QVariantList()},
                {Key::Presets, QVariantList()},
            };
        }

        QVariantMap toVariant(const QString& name, const FormConfig& config)
        {
            QVariantList fields;

            for (const FieldSpec& spec : config.fields)
            {
                fields.append(QVariantMap{
                    {Key::Name, spec.name},
                    {Key::Type, fieldTypeName(spec.type)},
                    {Key::Label, spec.label == spec.name ? QString() : spec.label},
                    {Key::Default, spec.defaultValue},
                    // A QVariantList, not a QStringList: paths step into lists of that type only
                    // ("0.fields.1.choices.2").
                    {Key::Choices, QVariant(spec.choices).toList()},
                    {Key::Min, spec.minimum},
                    {Key::Max, spec.maximum},
                });
            }

            QVariantList presets;

            for (const PresetSpec& spec : config.presets)
            {
                QVariantList values;

                for (const auto& [field, value] : spec.values)
                {
                    values.append(QVariantMap{{Key::Name, field}, {Key::Value, value}});
                }

                presets.append(QVariantMap{
                    {Key::Field, spec.field},
                    {Key::Choice, spec.choice},
                    {Key::Values, values},
                });
            }

            return {
                {Key::Name, name},        {Key::Form, config.form}, {Key::Title, config.title},
                {Key::Icon, config.icon}, {Key::Size, config.size}, {Key::Fields, fields},
                {Key::Presets, presets},
            };
        }

        QString tomlString(const QString& value)
        {
            QString escaped;

            for (const QChar character : value)
            {
                switch (character.unicode())
                {
                    case u'\\':
                        escaped += "\\\\"_L1;
                        break;
                    case u'"':
                        escaped += "\\\""_L1;
                        break;
                    case u'\n':
                        escaped += "\\n"_L1;
                        break;
                    case u'\t':
                        escaped += "\\t"_L1;
                        break;
                    default:
                        if (character.unicode() < 0x20 || character.unicode() == 0x7f)
                        {
                            escaped += u"\\u%1"_s.arg(static_cast<int>(character.unicode()), 4, 16, QChar(u'0'));
                        }
                        else
                        {
                            escaped += character;
                        }
                }
            }

            return u'"' + escaped + u'"';
        }

        QString tomlKey(const QString& key)
        {
            static const QRegularExpression bare(u"^[A-Za-z0-9_-]+$"_s);
            return bare.match(key).hasMatch() ? key : tomlString(key);
        }

        /// `key = value` and a line break.
        QString tomlLine(const QLatin1StringView key, const QString& value)
        {
            return key + u" = "_s + value + u'\n';
        }

        /// `value` as a TOML value of the type a field of `type` reads best: a number, a boolean, a date, a string.
        QString tomlValue(const FieldType type, const QString& value)
        {
            switch (type)
            {
                case FieldType::Int:
                {
                    bool ok = false;

                    if (const int number = value.toInt(&ok); ok)
                    {
                        return QString::number(number);
                    }
                    break;
                }
                case FieldType::Check:
                    if (const std::optional<bool> checked = checkedFromText(value))
                    {
                        return *checked ? u"true"_s : u"false"_s;
                    }
                    break;
                case FieldType::Date:
                    if (const QDate date = QDate::fromString(value, Qt::ISODate); date.isValid())
                    {
                        return date.toString(Qt::ISODate);
                    }
                    break;
                case FieldType::File:
                case FieldType::Dir:
                {
                    // The reader expands a leading ~/; writing it back keeps the file usable for another user.
                    const QString home = QDir::homePath();

                    if (value == home || value.startsWith(home + u'/'))
                    {
                        return tomlString(u'~' + value.mid(home.size()));
                    }
                    break;
                }
                default:
                    break;
            }

            return tomlString(value);
        }

        FieldType typeOf(const QVariantList& fields, const QString& name)
        {
            for (const QVariant& field : fields)
            {
                if (text(field.toMap(), Key::Name) == name)
                {
                    return fieldTypeFromName(text(field.toMap(), Key::Type));
                }
            }

            return FieldType::Invalid;
        }

        void writeField(const QVariantMap& field, const QString& prefix, QString* out)
        {
            const QString typeName = text(field, Key::Type);
            const FieldType type = fieldTypeFromName(typeName);
            const QString defaultValue = text(field, Key::Default);

            *out += u"\n[["_s + prefix + Key::FieldTable + u"]]\n"_s;
            *out += tomlLine(Key::Name, tomlString(text(field, Key::Name)));
            *out += tomlLine(Key::Type, tomlString(typeName));

            if (const QString label = text(field, Key::Label); !label.isEmpty())
            {
                *out += tomlLine(Key::Label, tomlString(label));
            }

            if (type == FieldType::Combo)
            {
                QStringList choices;

                // A choice row the window added and nobody filled in is no choice.
                for (const QString& choice : field.value(Key::Choices).toStringList())
                {
                    if (!choice.trimmed().isEmpty())
                    {
                        choices.append(tomlString(choice));
                    }
                }

                *out += tomlLine(Key::Choices, u'[' + choices.join(u", "_s) + u']');
            }

            if (!defaultValue.isEmpty())
            {
                *out += tomlLine(Key::Default, tomlValue(type, defaultValue));
            }

            if (type == FieldType::Int)
            {
                *out += tomlLine(Key::Min, QString::number(field.value(Key::Min).toInt()));
                *out += tomlLine(Key::Max, QString::number(field.value(Key::Max).toInt()));
            }
        }

        void writePreset(const QVariantMap& preset, const QVariantList& fields, const QString& prefix, QString* out)
        {
            QStringList values;

            for (const QVariant& entry : preset.value(Key::Values).toList())
            {
                const QVariantMap assignment = entry.toMap();
                const QString name = text(assignment, Key::Name);
                values.append(tomlKey(name) + u" = "_s + tomlValue(typeOf(fields, name), text(assignment, Key::Value)));
            }

            *out += u"\n[["_s + prefix + Key::PresetTable + u"]]\n"_s;
            *out += tomlLine(Key::Field, tomlString(text(preset, Key::Field)));
            *out += tomlLine(Key::Choice, tomlString(text(preset, Key::Choice)));
            *out += tomlLine(Key::Values, u"{ "_s + values.join(u", "_s) + u" }"_s);
        }

        void writeProfile(const QVariantMap& profile, QString* out)
        {
            QStringList keys;

            for (const QString& part : text(profile, Key::Name).split(ProfileSeparator, Qt::SkipEmptyParts))
            {
                keys.append(tomlKey(part));
            }

            const QString table = keys.join(ProfileSeparator);
            const QString prefix = keys.isEmpty() ? QString() : table + ProfileSeparator;

            if (!keys.isEmpty())
            {
                *out += u'[' + table + u"]\n"_s;
            }

            for (const QLatin1StringView key : {Key::Form, Key::Title, Key::Icon, Key::Size})
            {
                if (const QString value = text(profile, key); !value.isEmpty())
                {
                    *out += tomlLine(key, tomlString(value));
                }
            }

            const QVariantList fields = profile.value(Key::Fields).toList();

            for (const QVariant& field : fields)
            {
                writeField(field.toMap(), prefix, out);
            }

            for (const QVariant& preset : profile.value(Key::Presets).toList())
            {
                writePreset(preset.toMap(), fields, prefix, out);
            }
        }

        QString shownName(const QString& name)
        {
            return name.isEmpty() ? i18n("(top level)") : name;
        }
    } // namespace

    ConfigController::ConfigController(QString fileName, QObject* parent)
        : QObject(parent), m_fileName(std::move(fileName))
    {
    }

    bool ConfigController::load(QString* error)
    {
        QFile file(m_fileName);

        if (!file.exists())
        {
            return true;
        }

        if (!file.open(QIODevice::ReadOnly))
        {
            *error = i18n("Cannot read \"%1\": %2", m_fileName, file.errorString());
            return false;
        }

        const QByteArray content = file.readAll();
        QList<std::pair<QString, FormConfig>> profiles;

        if (!FormConfig::parseAll(content, m_fileName, &profiles, error))
        {
            return false;
        }

        QVariantList list;

        for (const auto& [name, config] : profiles)
        {
            list.append(toVariant(name, config));
        }

        m_profiles = list;

        // ponytail: a line that starts with # - a comment behind a value is not noticed, it only decides a hint.
        static const QRegularExpression comment(u"^\\s*#"_s, QRegularExpression::MultilineOption);
        m_hasComments = comment.match(QString::fromUtf8(content)).hasMatch();
        return true;
    }

    QString ConfigController::fileName() const
    {
        return m_fileName;
    }

    bool ConfigController::hasComments() const
    {
        return m_hasComments;
    }

    int ConfigController::revision() const
    {
        return m_revision;
    }

    QVariantList ConfigController::profiles() const
    {
        return m_profiles.toList();
    }

    QStringList ConfigController::profileNames() const
    {
        QStringList names;

        for (const QVariant& profile : m_profiles.toList())
        {
            names.append(text(profile.toMap(), Key::Name));
        }

        return names;
    }

    QStringList ConfigController::typeNames() const
    {
        return fieldTypeNames();
    }

    bool ConfigController::modified() const
    {
        return m_modified;
    }

    QString ConfigController::error() const
    {
        return m_error;
    }

    QString ConfigController::previewOutput() const
    {
        return m_previewOutput;
    }

    QVariant ConfigController::get(const QString& path) const
    {
        QVariant node = m_profiles;

        for (const QString& key : splitPath(path))
        {
            if (node.typeId() == QMetaType::QVariantList)
            {
                bool ok = false;
                const int index = key.toInt(&ok);
                const QVariantList list = node.toList();

                if (!ok || index < 0 || index >= list.size())
                {
                    return {};
                }

                node = list.at(index);
            }
            else
            {
                node = node.toMap().value(key);
            }
        }

        return node;
    }

    void ConfigController::set(const QString& path, const QVariant& value)
    {
        const QVariant plainValue = plain(value);

        if (get(path) == plainValue)
        {
            return;
        }

        if (modifyAt(m_profiles, splitPath(path),
                     [&plainValue](QVariant& node)
                     {
                         node = plainValue;
                         return true;
                     }))
        {
            touch();
        }
    }

    void ConfigController::append(const QString& path)
    {
        const QString list = path.section(PathSeparator, -1);
        QVariant entry;

        if (list == Key::Fields)
        {
            entry = emptyField();
        }
        else if (list == Key::Presets)
        {
            entry = emptyPreset();
        }
        else if (list == Key::Values)
        {
            entry = emptyPresetValue();
        }
        else if (list == Key::Choices)
        {
            entry = QString();
        }

        if (entry.isValid() &&
            modifyAt(m_profiles, splitPath(path),
                     [&entry](QVariant& node)
                     {
                         QVariantList entries = node.toList();
                         entries.append(entry);
                         node = entries;
                         return true;
                     }))
        {
            touch();
        }
    }

    void ConfigController::remove(const QString& path)
    {
        QStringList parent = splitPath(path);
        bool ok = false;
        const int index = parent.isEmpty() ? -1 : parent.takeLast().toInt(&ok);

        if (ok &&
            modifyAt(m_profiles, parent,
                     [index](QVariant& node)
                     {
                         QVariantList list = node.toList();

                         if (index < 0 || index >= list.size())
                         {
                             return false;
                         }

                         list.removeAt(index);
                         node = list;
                         return true;
                     }))
        {
            touch();
        }
    }

    void ConfigController::move(const QString& path, const int delta)
    {
        QStringList parent = splitPath(path);
        bool ok = false;
        const int index = parent.isEmpty() ? -1 : parent.takeLast().toInt(&ok);

        if (ok &&
            modifyAt(m_profiles, parent,
                     [index, delta](QVariant& node)
                     {
                         QVariantList list = node.toList();
                         const qsizetype target = index + delta;

                         if (index < 0 || index >= list.size() || target < 0 || target >= list.size())
                         {
                             return false;
                         }

                         list.move(index, target);
                         node = list;
                         return true;
                     }))
        {
            touch();
        }
    }

    bool ConfigController::nameTaken(const QString& name, const int except) const
    {
        const QStringList names = profileNames();

        for (int index = 0; index < names.size(); ++index)
        {
            if (index != except && names.at(index) == name)
            {
                return true;
            }
        }

        return false;
    }

    int ConfigController::addProfile(const QString& name, const int copyOf)
    {
        const QString trimmed = name.trimmed();

        if (nameTaken(trimmed, -1))
        {
            setError(i18n("There already is a profile \"%1\"", trimmed));
            return -1;
        }

        QVariantMap profile = copyOf >= 0 ? get(QString::number(copyOf)).toMap() : emptyProfile(trimmed);
        profile.insert(Key::Name, trimmed);

        QVariantList list = m_profiles.toList();

        // The top-level profile has to come first in the file, so it is kept first here too.
        const qsizetype target = trimmed.isEmpty() ? 0 : list.size();
        list.insert(target, profile);
        m_profiles = list;
        setError({});
        touch();
        return static_cast<int>(target);
    }

    int ConfigController::renameProfile(const int index, const QString& name)
    {
        const QString trimmed = name.trimmed();
        QVariantList list = m_profiles.toList();

        if (index < 0 || index >= list.size())
        {
            return -1;
        }

        if (nameTaken(trimmed, index))
        {
            setError(i18n("There already is a profile \"%1\"", trimmed));
            return -1;
        }

        QVariantMap profile = list.takeAt(index).toMap();
        profile.insert(Key::Name, trimmed);

        const int target = trimmed.isEmpty() ? 0 : index;
        list.insert(target, profile);
        m_profiles = list;
        setError({});
        touch();
        return target;
    }

    QString ConfigController::toToml(const QVariantList& profiles)
    {
        QString out;

        // Keys above the first table header belong to the top level, so the top-level profile goes first.
        for (const bool topLevel : {true, false})
        {
            for (const QVariant& profile : profiles)
            {
                if (text(profile.toMap(), Key::Name).isEmpty() != topLevel)
                {
                    continue;
                }

                if (!out.isEmpty())
                {
                    out += u'\n';
                }

                writeProfile(profile.toMap(), &out);
            }
        }

        return out;
    }

    bool ConfigController::validate(const QVariantList& profiles, QString* error)
    {
        QSet<QString> names;

        for (const QVariant& entry : profiles)
        {
            const QVariantMap profile = entry.toMap();
            const QString name = text(profile, Key::Name);

            if (names.contains(name))
            {
                *error = i18n("There are two profiles named \"%1\"", shownName(name));
                return false;
            }

            names.insert(name);

            const QVariantList fields = profile.value(Key::Fields).toList();

            if (fields.isEmpty())
            {
                *error = i18n("Profile \"%1\" has no fields", shownName(name));
                return false;
            }

            QSet<QString> fieldNames;

            for (const QVariant& field : fields)
            {
                const QString fieldName = text(field.toMap(), Key::Name);

                if (fieldName.isEmpty())
                {
                    *error = i18n("Profile \"%1\": a field has no name", shownName(name));
                    return false;
                }

                if (fieldNames.contains(fieldName))
                {
                    *error = i18n("Profile \"%1\": two fields are named \"%2\"", shownName(name), fieldName);
                    return false;
                }

                fieldNames.insert(fieldName);
            }
        }

        // Everything else - types, ranges, choices, presets - the reader already knows how to check.
        QList<std::pair<QString, FormConfig>> parsed;

        if (!FormConfig::parseAll(toToml(profiles).toUtf8(), i18n("The edited file"), &parsed, error))
        {
            return false;
        }

        for (auto& [name, config] : parsed)
        {
            if (!resolvePresets(&config.presets, config.fields, error))
            {
                *error = i18n("Profile \"%1\": %2", shownName(name), *error);
                return false;
            }
        }

        return true;
    }

    bool ConfigController::save()
    {
        const QVariantList profiles = m_profiles.toList();

        if (QString error; !validate(profiles, &error))
        {
            setError(error);
            return false;
        }

        QDir().mkpath(QFileInfo(m_fileName).absolutePath());

        // Saving rewrites the file, and its comments do not survive that - the original is kept once per session.
        if (!m_backedUp && QFile::exists(m_fileName))
        {
            const QString backup = m_fileName + BackupSuffix;
            QFile::remove(backup);

            if (!QFile::copy(m_fileName, backup))
            {
                setError(i18n("Cannot keep the original as \"%1\"", backup));
                return false;
            }

            m_backedUp = true;
        }

        QSaveFile file(m_fileName);

        if (!file.open(QIODevice::WriteOnly) || file.write(toToml(profiles).toUtf8()) < 0 || !file.commit())
        {
            setError(i18n("Cannot write \"%1\": %2", m_fileName, file.errorString()));
            return false;
        }

        m_modified = false;
        setError({});
        Q_EMIT changed();
        return true;
    }

    void ConfigController::preview(const int index)
    {
        if (m_preview != nullptr)
        {
            return;
        }

        // The profile on its own and nameless, so the form needs no --profile.
        QVariantMap profile = get(QString::number(index)).toMap();
        profile.insert(Key::Name, QString());
        const QVariantList single{profile};

        if (QString error; !validate(single, &error))
        {
            setError(error);
            return;
        }

        m_previewFile = new QTemporaryFile(this);

        if (!m_previewFile->open() || m_previewFile->write(toToml(single).toUtf8()) < 0 || !m_previewFile->flush())
        {
            setError(i18n("Cannot write the preview file: %1", m_previewFile->errorString()));
            delete m_previewFile;
            m_previewFile = nullptr;
            return;
        }

        setError({});
        m_preview = new QProcess(this);

        connect(m_preview, &QProcess::finished, this,
                [this](const int exitCode, const QProcess::ExitStatus status)
                {
                    // The form's own exit codes: 0 printed the values, 1 was cancelled, 2 could not show the form.
                    if (status != QProcess::NormalExit || exitCode > 1)
                    {
                        m_previewOutput = QString::fromLocal8Bit(m_preview->readAllStandardError()).trimmed();
                    }
                    else if (exitCode == 0)
                    {
                        m_previewOutput = QString::fromLocal8Bit(m_preview->readAllStandardOutput()).trimmed();
                    }
                    else
                    {
                        m_previewOutput = i18n("Cancelled: the form prints nothing and exits 1.");
                    }

                    m_preview->deleteLater();
                    m_preview = nullptr;
                    delete m_previewFile;
                    m_previewFile = nullptr;
                    Q_EMIT previewOutputChanged();
                });

        m_preview->start(QCoreApplication::applicationFilePath(),
                         {Option::argument(Option::File), m_previewFile->fileName()});
    }

    void ConfigController::touch()
    {
        m_modified = true;
        ++m_revision;
        Q_EMIT changed();
    }

    void ConfigController::setError(const QString& error)
    {
        if (m_error != error)
        {
            m_error = error;
            Q_EMIT errorChanged();
        }
    }
} // namespace Kurodlg::Configure
