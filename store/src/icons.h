// Petites icônes vectorielles (style trait) dessinées à la volée.
#pragma once
#include <QIcon>
#include <QPixmap>
#include <QString>

namespace Icons {
QPixmap pixmap(const QString& name, const QString& color = QStringLiteral("#e6e8f5"), int size = 20,
               qreal ratio = 2.0, qreal stroke = 2.0);
QIcon icon(const QString& name, const QString& color = QStringLiteral("#e6e8f5"), int size = 20);
// Rend un fichier SVG (ressource Qt) en image nette, sans plugin d'images.
QPixmap svg(const QString& path, int size, qreal ratio = 2.0);
}  // namespace Icons
