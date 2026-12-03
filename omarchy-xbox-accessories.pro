QT += core gui qml quick quickcontrols2 dbus svg

CONFIG += c++20 release
TARGET = omarchy-xbox-accessories
TEMPLATE = app

# Every file in src/ is part of the app, so new files need no edit here.
HEADERS += $$files(src/*.h)
SOURCES += $$files(src/*.cpp)

RESOURCES += src/resources.qrc

# The daemon finds and watches the controller with udev.
LIBS += -ludev
