QT += core gui quick quickcontrols2 multimedia testlib dbus
CONFIG += c++17 testcase
TARGET = stagecue_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += \
    ../src/backend.h \
    ../src/filepicker.h \
    ../src/playlistmodel.h \
    ../src/theme.h \
    ../src/translator.h

SOURCES += \
    stagecue_tests.cpp \
    ../src/backend.cpp \
    ../src/playlistmodel.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp
