// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>
#include <QStringList>
#include <QVariant>
#include <QtQmlIntegration>

class QProcess;
class QTemporaryFile;

namespace Kurodlg::Configure
{
    /// What `--file forms.toml --configure` edits: every profile of the file, as a tree the window reads
    /// and changes by path - `"0.fields.2.label"` is the label of the third field of the first profile.
    ///
    /// A profile is a map of `name`, `form`, `title`, `icon`, `size`, `fields` and `presets`; a field one of
    /// `name`, `type`, `label`, `default`, `choices`, `min`, `max`; a preset one of `field`, `choice` and
    /// `values`, a list of `{name, value}`. Values are kept as the form prints them; save() turns them back into
    /// TOML, and checks the result with the same parser `--file` uses before anything is written.
    class ConfigController : public QObject
    {
        Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("Created by main()")
        Q_PROPERTY(QString fileName READ fileName CONSTANT)
        Q_PROPERTY(bool hasComments READ hasComments CONSTANT)
        Q_PROPERTY(QVariantList profiles READ profiles NOTIFY changed)
        Q_PROPERTY(QStringList profileNames READ profileNames NOTIFY changed)
        Q_PROPERTY(QStringList typeNames READ typeNames CONSTANT)
        Q_PROPERTY(bool modified READ modified NOTIFY changed)
        Q_PROPERTY(QString error READ error NOTIFY errorChanged)
        Q_PROPERTY(QString previewOutput READ previewOutput NOTIFY previewOutputChanged)

    public:
        explicit ConfigController(QString fileName, QObject* parent = nullptr);

        /// Reads the file; one that does not exist yet is an empty start. False with `error` set when it does not
        /// parse.
        bool load(QString* error);

        [[nodiscard]] QString fileName() const;
        [[nodiscard]] bool hasComments() const;
        /// Counts the edits; a test's way to see whether one took.
        [[nodiscard]] int revision() const;

        /// The whole tree, which the window walks by path. A property rather than get(), so a binding that reads it
        /// depends on it: qmlcachegen drops a bare `controller.revision;` read, and the dependency with it.
        [[nodiscard]] QVariantList profiles() const;
        [[nodiscard]] QStringList profileNames() const;

        /// The field types a field can have, as the file spells them.
        [[nodiscard]] QStringList typeNames() const;
        [[nodiscard]] bool modified() const;
        [[nodiscard]] QString error() const;
        [[nodiscard]] QString previewOutput() const;

        /// The node at `path`, an invalid QVariant when there is none. "" is the list of profiles.
        [[nodiscard]] QVariant get(const QString& path) const;

        /// Replaces the node at `path`.
        Q_INVOKABLE void set(const QString& path, const QVariant& value);

        /// Appends a new, empty field, preset, preset value or combo choice to the list at `path` ("0.fields",
        /// "0.presets", "0.presets.1.values", "0.fields.2.choices"), chosen by the list's key.
        Q_INVOKABLE void append(const QString& path);

        /// Removes the list entry at `path`.
        Q_INVOKABLE void remove(const QString& path);

        /// Moves the list entry at `path` by `delta` places.
        Q_INVOKABLE void move(const QString& path, int delta);

        /// A new profile, or a copy of the profile `copyOf` when it is not -1. Its index, or -1 with error set.
        Q_INVOKABLE int addProfile(const QString& name, int copyOf = -1);

        /// The profile's index afterwards - the top-level one ("") moves to the front - or -1 with error set when
        /// another profile has that name.
        Q_INVOKABLE int renameProfile(int index, const QString& name);

        /// Checks every profile, keeps the original as `<file>.bak` before the first save and writes the file.
        Q_INVOKABLE bool save();

        /// Runs the form of profile `index` in a kurodlg of its own; what it prints lands in previewOutput.
        Q_INVOKABLE void preview(int index);

        /// The profiles as TOML, in the layout the README shows.
        [[nodiscard]] static QString toToml(const QVariantList& profiles);

        /// Checks `profiles` the way `--file` would read them. False with `error` set on the first problem.
        [[nodiscard]] static bool validate(const QVariantList& profiles, QString* error);

    Q_SIGNALS:
        void changed();
        void errorChanged();
        void previewOutputChanged();

    private:
        void touch();
        void setError(const QString& error);
        [[nodiscard]] bool nameTaken(const QString& name, int except) const;

        QString m_fileName;
        QVariant m_profiles = QVariantList();
        bool m_hasComments = false;
        bool m_backedUp = false;
        bool m_modified = false;
        int m_revision = 0;
        QString m_error;
        QString m_previewOutput;
        QProcess* m_preview = nullptr;
        QTemporaryFile* m_previewFile = nullptr;
    };
} // namespace Kurodlg::Configure
