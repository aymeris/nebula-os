// Lever et coucher du soleil, calculés hors ligne : la position vient du fuseau horaire du PC
// (/usr/share/zoneinfo/zone1970.tab), aucune localisation n'est demandée ni envoyée.
#pragma once
#include <QDate>
#include <QString>
#include <QTime>

namespace Daylight {

struct Place {
    double lat = 0, lon = 0;
    bool known = false;
};

// Coordonnées d'un fuseau (« Europe/Paris ») lues dans zone1970.tab ; known = false si absent.
Place placeForZone(const QString& zoneId, const QString& tabFile = QStringLiteral("/usr/share/zoneinfo/zone1970.tab"));
// Coordonnées « ±DDMM±DDDMM » ou « ±DDMMSS±DDDMMSS » (format de zone1970.tab).
Place parseIso6709(const QString& text);
// Heures locales du lever et du coucher ; sans position connue : 7 h et 19 h.
// Nuit polaire : lever = coucher = minuit ; jour polaire : lever 0 h 00, coucher 23 h 59.
void sunTimes(const QDate& date, const Place& place, QTime* rise, QTime* set);
// Fond d'écran du moment de la journée (matin, journée, soir, nuit)
QString wallpaperForHour(int hour);

}  // namespace Daylight
