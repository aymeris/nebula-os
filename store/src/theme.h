// Thème « verre dépoli », recoloré selon la couleur d'accent.
#pragma once
#include <QColor>
#include <QString>

namespace Accent {
QString primary();
void setPrimary(const QString& color);
QString secondary();
QString light();
}  // namespace Accent

QString rgba(const QString& hex, double alpha);
QString makeStyle(const QString& accent = QString());

inline const char* TEXT_COLOR = "#eef0fb";
inline const char* MUTED_COLOR = "#a2a5c4";
