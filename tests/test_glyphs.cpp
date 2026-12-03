#include <QtTest>

#include "glyphprovider.h"
#include "tests.h"

class GlyphTests : public QObject {
    Q_OBJECT

private slots:
    void drawsTheGlyphInTheColor()
    {
        GlyphProvider provider(QFINDTESTDATA("../src/glyphs"));
        QSize size;
        const QImage image = provider.requestImage("a/ff0000", &size, QSize(32, 32));
        QCOMPARE(size, QSize(32, 32));
        int red = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const QColor c = image.pixelColor(x, y);
                if (c.alpha() == 255) {
                    QCOMPARE(c, QColor(255, 0, 0));
                    ++red;
                }
            }
        QVERIFY(red > 20);
    }

    void unknownOrUnsafeNamesDrawNothing()
    {
        GlyphProvider provider(QFINDTESTDATA("../src/glyphs"));
        for (const char *id : {"nope/ffffff", "../art/elite-front/ffffff"}) {
            const QImage image = provider.requestImage(id, nullptr, QSize(16, 16));
            QCOMPARE(image.size(), QSize(16, 16));
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    QCOMPARE(image.pixelColor(x, y).alpha(), 0);
        }
    }
};

REGISTER_TEST(GlyphTests)
#include "test_glyphs.moc"
