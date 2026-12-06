// nebula-i18n — dictionnaires de la traduction anglaise de Nébula OS (outil de développement et de CI).
//
//   nebula-i18n                  phrases du store sans traduction (une par ligne, en JSON)
//   nebula-i18n fichier.cpp      idem, pour un seul fichier
//   nebula-i18n --stats          nombre de phrases traduites / manquantes par fichier
//   nebula-i18n --merge f.json   ajoute les traductions du fichier f.json au dictionnaire (trié)
//   nebula-i18n --prune          retire du dictionnaire les phrases qui n'existent plus dans le code
//   nebula-i18n --cli …          mêmes commandes pour les outils en ligne de commande (cli-en.json)
//   nebula-i18n --cli --check    CI : chaque phrase T("…") / TQ("…") est traduite, les %s, %1, couleurs du
//                                terminal et fins de ligne sont conservés, et clitr.h relit le dictionnaire
//                                à l'identique (code de sortie 1 sinon)
//
// Store : le dictionnaire en.json associe la phrase française exacte (telle qu'à l'exécution) à sa
// traduction ; les phrases sont repérées dans les littéraux du code (heuristique wanted()).
// Outils (--cli) : phrases écrites T("…") / TQ("…"), plus les textes entiers de perfcore / perfhelper
// que nebula-perf traduit à l'affichage, et les noms des modes de perf-modes.json.
// Dossier store/ : NEBULA_I18N_ROOT, sinon celui des sources à la compilation.
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "clitr.h"

#ifndef NEBULA_STORE_DIR
#define NEBULA_STORE_DIR "."
#endif

namespace {

using RE = QRegularExpression;
using Dict = QMap<QString, QString>;

struct Item {
    QString file, text;
};

QString g_root;  // dossier store/

RE rx(const char* pattern, RE::PatternOptions o = RE::NoPatternOption) {
    RE r(QString::fromUtf8(pattern), o | RE::UseUnicodePropertiesOption);
    r.optimize();
    return r;
}

bool has(const RE& r, const QString& s) { return r.match(s).hasMatch(); }

void print(const QString& s, FILE* to = stdout) {
    const QByteArray u = s.toUtf8() + '\n';
    std::fwrite(u.constData(), 1, size_t(u.size()), to);
}

QByteArray readBytes(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QString readText(const QString& path) { return QString::fromUtf8(readBytes(path)); }

// ── chaînes JSON (même forme que l'ancien extract.py : UTF-8 brut, contrôles échappés) ─────────────
QByteArray jsonString(const QString& s) {
    const QByteArray u = s.toUtf8();
    QByteArray o;
    o.reserve(u.size() + 2);
    o += '"';
    for (const char c : u) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        case '\b': o += "\\b"; break;
        case '\f': o += "\\f"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) o += QByteArray("\\u00") + QByteArray::number(int(c), 16).rightJustified(2, '0');
            else o += c;
        }
    }
    return o + '"';
}

bool load(const QString& path, Dict& d) {
    d.clear();
    if (!QFile::exists(path)) return true;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(readBytes(path), &err);
    if (!doc.isObject()) {
        print(path + " : JSON invalide (" + err.errorString() + ")", stderr);
        return false;
    }
    const QJsonObject o = doc.object();
    for (auto it = o.begin(); it != o.end(); ++it) d.insert(it.key(), it.value().toString());
    return true;
}

// Trié par octets UTF-8 (= ordre des points de code), une entrée par ligne.
bool save(const QString& path, const Dict& d) {
    std::vector<std::pair<QByteArray, QByteArray>> rows;
    rows.reserve(size_t(d.size()));
    for (auto it = d.begin(); it != d.end(); ++it) rows.emplace_back(it.key().toUtf8(), it.value().toUtf8());
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        return std::lexicographical_compare(a.first.begin(), a.first.end(), b.first.begin(), b.first.end(),
                                            [](char x, char y) { return static_cast<unsigned char>(x) < static_cast<unsigned char>(y); });
    });
    QByteArray out = rows.empty() ? QByteArray("{}") : QByteArray("{\n");
    for (size_t i = 0; i < rows.size(); ++i) {
        out += jsonString(QString::fromUtf8(rows[i].first)) + ": " + jsonString(QString::fromUtf8(rows[i].second));
        out += i + 1 < rows.size() ? ",\n" : "\n}";
    }
    out += '\n';
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(out) != out.size()) {
        print(path + " : écriture impossible", stderr);
        return false;
    }
    return true;
}

// ── littéraux du code C++ ─────────────────────────────────────────────────────────────────────────
QString stripCode(QString code) {
    static const RE raw = rx(R"re(R"(\w*)\((.*?)\)\1")re", RE::DotMatchesEverythingOption);  // JSON, SVG…
    static const RE line = rx(R"(^\s*//.*$)", RE::MultilineOption);
    static const RE block = rx(R"(/\*.*?\*/)", RE::DotMatchesEverythingOption);
    code.replace(raw, QStringLiteral("\"\""));
    code.replace(line, QString());
    code.replace(block, QString());
    return code;
}

int hexValue(QChar h) {
    const char16_t u = h.unicode();
    return u >= '0' && u <= '9' ? u - '0' : u >= 'a' && u <= 'f' ? u - 'a' + 10 : u >= 'A' && u <= 'F' ? u - 'A' + 10 : -1;
}

// Échappements C++ → texte à l'exécution (octal \033 et hexadécimal \x1b compris).
QString unescape(const QString& s) {
    QString o;
    o.reserve(s.size());
    for (qsizetype i = 0; i < s.size(); ++i) {
        const QChar c = s[i];
        if (c != '\\' || i + 1 >= s.size()) {
            o += c;
            continue;
        }
        const QChar e = s[++i];
        if (e >= '0' && e <= '7') {
            int v = 0, n = 0;
            for (; n < 3 && i < s.size() && s[i] >= '0' && s[i] <= '7'; ++n, ++i) v = v * 8 + (s[i].unicode() - '0');
            --i;
            o += QChar(v);
        } else if (e == 'x' && i + 1 < s.size() && hexValue(s[i + 1]) >= 0) {
            int v = 0;
            for (int n = 0; n < 2 && i + 1 < s.size() && hexValue(s[i + 1]) >= 0; ++n) v = v * 16 + hexValue(s[++i]);
            o += QChar(v);
        } else {
            switch (e.unicode()) {
            case 'n': o += '\n'; break;
            case 't': o += '\t'; break;
            case 'r': o += '\r'; break;
            case 'a': o += '\a'; break;
            case 'b': o += '\b'; break;
            case 'f': o += '\f'; break;
            case 'v': o += '\v'; break;
            default: o += e;  // \" \\ \' \?
            }
        }
    }
    return o;
}

// Contenu d'un groupe de littéraux adjacents "a" "b" (déjà isolé par une expression).
QString groupText(const QString& group) {
    static const RE lit = rx(R"re("((?:[^"\\\n]|\\.)*)")re");
    QString body;
    for (auto it = lit.globalMatch(group); it.hasNext();) body += it.next().captured(1);
    return unescape(body);
}

// Tous les littéraux, avec concaténation des littéraux adjacents ("a" "b").
QStringList literals(const QString& raw) {
    static const RE lit = rx(R"re((?<![A-Za-z0-9_])(?:u8)?"((?:[^"\\\n]|\\.)*)")re");
    static const RE next = rx(R"re(\s*(?:u8)?"((?:[^"\\\n]|\\.)*)")re");
    const QString code = stripCode(raw);
    QStringList out;
    qsizetype pos = 0;
    for (;;) {
        const auto m = lit.match(code, pos);
        if (!m.hasMatch()) break;
        QString body = m.captured(1);
        qsizetype end = m.capturedEnd();
        for (;;) {
            const auto m2 = next.match(code, end, RE::NormalMatch, RE::AnchorAtOffsetMatchOption);
            if (!m2.hasMatch()) break;
            body += m2.captured(1);
            end = m2.capturedEnd();
        }
        out << unescape(body);
        pos = end;
    }
    return out;
}

const RE& texty() {
    static const RE r = rx("[A-Za-zÀ-ÿ]");
    return r;
}

// Texte d'interface (et non code, chemin, commande, clé…) — même heuristique que l'ancien extract.py.
bool wanted(const QString& s, const QString& fname) {
    static const RE french = rx(R"(([à-ÿÀ-ß]|\b(le|la|les|des|du|une|un|et|ou|pour|avec|sans|sur|dans|est|pas|vos|votre|vous|de|à)\b))",
                                RE::CaseInsensitiveOption);
    static const RE code = rx(R"([{};]\s*$|^\w+\s*\{|\bqlineargradient\b|rgba?\(|\bpx\b.*;)");
    static const RE ctrl = rx(R"([\x{00}-\x{08}\x{0b}-\x{1f}\x{7f}])");
    static const RE assign = rx(R"(^[\w.-]*=)");
    static const RE shell = rx(R"(2>|>/dev/null|&&|\|\||\$\{|\$\(|;\s*\w+\s+-)");
    static const RE option = rx(R"((^|\s)--?[a-z])");
    static const RE command = rx(R"(^(setsid|flatpak|fwupdmgr|fastfetch|if |pkexec|konsole|xdg-|kwriteconfig|qdbus|systemctl|sh ))");
    static const RE ident = rx(R"(\A[a-z0-9_.\-/:*]+\z)");
    static const RE words = rx(R"(\A[\w.\-+]+(\s[\w.\-+]+)*\z)");
    static const RE spaces = rx(R"(\s+)");
    static const QSet<QString> notText = {QStringLiteral("!<arch>\ndebian-binary"), QStringLiteral("Nebula"),
                                          QStringLiteral("Fusion"), QStringLiteral("Inter")};
    const QString t = s.trimmed();
    if (t.size() < 2 || !has(texty(), t) || notText.contains(t)) return false;
    for (const char* p : {"/", "http", "org.", "com.", "io.", "net.", "#", ".", "-", ":/", "Q", "nebula:", "%1|"})
        if (t.startsWith(QLatin1String(p))) return false;
    if (has(code, t)) return false;
    for (const char* p : {"^", "[^", "[Desktop", "=", "<"})
        if (t.startsWith(QLatin1String(p))) return false;
    // code, pas du texte : expressions régulières, commandes, clés=valeurs, fichiers de configuration
    if (t.contains('\\') || has(ctrl, t) || has(assign, t) || has(shell, t) || (has(option, t) && !has(french, t)) ||
        (t.contains('*') && !t.contains(' ')))
        return false;
    if (has(command, t) || has(ident, t)) return false;  // identifiants, clés, commandes
    if (has(words, t) && !has(french, t) && fname != QLatin1String("data.cpp")) {
        // mots sans indice de français (noms propres, options…) : seulement les tables de data.cpp
        const bool alpha = std::all_of(t.begin(), t.end(), [](QChar c) { return c.isLetter(); });
        if (alpha && t.size() > 4 && t == t.toUpper()) return false;  // variable d'environnement (LANGUAGE…)
        return t.front().isUpper() && (t.contains(' ') || (alpha && t.size() >= 3));
    }
    if (fname == QLatin1String("settingsindex.cpp") && t == t.toLower() && t.contains(' ') &&
        t.split(spaces, Qt::SkipEmptyParts).size() > 4)
        return false;  // mots-clés de recherche : complétés par des mots anglais, pas traduits
    return true;
}

QStringList perfModeTexts(std::initializer_list<const char*> keys) {
    const QString path = g_root + "/../livebuild/config/includes.chroot_after_packages/usr/share/nebula/perf-modes.json";
    const QJsonObject db = QJsonDocument::fromJson(readBytes(path)).object();
    QList<QJsonValue> modes;
    for (const QJsonValue& m : db.value("modes").toArray()) modes << m;
    modes << db.value("custom");
    QStringList out;
    for (const QJsonValue& m : modes)
        for (const char* k : keys)
            if (const QString s = m.toObject().value(QLatin1String(k)).toString(); !s.isEmpty()) out << s;
    return out;
}

class Collector {
public:
    void add(const QString& file, const QString& s) {
        if (!m_seen.contains(s)) {
            m_seen.insert(s);
            m_items.append({file, s});
        }
    }
    bool seen(const QString& s) const { return m_seen.contains(s); }
    QList<Item> items() const { return m_items; }

private:
    QSet<QString> m_seen;
    QList<Item> m_items;
};

QList<Item> collectGui() {
    // fichiers de l'interface graphique (les outils en ligne de commande ont leur propre dictionnaire)
    static const QStringList skip = {"nebulahelper.cpp", "nebulacli.cpp", "nebulasystem.cpp", "perfhelper.cpp", "perfcli.cpp",
                                     "deploy.cpp", "i18n.cpp", "icons.cpp", "daylight.cpp", "screencolors.cpp"};
    static const QStringList order = {"mainwindow.cpp", "widgets.cpp", "fx.cpp", "pages.cpp", "data.cpp", "backend.cpp",
                                      "library.cpp", "customize.cpp", "desktop.cpp", "theme.cpp", "perf.cpp", "perfcore.cpp",
                                      "hud.cpp", "quicksettings.cpp", "welcome.cpp", "migration.cpp", "deploydialog.cpp",
                                      "settingsindex.cpp", "main.cpp"};
    QStringList files;
    for (const QString& f : QDir(g_root + "/src").entryList({"*.cpp"}, QDir::Files))
        if (!skip.contains(f)) files << f;
    std::sort(files.begin(), files.end());
    std::stable_sort(files.begin(), files.end(), [](const QString& a, const QString& b) {
        auto rank = [](const QString& f) { const qsizetype i = order.indexOf(f); return i < 0 ? order.size() : i; };
        return rank(a) < rank(b);
    });
    Collector c;
    for (const QString& f : files) {
        QString code = readText(g_root + "/src/" + f);
        if (f == QLatin1String("main.cpp")) code = code.mid(std::max<qsizetype>(0, code.indexOf("int main(")));  // pas les auto-tests
        for (const QString& s : literals(code))
            if (!c.seen(s) && wanted(s, f)) c.add(f, s);
    }
    // modes de performance : noms et descriptions de perf-modes.json (traduits au chargement, perf.cpp)
    for (const QString& s : perfModeTexts({"name", "subtitle", "description"})) c.add("perf-modes.json", s);
    return c.items();
}

QList<Item> collectCli() {
    static const char* const group = R"re(((?:"(?:[^"\\\n]|\\.)*"\s*)+))re";
    static const RE call = rx((QByteArray(R"(\bTQ?\(\s*)") + group + R"(\))").constData());
    static const RE extra = rx((QByteArray(R"(\b(?:notes|applied)\s*<<\s*)") + group + R"(;|\brefused\(\s*)" + group +
                                R"(\)|QJsonArray\{\s*)" + group + R"(\}|\berror\s*=\s*QStringLiteral\(\s*)" + group +
                                R"(\)\s*;)").constData());  // erreurs fixes (sans .arg), affichées à travers TD()
    Collector c;
    auto add = [&](const QString& f, const QString& s) {
        if (has(texty(), s)) c.add(f, s);
    };
    for (const char* f : {"nebulahelper.cpp", "nebulasystem.cpp", "nebulacli.cpp", "perfcli.cpp"})
        for (auto it = call.globalMatch(stripCode(readText(g_root + "/src/" + f))); it.hasNext();)
            add(f, groupText(it.next().captured(1)));
    // textes entiers de perfcore / perfhelper, affichés par nebula-perf à travers TD()
    for (const char* f : {"perfcore.cpp", "perfhelper.cpp"}) {
        const QString code = stripCode(readText(g_root + "/src/" + f));
        for (auto it = extra.globalMatch(code); it.hasNext();) {
            const auto m = it.next();
            for (int g = 1; g <= 4; ++g)
                if (m.hasCaptured(g)) add(f, groupText(m.captured(g)));
        }
        if (QLatin1String(f) == QLatin1String("perfcore.cpp"))  // raisons du mode actif (targetMode)
            for (const char* r : {"manuel", "jeu", "batterie faible", "batterie", "secteur"})
                if (code.contains('"' + QString::fromUtf8(r) + '"')) add(f, QString::fromUtf8(r));
    }
    for (const QString& s : perfModeTexts({"name"})) add("perf-modes.json", s);  // affichés par nebula-perf
    return c.items();
}

// ── cohérence d'une traduction ────────────────────────────────────────────────────────────────────
// Mêmes %s / %1 (dans le même ordre pour printf, sauf arguments numérotés), mêmes couleurs du terminal,
// même fin de ligne, mêmes \1 (remplacements d'expressions régulières).
bool sameCodes(const QString& k, const QString& v) {
    static const RE spec = rx(R"(%(?:\d+\$)?[-+#0]*\d*(?:\.\d+)?(?:ll|l|z)?[diouxXeEfgGcsp%]|%\d+)");
    static const RE numbered = rx(R"(\$|\A%\d+\z)");
    static const RE color = rx(R"(\x{1b}\[[0-9;]*m)");
    auto all = [](const RE& r, const QString& s) {
        QStringList l;
        for (auto it = r.globalMatch(s); it.hasNext();) l << it.next().captured();
        return l;
    };
    QStringList a = all(spec, k), b = all(spec, v);
    if (std::any_of(a.begin(), a.end(), [](const QString& x) { return has(numbered, x); })) {
        a.sort();
        b.sort();
    }
    return a == b && all(color, k) == all(color, v) && k.endsWith('\n') == v.endsWith('\n') &&
           k.count(QLatin1String("\\1")) == v.count(QLatin1String("\\1")) && k.count('%') == v.count('%');
}

int check(const QList<Item>& items, const Dict& d, const QString& path) {
    int bad = 0;
    QSet<QString> used;
    for (const Item& i : items) {
        used.insert(i.text);
        if (!d.contains(i.text)) {
            print(i.file + " : sans traduction : " + QString::fromUtf8(jsonString(i.text)));
            ++bad;
        }
    }
    for (auto it = d.begin(); it != d.end(); ++it) {
        if (it.value().trimmed().isEmpty() || !sameCodes(it.key(), it.value())) {
            print("traduction incohérente (%, couleurs, fin de ligne ou \\1) : " + QString::fromUtf8(jsonString(it.key())));
            ++bad;
        }
        if (!used.contains(it.key())) print("inutilisée (nebula-i18n --cli --prune) : " + QString::fromUtf8(jsonString(it.key())));
    }
    // lecture par les outils eux-mêmes : clitr.h doit retrouver exactement les mêmes phrases
    const QByteArray raw = readBytes(path);
    const clitr::Dict cd(std::string(raw.constData(), size_t(raw.size())));
    if (cd.size() != size_t(d.size())) {
        print(QStringLiteral("clitr.h lit %1 phrase(s) au lieu de %2").arg(cd.size()).arg(d.size()));
        ++bad;
    }
    for (auto it = d.begin(); it != d.end(); ++it) {
        const QByteArray k = it.key().toUtf8();
        const char* f = cd.find(std::string_view(k.constData(), size_t(k.size())));
        if (!f || QString::fromUtf8(f) != it.value()) {
            print("relue autrement par clitr.h : " + QString::fromUtf8(jsonString(it.key())));
            ++bad;
        }
    }
    print(QStringLiteral("%1 : %2 phrase(s), %3 problème(s)").arg(QFileInfo(path).fileName()).arg(d.size()).arg(bad));
    return bad ? 1 : 0;
}

const char* const USAGE =
    "nebula-i18n [--cli] [fichier.cpp]   phrases sans traduction (JSON, une par ligne)\n"
    "nebula-i18n [--cli] --stats         traduites / manquantes par fichier\n"
    "nebula-i18n [--cli] --merge f.json  ajoute les traductions de f.json au dictionnaire\n"
    "nebula-i18n [--cli] --prune         retire les phrases qui n'existent plus dans le code\n"
    "nebula-i18n --cli --check           CI : dictionnaire des outils complet et cohérent\n"
    "--cli : outils en ligne de commande (i18n/cli-en.json) ; sinon le store (i18n/en.json)\n";

}  // namespace

int main(int argc, char** argv) {
    QStringList args;
    for (int i = 1; i < argc; ++i) args << QString::fromLocal8Bit(argv[i]);
    g_root = qEnvironmentVariable("NEBULA_I18N_ROOT", QStringLiteral(NEBULA_STORE_DIR));
    if (args.contains("-h") || args.contains("--help")) {
        std::fputs(USAGE, stdout);
        return 0;
    }
    const bool cli = !args.isEmpty() && args.first() == QLatin1String("--cli");
    if (cli) args.removeFirst();
    const QString path = g_root + (cli ? "/i18n/cli-en.json" : "/i18n/en.json");
    Dict d;
    if (!load(path, d)) return 2;

    if (args.size() >= 2 && args.first() == QLatin1String("--merge")) {
        Dict add;
        if (!QFile::exists(args[1]) || !load(args[1], add)) {
            print(args[1] + " : illisible", stderr);
            return 2;
        }
        for (auto it = add.begin(); it != add.end();) {
            if (it.value().trimmed().isEmpty() || !sameCodes(it.key(), it.value())) {
                print("ignoré (%N, %s, couleurs, fin de ligne ou \\1 différents, ou vide) : " + QString::fromUtf8(jsonString(it.key())));
                it = add.erase(it);
            } else {
                ++it;
            }
        }
        d.insert(add);
        if (!save(path, d)) return 2;
        print(QStringLiteral("%1 ajoutées, %2 au total").arg(add.size()).arg(d.size()));
        return 0;
    }

    const QList<Item> items = cli ? collectCli() : collectGui();
    if (args.contains("--check")) return check(items, d, path);
    if (args.contains("--prune")) {
        QSet<QString> keep;
        for (const Item& i : items) keep.insert(i.text);
        const qsizetype n = d.size();
        d.removeIf([&](const Dict::iterator& it) { return !keep.contains(it.key()); });
        if (!save(path, d)) return 2;
        print(QStringLiteral("%1 retirées").arg(n - d.size()));
        return 0;
    }
    if (args.contains("--stats")) {
        std::vector<std::pair<QString, std::pair<int, int>>> per;  // ordre de première apparition
        for (const Item& i : items) {
            auto it = std::find_if(per.begin(), per.end(), [&](const auto& p) { return p.first == i.file; });
            if (it == per.end()) it = per.insert(per.end(), {i.file, {0, 0}});
            (d.contains(i.text) ? it->second.first : it->second.second)++;
        }
        int ok = 0, miss = 0;
        for (const auto& [f, n] : per) {
            print(QStringLiteral("%1 %2 traduites %3 manquantes").arg(f, -20).arg(n.first, 5).arg(n.second, 5));
            ok += n.first;
            miss += n.second;
        }
        print(QStringLiteral("total %1 traduites, %2 manquantes").arg(ok).arg(miss));
        return 0;
    }
    const QString only = args.value(0);
    for (const Item& i : items)
        if (!d.contains(i.text) && (only.isEmpty() || i.file == only)) print(QString::fromUtf8(jsonString(i.text)));
    return 0;
}
