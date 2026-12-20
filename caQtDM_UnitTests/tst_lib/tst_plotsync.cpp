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
 */

#include "tst_plotsync.h"

#include <cacartesianplot.h>
#include <castripplot.h>
#include <qwt_scale_draw.h>
#include <qwt_scale_widget.h>

#include <QCoreApplication>
#include <QFile>
#include <QUiLoader>
#include <QtMath>

#include <climits>

namespace {

// extent the left scale needs on its own
int naturalExtent(QwtPlot *plot)
{
    QwtScaleWidget *sw = plot->axisWidget(QwtPlot::yLeft);
    QwtScaleDraw *sd = sw->scaleDraw();
    const double saved = sd->minimumExtent();
    sd->setMinimumExtent(0);
    const int extent = qRound(sd->extent(sw->font()));
    sd->setMinimumExtent(saved);
    return extent;
}

int minimumExtent(QwtPlot *plot)
{
    return qRound(plot->axisWidget(QwtPlot::yLeft)->scaleDraw()->minimumExtent());
}

// returns an empty string when every plot of the group got the group maximum
QString alignmentError(const QList<QwtPlot *> &group, bool needDifferentExtents = true)
{
    int maxExtent = 0, minNatural = INT_MAX;
    foreach(QwtPlot *p, group) {
        maxExtent = qMax(maxExtent, naturalExtent(p));
        minNatural = qMin(minNatural, naturalExtent(p));
    }
    if(needDifferentExtents && minNatural == maxExtent)
        return QString("test setup: all natural extents equal (%1)").arg(maxExtent);
    QStringList bad;
    foreach(QwtPlot *p, group) {
        if(minimumExtent(p) != maxExtent)
            bad << QString("%1: minimumExtent=%2 natural=%3 expected=%4")
                   .arg(p->objectName()).arg(minimumExtent(p)).arg(naturalExtent(p)).arg(maxExtent);
    }
    return bad.join("; ");
}

template <class T> T *makePlot(QWidget *parent, const QString &name, int group, double ymax)
{
    T *p = new T(parent);
    p->setObjectName(name);
    p->setXaxisSyncGroup(group);
    p->setAxisScale(QwtPlot::yLeft, 0, ymax);
    p->updateAxes();
    return p;
}

template <class T> QList<QwtPlot *> asPlots(const QList<T *> &l)
{
    QList<QwtPlot *> r;
    foreach(T *p, l) r << p;
    return r;
}

}

void TestPlotSync::init()
{
    m_window = new FakeFileOpenWindow(Q_NULLPTR);
    m_mutexKnobData = new MutexKnobData();
    m_mutexKnobData->UpdateMechanism(MutexKnobData::UpdateDirect);
    m_internalPlugin = new InternalPlugin();
    m_internalPlugin->initCommunicationLayer(m_mutexKnobData, Q_NULLPTR, QMap<QString, QString>());
}

void TestPlotSync::cleanup()
{
    delete m_window; // owns the libs
    delete m_internalPlugin;
    delete m_mutexKnobData;
}

CaQtDM_Lib *TestPlotSync::makeLib(QWidget *parentAS, const QString &file)
{
    QMap<QString, ControlsInterface *> interfaces;
    interfaces.insert("internal", qobject_cast<ControlsInterface *>(m_internalPlugin));
    return new CaQtDM_Lib(m_window, file, "", m_mutexKnobData, interfaces, Q_NULLPTR, false, parentAS, {});
}

void TestPlotSync::cartesianGroupMapKeepsAllPlots()
{
    QWidget *panel = new QWidget(m_window);
    makePlot<caCartesianPlot>(panel, "a1", 1, 1);
    makePlot<caCartesianPlot>(panel, "a2", 1, 1e3);
    makePlot<caCartesianPlot>(panel, "a3", 1, 1e6);
    makePlot<caCartesianPlot>(panel, "b1", 2, 1);
    makePlot<caCartesianPlot>(panel, "b2", 2, 1e6);
    makePlot<caCartesianPlot>(panel, "none", 0, 1e9);
    CaQtDM_Lib *lib = makeLib(panel);

    QCOMPARE(lib->cartesianGroupList.count(), 2);
    QVERIFY(lib->cartesianGroupList.contains(1) && lib->cartesianGroupList.contains(2));
    QCOMPARE(int(lib->cartesianList.count(1)), 3);
    QCOMPARE(int(lib->cartesianList.count(2)), 2);
    QCOMPARE(int(lib->cartesianList.count(0)), 0);
    QCOMPARE(int(lib->cartesianList.size()), 5);
}

void TestPlotSync::stripGroupMapKeepsAllPlots()
{
    QWidget *panel = new QWidget(m_window);
    makePlot<caStripPlot>(panel, "a1", 5, 1);
    makePlot<caStripPlot>(panel, "a2", 5, 1e3);
    makePlot<caStripPlot>(panel, "a3", 5, 1e6);
    makePlot<caStripPlot>(panel, "b1", 9, 1);
    makePlot<caStripPlot>(panel, "b2", 9, 1e6);
    makePlot<caStripPlot>(panel, "none", 0, 1e9);
    CaQtDM_Lib *lib = makeLib(panel);

    QCOMPARE(lib->stripGroupList.count(), 2);
    QCOMPARE(int(lib->stripList.count(5)), 3);
    QCOMPARE(int(lib->stripList.count(9)), 2);
    QCOMPARE(int(lib->stripList.count(0)), 0);
    QCOMPARE(int(lib->stripList.size()), 5);
}

void TestPlotSync::cartesianGroupsAreAligned()
{
    QWidget *panel = new QWidget(m_window);
    QList<QwtPlot *> g1, g2;
    // widest scale first, in the middle and last
    g1 << makePlot<caCartesianPlot>(panel, "a1", 1, 1e6)
       << makePlot<caCartesianPlot>(panel, "a2", 1, 1)
       << makePlot<caCartesianPlot>(panel, "a3", 1, 1e3);
    g2 << makePlot<caCartesianPlot>(panel, "b1", 2, 1)
       << makePlot<caCartesianPlot>(panel, "b2", 2, 1e3);
    QwtPlot *none = makePlot<caCartesianPlot>(panel, "none", 0, 1e9);
    // strip plots with the same group number must not interfere
    QwtPlot *strip = makePlot<caStripPlot>(panel, "s1", 1, 1e9);
    CaQtDM_Lib *lib = makeLib(panel);

    lib->CartesianPlotsVerticalAlign();
    QCOMPARE(alignmentError(g1), QString());
    QCOMPARE(alignmentError(g2), QString());
    QVERIFY(minimumExtent(g1.first()) != minimumExtent(g2.first()));
    QCOMPARE(minimumExtent(none), 0);
    QCOMPARE(minimumExtent(strip), 0);

    // scales change afterwards (e.g. new limits): a new align run must follow
    g1[1]->setAxisScale(QwtPlot::yLeft, 0, 1e12);
    g1[1]->updateAxes();
    lib->CartesianPlotsVerticalAlign();
    QCOMPARE(alignmentError(g1), QString());
    QCOMPARE(alignmentError(g2), QString());

    // repeated calls are stable
    const int before = minimumExtent(g1.first());
    lib->CartesianPlotsVerticalAlign();
    QCOMPARE(minimumExtent(g1.first()), before);
}

void TestPlotSync::stripGroupsAreAligned()
{
    QWidget *panel = new QWidget(m_window);
    QList<QwtPlot *> g1, g2;
    g1 << makePlot<caStripPlot>(panel, "a1", 1, 1)
       << makePlot<caStripPlot>(panel, "a2", 1, 1e6)
       << makePlot<caStripPlot>(panel, "a3", 1, 1e3);
    g2 << makePlot<caStripPlot>(panel, "b1", 2, 1e3)
       << makePlot<caStripPlot>(panel, "b2", 2, 1);
    QwtPlot *none = makePlot<caStripPlot>(panel, "none", 0, 1e9);
    QwtPlot *cart = makePlot<caCartesianPlot>(panel, "c1", 1, 1e9);
    CaQtDM_Lib *lib = makeLib(panel);

    lib->StripPlotsVerticalAlign();
    QCOMPARE(alignmentError(g1), QString());
    QCOMPARE(alignmentError(g2), QString());
    QCOMPARE(minimumExtent(none), 0);
    QCOMPARE(minimumExtent(cart), 0);
}

void TestPlotSync::manyPlotsInOneGroup_data()
{
    QTest::addColumn<int>("count");
    QTest::newRow("1") << 1;
    QTest::newRow("2") << 2;
    QTest::newRow("3") << 3;
    QTest::newRow("10") << 10;
    QTest::newRow("50") << 50;
}

void TestPlotSync::manyPlotsInOneGroup()
{
    QFETCH(int, count);
    QWidget *panel = new QWidget(m_window);
    QList<QwtPlot *> carts, strips;
    for(int i = 0; i < count; ++i) {
        carts << makePlot<caCartesianPlot>(panel, QString("c%1").arg(i), -3, qPow(10.0, i % 9));
        strips << makePlot<caStripPlot>(panel, QString("s%1").arg(i), 42, qPow(10.0, i % 9));
    }
    CaQtDM_Lib *lib = makeLib(panel);
    QCOMPARE(int(lib->cartesianList.count(-3)), count);
    QCOMPARE(int(lib->stripList.count(42)), count);
    lib->CartesianPlotsVerticalAlign();
    lib->StripPlotsVerticalAlign();
    QCOMPARE(alignmentError(carts, count > 1), QString());
    QCOMPARE(alignmentError(strips, count > 1), QString());
}

QString TestPlotSync::writeUi()
{
    QString ui = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<ui version=\"4.0\">\n <class>MainWindow</class>\n"
                 " <widget class=\"QMainWindow\" name=\"MainWindow\">\n"
                 "  <property name=\"geometry\"><rect><x>0</x><y>0</y><width>900</width><height>1200</height></rect></property>\n"
                 "  <widget class=\"QWidget\" name=\"centralwidget\">\n";
    struct Def { const char *cls; const char *name; int group; const char *ymax; };
    const Def defs[] = {
        {"caCartesianPlot", "cart_a1", 1, "1"}, {"caCartesianPlot", "cart_a2", 1, "1000000"},
        {"caCartesianPlot", "cart_a3", 1, "1000"}, {"caCartesianPlot", "cart_b1", 2, "1000"},
        {"caCartesianPlot", "cart_b2", 2, "1"}, {"caCartesianPlot", "cart_none", 0, "1000000000"},
        {"caStripPlot", "strip_a1", 1, "1000000"}, {"caStripPlot", "strip_a2", 1, "1"},
        {"caStripPlot", "strip_a3", 1, "1000"}, {"caStripPlot", "strip_b1", 7, "1"},
        {"caStripPlot", "strip_b2", 7, "1000"}, {"caStripPlot", "strip_none", 0, "1000000000"}};
    int y = 0;
    for(const Def &d : defs) {
        const bool cart = QString(d.cls) == "caCartesianPlot";
        ui += QString("   <widget class=\"%1\" name=\"%2\">\n"
                      "    <property name=\"geometry\"><rect><x>10</x><y>%3</y><width>400</width><height>90</height></rect></property>\n")
              .arg(d.cls, d.name).arg(y);
        if(cart) {
            ui += QString("    <property name=\"YaxisScaling\"><enum>caCartesianPlot::User</enum></property>\n"
                          "    <property name=\"YaxisLimits\"><string>0;%1</string></property>\n").arg(d.ymax);
        } else {
            ui += QString("    <property name=\"channels\" stdset=\"0\"><string>internal://dummy_%1</string></property>\n"
                          "    <property name=\"YaxisScalingMax_1\"><enum>caStripPlot::User</enum></property>\n"
                          "    <property name=\"YaxisScalingMin_1\"><enum>caStripPlot::User</enum></property>\n"
                          "    <property name=\"YaxisLimitsMin_1\"><double>0</double></property>\n"
                          "    <property name=\"YaxisLimitsMax_1\"><double>%2</double></property>\n").arg(d.name, d.ymax);
        }
        ui += QString("    <property name=\"XaxisSyncGroup\"><number>%1</number></property>\n   </widget>\n").arg(d.group);
        y += 95;
    }
    ui += "  </widget>\n </widget>\n</ui>\n";
    const QString path = m_dir.filePath("plotsync.ui");
    QFile f(path);
    if(!f.open(QFile::WriteOnly)) return QString();
    f.write(ui.toUtf8());
    return path;
}

// the panel tests need the monitors designer plugin ($CAQTDM_COLLECT/designer)
static bool plotPluginsAvailable()
{
    const QByteArray collect = qgetenv("CAQTDM_COLLECT");
    if(!collect.isEmpty()) QCoreApplication::addLibraryPath(QString::fromLocal8Bit(collect));
    const QStringList widgets = QUiLoader().availableWidgets();
    return widgets.contains("caCartesianPlot") && widgets.contains("caStripPlot");
}

static QList<QwtPlot *> byPrefix(QWidget *w, const QString &prefix)
{
    QList<QwtPlot *> r;
    foreach(QwtPlot *p, w->findChildren<QwtPlot *>())
        if(p->objectName().startsWith(prefix)) r << p;
    return r;
}

void TestPlotSync::uiFileGroupsAreAligned()
{
    if(!plotPluginsAvailable()) QSKIP("designer plugin for caCartesianPlot/caStripPlot not found");
    const QString file = writeUi();
    QVERIFY(!file.isEmpty());
    CaQtDM_Lib *lib = makeLib(Q_NULLPTR, file);
    lib->allowResizing(true); // as the viewer does
    QCOMPARE(lib->findChildren<caCartesianPlot *>().count(), 6);
    QCOMPARE(lib->findChildren<caStripPlot *>().count(), 6);
    lib->show();
    QVERIFY(QTest::qWaitForWindowExposed(lib));
    QTest::qWait(300);

    QCOMPARE(int(lib->cartesianList.count(1)), 3);
    QCOMPARE(int(lib->cartesianList.count(2)), 2);
    QCOMPARE(int(lib->stripList.count(1)), 3);
    QCOMPARE(int(lib->stripList.count(7)), 2);
    QCOMPARE(alignmentError(byPrefix(lib, "cart_a")), QString());
    QCOMPARE(alignmentError(byPrefix(lib, "cart_b")), QString());
    QCOMPARE(alignmentError(byPrefix(lib, "strip_a")), QString());
    QCOMPARE(alignmentError(byPrefix(lib, "strip_b")), QString());
    QCOMPARE(minimumExtent(byPrefix(lib, "cart_none").first()), 0);
    QCOMPARE(minimumExtent(byPrefix(lib, "strip_none").first()), 0);

    // what the user sees: the canvases of one group start at the same x
    foreach(const QString &prefix, QStringList() << "cart_a" << "cart_b" << "strip_a" << "strip_b") {
        QList<int> lefts;
        foreach(QwtPlot *p, byPrefix(lib, prefix)) {
            p->replot();
            QCoreApplication::sendPostedEvents();
            lefts << p->canvas()->geometry().left();
        }
        for(int i = 1; i < lefts.count(); ++i)
            QVERIFY2(lefts[i] == lefts[0], qPrintable(QString("%1 canvas left edges differ: %2 vs %3").arg(prefix).arg(lefts[0]).arg(lefts[i])));
    }
}

void TestPlotSync::uiFileAlignmentSurvivesResize()
{
    if(!plotPluginsAvailable()) QSKIP("designer plugin for caCartesianPlot/caStripPlot not found");
    const QString file = writeUi();
    CaQtDM_Lib *lib = makeLib(Q_NULLPTR, file);
    lib->allowResizing(true);
    lib->show();
    QVERIFY(QTest::qWaitForWindowExposed(lib));
    QTest::qWait(300);
    foreach(const QSize &s, QList<QSize>() << QSize(1350, 1800) << QSize(450, 600) << QSize(900, 1200)) {
        lib->resize(s);
        QTest::qWait(300);
        QCOMPARE(alignmentError(byPrefix(lib, "cart_a")), QString());
        QCOMPARE(alignmentError(byPrefix(lib, "cart_b")), QString());
        QCOMPARE(alignmentError(byPrefix(lib, "strip_a")), QString());
        QCOMPARE(alignmentError(byPrefix(lib, "strip_b")), QString());
    }
}

void TestPlotSync::uiFileNoResizeMode()
{
    if(!plotPluginsAvailable()) QSKIP("designer plugin for caCartesianPlot/caStripPlot not found");
    const QString file = writeUi();
    CaQtDM_Lib *lib = makeLib(Q_NULLPTR, file);
    lib->allowResizing(false); // viewer option -noResize
    lib->show();
    QVERIFY(QTest::qWaitForWindowExposed(lib));
    QTest::qWait(300);
    QCOMPARE(int(lib->cartesianList.count(1)), 3);
    QCOMPARE(alignmentError(byPrefix(lib, "cart_a")), QString());
    QCOMPARE(alignmentError(byPrefix(lib, "strip_a")), QString());
}

void TestPlotSync::uiFileStripAlignmentSurvivesRuntime()
{
    if(!plotPluginsAvailable()) QSKIP("designer plugin for caCartesianPlot/caStripPlot not found");
    const QString file = writeUi();
    CaQtDM_Lib *lib = makeLib(Q_NULLPTR, file);
    lib->allowResizing(true);
    lib->show();
    QVERIFY(QTest::qWaitForWindowExposed(lib));
    QTest::qWait(300);
    QCOMPARE(alignmentError(byPrefix(lib, "strip_a")), QString());
    QCOMPARE(alignmentError(byPrefix(lib, "strip_b")), QString());
    // running plots (the lib starts them when the channels connect)
    foreach(caStripPlot *p, lib->findChildren<caStripPlot *>()) p->startPlot();
    QTest::qWait(3000);
    QCOMPARE(alignmentError(byPrefix(lib, "cart_a")), QString());
    QCOMPARE(alignmentError(byPrefix(lib, "strip_a")), QString());
    QCOMPARE(alignmentError(byPrefix(lib, "strip_b")), QString());
}
