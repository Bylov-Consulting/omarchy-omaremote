QT += core gui network qml quick quickcontrols2

CONFIG += c++17 release
TARGET = omaremote
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/keyring.h \
    src/rdp.h \
    src/server.h \
    src/theme.h \
    src/tools.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/keyring.cpp \
    src/rdp.cpp \
    src/server.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
