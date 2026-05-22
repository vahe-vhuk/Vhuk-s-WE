QT += core gui widgets webenginewidgets network
greaterThan(QT_MAJOR_VERSION, 5): QT += webenginecore

TEMPLATE = app
TARGET = VhuksWE
CONFIG += c++17
CONFIG -= app_bundle

DEFINES += VHUKS_WE_VERSION=\\\"1.0.0\\\"
DEFINES += UNICODE _UNICODE NOMINMAX

SOURCES += \
    src/main.cpp \
    src/ControlPanel.cpp \
    src/SettingsManager.cpp \
    src/SingleInstance.cpp \
    src/TrayController.cpp \
    src/WallpaperLibrary.cpp \
    src/WallpaperManager.cpp \
    src/WallpaperWindow.cpp \
    src/WindowsDesktop.cpp

HEADERS += \
    src/AppConstants.h \
    src/ControlPanel.h \
    src/SettingsManager.h \
    src/SingleInstance.h \
    src/TrayController.h \
    src/WallpaperInfo.h \
    src/WallpaperLibrary.h \
    src/WallpaperManager.h \
    src/WallpaperWindow.h \
    src/WindowsDesktop.h

RESOURCES += resources.qrc

win32 {
    LIBS += -luser32 -lshell32
    RC_FILE = assets/app.rc
    QMAKE_TARGET_PRODUCT = "Vhuk`s WE"
    QMAKE_TARGET_DESCRIPTION = "Vhuk`s WE live wallpaper engine"
    QMAKE_TARGET_COMPANY = "Vhuk"
    QMAKE_TARGET_COPYRIGHT = "Copyright (C) 2026 Vhuk"
}

