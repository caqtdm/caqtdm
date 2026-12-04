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

#ifndef TST_FONTSCALING_H
#define TST_FONTSCALING_H

#include <QObject>
#include <QList>

class TestFontScaling : public QObject
{
    Q_OBJECT

private:
    QList<double> scaledSizes();
    QList<double> reference;

private slots:
    void initTestCase();
    void cleanup();
    void cacheKeepsFontSizes();
    void smallCacheKeepsFontSizes();
};

#endif // TST_FONTSCALING_H
