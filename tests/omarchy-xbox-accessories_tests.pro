QT += core gui qml quick quickcontrols2 dbus svg testlib
CONFIG += c++20 testcase
TARGET = omarchy-xbox-accessories_tests
TEMPLATE = app

INCLUDEPATH += ../src

# The tests compile the app's sources straight in, except its entry points.
HEADERS += $$files(../src/*.h) $$files(*.h)
SOURCES += $$files(../src/*.cpp) $$files(*.cpp)
SOURCES -= ../src/main.cpp

# The daemon finds and watches the controller with udev.
LIBS += -ludev
