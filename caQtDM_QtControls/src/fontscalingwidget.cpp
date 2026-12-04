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
 *  Copyright (c) 2010 - 2014
 *
 *  Author:
 *    Anton Mezger
 *  Contact details:
 *    anton.mezger@psi.ch
 */

#include "fontscalingwidget.h"
#include <QEvent>
#include <QTextDocument>
#include <QTextCursor>
#include <QtDebug>
#include <QCache>

#define qslisttoc(x) 			do {}while(0)

#define FONT_SIZE_TOLERANCE_MARGIN 	3 /* pixel */
#define MIN_FONT_SIZE 			4

#define FONTMETRIC_CACHE_DEFAULT 	4096
#define FONTMETRIC_CACHE_MAX 		16384
#define FONTMETRIC_CACHE_STEP 		1024

#if QT_VERSION >= QT_VERSION_CHECK(5, 3, 0)
// never deleted: fonts must not be released after QApplication is gone
static QCache<QFont, QFontMetricsF> *metricCache = Q_NULLPTR;
static int metricCacheMax = -1; // -1: environment not read yet
static bool metricCacheEvicting = false;

static int fontMetricEnvSize(const char *name, int defaultSize)
{
    bool ok = false;
    int value = qgetenv(name).toInt(&ok);
    return (ok && value >= 0) ? value : defaultSize;
}
#endif

void FontScalingWidget::resetFontMetricCache()
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 3, 0)
    if(metricCache) metricCache->clear();
    metricCacheMax = -1;
    metricCacheEvicting = false;
#endif
}

// font metrics per font, reused over all widgets (loading a font is expensive)
QFontMetricsF FontScalingWidget::metricsFor(const QFont &f)
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 3, 0)
    if(!metricCache) metricCache = new QCache<QFont, QFontMetricsF>();
    if(metricCacheMax < 0) {
        metricCacheMax = fontMetricEnvSize("CAQTDM_FONTMETRIC_MAXCACHESIZE", FONTMETRIC_CACHE_MAX);
        metricCache->setMaxCost(qMin(fontMetricEnvSize("CAQTDM_FONTMETRIC_CACHESIZE", FONTMETRIC_CACHE_DEFAULT), metricCacheMax));
    }
    if(metricCache->maxCost() <= 0) return QFontMetricsF(f);

    if(QFontMetricsF *cached = metricCache->object(f)) return *cached;

    // miss on a full cache: grow by one step, at the maximum the oldest entry drops out
    if(metricCache->count() >= metricCache->maxCost()) {
        if(metricCache->maxCost() < metricCacheMax) {
            metricCache->setMaxCost(qMin(metricCache->maxCost() + FONTMETRIC_CACHE_STEP, metricCacheMax));
            qDebug() << "font metric cache full, enlarged to" << metricCache->maxCost();
        } else if(!metricCacheEvicting) {
            metricCacheEvicting = true;
            qDebug() << "font metric cache at maximum" << metricCacheMax << "- oldest entries are dropped";
        }
    }
    QFontMetricsF fm(f);
    metricCache->insert(f, new QFontMetricsF(fm));
    return fm;
#else
    return QFontMetricsF(f);
#endif
}

Q_LOGGING_CATEGORY(fontScalingWidgetLog, "caqtdm.widgets.fontscalingwidget")

FontScalingWidget::FontScalingWidget(QWidget *parent)
{
    Q_ASSERT(parent != NULL);
    d_widget = parent;
    d_scaleMode = 0;
    d_vertical = false;
    d_lateralBorderWidth = 2;
    d_botTopBorderWidth = 2;
    d_fontScaleFactor = 1.0;
    d_savedFont = d_widget->font();
}

void FontScalingWidget::setBotTopBorderWidth(double pixValue) 
{ 
    d_botTopBorderWidth = pixValue;
    if(d_scaleMode == 1 || d_scaleMode == 2) /* update */
        rescaleFont(text(), calculateTextSpace());
}

void FontScalingWidget::setLateralBorderWidth(double pixValue)
{ 
    d_lateralBorderWidth = pixValue;
    if(d_scaleMode == 1 || d_scaleMode == 2) /* update */
        rescaleFont(text(), calculateTextSpace());
}

void FontScalingWidget::setScaleMode(int mode)
{
    d_scaleMode = mode;
    if(mode == 1 || mode == 2) {
        rescaleFont(text(), calculateTextSpace());
    } else {
        //d_widget->setFont(d_savedFont); // no, let the designer do that
    }
}

double FontScalingWidget::calculateFontPointSizeF(const QString& text, const QSize &size)
{
    QTextDocument *textDoc = (QTextDocument *) Q_NULLPTR;
    QFontMetrics fmint = d_widget->fontMetrics();
    QFontMetricsF fm(fmint);
    QFont f = d_widget->font();
    QString longestLine;
    double txtWidth;
    double txtHeight;
    bool richText = false;
    int linecnt = text.count("\n") + 1;

    int watchdog=0; //watchdog needed because of endless processing, reason could be the used TTF
    // do we have richtext
    if(Qt::mightBeRichText(text)) {
        richText = true;
        textDoc = new QTextDocument();
        QTextCursor* textCursor = new QTextCursor(textDoc);
        textDoc->setDocumentMargin(0);
        textCursor->insertHtml(text);
        delete textCursor;
    }

    if(linecnt > 1) {
        QStringList lines = text.split("\n");
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            qSort(lines.begin(), lines.end(), FontScalingWidget::longerThan);
#else
            std::sort(lines.begin(), lines.end(), FontScalingWidget::longerThan);
#endif

        qslisttoc(lines);
        longestLine = lines.first();
        txtHeight = fm.lineSpacing() * linecnt;
    } else {
        longestLine = text; /* no newline */
        txtHeight = fm.height();
    }

    double borderH1 = size.height() - d_botTopBorderWidth;
    double borderH2;

     /* scale according to width and height */
    if(d_scaleMode == 2) {
        double borderW1 = size.width() - d_lateralBorderWidth;
        double borderW2 = borderW1 - d_lateralBorderWidth;

         /* first scale according to height (same algorithme as below) and then verify width */
        borderH2 = borderH1;
        if(txtHeight == (borderH1 + 1) || txtHeight == (borderH1)) {
            qCDebug(fontScalingWidgetLog) << "good: text for <" << widget()->objectName() << "> :text" << "\"" << text << "\""
                                          << txtHeight << "| borderH1:" << borderH1 << "borderH2:" << borderH2
                                          << "pointSizeF" << f.pointSizeF() << "h:" << borderH1;

        } else {
            watchdog=0;
            while(((txtHeight > borderH1) && f.pointSizeF() > MIN_FONT_SIZE)&&(watchdog<1000)) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(1.0);
                f.setPointSizeF(f.pointSizeF() - 0.5);
                qCDebug(fontScalingWidgetLog) << " -- DECREASING font size for object" << "\"" << d_widget->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH1;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
                watchdog++;
            }
            watchdog=0;
            while((txtHeight < borderH2)&&(watchdog<1000)) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(0.5);
                f.setPointSizeF(f.pointSizeF() + 0.5);
                qCDebug(fontScalingWidgetLog) << " ++ INCREASING font size for object" << "\"" << d_widget->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH2;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
                watchdog++;
            }
        }

        // check if width does not go outside
        if(!richText) {
            QFontMetricsF tmpFm = metricsFor(f);
            txtWidth = QMETRIC_QT456_FONT_WIDTH(tmpFm,longestLine);
        } else {
            textDoc->setDefaultFont(f);
            txtWidth = textDoc->idealWidth();
        }
        watchdog=0;
        while(((txtWidth > borderW2) && f.pointSizeF() > MIN_FONT_SIZE)&&(watchdog<1000) ){
            if(f.pointSizeF() <= 0.0) f.setPointSizeF(1.0);
            f.setPointSizeF(f.pointSizeF() - 0.5);
            qCDebug(fontScalingWidgetLog) << " -- next DECREASING font size" << "\"" << d_widget->objectName() << "\""
                                          << ":text" << "\"" << text << "\""
                                          << "width" << txtWidth << "height" << txtHeight
                                          << "- point size" << f.pointSizeF() << "- w:" << borderW2;
            if(!richText) {
                QFontMetricsF tmpFm = metricsFor(f);
                txtWidth = QMETRIC_QT456_FONT_WIDTH(tmpFm,longestLine);
            } else {
                textDoc->setDefaultFont(f);
                txtWidth = textDoc->idealWidth();
            }
            watchdog++;
        }

    /* scale according to height only */
    } else {

        borderH2 = borderH1;
        if(txtHeight == (borderH1 + 1) || txtHeight == (borderH1)) {
        //if(txtHeight == borderH1) {
            //printf("good: text h %.2f\e[0m | borderH1: %.2f borderH2: %.2f pointSizeF %.2f, h: %.2f\n",
            //   txtHeight, borderH1,borderH2, f.pointSizeF(), borderH1 );

        } else {
            watchdog=0;
            while(((txtHeight > borderH1) && f.pointSizeF() > MIN_FONT_SIZE)&&(watchdog<1000) ) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(1.0);
                f.setPointSizeF(f.pointSizeF() - 0.5);
                qCDebug(fontScalingWidgetLog) << " -- DECREASING font size" << "\"" << widget()->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH1;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
                watchdog++;
            }
            watchdog=0;
            while((txtHeight < borderH2)&&(watchdog<1000) ) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(0.5);
                f.setPointSizeF(f.pointSizeF() + 0.5);
                qCDebug(fontScalingWidgetLog) << " ++ INCREASING font size" << "\"" << widget()->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH2;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
                watchdog++;
            }
        }

    }
    if(richText) {
        delete textDoc;
    }
    return f.pointSizeF();
}

double FontScalingWidget::calculateVertFontPointSizeF(const QString& text, const QSize &size)
{
    QFontMetrics fmint = d_widget->fontMetrics();
    QFontMetricsF fm(fmint);
    QFont f = d_widget->font();
    QString longestLine;
    double txtWidth;
    double txtHeight;
    int linecnt = text.count("\n") + 1;

    if(linecnt > 1) {
        QStringList lines = text.split("\n");
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            qSort(lines.begin(), lines.end(), FontScalingWidget::longerThan);
#else
            std::sort(lines.begin(), lines.end(), FontScalingWidget::longerThan );
#endif
        qslisttoc(lines);
        longestLine = lines.first();
        txtHeight = fm.lineSpacing() * linecnt;
    } else {
        longestLine = text; /* no newline */
        txtHeight = fm.height();
    }

    double borderH1 = size.height() - d_botTopBorderWidth;
    double borderH2 = borderH1;
    double borderW1 = size.width() - d_lateralBorderWidth;
    double borderW2 = borderW1 - d_lateralBorderWidth;
     /* scale according to width and height */
    if(d_scaleMode == 2) {

         /* first scale according to height (same algorithme as below) and then verify width */
        if(txtHeight == (borderW1 + 1) || txtHeight == (borderW1)) {
             qCDebug(fontScalingWidgetLog) << "good: text for <" << widget()->objectName() << "> :text" << "\"" << text << "\""
                                           << txtHeight << " | borderH1:" << borderH1 << "borderH2:" << borderH2
                                           << "pointSizeF" << f.pointSizeF() << "h:" << borderH1;

        } else {
            while((txtHeight > borderW1) && f.pointSizeF() > MIN_FONT_SIZE) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(1.0);
                f.setPointSizeF(f.pointSizeF() - 0.5);
                qCDebug(fontScalingWidgetLog) << " -- DECREASING font size for object" << "\"" << d_widget->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH1;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
            }

            while(txtHeight < borderW2) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(0.5);
                f.setPointSizeF(f.pointSizeF() + 0.5);
                qCDebug(fontScalingWidgetLog) << " ++ INCREASING font size for object" << "\"" << d_widget->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH2;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
            }
        }

        // check if width does not go outside
        QFontMetricsF tmpFm = metricsFor(f);
        txtWidth = QMETRIC_QT456_FONT_WIDTH(tmpFm,longestLine);
        while((txtWidth > borderH2) && f.pointSizeF() > MIN_FONT_SIZE) {
            if(f.pointSizeF() <= 0.0) f.setPointSizeF(1.0);
            f.setPointSizeF(f.pointSizeF() - 0.5);
            qCDebug(fontScalingWidgetLog) << " -- next DECREASING font size" << "\"" << d_widget->objectName() << "\""
                                          << ":text" << "\"" << text << "\""
                                          << "width" << txtWidth << "height" << txtHeight
                                          << "- point size" << f.pointSizeF() << "- w:" << borderW2;
            QFontMetricsF tmpFm = metricsFor(f);
            txtWidth = QMETRIC_QT456_FONT_WIDTH(tmpFm,longestLine);
            //txtHeight = linecnt * tmpFm.lineSpacing();
        }

    /* scale according to height only */
    } else {

        if(txtHeight == (borderW1 + 1) || txtHeight == (borderW1)) {
            qCDebug(fontScalingWidgetLog) << "good: text h" << txtHeight << "| borderH1:" << borderH1 << "borderH2:" << borderH2
                                          << "pointSizeF" << f.pointSizeF() << "h:" << borderH1;

        } else {
            while((txtHeight > borderW1) && f.pointSizeF() > MIN_FONT_SIZE) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(1.0);
                f.setPointSizeF(f.pointSizeF() - 0.5);
                qCDebug(fontScalingWidgetLog) << " -- DECREASING font size" << "\"" << widget()->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH1;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
            }

            while(txtHeight < borderW2) {
                if(f.pointSizeF() <= 0.0) f.setPointSizeF(0.5);
                f.setPointSizeF(f.pointSizeF() + 0.5);
                qCDebug(fontScalingWidgetLog) << " ++ INCREASING font size" << "\"" << widget()->objectName() << "\""
                                              << ":text" << "\"" << text << "\""
                                              << "height" << txtHeight << "- point size" << f.pointSizeF() << "- h:" << borderH2;
                QFontMetricsF tmpFm = metricsFor(f);
                txtHeight = linecnt * tmpFm.lineSpacing();
            }
        }

    }
    return f.pointSizeF();
}

void FontScalingWidget::rescaleFont(const QString& text, const QSize &size)
{
    double fontSize;
    if((d_scaleMode != 1 && d_scaleMode != 2)) return;
    if(d_vertical) {
        fontSize = calculateVertFontPointSizeF(text, size);
    } else {
        fontSize = calculateFontPointSizeF(text, size);
    }
    if(fontSize < MIN_FONT_SIZE) fontSize = MIN_FONT_SIZE;
    QFont f = d_widget->font();
    f.setPointSizeF(fontSize);
    d_widget->setFont(f);
}





