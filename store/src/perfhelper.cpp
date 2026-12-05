// Nébula OS — partie système des modes de performance (exécutée en root).
//
// Lancé par :
//   * nebula-perf, via pkexec (règle polkit org.nebula.perfmode : sans mot de passe en session active) ;
//   * nebula-perfmode.service au démarrage (« restore » : réapplique le dernier mode choisi).
//
// Sécurité : aucune commande shell. Seules les valeurs de /usr/share/nebula/perf-modes.json
// (fichier root) sont acceptées ; chaque écriture vise un chemin sysfs/procfs connu.
// Fiabilité : processeur et turbo forment une transaction (tout ou rien, retour arrière
// automatique) ; les autres réglages sont « au mieux » et chacun est restauré s'il échoue.
//
// Usage :
//   nebula-perfmode-helper apply <ultra-eco|eco|balanced|performance|quality>
//   nebula-perfmode-helper apply custom cpu=… turbo=on|off aspm=… gpu=… disk=… writeback=…
//   nebula-perfmode-helper restore
//   nebula-perfmode-helper capabilities
#include <QCoreApplication>
#include <QDateTime>
#include <QFileInfo>
#include <QJsonDocument>
#include <cstdio>

#include "perfcore.h"

using namespace perf;

static int out(const QJsonObject& payload, int code = 0) {
    const QByteArray data = QJsonDocument(payload).toJson(QJsonDocument::Compact) + '\n';
    std::fwrite(data.constData(), 1, size_t(data.size()), stdout);
    std::fflush(stdout);
    return code;
}

static int refused(const QString& text) { return out({{"ok", false}, {"error", text}}, 1); }

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QStringList args = app.arguments();
    args.removeFirst();
    // Racine de test : ignorée en root (pkexec et systemd ne la transmettent jamais).
    const QString root = rootPrefix(true);
    if (args.isEmpty()) return refused("Commande attendue : apply, restore ou capabilities.");
    const QString cmd = args.first();
    if (cmd == "capabilities") return out({{"ok", true}, {"capabilities", systemCapabilities(root)}});

    Database db;
    if (!db.load(root + "/usr/share/nebula/perf-modes.json"))
        return refused("Le fichier des modes de performance est illisible.");
    const QString stateFile = root + "/var/lib/nebula/perfmode.json";

    QString mode, error;
    QJsonObject system;
    if (cmd == "apply") {
        if (args.size() < 2) return refused("Mode attendu.");
        mode = args.at(1);
        if (mode == "custom") {
            const QJsonObject base = db.mode(db.customDef().value("base").toString("balanced")).value("system").toObject();
            if (!parseCustomSystem(args.mid(2), db.allowed(), base, &system, &error)) return refused(error);
        } else if (!db.mode(mode).isEmpty() && args.size() == 2) {
            if (!validateSystem(db.mode(mode).value("system").toObject(), db.allowed(), &system, &error))
                return refused(error);
        } else {
            return refused(QStringLiteral("Mode inconnu : « %1 ».").arg(mode.left(40)));
        }
    } else if (cmd == "restore") {
        if (!QFileInfo::exists(stateFile))
            return out({{"ok", true}, {"mode", QJsonValue()}, {"applied", QJsonArray()},
                        {"notes", QJsonArray{"Aucun mode choisi pour l'instant"}}});
        const QJsonObject state = loadJson(stateFile);
        mode = state.value("mode").toString();
        if (!validateSystem(state.value("system").toObject(), db.allowed(), &system, &error))
            return refused("Dernier mode enregistré illisible : mode actuel conservé.");
        if (mode != "custom" && db.mode(mode).isEmpty())
            return refused("Dernier mode enregistré inconnu : mode actuel conservé.");
    } else {
        return refused(QStringLiteral("Commande inconnue : « %1 ».").arg(cmd.left(40)));
    }

    const SystemResult res = applySystem(system, root);
    if (!res.ok) return refused(res.error);
    // lisible par tous (0644) : nebula-perf compare l'état avant de redemander l'autorisation
    if (!saveJson(stateFile, {{"mode", mode}, {"system", system}, {"time", QDateTime::currentSecsSinceEpoch()}}, true))
        return out({{"ok", true}, {"mode", mode}, {"system", system},
                    {"applied", QJsonArray::fromStringList(res.applied)},
                    {"notes", QJsonArray::fromStringList(res.notes + QStringList{"Mode non mémorisé pour le prochain démarrage"})}});
    return out({{"ok", true}, {"mode", mode}, {"system", system}, {"applied", QJsonArray::fromStringList(res.applied)},
                {"notes", QJsonArray::fromStringList(res.notes)}});
}
