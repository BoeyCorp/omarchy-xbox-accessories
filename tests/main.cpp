#include <QGuiApplication>
#include <QList>
#include <QtTest>

#include "tests.h"

static QList<TestFactory> &factories() {
    static QList<TestFactory> list;
    return list;
}

int registerTest(TestFactory factory) {
    factories().append(factory);
    return factories().size();
}

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    int failures = 0;
    for (auto factory : factories()) {
        QScopedPointer<QObject> test(factory());
        failures += QTest::qExec(test.data(), argc, argv);
    }
    return failures == 0 ? 0 : 1;
}
