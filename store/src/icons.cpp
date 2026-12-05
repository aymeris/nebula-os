#include "icons.h"

#include <QHash>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>

#include "data.h"

namespace Icons {

QPixmap pixmap(const QString& name, const QString& color, int size, qreal ratio, qreal stroke) {
    static QHash<QString, QPixmap> cache;
    const QString key = QStringLiteral("%1|%2|%3|%4|%5").arg(name, color).arg(size).arg(ratio).arg(stroke);
    auto it = cache.constFind(key);
    if (it != cache.constEnd()) return *it;

    const QString svg = QStringLiteral(
        "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"%1\" "
        "stroke-width=\"%2\" stroke-linecap=\"round\" stroke-linejoin=\"round\">%3</svg>")
        .arg(color).arg(stroke).arg(iconPaths().value(name));
    const int px = int(size * ratio);
    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QSvgRenderer(svg.toUtf8()).render(&p, QRectF(0, 0, px, px));
    p.end();
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(ratio);
    cache.insert(key, pm);
    return pm;
}

QIcon icon(const QString& name, const QString& color, int size) {
    QIcon ic;
    ic.addPixmap(pixmap(name, color, size));
    return ic;
}

QPixmap svg(const QString& path, int size, qreal ratio) {
    const int px = int(size * ratio);
    QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QSvgRenderer(path).render(&p, QRectF(0, 0, px, px));
    p.end();
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(ratio);
    return pm;
}

}  // namespace Icons
