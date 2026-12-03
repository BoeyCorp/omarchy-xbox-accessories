#pragma once

#include <QObject>

// Each test_*.cpp holds one QObject test class and registers it here, so one
// binary runs them all. Use REGISTER_TEST(ClassName) after the class.
using TestFactory = QObject *(*)();
int registerTest(TestFactory factory);

#define REGISTER_TEST(Class) \
    static const int Class##Registered = registerTest([]() -> QObject * { return new Class; });
