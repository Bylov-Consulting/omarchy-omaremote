QT += core gui quick quickcontrols2 testlib
CONFIG += c++17 testcase
TARGET = omaremote_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/backend.h ../src/keyring.h ../src/rdp.h ../src/server.h ../src/theme.h ../src/tools.h ../src/translator.h
SOURCES += omaremote_tests.cpp ../src/backend.cpp ../src/keyring.cpp ../src/rdp.cpp ../src/server.cpp \
           ../src/theme.cpp ../src/translator.cpp
RESOURCES += ../src/resources.qrc
