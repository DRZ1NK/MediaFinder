QT += widgets network multimedia multimediawidgets
CONFIG += c++17 link_pkgconfig
PKGCONFIG += libsodium
TARGET = mediafinder
TEMPLATE = app

SOURCES += \
    main.cpp \
    config.cpp \
    setupdialog.cpp \
    musicplayer.cpp \
    util.cpp \
    blacklist.cpp \
    passworddialog.cpp \
    mediaviewer.cpp \
    mediastream.cpp \
    devmenu.cpp \
    mediafinder.cpp

HEADERS += \
    config.h \
    setupdialog.h \
    musicplayer.h \
    util.h \
    style.h \
    widgets.h \
    blacklist.h \
    passworddialog.h \
    mediaviewer.h \
    mediastream.h \
    devmenu.h \
    mediafinder.h
