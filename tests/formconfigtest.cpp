// SPDX-FileCopyrightText: 2026 Pascal Klose
// SPDX-License-Identifier: GPL-3.0-or-later

#include "form/formconfig.h"

#include <KLocalizedString>

#include <QDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace Kurodlg::Form;

class FormConfigTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void readsTheOnlyProfileWithoutAName();
    void readsANestedProfileByItsDottedName();
    void asksForAProfileWhenThereAreSeveral();
    void namesTheProfilesWhenOneIsMissing();
    void readsEveryFieldType();
    void readsPresets();
    void rejectsWhatItCannotUse_data();
    void rejectsWhatItCannotUse();

private:
    static bool parse(const char* text, const QString& profile, FormConfig* config, QString* error);
};

namespace
{
    constexpr const char* TwoProfiles = R"(
[dolphin.audio]
form = "Audio"
[[dolphin.audio.field]]
name = "codec"
type = "combo"
choices = ["opus", "flac"]

[dolphin.video]
form = "Video"
title = "AV1"
size = "640x420"
[[dolphin.video.field]]
name = "cq"
type = "int"
label = "CQ: quality"
default = 28
min = 10
max = 51
)";
} // namespace

void FormConfigTest::initTestCase()
{
    KLocalizedString::setApplicationDomain(QByteArrayLiteral("kurodlg"));

    // The messages are checked in English, whatever language the machine runs in.
    KLocalizedString::setLanguages({u"en_US"_s});
}

bool FormConfigTest::parse(const char* text, const QString& profile, FormConfig* config, QString* error)
{
    return FormConfig::parse(QByteArray(text), u"forms.toml"_s, profile, config, error);
}

void FormConfigTest::readsTheOnlyProfileWithoutAName()
{
    FormConfig config;
    QString error;

    QVERIFY2(parse("form = \"Rename\"\n[[field]]\nname = \"to\"\ntype = \"text\"\n", QString(), &config, &error),
             qPrintable(error));
    QCOMPARE(config.form, u"Rename"_s);
    QCOMPARE(config.fields.size(), 1);
    QCOMPARE(config.fields.first().name, u"to"_s);
    QCOMPARE(config.fields.first().label, u"to"_s);
}

void FormConfigTest::readsANestedProfileByItsDottedName()
{
    FormConfig config;
    QString error;

    QVERIFY2(parse(TwoProfiles, u"dolphin.video"_s, &config, &error), qPrintable(error));
    QCOMPARE(config.form, u"Video"_s);
    QCOMPARE(config.title, u"AV1"_s);
    QCOMPARE(config.size, u"640x420"_s);
    QCOMPARE(config.fields.first().label, u"CQ: quality"_s);
}

void FormConfigTest::asksForAProfileWhenThereAreSeveral()
{
    FormConfig config;
    QString error;

    QVERIFY(!parse(TwoProfiles, QString(), &config, &error));
    QVERIFY2(error.contains(u"dolphin.audio, dolphin.video"_s), qPrintable(error));
}

void FormConfigTest::namesTheProfilesWhenOneIsMissing()
{
    FormConfig config;
    QString error;

    QVERIFY(!parse(TwoProfiles, u"dolphin"_s, &config, &error));
    QVERIFY2(error.contains(u"dolphin.audio, dolphin.video"_s), qPrintable(error));
}

void FormConfigTest::readsEveryFieldType()
{
    constexpr const char* text = R"(
[[field]]
name = "cq"
type = "int"
default = 99
min = 10
max = 51
[[field]]
name = "tenbit"
type = "check"
default = true
[[field]]
name = "preset"
type = "combo"
choices = ["p4", "p5", "p6"]
default = "p5"
[[field]]
name = "out"
type = "dir"
default = "~/Videos"
[[field]]
name = "day"
type = "date"
default = 2026-11-29
)";

    FormConfig config;
    QString error;

    QVERIFY2(parse(text, QString(), &config, &error), qPrintable(error));
    QCOMPARE(config.fields.size(), 5);

    const FieldSpec& cq = config.fields.at(0);
    QCOMPARE(cq.type, FieldType::Int);
    QCOMPARE(cq.minimum, 10);
    QCOMPARE(cq.maximum, 51);
    QCOMPARE(cq.number, 51);

    QVERIFY(config.fields.at(1).checked);
    QCOMPARE(config.fields.at(2).choices, QStringList({u"p4"_s, u"p5"_s, u"p6"_s}));
    QCOMPARE(config.fields.at(2).defaultValue, u"p5"_s);
    QCOMPARE(config.fields.at(3).defaultValue, QDir::homePath() + u"/Videos"_s);
    QCOMPARE(config.fields.at(4).defaultValue, u"2026-11-29"_s);
}

void FormConfigTest::readsPresets()
{
    constexpr const char* text = R"(
[[field]]
name = "preset"
type = "combo"
choices = ["Archive", "Custom"]
[[preset]]
field = "preset"
choice = "Archive"
values = { cq = 20, tenbit = true }
)";

    FormConfig config;
    QString error;

    QVERIFY2(parse(text, QString(), &config, &error), qPrintable(error));
    QCOMPARE(config.presets.size(), 1);
    QCOMPARE(config.presets.first().choice, u"Archive"_s);

    const QList<std::pair<QString, QString>> expected{{u"cq"_s, u"20"_s}, {u"tenbit"_s, u"on"_s}};
    QCOMPARE(config.presets.first().values, expected);
}

void FormConfigTest::rejectsWhatItCannotUse_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::addColumn<QString>("reason");

    QTest::newRow("no profile") << QByteArray("form = \"x\"\n") << u"holds no form"_s;
    QTest::newRow("broken toml") << QByteArray("[[field]\n") << u"line 1"_s;
    QTest::newRow("unknown type") << QByteArray("[[field]]\nname = \"a\"\ntype = \"slider\"\n") << u"slider"_s;
    QTest::newRow("no name") << QByteArray("[[field]]\ntype = \"text\"\n") << u"needs a name"_s;
    QTest::newRow("misspelt key") << QByteArray("[[field]]\nname = \"a\"\ntype = \"text\"\ndefualt = \"x\"\n")
                                  << u"defualt"_s;
    QTest::newRow("misspelt profile key")
        << QByteArray("titel = \"x\"\n[[field]]\nname = \"a\"\ntype = \"text\"\n") << u"titel"_s;
    QTest::newRow("combo without choices")
        << QByteArray("[[field]]\nname = \"a\"\ntype = \"combo\"\n") << u"list of choices"_s;
    QTest::newRow("combo default not a choice")
        << QByteArray("[[field]]\nname = \"a\"\ntype = \"combo\"\nchoices = [\"x\"]\ndefault = \"y\"\n")
        << u"not one of the choices"_s;
    QTest::newRow("min as text") << QByteArray("[[field]]\nname = \"a\"\ntype = \"int\"\nmin = \"1\"\n")
                                 << u"whole number"_s;
    QTest::newRow("min above max") << QByteArray("[[field]]\nname = \"a\"\ntype = \"int\"\nmin = 5\nmax = 1\n")
                                   << u"larger than max"_s;
    QTest::newRow("preset without values")
        << QByteArray("[[field]]\nname = \"a\"\ntype = \"text\"\n[[preset]]\nfield = \"a\"\nchoice = \"b\"\n")
        << u"needs field, choice and values"_s;
}

void FormConfigTest::rejectsWhatItCannotUse()
{
    QFETCH(QByteArray, text);
    QFETCH(QString, reason);

    FormConfig config;
    QString error;

    QVERIFY(!parse(text.constData(), QString(), &config, &error));
    QVERIFY2(error.contains(reason), qPrintable(error));
    QVERIFY2(error.startsWith(u"forms.toml"_s), qPrintable(error));
}

QTEST_GUILESS_MAIN(FormConfigTest)

#include "formconfigtest.moc"
