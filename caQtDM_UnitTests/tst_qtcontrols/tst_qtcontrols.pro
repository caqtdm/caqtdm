include (../../caQtDM_Viewer/qtdefs.pri)
include(../unitTests.pri)

QT += network gui widgets designer

win32 {
    DEFINES += QWT_DLL
}

SOURCES += tst_qtcontrols.cpp \
    tst_pvdialog.cpp \
    tst_gensoftpv.cpp \
    tst_canumeric.cpp \
    tst_caspinbox.cpp \
    tst_caapplynumeric.cpp \
    tst_caimage.cpp \
    tst_alhparser.cpp \
    tst_alarmtree_logic.cpp \
    tst_themecolors.cpp \
    tst_textwidgets_theme.cpp \
    tst_buttons_theme.cpp \
    tst_containers_theme.cpp \
    tst_painted_theme.cpp \
    tst_alarmtree_logic.cpp \
    tst_fontscaling.cpp

HEADERS += tst_pvdialog.h \
    tst_gensoftpv.h \
    tst_canumeric.h \
    tst_caspinbox.h \
    tst_caapplynumeric.h \
    tst_caimage.h \
    tst_qenum.h \
    tst_numeric_suite.h \
    fakeformwindow.h \
    tst_alhparser.h \
    tst_alarmtree_logic.h \
    tst_themecolors.h \
    tst_theme_helpers.h \
    tst_textwidgets_theme.h \
    tst_buttons_theme.h \
    tst_containers_theme.h \
    tst_painted_theme.h \
    tst_alarmtree_logic.h \
    tst_fontscaling.h

# --- Tested classes below ---

HEADERS += ../../caQtDM_QtControls/src/pvdialog.h

SOURCES += ../../caQtDM_QtControls/src/pvdialog.cpp

# alh parser library sources compiled directly (caQtDM_Parsers/alhParserSrc)
SOURCES += ../../caQtDM_Parsers/alhParserSrc/alhmodel.cpp \
    ../../caQtDM_Parsers/alhParserSrc/alhconfigparser.cpp \
    ../../caQtDM_Parsers/alhParserSrc/alhuigenerator.cpp
RESOURCES += tst_alh_fixtures.qrc tst_theme_fixtures.qrc

INCLUDEPATH += ../../caQtDM_QtControls/src \
    ../../caQtDM_Lib/src \
    ../../caQtDM_Parsers/alhParserSrc \
    $$(QWTINCLUDE)

LIBS += \
    -L$$(CAQTDM_COLLECT) \
    -lqtcontrols

# tst_themecolors uses the QwtPlot API of caCartesianPlot directly
macx {
    LIBS += -lz
    LIBS += -F$$(QWTLIB) -framework $$(QWTLIBNAME)
    QMAKE_RPATHDIR += $$(QWTLIB)
} else {
    LIBS += \
        -L$$(QWTHOME)/lib \
        -l$$(QWTLIBNAME)
}
