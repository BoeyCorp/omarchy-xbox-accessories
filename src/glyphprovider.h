#pragma once

#include <QQuickImageProvider>

// Draws a glyph from src/glyphs in one color, for `image://glyph/<id>/<color>`
// (the color without its #, as rrggbb or aarrggbb). Glyph files are pure
// white, so the color replaces their pixels. One cached image per glyph,
// color, and size is far cheaper than a shader effect on every glyph.
class GlyphProvider : public QQuickImageProvider {
public:
    explicit GlyphProvider(const QString &directory = ":/glyphs");

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    QString m_directory;
};
