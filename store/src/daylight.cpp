#include "daylight.h"

#include <QDateTime>
#include <QFile>
#include <QRegularExpression>
#include <QTimeZone>
#include <cmath>
#include <numbers>

namespace Daylight {

Place parseIso6709(const QString& text) {
    static const QRegularExpression re(QStringLiteral("^([+-])(\\d{2})(\\d{2})(\\d{2})?([+-])(\\d{3})(\\d{2})(\\d{2})?$"));
    const auto m = re.match(text.trimmed());
    Place p;
    if (!m.hasMatch()) return p;
    const double lat = m.captured(2).toInt() + m.captured(3).toInt() / 60.0 + m.captured(4).toInt() / 3600.0;
    const double lon = m.captured(6).toInt() + m.captured(7).toInt() / 60.0 + m.captured(8).toInt() / 3600.0;
    if (lat > 90 || lon > 180) return p;
    p.lat = m.captured(1) == "-" ? -lat : lat;
    p.lon = m.captured(5) == "-" ? -lon : lon;
    p.known = true;
    return p;
}

Place placeForZone(const QString& zoneId, const QString& tabFile) {
    QFile f(tabFile);
    if (zoneId.isEmpty() || f.size() > 512 * 1024 || !f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    const QByteArray id = zoneId.toUtf8();
    while (!f.atEnd()) {
        const QByteArray line = f.readLine(1024);
        if (line.startsWith('#')) continue;
        const QList<QByteArray> cols = line.trimmed().split('\t');
        if (cols.size() >= 3 && cols.at(2) == id) return parseIso6709(QString::fromLatin1(cols.at(1)));
    }
    return {};
}

// Algorithme de l'almanach nautique (précision de quelques minutes, largement suffisante ici)
static double sunUtcHour(const QDate& date, const Place& place, bool rising, int* polar) {
    constexpr double rad = std::numbers::pi / 180.0;
    const int n = date.dayOfYear();
    const double lngHour = place.lon / 15.0;
    const double t = n + ((rising ? 6.0 : 18.0) - lngHour) / 24.0;
    const double m = 0.9856 * t - 3.289;
    double l = m + 1.916 * std::sin(m * rad) + 0.020 * std::sin(2 * m * rad) + 282.634;
    l = std::fmod(l + 360.0, 360.0);
    double ra = std::atan(0.91764 * std::tan(l * rad)) / rad;
    ra = std::fmod(ra + 360.0, 360.0);
    ra += std::floor(l / 90.0) * 90.0 - std::floor(ra / 90.0) * 90.0;
    ra /= 15.0;
    const double sinDec = 0.39782 * std::sin(l * rad);
    const double cosDec = std::cos(std::asin(sinDec));
    const double cosH = (std::cos(90.833 * rad) - sinDec * std::sin(place.lat * rad)) / (cosDec * std::cos(place.lat * rad));
    if (cosH > 1) {
        *polar = -1;  // le soleil ne se lève pas
        return 0;
    }
    if (cosH < -1) {
        *polar = 1;  // le soleil ne se couche pas
        return 0;
    }
    double h = rising ? 360.0 - std::acos(cosH) / rad : std::acos(cosH) / rad;
    h /= 15.0;
    const double localMean = h + ra - 0.06571 * t - 6.622;
    return std::fmod(localMean - lngHour + 48.0, 24.0);
}

void sunTimes(const QDate& date, const Place& place, QTime* rise, QTime* set) {
    if (!place.known || !date.isValid()) {
        *rise = QTime(7, 0);
        *set = QTime(19, 0);
        return;
    }
    int polarRise = 0, polarSet = 0;
    const double ur = sunUtcHour(date, place, true, &polarRise);
    const double us = sunUtcHour(date, place, false, &polarSet);
    if (polarRise < 0 || polarSet < 0) {
        *rise = *set = QTime(0, 0);
        return;
    }
    if (polarRise > 0 || polarSet > 0) {
        *rise = QTime(0, 0);
        *set = QTime(23, 59);
        return;
    }
    auto local = [&date](double utcHour) {
        const QDateTime utc(date, QTime(0, 0), QTimeZone::utc());
        return utc.addSecs(qint64(utcHour * 3600.0)).toLocalTime().time();
    };
    *rise = local(ur);
    *set = local(us);
}

QString wallpaperForHour(int hour) {
    if (hour >= 6 && hour < 11) return QStringLiteral("Aurora");
    if (hour >= 11 && hour < 18) return QStringLiteral("NebulaLight");
    if (hour >= 18 && hour < 21) return QStringLiteral("Solar");
    return QStringLiteral("Abyss");
}

}  // namespace Daylight
