#-------------------------------------------------
#
# Project created by QtCreator 2018-07-27T08:51:59
#
#-------------------------------------------------

# svg：工具栏图标是 SVG，QIcon 需要 Qt SVG 的 imageformats 插件才能加载(macdeployqt 会一并打包)
QT       += core gui sql concurrent widgets svg

TARGET = soaptyping
TEMPLATE = app

# 本项目要求 Qt 6.9+：指向 Qt5 会编译出行为不同的产物(QMultiMap::insert、QStringView
# 等语义不符)，而 QCheckBox::checkStateChanged 自 6.9 才提供。在此直接报错，
# 好过让使用者撞上一堆难以溯源的编译错误。
!versionAtLeast(QT_VERSION, 6.9.0): error("SOAPTyping requires Qt 6.9 or newer. Found Qt $$QT_VERSION")

# 拒绝所有在 Qt6 之前就已弃用的 API，防止 Qt5 写法回流。
DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000


SOURCES += \
        main.cpp \
    Mainwindow/mainwindow.cpp \
    Dialog/openfiledialog.cpp \
    DataBase/soaptypingdb.cpp \
    ThreadTask/analysisab1threadtask.cpp \
    ThreadTask/analysissamplethreadtask.cpp \
    Core/Ab1.cpp \
    Core/fileTablebase.cpp \
    Core/core.cpp \
    Mainwindow/sampletreewidget.cpp \
    Mainwindow/matchlistwidget.cpp \
    Mainwindow/multipeakwidget.cpp \
    Mainwindow/exonnavigatorwidget.cpp \
    Mainwindow/basealigntablewidget.cpp \
    Dialog/usercommentdlg.cpp \
    Dialog/savefiledlg.cpp \
    Dialog/gsspinfodlg.cpp \
    Dialog/finaltypedlg.cpp \
    Dialog/loadfiledlg.cpp \
    Dialog/deletefiledlg.cpp \
    Dialog/reportdlg.cpp \
    Dialog/allelepairdlg.cpp \
    Dialog/setdlg.cpp \
    Dialog/exontimdlg.cpp \
    Dialog/alignmentdlg.cpp \
    log/log.cpp \
    Dialog/updatedatadlg.cpp \
    ThreadTask/fileprocessthreadtask.cpp

HEADERS += \
    Mainwindow/mainwindow.h \
    Dialog/openfiledialog.h \
    DataBase/soaptypingdb.h \
    all_base_struct.h \
    ThreadTask/analysisab1threadtask.h \
    Core/Ab1.h \
    Core/fileTablebase.h \
    Core/core.h \
    ThreadTask/analysissamplethreadtask.h \
    Mainwindow/sampletreewidget.h \
    Mainwindow/matchlistwidget.h \
    Mainwindow/multipeakwidget.h \
    Mainwindow/exonnavigatorwidget.h \
    Mainwindow/basealigntablewidget.h \
    Dialog/usercommentdlg.h \
    Dialog/savefiledlg.h \
    Dialog/gsspinfodlg.h \
    Dialog/finaltypedlg.h \
    Dialog/loadfiledlg.h \
    Dialog/deletefiledlg.h \
    Dialog/reportdlg.h \
    Dialog/allelepairdlg.h \
    Dialog/setdlg.h \
    Dialog/exontimdlg.h \
    Dialog/alignmentdlg.h \
    log/log.h \
    log/macro_define.h \
    Dialog/updatedatadlg.h \
    ThreadTask/fileprocessthreadtask.h


FORMS += \
    Mainwindow/mainwindow.ui \
    Dialog/openfiledialog.ui \
    Dialog/usercommentdlg.ui \
    Dialog/savefiledlg.ui \
    Dialog/gsspinfodlg.ui \
    Dialog/finaltypedlg.ui \
    Dialog/loadfiledlg.ui \
    Dialog/deletefiledlg.ui \
    Dialog/reportdlg.ui \
    Dialog/allelepairdlg.ui \
    Dialog/setdlg.ui \
    Dialog/exontimdlg.ui \
    Dialog/alignmentdlg.ui \
    Dialog/updatedatadlg.ui
RESOURCES += \
    hla.qrc
# 各平台应用图标：Windows 走 RC_FILE(logo.ico)，macOS 用 .icns 打进 .app 包。
# RC_FILE 必须限定为 win32，否则在 mac 上会占用 CFBundleIconFile，导致 .icns 不生效。
win32: RC_FILE += SoapTyping.rc
macx:  ICON = soaptyping.icns

DISTFILES += \

# mac:CONFIG -= app_bundle

# 原有的 -Wno-unused-parameter / -Wno-unused-variable 已移除：
# 一来 qmake 把它们排在 Qt 的 -Wall -Wextra 之前，实际从未生效；
# 二来相关警告已在代码中逐个修正(未使用的参数去名、未使用的变量删除)，
# 无需再抑制。保持零警告，新问题才不会淹没在噪声里。
