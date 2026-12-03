# qrgui.pro — alternative qmake build for the Qt rewrite
# Build: qmake6 qrgui.pro && make
QT += core gui widgets svg

CONFIG += c++17

TARGET = qr_gui_qt
TEMPLATE = app

SOURCES += \
    main.cpp \
    QrCode.cpp \
    QrToPng.cpp \
    TinyPngOut.cpp

HEADERS += \
    QrCode.hpp \
    QrToPng.h \
    TinyPngOut.hpp
