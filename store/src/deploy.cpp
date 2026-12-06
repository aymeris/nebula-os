#include "deploy.h"

#include <QFileInfo>
#include <QList>
#include <QRegularExpression>
#include <QStringList>

namespace Deploy {

bool validLogin(const QString& v) {
    static const QRegularExpression re("^[a-z_][a-z0-9_-]{0,31}$");
    static const QStringList reserved = {"root", "daemon", "bin", "sys", "nobody", "sddm", "invite", "nebula"};
    return re.match(v).hasMatch() && !reserved.contains(v);
}

bool validFullName(const QString& v) {
    if (v.trimmed().isEmpty() || v.size() > 64 || v != v.trimmed()) return false;
    for (const QChar ch : v)
        if (!(ch.isLetterOrNumber() || ch == ' ' || ch == '-' || ch == '\'' || ch == '.')) return false;
    return true;
}

bool validZone(const QString& v, const QString& zoneinfoRoot) {
    static const QRegularExpression re("^[A-Z][A-Za-z_]+(/[A-Z][A-Za-z0-9_+-]+){1,2}$");
    if (!re.match(v).hasMatch() || v.contains("..")) return false;
    return zoneinfoRoot.isEmpty() || QFileInfo(zoneinfoRoot + '/' + v).isFile();
}

QByteArray toConf(const Config& c) {
    return "# Nébula OS : déploiement sur plusieurs PC (créé par Nébula Store)\n"
           "full_name=" + c.fullName.toUtf8() + "\nlogin=" + c.login.toUtf8() +
           "\neditable=" + (c.editable ? "true" : "false") + "\nzone=" + c.zone.toUtf8() + '\n';
}

bool parseConf(const QByteArray& data, Config* out, QString* error, const QString& zoneinfoRoot) {
    const auto bad = [error](const QString& m) {
        if (error) *error = m;
        return false;
    };
    if (data.size() > 4096) return bad("deploy.conf trop gros");
    Config c;
    bool hasName = false, hasLogin = false, hasZone = false;
    for (const QByteArray& raw : data.split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.isEmpty() || line.startsWith('#')) continue;
        const int eq = line.indexOf('=');
        if (eq <= 0) return bad("ligne invalide : " + line.left(40));
        const QString key = line.left(eq).trimmed(), val = line.mid(eq + 1).trimmed();
        if (key == "full_name") {
            if (!validFullName(val)) return bad("nom du compte invalide");
            c.fullName = val;
            hasName = true;
        } else if (key == "login") {
            if (!validLogin(val)) return bad("identifiant invalide (minuscules, chiffres, - et _)");
            c.login = val;
            hasLogin = true;
        } else if (key == "editable") {
            if (val != "true" && val != "false") return bad("editable doit valoir true ou false");
            c.editable = val == "true";
        } else if (key == "zone") {
            if (!validZone(val, zoneinfoRoot)) return bad("fuseau horaire inconnu");
            c.zone = val;
            hasZone = true;
        } else {
            return bad("clé inconnue : " + key.left(40));
        }
    }
    if (!hasName || !hasLogin || !hasZone) return bad("deploy.conf incomplet (full_name, login, zone)");
    if (out) *out = c;
    return true;
}

QByteArray withUserPresets(const QByteArray& usersConf, const Config& c) {
    static const QRegularExpression presets("^presets\\s*:", QRegularExpression::MultilineOption);
    if (presets.match(QString::fromUtf8(usersConf)).hasMatch()) return {};
    const QByteArray ed = c.editable ? "true" : "false";
    QByteArray out = usersConf;
    if (!out.isEmpty() && !out.endsWith('\n')) out += '\n';
    // valeurs déjà validées : ni guillemet, ni barre oblique inverse, ni retour à la ligne
    out += "\n# Nébula OS : déploiement (clé nebula-deploy)\npresets:\n"
           "    fullName:\n        value: \"" + c.fullName.toUtf8() + "\"\n        editable: " + ed + "\n"
           "    loginName:\n        value: \"" + c.login.toUtf8() + "\"\n        editable: " + ed + "\n";
    return out;
}

QByteArray withZone(const QByteArray& localeConf, const Config& c) {
    const QString region = c.zone.section('/', 0, 0), zone = c.zone.section('/', 1);
    QList<QByteArray> lines = localeConf.split('\n');
    bool r = false, z = false;
    for (QByteArray& l : lines) {
        if (l.startsWith("region:")) {
            l = "region: \"" + region.toUtf8() + '"';
            r = true;
        } else if (l.startsWith("zone:")) {
            l = "zone: \"" + zone.toUtf8() + '"';
            z = true;
        }
    }
    while (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();
    if (!r) lines << "region: \"" + region.toUtf8() + '"';
    if (!z) lines << "zone: \"" + zone.toUtf8() + '"';
    return lines.join('\n') + '\n';
}

}  // namespace Deploy
