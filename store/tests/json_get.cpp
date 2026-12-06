// Valeur d'une clé d'un fichier JSON, écrite en JSON compact (tests de la CI, en C++ comme le reste) :
//   json-get fichier.json clé      →  true · 8000 · "oracle" · ["…","…"]
// Code de retour : 0, ou 1 si le fichier est illisible ou la clé absente.
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

int main(int argc, char** argv) {
    if (argc != 3) {
        std::fputs("usage : json-get <fichier.json> <clé>\n", stderr);
        return 2;
    }
    QFile f(QString::fromLocal8Bit(argv[1]));
    if (!f.open(QIODevice::ReadOnly)) return 1;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    const QString key = QString::fromUtf8(argv[2]);
    if (!o.contains(key)) return 1;
    // une valeur seule n'est pas un document JSON : on l'écrit dans un tableau, puis on retire les crochets
    QByteArray out = QJsonDocument(QJsonArray{o.value(key)}).toJson(QJsonDocument::Compact);
    out = out.mid(1, out.size() - 2);
    std::printf("%s\n", out.constData());
    return 0;
}
