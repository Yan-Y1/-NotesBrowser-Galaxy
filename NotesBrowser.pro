INCLUDEPATH += .
QT += core gui widgets network concurrent
CONFIG += c++14
TEMPLATE = app
TARGET = NotesBrowser-Galaxy
SOURCES += main.cpp library.cpp art.cpp topicmap.cpp results.cpp reader.cpp browser.cpp tests/diagnostics.cpp
HEADERS += library.h ai.h art.h topicmap.h results.h reader.h browser.h
RESOURCES += icons.qrc
RC_FILE = app.rc
win32-g++:QMAKE_LFLAGS += -static-libgcc -static-libstdc++
CODECFORSRC = UTF-8
msvc:QMAKE_CXXFLAGS += /utf-8

# qmake 5's rcc dependency scanner cannot resolve non-ASCII Windows build paths.
# The embedded stylesheet is the only dependent file, so list it directly.
win32-g++ {
    load(resources)
    rcc.depend_command =
    rcc.depends += $$relative_path($$PWD/theme.qss, $$OUT_PWD)
}
