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

#include <QTest>
#include <QFont>
#include <QSize>
#include <QStringList>

#include "tst_fontscaling.h"
#include "epushbutton.h"

// font sizes of buttons scaled over a set of fonts, texts, sizes and modes
QList<double> TestFontScaling::scaledSizes()
{
    QList<double> result;
    QStringList texts;
    texts << "Hello World" << "first\nsecond line";
    QList<QSize> sizes;
    sizes << QSize(120, 30) << QSize(60, 200);
    QList<QFont> fonts;
    QFont small, bold;
    small.setPointSizeF(8);
    bold.setPointSizeF(11.5);
    bold.setBold(true);
    fonts << small << bold;

    for(int mode = EPushButton::Height; mode <= EPushButton::WidthAndHeight; mode++) {
        foreach(const QFont &font, fonts) {
            foreach(const QString &text, texts) {
                foreach(const QSize &size, sizes) {
                    EPushButton button(text, Q_NULLPTR);
                    button.setFont(font);
                    button.setProperty("fontScaleMode", mode);
                    button.resize(size);
                    button.show();
                    result << button.font().pointSizeF();
                    // second pass starts from the scaled font
                    button.resize(size * 2);
                    QTest::qWait(0);
                    result << button.font().pointSizeF();
                }
            }
        }
    }
    return result;
}

void TestFontScaling::cleanup()
{
    qunsetenv("CAQTDM_FONTMETRIC_CACHESIZE");
    qunsetenv("CAQTDM_FONTMETRIC_MAXCACHESIZE");
    FontScalingWidget::resetFontMetricCache();
}

// reference without cache (slow, so only once)
void TestFontScaling::initTestCase()
{
    qputenv("CAQTDM_FONTMETRIC_CACHESIZE", "0");
    FontScalingWidget::resetFontMetricCache();
    reference = scaledSizes();

    bool scaled = false;
    foreach(double size, reference) {
        if(size != 8 && size != 11.5) scaled = true;
    }
    QVERIFY2(scaled, "font scaling did not change any font size");
}

void TestFontScaling::cacheKeepsFontSizes()
{
    qunsetenv("CAQTDM_FONTMETRIC_CACHESIZE");
    FontScalingWidget::resetFontMetricCache();
    QCOMPARE(scaledSizes(), reference); // cold cache
    QCOMPARE(scaledSizes(), reference); // warm cache
}

void TestFontScaling::smallCacheKeepsFontSizes()
{
    // forces growing and dropping of entries
    qputenv("CAQTDM_FONTMETRIC_CACHESIZE", "2");
    qputenv("CAQTDM_FONTMETRIC_MAXCACHESIZE", "4");
    FontScalingWidget::resetFontMetricCache();
    QCOMPARE(scaledSizes(), reference);
    QCOMPARE(scaledSizes(), reference);
}
