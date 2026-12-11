/*
 *  This file is part of the caQtDM Framework, developed at the Paul Scherrer Institut,
 *  Villigen, Switzerland
 *
 *  The caQtDM Framework is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  The caQtDM Framework is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with the caQtDM Framework.  If not, see <http://www.gnu.org/licenses/>.
 *
 *  Copyright (c) 2010 - 2026
 *
 *  Author:
 *    Erik Schwarz
 *  Contact details:
 *    erik.schwarz@psi.ch
 */

#include "tst_caqtdm_lib.h"
#include "panelthemeapplier.h"
#include "MessageWindow.h"

#include <caapplynumeric.h>
#include <cainclude.h>
#include <canumeric.h>
#include <caspinbox.h>
#include <castripplot.h>
#include <cacartesianplot.h>
#include <cagraphics.h>
#include <calabelvertical.h>
#include <calabel.h>
#include <cameter.h>
#include <cathermo.h>
#include <calineedit.h>
#include <themecolors.h>
#include <catogglebutton.h>
#include <cawavetable.h>
#include <caframe.h>
#include <carelateddisplay.h>
#include <catable.h>
#include <epushbutton.h>
#include <cawavetable.h>
#include <gensoftpv.h>

#include <QLineEdit>
#include <QLabel>
#include <QTextBrowser>
#include <QMainWindow>
#include <QMenuBar>
#include <QPushButton>
#include <QTabWidget>
#include <QTextEdit>
#include <qwt_legend_label.h>

#include <cfloat>
#include <climits>

class WaveWriteProbe : public InternalPlugin
{
public:
    knobData *source = Q_NULLPTR;
    bool unlocked = true;
    bool copied = true;
    bool typed = true;
    bool fallback = false;
    int calls = 0;
    QVector<double> values;

    bool pvSetWave(knobData *, float *f, double *d, int16_t *s, int32_t *l,
                   char *c, int count, char *, char *) override
    {
        record(f, d, s, l, c, count);
        return !fallback;
    }

    int pvSetWave(char *, float *f, double *d, int16_t *s, int32_t *l,
                  char *c, int count, char *, char *) override
    {
        record(f, d, s, l, c, count);
        return 1;
    }

private:
    void record(float *f, double *d, int16_t *s, int32_t *l, char *c, int count)
    {
        ++calls;
        QMutex *mutex = static_cast<QMutex *>(source->mutex);
        const bool acquired = mutex->tryLock();
        unlocked = unlocked && acquired;
        if(acquired) mutex->unlock();
        typed = typed && (int(f != Q_NULLPTR) + int(d != Q_NULLPTR)
                         + int(s != Q_NULLPTR) + int(l != Q_NULLPTR) + int(c != Q_NULLPTR) == 1);
        values.clear();
        for(int i = 0; i < count; ++i) {
            switch(source->edata.fieldtype) {
            case caDOUBLE: copied = copied && d != source->edata.dataB; values.append(d[i]); break;
            case caFLOAT: copied = copied && f != source->edata.dataB; values.append(f[i]); break;
            case caINT: copied = copied && s != source->edata.dataB; values.append(s[i]); break;
            case caLONG: copied = copied && l != source->edata.dataB; values.append(l[i]); break;
            case caCHAR: copied = copied && c != source->edata.dataB; values.append((unsigned char)c[i]); break;
            }
        }
    }
};

void TestCaQtDM_Lib::waveformWriteReleasesDataMutex_data()
{
    QTest::addColumn<int>("type");
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("format");
    QTest::addColumn<double>("expected");
    QTest::addColumn<bool>("fallback");
    QTest::newRow("double") << int(genSoftPV::Double) << "7.5" << int(caWaveTable::decimal) << 7.5 << false;
    QTest::newRow("float") << int(genSoftPV::Float) << "7.5" << int(caWaveTable::decimal) << 7.5 << false;
    QTest::newRow("short") << int(genSoftPV::Int) << "7" << int(caWaveTable::decimal) << 7.0 << false;
    QTest::newRow("long") << int(genSoftPV::Long) << "7" << int(caWaveTable::decimal) << 7.0 << false;
    QTest::newRow("char") << int(genSoftPV::Char) << "65" << int(caWaveTable::decimal) << 65.0 << false;
    QTest::newRow("char-text") << int(genSoftPV::Char) << "A" << int(caWaveTable::string) << 65.0 << false;
    QTest::newRow("legacy-fallback") << int(genSoftPV::Double) << "7.5" << int(caWaveTable::decimal) << 7.5 << true;
}

void TestCaQtDM_Lib::waveformWriteReleasesDataMutex()
{
    QFETCH(int, type);
    QFETCH(QString, text);
    QFETCH(int, format);
    QFETCH(double, expected);
    QFETCH(bool, fallback);
    m_mutexKnobData->UpdateMechanism(MutexKnobData::UpdateTimed);
    genSoftPV *definition = new genSoftPV(m_parentAS);
    definition->setVariable("waveWriteTest");
    definition->setDataType(static_cast<genSoftPV::DataType>(type));
    definition->setNelm(3);
    definition->setValue("1;2;3");
    m_caQtDM_Lib->HandleWidget(definition, "", true, true);
    caWaveTable *table = new caWaveTable(m_parentAS);
    table->setPV("internal://waveWriteTest");
    m_caQtDM_Lib->HandleWidget(table, "", false, false);
    QMetaObject::invokeMethod(m_internalPlugin, "updateChannels", Qt::DirectConnection);

    WaveWriteProbe probe;
    probe.source = m_mutexKnobData->getMutexKnobDataPV(table, table->getPV());
    QVERIFY(probe.source);
    probe.fallback = fallback;
    const QVariant originalInterface = table->property("Interface");
    const QByteArray originalData(static_cast<const char *>(probe.source->edata.dataB), probe.source->edata.dataSize);
    table->setProperty("Interface", QVariantList{QVariant::fromValue(static_cast<void *>(qobject_cast<ControlsInterface *>(&probe)))});
    m_caQtDM_Lib->TreatRequestedWave(table->getPV(), text,
                                  static_cast<caWaveTable::FormatType>(format), 1, table);
    QCOMPARE(probe.calls, fallback ? 2 : 1);
    QVERIFY2(probe.unlocked, "Plugin called while waveform data mutex is held");
    QVERIFY2(probe.copied, "Plugin received the monitor buffer instead of a snapshot");
    QVERIFY2(probe.typed, "Only the matching waveform pointer must be supplied");
    QCOMPARE(probe.values, QVector<double>({1.0, expected, 3.0}));
    QCOMPARE(QByteArray(static_cast<const char *>(probe.source->edata.dataB), probe.source->edata.dataSize), originalData);

    // Exercise synchronous publication as well as the non-blocking lock probe.
    table->setProperty("Interface", originalInterface);
    if(type == genSoftPV::Char) return; // InternalPlugin::setWaveForPv has no char buffer support.
    m_caQtDM_Lib->TreatRequestedWave(table->getPV(), text,
                                  static_cast<caWaveTable::FormatType>(format), 1, table);
    QVector<double> published;
    for(int i = 0; i < 3; ++i) {
        switch(probe.source->edata.fieldtype) {
        case caDOUBLE: published.append(static_cast<double *>(probe.source->edata.dataB)[i]); break;
        case caFLOAT: published.append(static_cast<float *>(probe.source->edata.dataB)[i]); break;
        case caINT: published.append(static_cast<int16_t *>(probe.source->edata.dataB)[i]); break;
        case caLONG: published.append(static_cast<int32_t *>(probe.source->edata.dataB)[i]); break;
        }
    }
    QCOMPARE(published, QVector<double>({1.0, expected, 3.0}));
}

// registers a genSoftPV-defined internal channel and pumps one publish cycle
static genSoftPV *registerInternalGenSoftPV(CaQtDM_Lib *lib, InternalPlugin *plugin, QWidget *host,
                                            const QString &variable, const QString &hopr,
                                            const QString &lopr, const QString &drvl = QString(),
                                            const QString &drvh = QString(), int precision = -1)
{
    genSoftPV *softpv = new genSoftPV(host);
    softpv->setVariable(variable);
    softpv->setDataType(genSoftPV::Double);
    if(!hopr.isEmpty()) softpv->setHopr(hopr);
    if(!lopr.isEmpty()) softpv->setLopr(lopr);
    if(!drvl.isEmpty()) softpv->setDrvl(drvl);
    if(!drvh.isEmpty()) softpv->setDrvh(drvh);
    if(precision >= 0) softpv->setPrecision(precision);
    lib->HandleWidget(softpv, "", true, true);

    QMetaObject::invokeMethod(plugin, "updateChannels", Qt::DirectConnection);
    return softpv;
}

// writes a field of a running internal channel through the real plugin API
// (the caput equivalent) and lets it publish the resulting change
static void writeInternalField(InternalPlugin *plugin, const QString &variable, const QString &field,
                               double value)
{
    // no "internal://" scheme prefix: CaQtDM_Lib::addMonitor() strips that
    // before ever reaching the plugin interface, and InternalChannel::splitField()
    // expects the already-stripped form
    QByteArray pv = (variable + "." + field).toLatin1();
    plugin->pvSetValue(pv.data(), value, 0, Q_NULLPTR, Q_NULLPTR, Q_NULLPTR, 0);
}

// shared across caApplyNumeric/caNumeric/caSpinbox; each caller needs a unique
// variable name since InternalPlugin caches channels by base name
template<class WidgetT>
static void checkChannelDispLimits(CaQtDM_Lib *lib, InternalPlugin *plugin, QWidget *host,
                                    const QString &variable)
{
    registerInternalGenSoftPV(lib, plugin, host, variable, "90", "10");

    WidgetT *w = new WidgetT(host);
    w->setLimitsMode(WidgetT::Channel);
    w->setPV("internal://" + variable);
    lib->HandleWidget(w, "", false, false);

    QMetaObject::invokeMethod(plugin, "updateChannels", Qt::DirectConnection);

    QCOMPARE(w->getMinValue(), 10.0);
    QCOMPARE(w->getMaxValue(), 90.0);

    // the actual purpose of HOPR/LOPR: values outside the range are rejected
    w->setValue(50.0);
    QCOMPARE(w->value(), 50.0);
    w->setValue(500.0);   // above HOPR
    QCOMPARE(w->value(), 50.0);
    w->setValue(-500.0);  // below LOPR
    QCOMPARE(w->value(), 50.0);

    delete w;
}

template<class WidgetT>
static void checkFallbackWithoutLimits(CaQtDM_Lib *lib, InternalPlugin *plugin, QWidget *host,
                                        const QString &variable)
{
    // neither HOPR/LOPR nor DRVL/DRVH configured
    registerInternalGenSoftPV(lib, plugin, host, variable, "", "");

    WidgetT *w = new WidgetT(host);
    w->setLimitsMode(WidgetT::Channel);
    w->setPV("internal://" + variable);
    lib->HandleWidget(w, "", false, false);

    QMetaObject::invokeMethod(plugin, "updateChannels", Qt::DirectConnection);

    QCOMPARE(w->getMinValue(), -100000.0);
    QCOMPARE(w->getMaxValue(), 100000.0);

    delete w;
}

template<class WidgetT>
static void checkUserModeIgnoresChannel(CaQtDM_Lib *lib, InternalPlugin *plugin, QWidget *host,
                                        const QString &variable)
{
    registerInternalGenSoftPV(lib, plugin, host, variable, "90", "10");

    WidgetT *w = new WidgetT(host);
    w->setLimitsMode(WidgetT::User);
    w->setMinValue(1.0);
    w->setMaxValue(2.0);
    w->setPV("internal://" + variable);
    lib->HandleWidget(w, "", false, false);

    QMetaObject::invokeMethod(plugin, "updateChannels", Qt::DirectConnection);

    QCOMPARE(w->getMinValue(), 1.0);
    QCOMPARE(w->getMaxValue(), 2.0);

    delete w;
}

template<class WidgetT>
static void checkWidgetPicksUpFieldWrite(CaQtDM_Lib *lib, InternalPlugin *plugin, QWidget *host,
                                         const QString &variable)
{
    // HOPR/LOPR inside DRVL/DRVH: the widget follows HOPR/LOPR first
    registerInternalGenSoftPV(lib, plugin, host, variable, "90", "10", "0", "100");

    WidgetT *w = new WidgetT(host);
    w->setLimitsMode(WidgetT::Channel);
    w->setPV("internal://" + variable);
    lib->HandleWidget(w, "", false, false);

    QMetaObject::invokeMethod(plugin, "updateChannels", Qt::DirectConnection);

    QCOMPARE(w->getMinValue(), 10.0);
    QCOMPARE(w->getMaxValue(), 90.0);

    // reset HOPR/LOPR to 0 through the real plugin write path (like a caput
    // to NAME.HOPR/NAME.LOPR); the widget must recognize the change and fall
    // back to DRVL/DRVH
    writeInternalField(plugin, variable, "HOPR", 0.0);
    writeInternalField(plugin, variable, "LOPR", 0.0);

    QCOMPARE(w->getMinValue(), 0.0);
    QCOMPARE(w->getMaxValue(), 100.0);

    delete w;
}

// maxChannelPrecision caps the decimals taken from the channel; default 4 is
// what caQtDM_Lib had hard coded before the property existed
template<class WidgetT>
static void checkMaxChannelPrecision(CaQtDM_Lib *lib, InternalPlugin *plugin, QWidget *host,
                                     const QString &variable)
{
    // no HOPR/LOPR: the limits fall back to +-100000
    registerInternalGenSoftPV(lib, plugin, host, variable, "", "", QString(), QString(), 8);

    WidgetT *w = new WidgetT(host);
    w->setPrecisionMode(WidgetT::Channel);
    w->setPV("internal://" + variable);
    lib->HandleWidget(w, "", false, false);

    QMetaObject::invokeMethod(plugin, "updateChannels", Qt::DirectConnection);

    QCOMPARE(w->getMaxChannelPrecision(), 4);
    QCOMPARE(w->decDigits(), 4);

    // raising the cap lets the channel precision through on the next initialize
    w->setMaxChannelPrecision(10);
    writeInternalField(plugin, variable, "PREC", 8.0);
    QCOMPARE(w->decDigits(), 8);

    delete w;
}

void TestCaQtDM_Lib::initTestCase()
{
    // code to be executed before the first test function

    m_fakeFileOpenWindow = Q_NULLPTR;
    m_parentAS = Q_NULLPTR;
    m_mutexKnobData = Q_NULLPTR;
    m_internalPlugin = Q_NULLPTR;
    m_caQtDM_Lib = Q_NULLPTR;
}

void TestCaQtDM_Lib::init()
{
    // code to be executed before each test function

    m_fakeFileOpenWindow = new FakeFileOpenWindow(Q_NULLPTR);
    m_parentAS = new caInclude(m_fakeFileOpenWindow);
    m_mutexKnobData = new MutexKnobData();
    m_mutexKnobData->UpdateMechanism(MutexKnobData::UpdateDirect); // synchronous widget updates

    m_internalPlugin = new InternalPlugin();
    m_internalPlugin->initCommunicationLayer(m_mutexKnobData, Q_NULLPTR, QMap<QString, QString>());

    QMap<QString, ControlsInterface *> interfaces;
    interfaces.insert("internal", qobject_cast<ControlsInterface *>(m_internalPlugin));

    m_caQtDM_Lib = new CaQtDM_Lib(m_fakeFileOpenWindow,
                                  "",
                                  "",
                                  m_mutexKnobData,
                                  interfaces,
                                  Q_NULLPTR,
                                  false,
                                  m_parentAS,
                                  {});
}

void TestCaQtDM_Lib::cleanupTestCase()
{
    // code to be executed after the last test function
}

void TestCaQtDM_Lib::cleanup()
{
    // code to be executed after each test function

    PanelThemeApplier::setPanelStyleSheet(QString());
    delete m_caQtDM_Lib;
    delete m_internalPlugin;
    delete m_mutexKnobData;
    delete m_fakeFileOpenWindow;
}

void TestCaQtDM_Lib::checkJsonStringWorks()
{
    QString emptyJson = "{}";
    QCOMPARE(m_caQtDM_Lib->checkJsonString(emptyJson), true);

    QString validJson
        = R"({"root":{"children":[{"id":"node-1","metadata":{"tags":["alpha","beta"],"priority":7}},{"id":"node-2","metadata":{"tags":[],"priority":0}}],"configuration":{"featureFlags":{"enableQuantumMode":false,"useLegacyFluxCapacitor":true},"thresholds":[0.1,0.5,0.9]},"auditTrail":[{"timestamp":"1970-01-01T00:00:00Z","action":"INITIALIZE"},{"timestamp":"2099-12-31T23:59:59Z","action":"TERMINATE"}],"nullableField":null,"emptyObject":{},"emptyArray":[]}})";
    QCOMPARE(m_caQtDM_Lib->checkJsonString(validJson), true);

    QString validMultilineJson = R"({
        "a": 1,
        "caqtdm_monitor": {
            "maxdisplayrate": 42
        },
        "b": 2
    })";
    QCOMPARE(m_caQtDM_Lib->checkJsonString(validMultilineJson), true);

    QString emptyString = "";
    QCOMPARE(m_caQtDM_Lib->checkJsonString(emptyString), false);

    QString invalidJson
        = R"({"root":{"children":[{"id":"node-1","metadata":{"tags":["alpha","beta"],"priority":7}},{"id":"node-2","metadata":{"tags":[],"priority":0}}],"configuration":{"featureFlags":{"enableQuantumMode":false,"useLegacyFluxCapacitor":true},"thresholds":[0.1,0.5,0.9]},"auditTrail":[{"timestamp":"1970-01-01T00:00:00Z","action"2099-12-31T23:59:59Z","action":"TERMINATE"}],"nullableField":null,"emptyObject":{},"emptyArray":[]}})";
    QCOMPARE(m_caQtDM_Lib->checkJsonString(invalidJson), false);

    QString invalidJsonMissingBracket
        = R"({"root":{"children":[{"id":"node-1","metadata":{"tags":["alpha","beta"],"priority":7}},{"id":"node-2","metadata":{"tags":[],"priority":0}}],"configuration":{"featureFlags":{"enableQuantumMode":false,"useLegacyFluxCapacitor":true},"thresholds":[0.1,0.5,0.9]},"auditTrail":[{"timestamp":"1970-01-01T00:00:00Z","action":"INITIALIZE"},{"timestamp":"2099-12-31T23:59:59Z","action":"TERMINATE"}],"nullableField":null,"emptyObject":{},"emptyArray":[]})";
    QCOMPARE(m_caQtDM_Lib->checkJsonString(invalidJsonMissingBracket), false);
}

void TestCaQtDM_Lib::parseForDisplayRateWorks()
{
    QString json = R"({"a": 1,"b": 2})";
    int rate = -1;

    int result = m_caQtDM_Lib->parseForDisplayRate(json, rate);
    QCOMPARE(result, 0);
    QCOMPARE(rate, -1);

    json = R"({
        "a": 1,
        "caqtdm_monitor": {
            "maxdisplayrate": 42
        },
        "b": 2
    })";
    rate = 0;

    result = m_caQtDM_Lib->parseForDisplayRate(json, rate);
    QCOMPARE(result, 1);
    QCOMPARE(rate, 42);

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &error);
    QCOMPARE(error.error, QJsonParseError::NoError);
    QCOMPARE(doc.isObject(), true);

    QJsonObject root = doc.object();
    QCOMPARE(root.contains("caqtdm_monitor"), false);
    QCOMPARE(root["a"].toInt(), 1);
    QCOMPARE(root["b"].toInt(), 2);

    json = R"({"arr":{"e":-1,"i":1,"s":1},"caqtdm_monitor":{"maxdisplayrate":1},"dbnd":{"abs":0},"sync":{"before":""}})";
    rate = 0;

    result = m_caQtDM_Lib->parseForDisplayRate(json, rate);
    qDebug() << json;
    QCOMPARE(result, 1);
    QCOMPARE(rate, 1);

    doc = QJsonDocument::fromJson(json.toUtf8(), &error);
    QCOMPARE(error.error, QJsonParseError::NoError);
    QCOMPARE(doc.isObject(), true);

    root = doc.object();
    QCOMPARE(root.contains("caqtdm_monitor"), false);
    QCOMPARE(root["arr"].toObject(), QJsonObject({{"e", -1}, {"i", 1}, {"s", 1}}));
    QCOMPARE(root["dbnd"].toObject(), QJsonObject({{"abs", 0}}));
    QCOMPARE(root["sync"].toObject(), QJsonObject({{"before", ""}}));
}

void TestCaQtDM_Lib::parseForQRectConstWorks()
{
    QString json = R"({"badkey":[1,2,3]})";
    double valueArray[3] = {0.0, 0.0, 0.0};

    QCOMPARE(m_caQtDM_Lib->parseForQRectConst(json, valueArray), false);
    QCOMPARE(valueArray[0], 0.0);
    QCOMPARE(valueArray[1], 0.0);
    QCOMPARE(valueArray[2], 0.0);
    QCOMPARE(json, QString(R"({"badkey":[1,2,3]})"));

    json = R"({"valueconst":[1,2,3]})";
    valueArray[0] = 1.0;
    valueArray[1] = 2.0;
    valueArray[2] = 3.0;

    QCOMPARE(m_caQtDM_Lib->parseForQRectConst(json, valueArray), true);
    QCOMPARE(valueArray[0], 1.0);
    QCOMPARE(valueArray[1], 2.0);
    QCOMPARE(valueArray[2], 3.0);
    QCOMPARE(json, QString(R"({"valueconst":[1,2,3]})"));
}

void TestCaQtDM_Lib::treatMacroWorks()
{
    m_caQtDM_Lib->unknownMacrosList.clear();
    m_caQtDM_Lib->level = 0;
    m_caQtDM_Lib->savedFile[0] = "test.ui";

    {
        QMap<QString, QString> map;
        map["A"] = "$(B)";
        map["B"] = "$(C)";
        map["C"] = "final";

        QString text = "prefix $(A) suffix";
        bool doNothing = true;

        QCOMPARE(m_caQtDM_Lib->treatMacro(map, text, &doNothing, "widget"),
                 QString("prefix final suffix"));
        QCOMPARE(doNothing, false);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.isEmpty(), true);
    }

    m_caQtDM_Lib->unknownMacrosList.clear();

    {
        QMap<QString, QString> map;
        map["A"] = "literal";

        QString text = R"(pv $(A{"regex":"literal","value":"JSON"}))";
        bool doNothing = true;

        QCOMPARE(m_caQtDM_Lib->treatMacro(map, text, &doNothing, "widget"), QString("pv JSON"));
        QCOMPARE(doNothing, false);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.isEmpty(), true);
    }

    m_caQtDM_Lib->unknownMacrosList.clear();

    {
        QMap<QString, QString> map;
        map["A"] = "prefix-123-suffix";

        QString text = R"(pv $(A{"regex":"[0-9]+","value":"456"}))";
        bool doNothing = true;

        QCOMPARE(m_caQtDM_Lib->treatMacro(map, text, &doNothing, "widget"),
                 QString("pv prefix-456-suffix"));
        QCOMPARE(doNothing, false);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.isEmpty(), true);
    }

    m_caQtDM_Lib->unknownMacrosList.clear();

    {
        QMap<QString, QString> map;
        map["A"] = "prefix-123-suffix";
        map["B"] = "456";

        QString text = R"lim(pv $(A{"regex":"[0-9]+","value":"$(B)"}))lim";
        bool doNothing = true;

        QCOMPARE(m_caQtDM_Lib->treatMacro(map, text, &doNothing, "widget"),
                 QString("pv prefix-456-suffix"));
        QCOMPARE(doNothing, false);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.isEmpty(), true);
    }

    m_caQtDM_Lib->unknownMacrosList.clear();

    {
        QMap<QString, QString> map;
        map["A"] = "one";

        QString text = "pv $(MISSING)";
        bool doNothing = false;

        QCOMPARE(m_caQtDM_Lib->treatMacro(map, text, &doNothing, "widget42"),
                 QString("pv $(MISSING)"));
        QCOMPARE(doNothing, false);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.size(), 1);

        QString key = "(MISSING)###widget42###test.ui";
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.contains(key), true);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.value(key), QString("test.ui"));
    }

    {
        QMap<QString, QString> map;
        QString text = "pv $(A)";
        bool doNothing = false;

        QCOMPARE(m_caQtDM_Lib->treatMacro(map, text, &doNothing, "widget"), QString("pv $(A)"));
        QCOMPARE(doNothing, true);
    }

    m_caQtDM_Lib->unknownMacrosList.clear();

    {
        // Cases taken from the manual display test caQtDM_Tests/macrotest.ui,
        // which pairs each expression with its expected result for the macros
        // TEST=12345, TEST1=abcd, TESTLEER=<empty>; TEST2..TEST5 are undefined.
        QMap<QString, QString> map;
        map["TEST"] = "12345";
        map["TEST1"] = "abcd";
        map["TESTLEER"] = "";

        const struct {
            const char *input;
            const char *expected;
        } cases[] = {
            {R"lim($(TEST))lim", "12345"},
            {R"lim($(TEST)$(TEST1)$(TEST)$(TEST1)$(TEST)$(TEST1))lim",
             "12345abcd12345abcd12345abcd"},
            {R"lim(xyz$$876_$(TEST{"regex":"([1,2]+)([3])","value":"A\\1"})______)lim",
             "xyz$$876_A1245______"},
            {R"lim($(TEST{Bla})$(TEST1)$(TEST))lim", "12345abcd12345"},
            {R"lim($(TEST{"regex":"\\S+","value":"HUI2HUIHUI"}) $(TEST{Bla}) $(TEST1)$(TEST))lim",
             "HUI2HUIHUI 12345 abcd12345"},
            {R"lim($(TEST{"regex":"([1,2]+)([3])","value":"A"}))lim", "A45"},
            {R"lim($(TEST{"regex":"([1,2]+)([3])","value":"A\\2"}))lim", "A345"},
            {R"lim($(TEST5=This) $(TEST5=is) $(TEST5=a) $(TEST5=macro) $(TEST5=test))lim",
             "This is a macro test"},
            {R"lim( $(TEST=Error!!))lim", " 12345"},
            {R"lim($(TEST5{"regex":"\\S+","value":"$(TEST1)"}=RegExConst))lim", "RegExConst"},
            {R"lim($(TEST5{"regex":"\\S+","value":"$(TEST1)"}=$(TEST)))lim", "12345"},
            {R"lim($(TEST5=$(TEST4=$(TEST3=chain constant test))))lim", "chain constant test"},
            {R"lim($(TEST5=$(TEST4=$(TEST3=$(TEST1)))))lim", "abcd"},
            {R"lim($(TEST5=->$(TEST=$(TEST3=$(TEST4)))<-))lim", "->12345<-"},
            {R"lim($(TESTLEER=1$(TEST=2$(TEST3=3$(TEST4)3)2)1))lim", ""},
            {R"lim($(TESTLEER)<-LEER)lim", "<-LEER"},
            {R"lim(->$(TESTLEER=not OK)$(TEST=$(TEST3=Boing))$(TEST4=)<-)lim", "->12345<-"},
            {R"lim($(TESTLEER)-$(TEST))lim", "-12345"},
            {R"lim($(TEST)-$(TESTLEER)$(TEST)=0)lim", "12345-12345=0"},
            {R"lim(->$(TESTLEER=Error)<-)lim", "-><-"},
            {R"lim($(TEST2=1);$(TEST2=2);$(TEST2=3);$(TEST2=4);$(TEST2=5);$(TEST2=6))lim",
             "1;2;3;4;5;6"},
        };

        for (const auto &testCase : cases) {
            bool doNothing = true;
            QString result = m_caQtDM_Lib->treatMacro(map,
                                                      QString::fromUtf8(testCase.input),
                                                      &doNothing,
                                                      "widget");
            QVERIFY2(result == QString::fromUtf8(testCase.expected),
                     qPrintable(QString("input '%1' gave '%2', expected '%3'")
                                    .arg(testCase.input, result, testCase.expected)));
            QCOMPARE(doNothing, false);
        }
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.isEmpty(), true);
    }

    m_caQtDM_Lib->unknownMacrosList.clear();

    {
        // also from macrotest.ui: an undefined macro without default value
        // stays untouched and is registered as unknown
        QMap<QString, QString> map;
        map["TEST"] = "12345";
        map["TEST1"] = "abcd";
        map["TESTLEER"] = "";

        QString text = R"lim($(TEST2),not Resolved Macro=OK)lim";
        bool doNothing = true;

        QCOMPARE(m_caQtDM_Lib->treatMacro(map, text, &doNothing, "widget42"), text);
        QCOMPARE(doNothing, false);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.size(), 1);
        QCOMPARE(m_caQtDM_Lib->unknownMacrosList.contains("(TEST2)###widget42###test.ui"), true);
    }
}

void TestCaQtDM_Lib::getLongValueFromStringWorks()
{
    // the function may modify the buffer ('O' -> '0'), so writable buffers are required
    char buffer[SMALL_STRING_LENGTH];
    char *end = Q_NULLPTR;

    qstrncpy(buffer, "17", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::octal, &end), 15L);
    QCOMPARE(*end, '\0');

    // caQtDM represents octal values with an 'O' prefix
    qstrncpy(buffer, "O17", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::octal, &end), 15L);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "ff", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::hexadecimal, &end), 255L);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "0x1F", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::hexadecimal, &end), 31L);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "42", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 42L);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "-42", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), -42L);
    QCOMPARE(*end, '\0');

    // hexadecimal and octal notations are auto-detected in decimal mode
    qstrncpy(buffer, "0x1F", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 31L);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "O17", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 15L);
    QCOMPARE(*end, '\0');

    // trailing garbage: end points to the first unparsed character
    qstrncpy(buffer, "42abc", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 42L);
    QCOMPARE(*end, 'a');

    // nothing parsed at all: end stays at the beginning of the buffer
    qstrncpy(buffer, "abc", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 0L);
    QCOMPARE(end, buffer);

    // limits of long (size is platform dependent, so the inputs are generated)
    qstrncpy(buffer, QString::number(LONG_MAX).toLatin1().constData(), sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             LONG_MAX);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, QString::number(LONG_MIN).toLatin1().constData(), sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             LONG_MIN);
    QCOMPARE(*end, '\0');

    // decimal overflow saturates at the limits (strtol semantics)
    qstrncpy(buffer, "9999999999999999999999999", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             LONG_MAX);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "-9999999999999999999999999", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             LONG_MIN);
    QCOMPARE(*end, '\0');

    // all bits set in hexadecimal is ULONG_MAX (strtoul), which maps to -1 as long
    QString allF(int(2 * sizeof(long)), QChar('f'));
    qstrncpy(buffer, allF.toLatin1().constData(), sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getLongValueFromString(buffer, CaQtDM_Lib_Interface::hexadecimal, &end),
             -1L);
    QCOMPARE(*end, '\0');
}

void TestCaQtDM_Lib::getDoubleValueFromStringWorks()
{
    char buffer[SMALL_STRING_LENGTH];
    char *end = Q_NULLPTR;

    qstrncpy(buffer, "17", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::octal, &end), 15.0);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "ff", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::hexadecimal, &end), 255.0);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "3.14", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 3.14);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "-2.5e3", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), -2500.0);
    QCOMPARE(*end, '\0');

    // hexadecimal notation is auto-detected in decimal mode
    qstrncpy(buffer, "0x10", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 16.0);
    QCOMPARE(*end, '\0');

    // nothing parsed at all: end stays at the beginning of the buffer
    qstrncpy(buffer, "abc", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end), 0.0);
    QCOMPARE(end, buffer);

    // limits of double survive a round trip through their string representation
    qstrncpy(buffer, QString::number(DBL_MAX, 'g', 17).toLatin1().constData(), sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             DBL_MAX);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, QString::number(-DBL_MAX, 'g', 17).toLatin1().constData(), sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             -DBL_MAX);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, QString::number(DBL_MIN, 'g', 17).toLatin1().constData(), sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             DBL_MIN);
    QCOMPARE(*end, '\0');

    // overflow yields infinity (strtod semantics)
    qstrncpy(buffer, "1e309", sizeof(buffer));
    double result = m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal,
                                                           &end);
    QVERIFY(qIsInf(result) && result > 0.0);
    QCOMPARE(*end, '\0');

    qstrncpy(buffer, "-1e309", sizeof(buffer));
    result = m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end);
    QVERIFY(qIsInf(result) && result < 0.0);
    QCOMPARE(*end, '\0');

    // underflow yields zero
    qstrncpy(buffer, "1e-999", sizeof(buffer));
    QCOMPARE(m_caQtDM_Lib->getDoubleValueFromString(buffer, CaQtDM_Lib_Interface::decimal, &end),
             0.0);
    QCOMPARE(*end, '\0');
}

void TestCaQtDM_Lib::computeNumericMaxMinPrecUsesChannelDispLimits()
{
    checkChannelDispLimits<caApplyNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                            "T_ApplyNumeric_Channel");
    checkChannelDispLimits<caNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                       "T_Numeric_Channel");
    checkChannelDispLimits<caSpinbox>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                       "T_Spinbox_Channel");
}

void TestCaQtDM_Lib::computeNumericMaxMinPrecFallsBackWithoutLimits()
{
    checkFallbackWithoutLimits<caApplyNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                                "T_ApplyNumeric_Fallback");
    checkFallbackWithoutLimits<caNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                           "T_Numeric_Fallback");
    checkFallbackWithoutLimits<caSpinbox>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                           "T_Spinbox_Fallback");
}

void TestCaQtDM_Lib::computeNumericMaxMinPrecIgnoresChannelInUserMode()
{
    checkUserModeIgnoresChannel<caApplyNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                                 "T_ApplyNumeric_User");
    checkUserModeIgnoresChannel<caNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                            "T_Numeric_User");
    checkUserModeIgnoresChannel<caSpinbox>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                            "T_Spinbox_User");
}

void TestCaQtDM_Lib::computeNumericMaxMinPrecHonoursMaxChannelPrecision()
{
    checkMaxChannelPrecision<caApplyNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                              "T_ApplyNumeric_Prec");
    checkMaxChannelPrecision<caNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                         "T_Numeric_Prec");
    checkMaxChannelPrecision<caSpinbox>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                         "T_Spinbox_Prec");
}

void TestCaQtDM_Lib::computeNumericMaxMinPrecUpdatesWhenChannelChanges()
{
    checkWidgetPicksUpFieldWrite<caApplyNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                                  "T_ApplyNumeric_Live");
    checkWidgetPicksUpFieldWrite<caNumeric>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                             "T_Numeric_Live");
    checkWidgetPicksUpFieldWrite<caSpinbox>(m_caQtDM_Lib, m_internalPlugin, m_parentAS,
                                             "T_Spinbox_Live");
}

void TestCaQtDM_Lib::panelThemeDefaultsToLegacyLight()
{
    const QPalette applicationPalette = QApplication::palette();
    QPalette darkPalette = applicationPalette;
    darkPalette.setColor(QPalette::Window, QColor(30, 30, 30));
    darkPalette.setColor(QPalette::WindowText, Qt::white);
    darkPalette.setColor(QPalette::Base, QColor(20, 20, 20));
    darkPalette.setColor(QPalette::Text, Qt::white);
    QApplication::setPalette(darkPalette);

    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    QLineEdit inherited(content);
    QLineEdit authored(content);
    QTabWidget tabs(content);
    tabs.addTab(new QWidget(&tabs), "first");
    panel.menuBar()->addMenu("File");
#if QT_VERSION >= QT_VERSION_CHECK(5, 7, 0)
    panel.setStyleSheet("QTabBar::tab { background: #eeeeee; }");
#endif
    const QString authoredStyle = "QLineEdit { color: rgb(255, 0, 0); }";
    authored.setStyleSheet(authoredStyle);
    QPalette authoredPalette = authored.palette();
    authoredPalette.setColor(QPalette::Text, Qt::red);
    authored.setPalette(authoredPalette);

    PanelThemeApplier::apply(&panel);

    QCOMPARE(content->palette().color(QPalette::Window), ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Light));
    QVERIFY(!panel.testAttribute(Qt::WA_SetPalette));
    QVERIFY(content->testAttribute(Qt::WA_SetPalette));
    QVERIFY(!inherited.testAttribute(Qt::WA_SetPalette));
    QCOMPARE(inherited.palette().color(QPalette::Text), QColor(Qt::black));
    QCOMPARE(authored.palette().color(QPalette::Text), QColor(Qt::red));
    QCOMPARE(authored.styleSheet(), authoredStyle);
    QCOMPARE(tabs.tabBar()->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(panel.menuBar()->palette().color(QPalette::Window),
             QApplication::palette().color(QPalette::Window));
    QCOMPARE(panel.menuBar()->palette().color(QPalette::WindowText),
             QApplication::palette().color(QPalette::WindowText));
    QCOMPARE(panel.menuBar()->palette().color(QPalette::Text),
             QApplication::palette().color(QPalette::Text));

    QApplication::setPalette(applicationPalette);
}

void TestCaQtDM_Lib::panelThemeSystemModeDoesNotChangePalette()
{
    const QPalette applicationPalette = QApplication::palette();
    QPalette darkPalette = applicationPalette;
    darkPalette.setColor(QPalette::Button, QColor(45, 45, 45));
    QApplication::setPalette(darkPalette);

    QWidget panel;
    panel.setProperty("caqtdmThemeMode", "System");
    caNumeric numeric(&panel);
    numeric.resize(140, 60);
    numeric.setColorMode(caNumeric::Default);

    PanelThemeApplier::apply(&panel);

    QVERIFY(panel.testAttribute(Qt::WA_SetPalette));
    QCOMPARE(panel.palette().color(QPalette::Window),
             QApplication::palette().color(QPalette::Window));
    QCOMPARE(panel.palette().color(QPalette::Text),
             QApplication::palette().color(QPalette::Text));
    panel.show();
    QApplication::processEvents();
    QPushButton *arrowButton = Q_NULLPTR;
    for (QPushButton *button : numeric.findChildren<QPushButton *>()) {
        if (!button->icon().isNull()) {
            arrowButton = button;
            break;
        }
    }
    QVERIFY(arrowButton);
    const QImage icon = arrowButton->icon().pixmap(arrowButton->iconSize()).toImage();
    QVERIFY(!icon.isNull());
    QCOMPARE(icon.pixelColor(0, 0), QColor(45, 45, 45));

    QApplication::setPalette(applicationPalette);
}

void TestCaQtDM_Lib::panelThemeIncludesRemainIndependent()
{
    QWidget panel;
    QWidget included(&panel);
    included.setProperty("caqtdmThemeMode", "System");

    PanelThemeApplier::apply(&included);
    PanelThemeApplier::apply(&panel);

    QCOMPARE(panel.palette().color(QPalette::Window), ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Light));
    QCOMPARE(included.palette().color(QPalette::Window),
             QApplication::palette().color(QPalette::Window));
    QCOMPARE(included.palette().color(QPalette::WindowText),
             QApplication::palette().color(QPalette::WindowText));
    QCOMPARE(included.palette().color(QPalette::Base),
             QApplication::palette().color(QPalette::Base));
    QCOMPARE(included.palette().color(QPalette::Text),
             QApplication::palette().color(QPalette::Text));
    QVERIFY(panel.testAttribute(Qt::WA_SetPalette));
    QVERIFY(included.testAttribute(Qt::WA_SetPalette));
}

void TestCaQtDM_Lib::panelThemeEnvironmentOverrideWins()
{
    const QByteArray originalOverride = qgetenv("CAQTDM_PANEL_THEME_MODE");
    QWidget panel;
    panel.setProperty("caqtdmThemeMode", "System");

    qputenv("CAQTDM_PANEL_THEME_MODE", "LegacyLight");
    QVERIFY(PanelThemeApplier::usesLegacyLightTheme(&panel));

    qputenv("CAQTDM_PANEL_THEME_MODE", "System");
    QVERIFY(!PanelThemeApplier::usesLegacyLightTheme(&panel));

    qunsetenv("CAQTDM_PANEL_THEME_MODE");
    QVERIFY(!PanelThemeApplier::usesLegacyLightTheme(&panel));

    if (originalOverride.isEmpty())
        qunsetenv("CAQTDM_PANEL_THEME_MODE");
    else
        qputenv("CAQTDM_PANEL_THEME_MODE", originalOverride);
}

void TestCaQtDM_Lib::panelThemeAppliesWidgetDetails()
{
    const QPalette applicationPalette = QApplication::palette();
    QPalette darkPalette = applicationPalette;
    darkPalette.setColor(QPalette::Window, QColor(30, 30, 30));
    darkPalette.setColor(QPalette::WindowText, Qt::white);
    darkPalette.setColor(QPalette::Base, QColor(20, 20, 20));
    darkPalette.setColor(QPalette::Text, Qt::white);
    darkPalette.setColor(QPalette::Light, QColor(70, 70, 70));
    darkPalette.setColor(QPalette::Dark, QColor(25, 25, 25));
    QApplication::setPalette(darkPalette);

    QWidget panel;
    panel.setStyleSheet("QWidget { background: wheat; }");
    caToggleButton toggle(&panel);
    caNumeric numeric(&panel);
    numeric.resize(140, 60);
    caNumeric defaultNumeric(&panel);
    defaultNumeric.resize(140, 60);
    defaultNumeric.setColorMode(caNumeric::Default);
    caApplyNumeric applyNumeric(&panel);
    applyNumeric.resize(140, 80);
    applyNumeric.setColorMode(caApplyNumeric::Default);
    caSpinbox spinbox(&panel);
    spinbox.resize(140, 60);
    spinbox.setColorMode(caSpinbox::Default);
    caWaveTable table(&panel);
    table.displayText(0, 0, "NC");
    QWidget included(&panel);
    included.setProperty("caqtdmThemeMode", "System");
    caWaveTable includedTable(&included);
    PanelThemeApplier::apply(&included);
    caStripPlot plot(&panel);
    plot.setScaleColor(Qt::black);
    plot.defineCurves(QStringList() << "curve", caStripPlot::Second, 60, 300, 1);

    PanelThemeApplier::apply(&panel);

    defaultNumeric.setConnectedColors(false);
    applyNumeric.setConnectedColors(false);
    spinbox.setConnectedColors(false);
    QVERIFY(defaultNumeric.styleSheet().isEmpty());
    QVERIFY(applyNumeric.styleSheet().isEmpty());
    QVERIFY(spinbox.styleSheet().isEmpty());
    QCOMPARE(defaultNumeric.palette().color(QPalette::Text), QColor(Qt::black));
    QCOMPARE(applyNumeric.palette().color(QPalette::Text), QColor(Qt::black));
    QCOMPARE(spinbox.palette().color(QPalette::Text), QColor(Qt::black));
    QCOMPARE(toggle.palette().color(QPalette::WindowText), QColor(Qt::black));
    QVERIFY(toggle.styleSheet().isEmpty());
    QCOMPARE(numeric.palette().color(QPalette::Light), QColor(Qt::white));
    QCOMPARE(numeric.palette().color(QPalette::Dark), QColor(160, 160, 160));
    QCOMPARE(table.viewport()->palette().color(QPalette::Base), QColor(Qt::white));
    QCOMPARE(table.viewport()->palette().color(QPalette::Text), QColor(Qt::black));
    QCOMPARE(table.item(0, 0)->foreground().style(), Qt::NoBrush);
    QCOMPARE(includedTable.viewport()->palette().color(QPalette::Text), QColor(Qt::white));
    QCOMPARE(plot.itemList(QwtPlotItem::Rtti_PlotCurve).first()->title().color(), QColor(Qt::black));
    table.resize(200, 80);
    panel.show();
    QApplication::processEvents();
    QLabel *numericDigit = defaultNumeric.findChild<QLabel *>("layoutmember0");
    QLabel *applyDigit = applyNumeric.findChild<QLabel *>("layoutmember0");
    QLabel *spinDigit = spinbox.findChild<QLabel *>("layoutmember0");
    QVERIFY(numericDigit);
    QVERIFY(applyDigit);
    QVERIFY(spinDigit);
    QCOMPARE(numericDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(applyDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(spinDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    QPalette restyledDigit = spinDigit->palette();
    restyledDigit.setColor(QPalette::WindowText, Qt::white);
    spinDigit->setPalette(restyledDigit);
    QApplication::processEvents();
    QCOMPARE(spinDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    QWidget *defaultNumbers[] = {&defaultNumeric, &applyNumeric, &spinbox};
    for (QWidget *defaultNumber : defaultNumbers) {
        QPushButton *arrowButton = Q_NULLPTR;
        for (QPushButton *button : defaultNumber->findChildren<QPushButton *>()) {
            if (!button->icon().isNull()) {
                arrowButton = button;
                break;
            }
        }
        QVERIFY2(arrowButton, defaultNumber->metaObject()->className());
        const QImage icon = arrowButton->icon().pixmap(arrowButton->iconSize()).toImage();
        QVERIFY(!icon.isNull());
        QCOMPARE(icon.pixelColor(0, 0), QColor(224, 224, 224));
    }
    spinbox.setIntDigits(5);
    QApplication::processEvents();
    spinDigit = spinbox.findChild<QLabel *>("layoutmember0");
    QVERIFY(spinDigit);
    QCOMPARE(spinDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    const QImage tableImage = table.viewport()->grab().toImage();
    QCOMPARE(tableImage.pixelColor(40, 5), QColor(Qt::white));
    QCOMPARE(tableImage.pixelColor(tableImage.width() - 5, tableImage.height() - 5),
             QColor(Qt::white));
    const QList<QwtLegendLabel *> legendLabels = plot.findChildren<QwtLegendLabel *>();
    QVERIFY(!legendLabels.isEmpty());
    QCOMPARE(legendLabels.first()->text().color(), QColor(Qt::black));
    plot.setScaleColor(Qt::blue);
    QApplication::processEvents();
    QCOMPARE(legendLabels.first()->text().color(), QColor(Qt::blue));
    plot.setScaleColor(Qt::black);
    QApplication::processEvents();
    QCOMPARE(legendLabels.first()->text().color(), QColor(Qt::black));

    QPushButton *arrow = Q_NULLPTR;
    for (QPushButton *button : numeric.findChildren<QPushButton *>()) {
        if (!button->icon().isNull()) {
            arrow = button;
            break;
        }
    }
    QVERIFY(arrow);
    const qint64 legacyIcon = arrow->icon().cacheKey();

    panel.setProperty("caqtdmThemeMode", "System");
    PanelThemeApplier::apply(&panel);
    QApplication::processEvents();
    QCOMPARE(toggle.palette().color(QPalette::WindowText), QColor(Qt::white));
    QCOMPARE(numericDigit->palette().color(QPalette::WindowText), QColor(Qt::white));
    QCOMPARE(applyDigit->palette().color(QPalette::WindowText), QColor(Qt::white));
    QCOMPARE(spinDigit->palette().color(QPalette::WindowText), QColor(Qt::white));
    QCOMPARE(applyNumeric.palette().color(QPalette::Text), QColor(Qt::white));
    QCOMPARE(spinbox.palette().color(QPalette::Text), QColor(Qt::white));
    QCOMPARE(table.viewport()->palette().color(QPalette::Text), QColor(Qt::white));
    QVERIFY(arrow->icon().cacheKey() != legacyIcon);

    panel.setProperty("caqtdmThemeMode", "LegacyLight");
    PanelThemeApplier::apply(&panel);
    QApplication::processEvents();
    QCOMPARE(numericDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(applyDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(spinDigit->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(table.viewport()->palette().color(QPalette::Base), QColor(Qt::white));
    QCOMPARE(toggle.palette().color(QPalette::WindowText), QColor(Qt::black));

    spinbox.setForeground(Qt::red);
    spinbox.setColorMode(caSpinbox::Static);
    QApplication::processEvents();
    QCOMPARE(spinDigit->palette().color(QPalette::WindowText), QColor(Qt::red));

    QApplication::setPalette(applicationPalette);
}

void TestCaQtDM_Lib::panelThemePreservesAuthoredWidgetColors()
{
    QWidget panel;
    caToggleButton toggle(&panel);
    toggle.setColorMode(caToggleButton::Static);
    toggle.setBackground(Qt::green);
    toggle.setForeground(Qt::red);
    caWaveTable table(&panel);
    table.noStyle("background-color: magenta; color: yellow;");
    caWaveTable paletteTable(&panel);
    QPalette authoredPalette = paletteTable.palette();
    authoredPalette.setColor(QPalette::Base, Qt::yellow);
    authoredPalette.setColor(QPalette::Text, Qt::magenta);
    paletteTable.setPalette(authoredPalette);
    caStripPlot plot(&panel);
    plot.setScaleColor(Qt::red);
    plot.defineCurves(QStringList() << "curve", caStripPlot::Second, 60, 300, 1);

    PanelThemeApplier::apply(&panel);

    QVERIFY(toggle.styleSheet().contains("255, 0, 0"));
    QCOMPARE(toggle.getForeground(), QColor(Qt::red));
    QCOMPARE(table.styleSheet(), QString("background-color: magenta; color: yellow;"));
    QCOMPARE(paletteTable.viewport()->palette().color(QPalette::Base), QColor(Qt::yellow));
    QCOMPARE(paletteTable.viewport()->palette().color(QPalette::Text), QColor(Qt::magenta));
    QCOMPARE(plot.itemList(QwtPlotItem::Rtti_PlotCurve).first()->title().color(), QColor(Qt::red));
}

void TestCaQtDM_Lib::panelStyleSheetIsScopedAndOverridesRootStyle()
{
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    QVERIFY(application);
    const QString applicationStyleSheet = application->styleSheet();
    PanelThemeApplier::setPanelStyleSheet("QLineEdit { color: blue; }");

    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    panel.setStyleSheet("QLineEdit { color: red; }");
    QLineEdit field(content);
    QWidget included(content);
    included.setStyleSheet("QLineEdit { color: green; }");
    QLineEdit includedField(&included);
    caToggleButton alarmButton(content);
    alarmButton.setColorMode(caToggleButton::Static);
    alarmButton.setForeground(Qt::red);
    MessageWindow messageWindow;

    PanelThemeApplier::apply(&included);
    PanelThemeApplier::apply(&panel);

    QVERIFY(panel.styleSheet().endsWith("QLineEdit { color: blue; }"));
    QVERIFY(included.styleSheet().endsWith("QLineEdit { color: blue; }"));
    QCOMPARE(application->styleSheet(), applicationStyleSheet);
    QCOMPARE(messageWindow.styleSheet(), QString());
    QVERIFY(alarmButton.styleSheet().contains("255, 0, 0"));

    const QPalette originalPalette = application->palette();
    QPalette systemPalette = originalPalette;
    systemPalette.setColor(QPalette::Window, QColor(30, 30, 30));
    systemPalette.setColor(QPalette::Text, Qt::white);
    application->setPalette(systemPalette);
    QWidget systemPanel;
    systemPanel.setProperty("caqtdmThemeMode", "System");
    PanelThemeApplier::apply(&systemPanel);
    // a stylesheet file is written for the light palette and forces it
    QCOMPARE(systemPanel.palette().color(QPalette::Window), ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Light));
    QCOMPARE(systemPanel.property("caqtdmAppliedThemeScheme").toString(), QString("light"));
    QVERIFY(systemPanel.styleSheet().endsWith("QLineEdit { color: blue; }"));
    PanelThemeApplier::setPanelStyleSheet(QString());
    PanelThemeApplier::apply(&systemPanel);
    QCOMPARE(systemPanel.palette().color(QPalette::Window), QColor(30, 30, 30));
    QCOMPARE(systemPanel.property("caqtdmAppliedThemeScheme").toString(), QString("dark"));
    application->setPalette(originalPalette);

    Q_UNUSED(field);
    Q_UNUSED(includedField);
}

void TestCaQtDM_Lib::panelThemeModeParsing()
{
    bool ok = false;
    QCOMPARE(PanelThemeApplier::parseMode("LegacyLight", &ok), PanelThemeApplier::Legacy);
    QVERIFY(ok);
    QCOMPARE(PanelThemeApplier::parseMode(" legacy ", &ok), PanelThemeApplier::Legacy);
    QVERIFY(ok);
    QCOMPARE(PanelThemeApplier::parseMode("System", &ok), PanelThemeApplier::System);
    QVERIFY(ok);
    QCOMPARE(PanelThemeApplier::parseMode("DARK", &ok), PanelThemeApplier::Dark);
    QVERIFY(ok);
    QCOMPARE(PanelThemeApplier::parseMode("bogus", &ok), PanelThemeApplier::Legacy);
    QVERIFY(!ok);
    QCOMPARE(PanelThemeApplier::parseMode(QString(), &ok), PanelThemeApplier::Legacy);
    QVERIFY(!ok);
    QCOMPARE(PanelThemeApplier::modeName(PanelThemeApplier::Dark), QString("dark"));
    QCOMPARE(PanelThemeApplier::modeName(PanelThemeApplier::System), QString("system"));
    QCOMPARE(PanelThemeApplier::modeName(PanelThemeApplier::Legacy), QString("legacy"));

    QWidget panel;
    QCOMPARE(PanelThemeApplier::modeOf(&panel), PanelThemeApplier::Legacy);
    panel.setProperty("caqtdmThemeMode", "dark");
    QCOMPARE(PanelThemeApplier::modeOf(&panel), PanelThemeApplier::Dark);
    QVERIFY(!PanelThemeApplier::usesLegacyLightTheme(&panel));
}

void TestCaQtDM_Lib::panelThemeDarkModeUsesOwnPalette()
{
    const QByteArray originalTheme = qgetenv("CAQTDM_THEME");
    const QByteArray originalOverride = qgetenv("CAQTDM_PANEL_THEME_MODE");
    qunsetenv("CAQTDM_PANEL_THEME_MODE");

    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();
    QPalette lightSystem = originalPalette;
    lightSystem.setColor(QPalette::Window, Qt::white);
    application->setPalette(lightSystem);

    qputenv("CAQTDM_THEME", "dark");
    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    caThermo thermo(content);
    thermo.setColorMode(caThermo::Default);
    PanelThemeApplier::apply(&panel);

    QCOMPARE(content->property("caqtdmAppliedThemeScheme").toString(), QString("dark"));
    QVERIFY(!content->property("caqtdmAppliedLegacyLight").toBool());
    QCOMPARE(content->palette().color(QPalette::Window), QColor(48, 48, 48));
    QCOMPARE(content->palette().color(QPalette::WindowText), QColor(232, 232, 232));
    QVERIFY(content->autoFillBackground());
    QCOMPARE(panel.palette().color(QPalette::Window), lightSystem.color(QPalette::Window));
    // the pilot widget follows the dark panel
    QCOMPARE(thermo.palette().color(QPalette::Window), QColor(48, 48, 48));

    // CAQTDM_THEME wins over the alias and over the panel property
    qputenv("CAQTDM_PANEL_THEME_MODE", "System");
    content->setProperty("caqtdmThemeMode", "legacy");
    QCOMPARE(PanelThemeApplier::modeOf(&panel), PanelThemeApplier::Dark);
    qunsetenv("CAQTDM_THEME");
    QCOMPARE(PanelThemeApplier::modeOf(&panel), PanelThemeApplier::System);
    qunsetenv("CAQTDM_PANEL_THEME_MODE");

    // back to legacy: the widget returns to its light defaults
    PanelThemeApplier::apply(&panel);
    QCOMPARE(content->property("caqtdmAppliedThemeScheme").toString(), QString("light"));
    QCOMPARE(content->palette().color(QPalette::Window), ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Light));
    QVERIFY(!content->autoFillBackground());
    QCOMPARE(thermo.palette().color(QPalette::Window), QColor(224, 224, 224));

    application->setPalette(originalPalette);
    if (originalTheme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", originalTheme);
    if (originalOverride.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE");
    else qputenv("CAQTDM_PANEL_THEME_MODE", originalOverride);
}

void TestCaQtDM_Lib::panelThemeSystemSchemeFollowsPaletteLightness()
{
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();

    QWidget panel;
    panel.setProperty("caqtdmThemeMode", "system");

    QPalette dark = originalPalette;
    dark.setColor(QPalette::Window, QColor(30, 30, 30));
    application->setPalette(dark);
    PanelThemeApplier::apply(&panel);
    QCOMPARE(panel.property("caqtdmAppliedThemeScheme").toString(), QString("dark"));
    QCOMPARE(panel.palette().color(QPalette::Window), QColor(30, 30, 30));

    QPalette light = originalPalette;
    light.setColor(QPalette::Window, QColor(240, 240, 240));
    application->setPalette(light);
    PanelThemeApplier::apply(&panel);
    QCOMPARE(panel.property("caqtdmAppliedThemeScheme").toString(), QString("light"));

    application->setPalette(originalPalette);
}

void TestCaQtDM_Lib::panelThemeDarkStyleSheetKeepsDarkMode()
{
    const QByteArray originalTheme = qgetenv("CAQTDM_THEME");
    const QByteArray originalOverride = qgetenv("CAQTDM_PANEL_THEME_MODE");
    qunsetenv("CAQTDM_THEME");
    qunsetenv("CAQTDM_PANEL_THEME_MODE");
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();
    QPalette light = originalPalette;
    light.setColor(QPalette::Window, QColor(240, 240, 240));
    application->setPalette(light);

    PanelThemeApplier::setPanelStyleSheet("QLineEdit { color: blue; }");
    PanelThemeApplier::setPanelDarkStyleSheet("QLineEdit { color: yellow; }");
    QVERIFY(PanelThemeApplier::hasPanelDarkStyleSheet());

    QWidget panel;
    panel.setProperty("caqtdmThemeMode", "dark");
    PanelThemeApplier::apply(&panel);
    QCOMPARE(panel.property("caqtdmAppliedThemeScheme").toString(), QString("dark"));
    QCOMPARE(panel.palette().color(QPalette::Window), QColor(48, 48, 48));
    QVERIFY(panel.styleSheet().endsWith("QLineEdit { color: yellow; }"));

    panel.setProperty("caqtdmThemeMode", "legacy");
    PanelThemeApplier::apply(&panel);
    QCOMPARE(panel.property("caqtdmAppliedThemeScheme").toString(), QString("light"));
    QVERIFY(panel.styleSheet().endsWith("QLineEdit { color: blue; }"));

    // system picks the file by the application palette
    panel.setProperty("caqtdmThemeMode", "system");
    QPalette dark = originalPalette;
    dark.setColor(QPalette::Window, QColor(30, 30, 30));
    application->setPalette(dark);
    PanelThemeApplier::apply(&panel);
    QVERIFY(panel.styleSheet().endsWith("QLineEdit { color: yellow; }"));
    application->setPalette(light);
    PanelThemeApplier::apply(&panel);
    QVERIFY(panel.styleSheet().endsWith("QLineEdit { color: blue; }"));

    // without the dark variant the stylesheet forces legacy again
    PanelThemeApplier::setPanelStyleSheet("QLineEdit { color: blue; }");
    QVERIFY(!PanelThemeApplier::hasPanelDarkStyleSheet());
    panel.setProperty("caqtdmThemeMode", "dark");
    PanelThemeApplier::apply(&panel);
    QCOMPARE(panel.property("caqtdmAppliedThemeScheme").toString(), QString("light"));
    QCOMPARE(panel.palette().color(QPalette::Window), ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Light));
    QVERIFY(panel.styleSheet().endsWith("QLineEdit { color: blue; }"));

    PanelThemeApplier::setPanelStyleSheet(QString());
    application->setPalette(originalPalette);
    if (originalTheme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", originalTheme);
    if (originalOverride.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE");
    else qputenv("CAQTDM_PANEL_THEME_MODE", originalOverride);
}

void TestCaQtDM_Lib::panelThemeReappliesOnApplicationPaletteChange()
{
    const QByteArray originalTheme = qgetenv("CAQTDM_THEME");
    const QByteArray originalOverride = qgetenv("CAQTDM_PANEL_THEME_MODE");
    qunsetenv("CAQTDM_THEME");
    qunsetenv("CAQTDM_PANEL_THEME_MODE");
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();
    QPalette light = originalPalette;
    light.setColor(QPalette::Window, QColor(240, 240, 240));
    application->setPalette(light);
    QTest::qWait(20);

    // the lib registered its panel root (the caInclude parent) in the constructor
    m_parentAS->setProperty("caqtdmThemeMode", "system");
    m_caQtDM_Lib->themeChanged();
    QTest::qWait(20);
    QCOMPARE(m_parentAS->property("caqtdmAppliedThemeScheme").toString(), QString("light"));
    QCOMPARE(m_parentAS->palette().color(QPalette::Window), QColor(240, 240, 240));

    // the application palette change alone must re-apply the panels: the event is
    // posted to top-level widgets and the lib applies deferred, so let the loop run
    QPalette dark = originalPalette;
    dark.setColor(QPalette::Window, QColor(30, 30, 30));
    application->setPalette(dark);
    QTest::qWait(20);
    QCOMPARE(m_parentAS->property("caqtdmAppliedThemeScheme").toString(), QString("dark"));
    QCOMPARE(m_parentAS->palette().color(QPalette::Window), QColor(30, 30, 30));

    application->setPalette(light);
    QTest::qWait(20);
    QCOMPARE(m_parentAS->property("caqtdmAppliedThemeScheme").toString(), QString("light"));

    application->setPalette(originalPalette);
    QTest::qWait(20);
    if (originalTheme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", originalTheme);
    if (originalOverride.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE");
    else qputenv("CAQTDM_PANEL_THEME_MODE", originalOverride);
}

void TestCaQtDM_Lib::panelThemeLegacyPaintsItselfOnDarkSystem()
{
    const QByteArray originalTheme = qgetenv("CAQTDM_THEME");
    const QByteArray originalOverride = qgetenv("CAQTDM_PANEL_THEME_MODE");
    qunsetenv("CAQTDM_THEME");
    qunsetenv("CAQTDM_PANEL_THEME_MODE");
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();

    QPalette dark = originalPalette;
    dark.setColor(QPalette::Window, QColor(30, 30, 30));
    dark.setColor(QPalette::WindowText, Qt::white);
    application->setPalette(dark);

    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    QVERIFY(!content->autoFillBackground());
    PanelThemeApplier::apply(&panel);                       // legacy by default
    QCOMPARE(content->palette().color(QPalette::Window), ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Light));
    QCOMPARE(content->palette().color(QPalette::WindowText), QColor(Qt::black));
    QVERIFY(content->autoFillBackground());                 // white panel on a dark desktop

    // viewer order: the content root is seeded before its children exist, apply()
    // runs afterwards with the same palette -- the children must still get it
    PanelThemeApplier::seed(content, PanelThemeApplier::Legacy);
    QLabel *label = new QLabel("x", content);
    QTextEdit *text = new QTextEdit(content);
    caToggleButton *toggle = new caToggleButton(content);
    QWidget *page = new QWidget(content);                    // own, complete palette: Qt would
    page->setPalette(ThemeColors::palette(ThemeColors::Light)); // not propagate through it
    QTextEdit *nested = new QTextEdit(page);
    panel.show();
    QCoreApplication::processEvents();
    PanelThemeApplier::apply(&panel);
    QCOMPARE(label->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(text->palette().color(QPalette::Text), QColor(Qt::black));
    QCOMPARE(toggle->palette().color(QPalette::WindowText), QColor(Qt::black));
    QCOMPARE(nested->palette().color(QPalette::Text), QColor(Qt::black));

    QPalette light = originalPalette;
    light.setColor(QPalette::Window, QColor(240, 240, 240));
    application->setPalette(light);
    PanelThemeApplier::apply(&panel);
    QVERIFY(!content->autoFillBackground());                // unchanged look on a light desktop

    // dark panel on the dark desktop needs no own fill, on the light desktop it does
    panel.setProperty("caqtdmThemeMode", "dark");          // the mode lives on the .ui root
    PanelThemeApplier::apply(&panel);
    QVERIFY(content->autoFillBackground());
    application->setPalette(dark);
    PanelThemeApplier::apply(&panel);
    QVERIFY(!content->autoFillBackground());

    application->setPalette(originalPalette);
    if (originalTheme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", originalTheme);
    if (originalOverride.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE");
    else qputenv("CAQTDM_PANEL_THEME_MODE", originalOverride);
}

void TestCaQtDM_Lib::panelThemeAdaptsAuthoredColorsInDark()
{
    const QByteArray originalTheme = qgetenv("CAQTDM_THEME");
    const QByteArray originalOverride = qgetenv("CAQTDM_PANEL_THEME_MODE");
    const QByteArray originalAdapt = qgetenv("CAQTDM_THEME_ADAPT");
    qunsetenv("CAQTDM_PANEL_THEME_MODE");
    qunsetenv("CAQTDM_THEME_ADAPT");
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();
    QPalette light = originalPalette;
    light.setColor(QPalette::Window, QColor(240, 240, 240));
    application->setPalette(light);

    const QColor wheat(245, 222, 179);
    QMainWindow panel;
    panel.setStyleSheet("QTabBar::tab { background: #E1E1E1; color: black; }");
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    caLineEdit *field = new caLineEdit(content);
    field->setColorMode(caLineEdit::Static);
    field->setBackground(wheat);
    field->setForeground(Qt::black);
    QLabel *label = new QLabel(content);
    label->setStyleSheet("color: black; background-color: wheat;");
    caLineEdit *alarmField = new caLineEdit(content);
    alarmField->setColorMode(caLineEdit::Alarm_Static);
    alarmField->setBackground(wheat);
    panel.show();                                                         // line edits colour once shown
    QCoreApplication::processEvents();

    qputenv("CAQTDM_THEME", "dark");
    PanelThemeApplier::adaptAuthoredColors(&panel);
    QCOMPARE(field->getBackground(), QColor(0x3a, 0x32, 0x26));          // curated wheat
    QVERIFY(field->getForeground().lightness() > 200);                   // pair rule
    QCOMPARE(field->property("caqtdmAuthored.background").value<QColor>(), wheat);
    QVERIFY(label->styleSheet().contains("background-color: #3a3226"));
    QVERIFY(label->styleSheet().contains("color: #e8e8e8"));
    QCOMPARE(alarmField->getBackground(), QColor(0x3a, 0x32, 0x26));
    alarmField->setAlarmColors(MAJOR_ALARM, 0.0, wheat, Qt::black);
    QVERIFY(alarmField->styleSheet().contains("255, 0, 0"));              // alarm colours untouched
    PanelThemeApplier::apply(&panel);                                     // idempotent
    QCOMPARE(field->getBackground(), QColor(0x3a, 0x32, 0x26));
    QVERIFY(panel.styleSheet().contains("background: #353535"));          // root stylesheet adapted

    qputenv("CAQTDM_THEME", "legacy");                                    // back to light: originals
    PanelThemeApplier::apply(&panel);
    QCOMPARE(field->getBackground(), wheat);
    QCOMPARE(field->getForeground(), QColor(Qt::black));
    QCOMPARE(label->styleSheet(), QString("color: black; background-color: wheat;"));
    QVERIFY(panel.styleSheet().startsWith("QTabBar::tab { background: #E1E1E1; color: black; }"));

    qputenv("CAQTDM_THEME", "dark");                                      // panel opt-out
    panel.setProperty("caqtdmThemeAdapt", false);
    PanelThemeApplier::apply(&panel);
    QCOMPARE(field->getBackground(), wheat);
    panel.setProperty("caqtdmThemeAdapt", QVariant());
    qputenv("CAQTDM_THEME_ADAPT", "0");                                   // global off
    PanelThemeApplier::apply(&panel);
    QCOMPARE(field->getBackground(), wheat);

    application->setPalette(originalPalette);
    if (originalTheme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", originalTheme);
    if (originalOverride.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE");
    else qputenv("CAQTDM_PANEL_THEME_MODE", originalOverride);
    if (originalAdapt.isEmpty()) qunsetenv("CAQTDM_THEME_ADAPT"); else qputenv("CAQTDM_THEME_ADAPT", originalAdapt);
}

namespace {
// dark theme on a light application palette, restored by the destructor
struct DarkThemeScope {
    QByteArray theme, override, adapt;
    QPalette palette;
    DarkThemeScope()
    {
        theme = qgetenv("CAQTDM_THEME");
        override = qgetenv("CAQTDM_PANEL_THEME_MODE");
        adapt = qgetenv("CAQTDM_THEME_ADAPT");
        qunsetenv("CAQTDM_PANEL_THEME_MODE");
        qunsetenv("CAQTDM_THEME_ADAPT");
        QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
        palette = application->palette();
        QPalette light = palette;
        light.setColor(QPalette::Window, QColor(240, 240, 240));
        application->setPalette(light);
        qputenv("CAQTDM_THEME", "dark");
    }
    ~DarkThemeScope()
    {
        static_cast<QApplication *>(QCoreApplication::instance())->setPalette(palette);
        if (theme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", theme);
        if (override.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE"); else qputenv("CAQTDM_PANEL_THEME_MODE", override);
        if (adapt.isEmpty()) qunsetenv("CAQTDM_THEME_ADAPT"); else qputenv("CAQTDM_THEME_ADAPT", adapt);
    }
};
QString rgbaOf(const QColor &c)
{
    return QString("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}
}

// widgets marked self-styled (or their internal children) are left alone by the matrix
void TestCaQtDM_Lib::panelThemeSkipsSelfStyledWidgets()
{
    DarkThemeScope scope;
    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    QLabel *label = new QLabel(content);
    label->setStyleSheet("color: black;");
    ThemeColors::markSelfStyled(label);
    caRelatedDisplay *related = new caRelatedDisplay(content);
    related->setStacking(caRowColMenu::Row);
    panel.show();
    QCoreApplication::processEvents();

    PanelThemeApplier::adaptAuthoredColors(&panel);
    PanelThemeApplier::apply(&panel);
    QCOMPARE(label->styleSheet(), QString("color: black;"));
    const QColor adapted = related->getBackground();
    QVERIFY(adapted != QColor(Qt::gray));
    EPushButton *cell = Q_NULLPTR;
    for (EPushButton *candidate : related->findChildren<EPushButton *>()) {
        if (!candidate->isHidden()) { cell = candidate; break; }
    }
    QVERIFY(cell != Q_NULLPTR);
    QVERIFY(cell->styleSheet().contains(rgbaOf(adapted)));       // adapted once, through the parent

    qputenv("CAQTDM_THEME", "legacy");
    PanelThemeApplier::apply(&panel);
    QCOMPARE(related->getBackground(), QColor(Qt::gray));
    QVERIFY(cell->styleSheet().contains(rgbaOf(QColor(Qt::gray))));
}

// an Outline frame and the include frame use their colour as a line: foreground ramp
void TestCaQtDM_Lib::panelThemeAdaptsFrameRoles()
{
    DarkThemeScope scope;
    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    caFrame *outline = new caFrame(content);
    caFrame *filled = new caFrame(content);
    filled->setBackgroundMode(caFrame::Filled);
    caInclude *include = new caInclude(content);
    panel.show();
    QCoreApplication::processEvents();

    PanelThemeApplier::adaptAuthoredColors(&panel);
    PanelThemeApplier::apply(&panel);
    QVERIFY(outline->getBackground().lightness() > 160);
    QVERIFY(filled->getBackground().lightness() < 110);
    QVERIFY(include->getFrameColor() != QColor(Qt::gray));
    QVERIFY(include->getFrameColor().lightness() > 160);
    QCOMPARE(include->getIncludeFrame()->palette().color(QPalette::WindowText), include->getFrameColor());

    qputenv("CAQTDM_THEME", "legacy");
    PanelThemeApplier::apply(&panel);
    QCOMPARE(outline->getBackground(), QColor(Qt::gray));
    QCOMPARE(filled->getBackground(), QColor(Qt::gray));
    QCOMPARE(include->getFrameColor(), QColor(Qt::gray));
    QCOMPARE(include->getIncludeFrame()->palette().color(QPalette::WindowText), QColor(Qt::gray));
}

// tables: Static text follows the palette, the built-in Qt6 look follows the scheme
void TestCaQtDM_Lib::panelThemeTablesFollowScheme()
{
    DarkThemeScope scope;
    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    caTable *table = new caTable(content);
    table->setRowCount(1);
    table->setColumnCount(3);
    caWaveTable *waveTable = new caWaveTable(content);
    panel.show();
    QCoreApplication::processEvents();

    PanelThemeApplier::apply(&panel);
    QTest::qWait(20);
    table->displayText(0, 1, NO_ALARM, "x");
    QCOMPARE(table->item(0, 1)->foreground().style(), Qt::NoBrush);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QCOMPARE(table->palette().color(QPalette::AlternateBase),
             ThemeColors::color(ThemeColors::TableAlternateBase, ThemeColors::Dark));
    QCOMPARE(waveTable->palette().color(QPalette::AlternateBase),
             ThemeColors::color(ThemeColors::TableAlternateBase, ThemeColors::Dark));
    QVERIFY(table->property(ThemeColors::SelfStyledProperty).toBool());
#endif
    qputenv("CAQTDM_THEME", "legacy");
    PanelThemeApplier::apply(&panel);
    QTest::qWait(20);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QCOMPARE(table->palette().color(QPalette::AlternateBase),
             ThemeColors::color(ThemeColors::TableAlternateBase, ThemeColors::Light));
    QCOMPARE(waveTable->palette().color(QPalette::AlternateBase),
             ThemeColors::color(ThemeColors::TableAlternateBase, ThemeColors::Light));
#endif
}

// plots: the matrix adapts frame and scale colour, never canvas and curves
void TestCaQtDM_Lib::panelThemeAdaptsPlotFrameNotCanvas()
{
    DarkThemeScope scope;
    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    caCartesianPlot *plot = new caCartesianPlot(content);
    plot->setForeground(QColor(218, 218, 218));          // authored light frame
    plot->setBackground(Qt::white);                      // authored canvas
    plot->setScaleColor(Qt::black);
    plot->setColor_1(QColor(170, 255, 255));                // light curve: stays
    plot->setColor_2(Qt::black);                             // no contrast on the dark canvas: flipped
    plot->setColor_3(Qt::red);                               // semantic: never touched
    panel.show();
    QCoreApplication::processEvents();

    PanelThemeApplier::adaptAuthoredColors(&panel);
    PanelThemeApplier::apply(&panel);
    QVERIFY(plot->getForeground().lightness() < 110);    // frame surface: background ramp
    QVERIFY(plot->getScaleColor().lightness() > 160);    // scale text: foreground ramp
    QVERIFY(plot->getBackground().lightness() < 60);     // canvas: background ramp
    QCOMPARE(plot->getColor_1(), QColor(170, 255, 255)); // curve keeps its colour
    QVERIFY(plot->getColor_2().lightness() > 200);       // black curve flipped to light
    QCOMPARE(plot->getColor_3(), QColor(Qt::red));
    QCOMPARE(plot->axisWidget(QwtPlot::xBottom)->palette().color(QPalette::Text), plot->getScaleColor());

    qputenv("CAQTDM_THEME", "legacy");
    PanelThemeApplier::apply(&panel);
    QCOMPARE(plot->getForeground(), QColor(218, 218, 218));
    QCOMPARE(plot->getScaleColor(), QColor(Qt::black));
    QCOMPARE(plot->getBackground(), QColor(Qt::white));
    QCOMPARE(plot->getColor_2(), QColor(Qt::black));
}

// Default mode widgets theme their line colour themselves, the matrix leaves it alone
void TestCaQtDM_Lib::panelThemeKeepsDefaultLineColor()
{
    DarkThemeScope scope;
    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    caGraphics *fixed = new caGraphics(content);
    fixed->setLineColor(QColor(200, 200, 200));
    caGraphics *themed = new caGraphics(content);
    themed->setColorMode(caGraphics::Default);
    themed->setLineColor(QColor(200, 200, 200));
    panel.show();
    QCoreApplication::processEvents();
    PanelThemeApplier::adaptAuthoredColors(&panel);
    PanelThemeApplier::apply(&panel);
    QVERIFY(fixed->getLineColor() != QColor(200, 200, 200));           // Static: adapted
    QCOMPARE(themed->getLineColor(), QColor(200, 200, 200));           // Default: untouched
}

// an Alarm dial keeps its authored scale colour (the dial shows alarm colours, not a theme)
void TestCaQtDM_Lib::panelThemeKeepsScaleColorOfAlarmDial()
{
    DarkThemeScope scope;
    QMainWindow panel;
    QWidget *content = new QWidget(&panel);
    panel.setCentralWidget(content);
    caMeter *alarm = new caMeter(content);
    alarm->setColorMode(caMeter::Alarm);
    alarm->setScaleDefaultColor(false);
    alarm->setScaleColor(Qt::black);
    caMeter *fixed = new caMeter(content);
    fixed->setColorMode(caMeter::Static);
    fixed->setScaleDefaultColor(false);
    fixed->setScaleColor(Qt::black);
    panel.show();
    QCoreApplication::processEvents();
    PanelThemeApplier::adaptAuthoredColors(&panel);
    PanelThemeApplier::apply(&panel);
    QCOMPARE(alarm->getScaleColor(), QColor(Qt::black));               // untouched
    QVERIFY(fixed->getScaleColor().lightness() > 160);                  // Static: adapted with the base
}

// a nested include root keeps its own stylesheet across a system light/dark round
// trip: the enclosing panel must not record the adapted sheet as the authored one
void TestCaQtDM_Lib::panelThemeRestoresNestedIncludeStyleSheet()
{
    const QByteArray originalTheme = qgetenv("CAQTDM_THEME");
    const QByteArray originalOverride = qgetenv("CAQTDM_PANEL_THEME_MODE");
    qunsetenv("CAQTDM_THEME");
    qunsetenv("CAQTDM_PANEL_THEME_MODE");
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();
    QPalette light = originalPalette;
    light.setColor(QPalette::Window, QColor(240, 240, 240));
    light.setColor(QPalette::Base, QColor(255, 255, 255));
    QPalette dark = originalPalette;
    dark.setColor(QPalette::Window, QColor(30, 30, 30));
    dark.setColor(QPalette::Base, QColor(40, 40, 40));
    application->setPalette(light);
    QTest::qWait(20);

    QWidget panel;
    panel.setProperty("caqtdmThemeMode", "system");
    // an include loaded from a QMainWindow .ui: the sheet sits on the window,
    // the theme root property on its central widget
    QMainWindow *included = new QMainWindow(&panel);
    included->setWindowFlags(Qt::Widget);
    included->setCentralWidget(new QWidget(included));
    included->setProperty("caqtdmThemeMode", "system");
    const QString authored = "caLineEdit { background: lightyellow; color: black; }";
    included->setStyleSheet(authored);
    caLineEdit *edit = new caLineEdit(included->centralWidget());
    edit->setColorMode(caLineEdit::Default);
    panel.show();
    // load order: the include is applied before the enclosing panel
    PanelThemeApplier::apply(included);
    PanelThemeApplier::apply(&panel);
    QTest::qWait(20);
    QCOMPARE(included->styleSheet(), authored);
    QVERIFY(edit->styleSheet().contains("rgba(255, 255, 224, 255)"));

    application->setPalette(dark);
    QTest::qWait(20);
    PanelThemeApplier::apply(included);
    PanelThemeApplier::apply(&panel);
    QTest::qWait(20);
    QVERIFY(!included->styleSheet().contains("lightyellow"));
    QVERIFY(!edit->styleSheet().contains("rgba(255, 255, 224, 255)"));

    application->setPalette(light);
    QTest::qWait(20);
    PanelThemeApplier::apply(included);
    PanelThemeApplier::apply(&panel);
    QTest::qWait(20);
    QCOMPARE(included->styleSheet(), authored);
    QVERIFY(edit->styleSheet().contains("rgba(255, 255, 224, 255)"));

    application->setPalette(originalPalette);
    QTest::qWait(20);
    if (originalTheme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", originalTheme);
    if (originalOverride.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE");
    else qputenv("CAQTDM_PANEL_THEME_MODE", originalOverride);
}

namespace {
// system mode on a light application palette; restored by the destructor
struct SystemThemeScope {
    QByteArray theme, override;
    QPalette palette, light, dark;
    QApplication *application;
    SystemThemeScope()
    {
        theme = qgetenv("CAQTDM_THEME");
        override = qgetenv("CAQTDM_PANEL_THEME_MODE");
        qunsetenv("CAQTDM_THEME");
        qunsetenv("CAQTDM_PANEL_THEME_MODE");
        application = static_cast<QApplication *>(QCoreApplication::instance());
        palette = application->palette();
        light = palette;
        light.setColor(QPalette::Window, QColor(240, 240, 240));
        dark = palette;
        dark.setColor(QPalette::Window, QColor(30, 30, 30));
        application->setPalette(light);
        QTest::qWait(20);
    }
    ~SystemThemeScope()
    {
        application->setPalette(palette);
        QTest::qWait(20);
        if (theme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", theme);
        if (override.isEmpty()) qunsetenv("CAQTDM_PANEL_THEME_MODE");
        else qputenv("CAQTDM_PANEL_THEME_MODE", override);
    }
};
}

// the dispatcher's load-time colour copies (BColor/FColor/LColor) follow the
// scheme, so a reconnect or alarm update after a switch uses adapted colours
void TestCaQtDM_Lib::panelThemeSyncsDispatcherSnapshots()
{
    SystemThemeScope scope;
    m_parentAS->setProperty("caqtdmThemeMode", "system");
    const QString variable = "themeSnapshotVar";
    registerInternalGenSoftPV(m_caQtDM_Lib, m_internalPlugin, m_parentAS, variable, "100", "0");

    const QColor wheat(245, 222, 179);
    caLineEdit *field = new caLineEdit(m_parentAS);
    field->setColorMode(caLineEdit::Static);
    field->setBackground(wheat);
    field->setForeground(Qt::black);
    field->setPV("internal://" + variable);
    m_caQtDM_Lib->HandleWidget(field, "", false, false);
    QMetaObject::invokeMethod(m_internalPlugin, "updateChannels", Qt::DirectConnection);
    QCOMPARE(field->property("BColor").value<QColor>(), wheat);
    QCOMPARE(field->property("FColor").value<QColor>(), QColor(Qt::black));

    scope.application->setPalette(scope.dark);                           // system -> dark
    QTest::qWait(20);
    const QColor adapted = ThemeColors::adapt(wheat, ThemeColors::Dark, ThemeColors::BackgroundRole);
    QCOMPARE(field->property("caqtdmAuthored.background").value<QColor>(), wheat);
    QCOMPARE(field->getBackground(), adapted);
    QCOMPARE(field->property("BColor").value<QColor>(), adapted);
    QVERIFY(field->property("FColor").value<QColor>().lightness() > 200);  // pair rule

    scope.application->setPalette(scope.light);                          // back: authored
    QTest::qWait(20);
    QCOMPARE(field->property("BColor").value<QColor>(), wheat);
    QCOMPARE(field->property("FColor").value<QColor>(), QColor(Qt::black));
    // the widgets stay: their monitors are redisplayed again when the scope restores the palette
}

// a theme switch rewrites the authored colours; the panel shows its last data
// again so alarm colours come back, and the authored originals never hold them
void TestCaQtDM_Lib::panelThemeRedisplaysAlarmAfterSwitch()
{
    SystemThemeScope scope;
    m_parentAS->setProperty("caqtdmThemeMode", "system");
    const QString variable = "themeAlarmVar";
    genSoftPV *softpv = new genSoftPV(m_parentAS);
    softpv->setVariable(variable);
    softpv->setDataType(genSoftPV::Double);
    softpv->setHopr("100");
    softpv->setLopr("0");
    softpv->setHihi("50");
    m_caQtDM_Lib->HandleWidget(softpv, "", true, true);
    QMetaObject::invokeMethod(m_internalPlugin, "updateChannels", Qt::DirectConnection);

    caGraphics *graphics = new caGraphics(m_parentAS);
    graphics->setColorMode(caGraphics::Alarm);
    graphics->setForeground(Qt::black);
    graphics->setLineColor(Qt::black);
    graphics->setChannelA("internal://" + variable);
    const QColor wheat(245, 222, 179);
    caLineEdit *field = new caLineEdit(m_parentAS);
    field->setColorMode(caLineEdit::Alarm_Static);
    field->setAlarmHandling(caLineEdit::onBackground);
    field->setBackground(wheat);
    field->setForeground(Qt::black);
    field->setPV("internal://" + variable);
    m_caQtDM_Lib->themeChanged();                    // like load: originals recorded before any monitor
    QTest::qWait(20);
    m_caQtDM_Lib->HandleWidget(graphics, "", false, false);
    m_caQtDM_Lib->HandleWidget(field, "", false, false);
    QMetaObject::invokeMethod(m_internalPlugin, "updateChannels", Qt::DirectConnection);

    writeInternalField(m_internalPlugin, variable, "VAL", 100.0);        // above HIHI: MAJOR
    const QColor red(255, 0, 0);
    QCOMPARE(graphics->getLineColor(), red);
    QVERIFY(field->styleSheet().contains("255, 0, 0"));

    scope.application->setPalette(scope.dark);                           // system -> dark
    QTest::qWait(20);
    QCOMPARE(graphics->property("caqtdmAuthored.lineColor").value<QColor>(), QColor(Qt::black));
    QCOMPARE(graphics->property("caqtdmAuthored.foreground").value<QColor>(), QColor(Qt::black));
    QCOMPARE(graphics->getLineColor(), red);                             // redisplayed
    QVERIFY(field->styleSheet().contains("255, 0, 0"));

    scope.application->setPalette(scope.light);
    QTest::qWait(20);
    QCOMPARE(graphics->getLineColor(), red);
    QVERIFY(field->styleSheet().contains("255, 0, 0"));
}

// a label with a transparent background shows the panel: its text is read
// against the window colour of the scheme, the background stays transparent
void TestCaQtDM_Lib::panelThemeKeepsTransparentTextReadable()
{
    DarkThemeScope scope;
    QWidget panel;
    caLabel *label = new caLabel(&panel);
    label->setColorMode(caLabel::Static);
    label->setForeground(QColor(0, 0, 255));
    label->setBackground(QColor(255, 255, 255, 0));
    panel.show();
    QCoreApplication::processEvents();

    PanelThemeApplier::adaptAuthoredColors(&panel);
    QCOMPARE(label->getBackground().alpha(), 0);
    const QColor window = ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Dark);
    QVERIFY2(ThemeColors::contrastRatio(label->getForeground(), window) >= 3.0,
             qPrintable(label->getForeground().name()));

    qputenv("CAQTDM_THEME", "legacy");                                    // restore
    PanelThemeApplier::adaptAuthoredColors(&panel);
    QCOMPARE(label->getForeground(), QColor(0, 0, 255));
}

// the fill of a graphic is a surface (background ramp), its line keeps the any
// ramp; a graphic the author filled dark keeps fill and line
void TestCaQtDM_Lib::panelThemeAdaptsFillsAsSurfaces()
{
    DarkThemeScope scope;
    QWidget panel;
    caGraphics *light = new caGraphics(&panel);
    light->setFillStyle(caGraphics::Filled);
    light->setForeground(QColor(0xda, 0xda, 0xda));
    light->setLineColor(Qt::black);
    caGraphics *dark = new caGraphics(&panel);
    dark->setFillStyle(caGraphics::Filled);
    dark->setForeground(QColor(0x82, 0x04, 0x00));
    dark->setLineColor(QColor(0x82, 0x04, 0x00));
    panel.show();
    QCoreApplication::processEvents();

    PanelThemeApplier::adaptAuthoredColors(&panel);
    QVERIFY2(light->getForeground().lightness() < 110, qPrintable(light->getForeground().name()));
    QVERIFY2(light->getLineColor().lightness() > 200, qPrintable(light->getLineColor().name()));
    QCOMPARE(dark->getForeground(), QColor(0x82, 0x04, 0x00));
    QCOMPARE(dark->getLineColor(), QColor(0x82, 0x04, 0x00));

    qputenv("CAQTDM_THEME", "legacy");
    PanelThemeApplier::adaptAuthoredColors(&panel);
    QCOMPARE(light->getForeground(), QColor(0xda, 0xda, 0xda));
    QCOMPARE(light->getLineColor(), QColor(Qt::black));
}

// text on an authored dark surface keeps its colour coding; the same text on a
// light surface is adapted with the surface
void TestCaQtDM_Lib::panelThemeKeepsDarkBuiltPairs()
{
    DarkThemeScope scope;
    QWidget panel;
    const QColor pink(0xae, 0x4e, 0xbc), grey(0x5a, 0x5a, 0x5a), wheat(245, 222, 179);
    caLineEdit *built = new caLineEdit(&panel);
    built->setColorMode(caLineEdit::Static);
    built->setBackground(grey);
    built->setForeground(pink);
    caLineEdit *light = new caLineEdit(&panel);
    light->setColorMode(caLineEdit::Static);
    light->setBackground(wheat);
    light->setForeground(pink);
    panel.show();
    QCoreApplication::processEvents();

    caLineEdit *signal = new caLineEdit(&panel);                 // saturated signal colour: kept
    signal->setColorMode(caLineEdit::Static);
    signal->setBackground(QColor(0x00, 0xaa, 0xff));
    signal->setForeground(Qt::black);
    caLineEdit *grey160 = new caLineEdit(&panel);                // neutral mid grey: adapted
    grey160->setColorMode(caLineEdit::Static);
    grey160->setBackground(QColor(0xa0, 0xa0, 0xa0));
    grey160->setForeground(Qt::black);

    PanelThemeApplier::adaptAuthoredColors(&panel);
    QCOMPARE(built->getBackground(), grey);
    QCOMPARE(built->getForeground(), pink);
    QCOMPARE(signal->getBackground(), QColor(0x00, 0xaa, 0xff));
    QCOMPARE(signal->getForeground(), QColor(Qt::black));
    QVERIFY(grey160->getBackground() != QColor(0xa0, 0xa0, 0xa0));
    QVERIFY(grey160->getForeground().lightness() > 200);
    QCOMPARE(light->getBackground(), QColor(0x3a, 0x32, 0x26));
    QVERIFY(light->getForeground() != pink);                                  // ramped with the surface
    QVERIFY(ThemeColors::contrastRatio(light->getForeground(), light->getBackground()) >= 3.0);

    qputenv("CAQTDM_THEME", "legacy");
    PanelThemeApplier::adaptAuthoredColors(&panel);
    QCOMPARE(light->getBackground(), wheat);
    QCOMPARE(light->getForeground(), pink);
}

// colour mode Alarm: the dispatcher owns foreground/lineColor of a graphic, a
// theme pass must not write the authored colours over the displayed alarm colour
void TestCaQtDM_Lib::panelThemeLeavesAlarmOwnedColours()
{
    DarkThemeScope scope;
    QWidget panel;
    caGraphics *graphics = new caGraphics(&panel);
    graphics->setColorMode(caGraphics::Alarm);
    graphics->setFillStyle(caGraphics::Filled);
    graphics->setForeground(QColor(0x64, 0x00, 0x64));
    graphics->setLineColor(QColor(0x64, 0x00, 0x64));
    caLabelVertical *label = new caLabelVertical(&panel);
    label->setColorMode(caLabelVertical::Alarm);
    label->setForeground(Qt::black);
    panel.show();
    QCoreApplication::processEvents();
    PanelThemeApplier::adaptAuthoredColors(&panel);                        // records the originals
    graphics->setAlarmColors(NO_ALARM);                                    // dispatcher: green
    label->setAlarmColors(MAJOR_ALARM);
    const QColor green = graphics->getForeground();
    QCOMPARE(green, ThemeColors::color(ThemeColors::AlarmNoAlarm));

    PanelThemeApplier::adaptAuthoredColors(&panel);                        // theme pass
    QCOMPARE(graphics->getForeground(), green);
    QCOMPARE(graphics->getLineColor(), green);
    QCOMPARE(label->getForeground(), ThemeColors::color(ThemeColors::AlarmMajor));
    QCOMPARE(graphics->property("caqtdmAuthored.foreground").value<QColor>(), QColor(0x64, 0x00, 0x64));
}

// legacy on a dark desktop: the panel paints itself, an include root inside it
// stays transparent and shows the panel surface
void TestCaQtDM_Lib::panelThemeIncludesStayTransparentOnDarkDesktop()
{
    const QByteArray originalTheme = qgetenv("CAQTDM_THEME");
    qunsetenv("CAQTDM_THEME");
    QApplication *application = static_cast<QApplication *>(QCoreApplication::instance());
    const QPalette originalPalette = application->palette();
    QPalette dark = originalPalette;
    dark.setColor(QPalette::Window, QColor(30, 30, 30));
    application->setPalette(dark);
    QTest::qWait(20);

    QWidget panel;
    QWidget *included = new QWidget(&panel);
    PanelThemeApplier::apply(included);                                    // include applied first
    PanelThemeApplier::apply(&panel);
    QVERIFY(panel.autoFillBackground());
    QVERIFY(!included->autoFillBackground());
    QCOMPARE(panel.palette().color(QPalette::Window), ThemeColors::color(ThemeColors::PaletteWindow, ThemeColors::Light));

    application->setPalette(originalPalette);
    QTest::qWait(20);
    if (originalTheme.isEmpty()) qunsetenv("CAQTDM_THEME"); else qputenv("CAQTDM_THEME", originalTheme);
}

// the <palette> blocks of a .ui (recorded by object name) are adapted role by
// role, also on self-styled tables; a surface without its text role gets a
// readable text; a widget building its palette in code is left alone; the
// original palette returns in the light scheme
void TestCaQtDM_Lib::panelThemeAdaptsAuthoredPalettes()
{
    DarkThemeScope scope;
    QWidget panel;
    panel.setObjectName("Form");
    QTextBrowser *browser = new QTextBrowser(&panel);
    browser->setObjectName("textBrowser");
    QPalette light = browser->palette();
    light.setColor(QPalette::Base, QColor(0xe8, 0xe5, 0xe3));                // only Base authored
    browser->setPalette(light);
    QLabel *label = new QLabel("x", &panel);
    label->setObjectName("label");
    QPalette labelPalette = label->palette();
    labelPalette.setColor(QPalette::Window, QColor(0xaa, 0xff, 0xff));
    labelPalette.setColor(QPalette::WindowText, Qt::black);
    label->setPalette(labelPalette);
    caWaveTable *table = new caWaveTable(&panel);
    table->setObjectName("table");
    QPalette tablePalette = table->palette();
    tablePalette.setColor(QPalette::Base, QColor(0xe0, 0xdf, 0xde));
    table->setPalette(tablePalette);
    caCartesianPlot *plot = new caCartesianPlot(&panel);                     // palette built in code
    plot->setObjectName("plot");
    QPalette plotPalette = plot->palette();
    plotPalette.setColor(QPalette::Base, QColor(0xe0, 0xdf, 0xde));
    plot->setPalette(plotPalette);
    panel.show();
    QCoreApplication::processEvents();

    auto block = [](const char *cls, const char *name, const char *role, int r, int g, int b) {
        return QString("<widget class=\"%1\" name=\"%2\"><property name=\"palette\"><palette><active>"
                       "<colorrole role=\"%3\"><brush brushstyle=\"SolidPattern\"><color alpha=\"255\">"
                       "<red>%4</red><green>%5</green><blue>%6</blue></color></brush></colorrole></active>"
                       "</palette></property></widget>").arg(cls, name, role).arg(r).arg(g).arg(b);
    };
    const QString ui = "<ui version=\"4.0\"><widget class=\"QWidget\" name=\"Form\">"
            + block("QTextBrowser", "textBrowser", "Base", 0xe8, 0xe5, 0xe3)
            + QString("<widget class=\"QLabel\" name=\"label\"><property name=\"palette\"><palette><active>"
                      "<colorrole role=\"Window\"><brush brushstyle=\"SolidPattern\"><color alpha=\"255\">"
                      "<red>170</red><green>255</green><blue>255</blue></color></brush></colorrole>"
                      "<colorrole role=\"WindowText\"><brush brushstyle=\"SolidPattern\"><color alpha=\"255\">"
                      "<red>0</red><green>0</green><blue>0</blue></color></brush></colorrole>"
                      "</active></palette></property></widget>")
            + block("caWaveTable", "table", "Base", 0xe0, 0xdf, 0xde)
            + block("caCartesianPlot", "plot", "Base", 0xe0, 0xdf, 0xde)
            + "</widget></ui>";
    PanelThemeApplier::recordAuthoredPalettes(&panel, ui.toUtf8());
    QVERIFY(browser->property("caqtdmAuthored.palette").isValid());
    QVERIFY(plot->property("caqtdmAuthored.palette").isValid());             // recorded, but never written

    PanelThemeApplier::adaptAuthoredColors(&panel);
    const QColor base = browser->palette().color(QPalette::Base);
    const QColor text = browser->palette().color(QPalette::Text);
    QVERIFY2(base.lightness() < 110, qPrintable(base.name()));
    QVERIFY2(ThemeColors::contrastRatio(text, base) >= 3.0, qPrintable(text.name() + " on " + base.name()));
    QVERIFY(label->palette().color(QPalette::Window).lightness() < 110);
    QVERIFY(label->palette().color(QPalette::WindowText).lightness() > 200);
    const QColor tableBase = table->palette().color(QPalette::Base);
    QVERIFY2(tableBase.lightness() < 110, qPrintable(tableBase.name()));
    QVERIFY(ThemeColors::contrastRatio(table->palette().color(QPalette::Text), tableBase) >= 3.0);
    QCOMPARE(plot->palette().color(QPalette::Base), QColor(0xe0, 0xdf, 0xde));

    qputenv("CAQTDM_THEME", "legacy");
    PanelThemeApplier::adaptAuthoredColors(&panel);
    QCOMPARE(browser->palette().color(QPalette::Base), QColor(0xe8, 0xe5, 0xe3));
    QCOMPARE(browser->palette().color(QPalette::Text), panel.palette().color(QPalette::Text));
    QCOMPARE(label->palette().color(QPalette::Window), QColor(0xaa, 0xff, 0xff));
    QCOMPARE(table->palette().color(QPalette::Base), QColor(0xe0, 0xdf, 0xde));
}
