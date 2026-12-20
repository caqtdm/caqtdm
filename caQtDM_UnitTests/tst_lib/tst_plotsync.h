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

#ifndef TST_PLOTSYNC_H
#define TST_PLOTSYNC_H

#include "fakefileopenwindow.h"

#include <caqtdm_lib.h>
#include <internal_plugin.h>

#include <QObject>
#include <QTemporaryDir>
#include <QTest>

class TestPlotSync : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void cartesianGroupMapKeepsAllPlots();
    void stripGroupMapKeepsAllPlots();
    void cartesianGroupsAreAligned();
    void stripGroupsAreAligned();
    void manyPlotsInOneGroup_data();
    void manyPlotsInOneGroup();
    void uiFileGroupsAreAligned();
    void uiFileAlignmentSurvivesResize();
    void uiFileNoResizeMode();
    void uiFileStripAlignmentSurvivesRuntime();

private:
    CaQtDM_Lib *makeLib(QWidget *parentAS, const QString &file = QString());
    QString writeUi();

    FakeFileOpenWindow *m_window;
    MutexKnobData *m_mutexKnobData;
    InternalPlugin *m_internalPlugin;
    QTemporaryDir m_dir;
};

#endif
