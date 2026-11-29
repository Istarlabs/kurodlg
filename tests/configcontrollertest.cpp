// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "configure/configcontroller.h"

#include <KLocalizedString>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace Kurodlg::Configure;

class ConfigControllerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void writingAndReadingBackKeepsEveryProfile();
    void writesTheTopLevelFirstAndEscapes();
    void editsByPath();
    void editsComboChoicesByPath();
    void namesProfilesUniquely();
    void validationRejectsWhatTheFileCouldNotHold_data();
    void validationRejectsWhatTheFileCouldNotHold();
    void savingKeepsTheOriginalOnce();
    void aMissingFileIsAnEmptyStart();

private:
    static QString write(const QTemporaryDir& directory, const QString& name, const QByteArray& text);
};

namespace
{
    constexpr const char* Sample = R"(# my forms
form = "Rename"
[[field]]
name = "to"
type = "text"

[dolphin.audio]
form = "Encoding options"
title = "AV1"
[[dolphin.audio.field]]
name = "preset"
type = "combo"
label = "Preset: speed"
choices = ["p4", "p5", "p6"]
default = "p5"
[[dolphin.audio.field]]
name = "cq"
type = "int"
default = 28
min = 10
max = 51
[[dolphin.audio.field]]
name = "tenbit"
type = "check"
default = true
[[dolphin.audio.field]]
name = "out"
type = "dir"
default = "~/Videos"
[[dolphin.audio.field]]
name = "day"
type = "date"
default = 2026-11-29
[[dolphin.audio.preset]]
field = "preset"
choice = "p4"
values = { cq = 30, tenbit = false }
)";

    QVariantMap field(const QString& name, const QString& type)
    {
        return {
            {u"name"_s, name},
            {u"type"_s, type},
            {u"label"_s, QString()},
            {u"default"_s, QString()},
            {u"choices"_s, QStringList()},
            {u"min"_s, 0},
            {u"max"_s, 100},
        };
    }

    QVariantMap profile(const QString& name, const QVariantList& fields, const QVariantList& presets = {})
    {
        return {
            {u"name"_s, name},      {u"form"_s, QString()}, {u"title"_s, QString()}, {u"icon"_s, QString()},
            {u"size"_s, QString()}, {u"fields"_s, fields},  {u"presets"_s, presets},
        };
    }
} // namespace

void ConfigControllerTest::initTestCase()
{
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("kurodlg"));

    // The messages are checked in English, whatever language the machine runs in.
    KLocalizedString::setLanguages({u"en_US"_s});
}

QString ConfigControllerTest::write(const QTemporaryDir& directory, const QString& name, const QByteArray& text)
{
    const QString path = directory.filePath(name);
    QFile file(path);

    if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size())
    {
        qFatal("cannot write %s", qPrintable(path));
    }

    return path;
}

void ConfigControllerTest::writingAndReadingBackKeepsEveryProfile()
{
    const QTemporaryDir directory;
    ConfigController original(write(directory, u"a.toml"_s, Sample));
    QString error;
    QVERIFY2(original.load(&error), qPrintable(error));
    QCOMPARE(original.profileNames(), QStringList({QString(), u"dolphin.audio"_s}));
    QVERIFY(original.hasComments());

    const QString text = ConfigController::toToml(original.get(QString()).toList());
    ConfigController reread(write(directory, u"b.toml"_s, text.toUtf8()));
    QVERIFY2(reread.load(&error), qPrintable(error + u"\n"_s + text));

    QCOMPARE(reread.get(QString()), original.get(QString()));
    QVERIFY(!reread.hasComments());

    // The home folder goes back to ~/, the date stays a date, the label keeps its colon.
    QVERIFY2(text.contains(u"default = \"~/Videos\""_s), qPrintable(text));
    QVERIFY2(text.contains(u"default = 2026-11-29"_s), qPrintable(text));
    QVERIFY2(text.contains(u"values = { cq = 30, tenbit = false }"_s), qPrintable(text));
    QCOMPARE(reread.get(u"1.fields.0.label"_s).toString(), u"Preset: speed"_s);
}

void ConfigControllerTest::writesTheTopLevelFirstAndEscapes()
{
    QVariantMap quoted = field(u"say"_s, u"text"_s);
    quoted[u"default"_s] = u"a \"b\" \\ c"_s;

    const QString text = ConfigController::toToml({
        profile(u"x.with space"_s, {field(u"a"_s, u"text"_s)}),
        profile(QString(), {quoted}),
    });

    QVERIFY2(text.startsWith(u"\n[[field]]\nname = \"say\""_s), qPrintable(text));
    QVERIFY2(text.contains(u"default = \"a \\\"b\\\" \\\\ c\""_s), qPrintable(text));
    QVERIFY2(text.contains(u"[x.\"with space\"]"_s), qPrintable(text));

    QString error;
    QVERIFY2(ConfigController::validate(
                 {profile(QString(), {quoted}), profile(u"x.with space"_s, {field(u"a"_s, u"text"_s)})}, &error),
             qPrintable(error));
}

void ConfigControllerTest::editsByPath()
{
    const QTemporaryDir directory;
    ConfigController controller(write(directory, u"a.toml"_s, Sample));
    QString error;
    QVERIFY(controller.load(&error));
    QVERIFY(!controller.modified());

    const int before = controller.revision();
    controller.set(u"1.fields.1.label"_s, u"Quality"_s);
    QCOMPARE(controller.get(u"1.fields.1.label"_s).toString(), u"Quality"_s);
    QVERIFY(controller.modified());
    QVERIFY(controller.revision() > before);

    controller.append(u"1.fields"_s);
    QCOMPARE(controller.get(u"1.fields"_s).toList().size(), 6);
    QCOMPARE(controller.get(u"1.fields.5.type"_s).toString(), u"text"_s);

    controller.move(u"1.fields.1"_s, -1);
    QCOMPARE(controller.get(u"1.fields.0.name"_s).toString(), u"cq"_s);

    controller.remove(u"1.fields.0"_s);
    QCOMPARE(controller.get(u"1.fields.0.name"_s).toString(), u"preset"_s);

    controller.append(u"1.presets.0.values"_s);
    QCOMPARE(controller.get(u"1.presets.0.values"_s).toList().size(), 3);

    // Paths that lead nowhere change nothing.
    const int revision = controller.revision();
    controller.set(u"1.fields.99.name"_s, u"x"_s);
    controller.set(u"1.nonsense"_s, u"x"_s);
    controller.move(u"1.fields.0"_s, -1);
    QCOMPARE(controller.revision(), revision);
}

void ConfigControllerTest::editsComboChoicesByPath()
{
    const QTemporaryDir directory;
    ConfigController controller(write(directory, u"a.toml"_s, Sample));
    QString error;
    QVERIFY(controller.load(&error));

    const QString choices = u"1.fields.0.choices"_s;
    QCOMPARE(controller.get(choices).toStringList(), QStringList({u"p4"_s, u"p5"_s, u"p6"_s}));

    controller.append(choices);
    controller.set(choices + u".3"_s, u"p7"_s);
    controller.remove(choices + u".2"_s);
    controller.append(choices);
    QCOMPARE(controller.get(choices).toStringList(), QStringList({u"p4"_s, u"p5"_s, u"p7"_s, QString()}));

    // The row nobody filled in is not written.
    const QString text = ConfigController::toToml(controller.get(QString()).toList());
    QVERIFY2(text.contains(u"choices = [\"p4\", \"p5\", \"p7\"]"_s), qPrintable(text));
    QVERIFY2(ConfigController::validate(controller.get(QString()).toList(), &error), qPrintable(error));

    // A choice a preset still names cannot go.
    controller.remove(choices + u".0"_s);
    QVERIFY(!ConfigController::validate(controller.get(QString()).toList(), &error));
    QVERIFY2(error.contains(u"\"p4\" is not one of its choices"_s), qPrintable(error));
}

void ConfigControllerTest::namesProfilesUniquely()
{
    const QTemporaryDir directory;
    ConfigController controller(write(directory, u"a.toml"_s, Sample));
    QString error;
    QVERIFY(controller.load(&error));

    QCOMPARE(controller.addProfile(u"dolphin.audio"_s), -1);
    QVERIFY(!controller.error().isEmpty());

    QCOMPARE(controller.addProfile(u" video "_s, 1), 2);
    QCOMPARE(controller.get(u"2.name"_s).toString(), u"video"_s);
    QCOMPARE(controller.get(u"2.form"_s).toString(), u"Encoding options"_s);
    QVERIFY(controller.error().isEmpty());

    QCOMPARE(controller.renameProfile(2, u"dolphin.audio"_s), -1);
    QCOMPARE(controller.renameProfile(0, u"rename"_s), 0);

    // The top level is always first.
    QCOMPARE(controller.renameProfile(2, QString()), 0);
    QCOMPARE(controller.profileNames(), QStringList({QString(), u"rename"_s, u"dolphin.audio"_s}));
}

void ConfigControllerTest::validationRejectsWhatTheFileCouldNotHold_data()
{
    QTest::addColumn<QVariantList>("profiles");
    QTest::addColumn<QString>("reason");

    QVariantMap combo = field(u"mode"_s, u"combo"_s);
    combo[u"choices"_s] = QStringList({u"fast"_s, u""_s, u"slow"_s});
    combo[u"default"_s] = u"medium"_s;

    QVariantMap goodCombo = combo;
    goodCombo[u"default"_s] = u"slow"_s;

    const QVariantMap badPreset{
        {u"field"_s, u"mode"_s},
        {u"choice"_s, u"fast"_s},
        {u"values"_s, QVariantList{QVariantMap{{u"name"_s, u"missing"_s}, {u"value"_s, u"1"_s}}}},
    };

    QTest::newRow("no fields") << QVariantList{profile(u"a"_s, {})} << u"has no fields"_s;
    QTest::newRow("two profiles, one name")
        << QVariantList{profile(u"a"_s, {field(u"x"_s, u"text"_s)}), profile(u"a"_s, {field(u"x"_s, u"text"_s)})}
        << u"two profiles"_s;
    QTest::newRow("nameless field") << QVariantList{profile(u"a"_s, {field(QString(), u"text"_s)})} << u"no name"_s;
    QTest::newRow("two fields, one name")
        << QVariantList{profile(u"a"_s, {field(u"x"_s, u"text"_s), field(u"x"_s, u"int"_s)})} << u"two fields"_s;
    QTest::newRow("default not a choice") << QVariantList{profile(u"a"_s, {combo})} << u"not one of the choices"_s;
    QTest::newRow("preset for a missing field")
        << QVariantList{profile(u"a"_s, {goodCombo}, {badPreset})} << u"no other field named"_s;
}

void ConfigControllerTest::validationRejectsWhatTheFileCouldNotHold()
{
    QFETCH(QVariantList, profiles);
    QFETCH(QString, reason);

    QString error;
    QVERIFY(!ConfigController::validate(profiles, &error));
    QVERIFY2(error.contains(reason), qPrintable(error));
}

void ConfigControllerTest::savingKeepsTheOriginalOnce()
{
    const QTemporaryDir directory;
    const QString path = write(directory, u"a.toml"_s, Sample);
    ConfigController controller(path);
    QString error;
    QVERIFY(controller.load(&error));

    controller.set(u"0.form"_s, u"First"_s);
    QVERIFY2(controller.save(), qPrintable(controller.error()));
    QVERIFY(!controller.modified());

    controller.set(u"0.form"_s, u"Second"_s);
    QVERIFY2(controller.save(), qPrintable(controller.error()));

    QFile backup(path + u".bak"_s);
    QVERIFY(backup.open(QIODevice::ReadOnly));
    QCOMPARE(backup.readAll(), QByteArray(Sample));

    ConfigController reread(path);
    QVERIFY(reread.load(&error));
    QCOMPARE(reread.get(u"0.form"_s).toString(), u"Second"_s);

    // What does not validate is not written.
    controller.remove(u"1.fields.0"_s);
    controller.set(u"1.presets.0.field"_s, u"gone"_s);
    QVERIFY(!controller.save());
    QVERIFY(!controller.error().isEmpty());
}

void ConfigControllerTest::aMissingFileIsAnEmptyStart()
{
    const QTemporaryDir directory;
    const QString path = directory.filePath(u"new/forms.toml"_s);
    ConfigController controller(path);
    QString error;

    QVERIFY(controller.load(&error));
    QVERIFY(controller.profileNames().isEmpty());

    QCOMPARE(controller.addProfile(u"first"_s), 0);
    controller.append(u"0.fields"_s);
    controller.set(u"0.fields.0.name"_s, u"x"_s);
    QVERIFY2(controller.save(), qPrintable(controller.error()));
    QVERIFY(QFile::exists(path));
    QVERIFY(!QFile::exists(path + u".bak"_s));
}

QTEST_GUILESS_MAIN(ConfigControllerTest)

#include "configcontrollertest.moc"
