#include "glyphprovider.h"

#include <QColor>
#include <QPainter>
#include <QRegularExpression>
#include <QSvgRenderer>

GlyphProvider::GlyphProvider(const QString &directory)
    : QQuickImageProvider(QQuickImageProvider::Image), m_directory(directory) {}

QImage GlyphProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    const QString name = id.section('/', 0, 0);
    const QColor color("#" + id.section('/', 1, 1));
    const QSize target(requestedSize.width() > 0 ? requestedSize.width() : 48,
                       requestedSize.height() > 0 ? requestedSize.height() : 48);
    if (size)
        *size = target;

    QImage image(target, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    // Names come from QML, so only plain ids reach the file system.
    static const QRegularExpression valid("^[a-z0-9_]{1,32}$");
    QSvgRenderer renderer(m_directory + "/" + name + ".svg");
    if (!valid.match(name).hasMatch() || !renderer.isValid())
        return image;

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.setAspectRatioMode(Qt::KeepAspectRatio);
    renderer.render(&painter);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), color.isValid() ? color : QColor(Qt::white));
    return image;
}
