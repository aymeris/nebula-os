#include "migration.h"
#include "i18n.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QThreadPool>
#include <QVBoxLayout>

#include "library.h"
#include "widgets.h"
#include "session.h"

namespace Migration {

QList<Volume> parseVolumes(const QByteArray& lsblkJson) {
    QList<Volume> out;
    static const QRegularExpression devOk("^/dev/[a-zA-Z0-9/_-]{1,64}$");
    std::function<void(const QJsonArray&)> walk = [&](const QJsonArray& arr) {
        for (const QJsonValue& v : arr) {
            const QJsonObject o = v.toObject();
            const QString fs = o.value("fstype").toString();
            const QString dev = o.value("path").toString();
            if ((fs == QLatin1String("ntfs") || fs == QLatin1String("ntfs3")) && devOk.match(dev).hasMatch()) {
                Volume vol;
                vol.device = dev;
                vol.label = o.value("label").toString().left(64);
                vol.size = o.value("size").toVariant().toLongLong();
                for (const QJsonValue& m : o.value("mountpoints").toArray())
                    if (m.isString() && m.toString().startsWith('/')) vol.mountPoint = m.toString();
                // petites partitions de récupération Windows : inutiles ici
                if (vol.size == 0 || vol.size > 2LL * 1024 * 1024 * 1024) out.append(vol);
            }
            walk(o.value("children").toArray());
        }
    };
    walk(QJsonDocument::fromJson(lsblkJson).object().value("blockdevices").toArray());
    return out;
}

QStringList windowsUsers(const QString& mountRoot) {
    static const QStringList skip = {"public", "default", "default user", "all users", "defaultapppool", "wdagutilityaccount"};
    QStringList out;
    const QDir users(mountRoot + "/Users");
    for (const QFileInfo& fi : users.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks, QDir::Name)) {
        if (skip.contains(fi.fileName().toLower())) continue;
        if (QFileInfo::exists(fi.filePath() + "/NTUSER.DAT") || QFileInfo::exists(fi.filePath() + "/Desktop") ||
            QFileInfo::exists(fi.filePath() + "/Documents"))
            out << fi.fileName();
    }
    return out;
}

QList<Item> items(const QString& userDir, const QString& home) {
    const auto loc = [&](QStandardPaths::StandardLocation l, const QString& fallback) {
        const QString p = QStandardPaths::writableLocation(l);
        return p.isEmpty() || p == home ? home + '/' + fallback : p;
    };
    QList<Item> all = {
        {"documents", "Documents", userDir + "/Documents", loc(QStandardPaths::DocumentsLocation, "Documents")},
        {"pictures", "Images", userDir + "/Pictures", loc(QStandardPaths::PicturesLocation, "Images")},
        {"music", "Musique", userDir + "/Music", loc(QStandardPaths::MusicLocation, "Musique")},
        {"videos", "Vidéos", userDir + "/Videos", loc(QStandardPaths::MoviesLocation, "Vidéos")},
        {"desktop", "Bureau", userDir + "/Desktop", loc(QStandardPaths::DesktopLocation, "Bureau")},
        {"downloads", "Téléchargements", userDir + "/Downloads", loc(QStandardPaths::DownloadLocation, "Téléchargements")},
    };
    const QString docs = all.first().dest;
    for (const auto& [id, label, rel] :
         {std::tuple{"chrome", L("Favoris de Google Chrome"), L("AppData/Local/Google/Chrome/User Data/Default/Bookmarks")},
          std::tuple{"edge", L("Favoris de Microsoft Edge"), L("AppData/Local/Microsoft/Edge/User Data/Default/Bookmarks")}})
        all.append({id, label, userDir + '/' + rel, docs + "/Favoris " + QString(label).section(' ', -1) + ".html", true});
    all.append({"wallpaper", L("Fond d'écran"), userDir + "/AppData/Roaming/Microsoft/Windows/Themes/TranscodedWallpaper",
                loc(QStandardPaths::PicturesLocation, "Images") + "/Fond d'écran Windows.jpg", true});
    QList<Item> out;
    for (const Item& it : all) {
        const QFileInfo fi(it.source);
        if (fi.exists() && !fi.isSymLink() && (it.file ? fi.isFile() : fi.isDir())) out.append(it);
    }
    return out;
}

static QString esc(const QString& s) { return s.toHtmlEscaped(); }

QByteArray chromiumBookmarksToHtml(const QByteArray& json) {
    const QJsonObject roots = QJsonDocument::fromJson(json).object().value("roots").toObject();
    if (roots.isEmpty()) return {};
    int count = 0;
    std::function<void(const QJsonObject&, QString&, int)> node = [&](const QJsonObject& o, QString& out, int depth) {
        if (depth > 32 || count > 100000) return;
        const QString indent(depth * 4, ' ');
        if (o.value("type").toString() == QLatin1String("url")) {
            const QString url = o.value("url").toString();
            if (!url.startsWith("http://") && !url.startsWith("https://")) return;  // ni javascript:, ni file:
            out += indent + L("<DT><A HREF=\"") + esc(url) + "\">" + esc(o.value("name").toString()) + "</A>\n";
            ++count;
        } else if (o.value("type").toString() == QLatin1String("folder")) {
            out += indent + "<DT><H3>" + esc(o.value("name").toString()) + "</H3>\n" + indent + "<DL><p>\n";
            for (const QJsonValue& c : o.value("children").toArray()) node(c.toObject(), out, depth + 1);
            out += indent + "</DL><p>\n";
        }
    };
    QString body;
    for (const char* key : {"bookmark_bar", "other", "synced"})
        if (roots.contains(QLatin1String(key))) node(roots.value(QLatin1String(key)).toObject(), body, 1);
    if (count == 0) return {};
    return (L("<!DOCTYPE NETSCAPE-Bookmark-file-1>\n<META HTTP-EQUIV=\"Content-Type\" CONTENT=\"text/html; charset=UTF-8\">\n"
            "<TITLE>Favoris</TITLE>\n<H1>Favoris importés de Windows</H1>\n<DL><p>\n") +
            body + "</DL><p>\n")
        .toUtf8();
}

qint64 treeSize(const QString& path, const std::atomic_bool& cancel) {
    const QFileInfo root(path);
    if (root.isSymLink()) return 0;
    if (root.isFile()) return root.size();
    qint64 total = 0;
    QDirIterator it(path, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext() && !cancel) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

// « photo.jpg » → « photo (Windows).jpg », puis « photo (Windows 2).jpg »…
static QString nthName(const QString& path, int i) {
    const QFileInfo fi(path);
    const QString suffix = fi.suffix().isEmpty() ? QString() : '.' + fi.suffix();
    return fi.dir().filePath(fi.completeBaseName() +
                             (i == 1 ? " (Windows)" : L(" (Windows %1)").arg(i)) + suffix);
}

QString freeName(const QString& path) {
    for (int i = 1; i < 1000; ++i)
        if (const QString cand = nthName(path, i); !QFileInfo::exists(cand)) return cand;
    return {};
}

static bool copyFile(const QString& from, const QString& to, const std::atomic_bool& cancel,
                     const std::function<void(qint64)>& onBytes) {
    QFile in(from), out(to);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return false;
    QByteArray buf;
    while (!in.atEnd()) {
        if (cancel) {
            out.remove();
            return false;
        }
        buf = in.read(1 << 20);
        if (buf.isEmpty() && in.error() != QFile::NoError) break;
        if (out.write(buf) != buf.size()) {
            out.remove();
            return false;
        }
        onBytes(buf.size());
    }
    out.close();
    out.setFileTime(QFileInfo(from).lastModified(), QFileDevice::FileModificationTime);
    return true;
}

int copyTree(const QString& src, const QString& dst, const std::atomic_bool& cancel,
             const std::function<void(qint64)>& onBytes, QStringList* errors) {
    int copied = 0;
    const QFileInfo root(src);
    if (root.isSymLink() || !root.exists()) return 0;
    const auto one = [&](const QFileInfo& f, const QString& target) {
        QDir().mkpath(QFileInfo(target).absolutePath());
        // nom existant de même taille = déjà copié (assistant relancé) : rien à faire ;
        // sinon premier nom libre parmi « nom », « nom (Windows) », « nom (Windows 2) »…
        QString to = target;
        for (int i = 1; !to.isEmpty() && QFileInfo::exists(to); ++i) {
            if (QFileInfo(to).size() == f.size()) {
                onBytes(f.size());
                return;
            }
            to = i < 1000 ? nthName(target, i) : QString();
        }
        if (!to.isEmpty() && copyFile(f.filePath(), to, cancel, onBytes)) ++copied;
        else if (!cancel && errors && errors->size() < 50) errors->append(f.filePath());
    };
    if (root.isFile()) {
        one(root, dst);
        return copied;
    }
    QDirIterator it(src, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    const QDir base(src);
    while (it.hasNext() && !cancel) {
        it.next();
        const QFileInfo f = it.fileInfo();
        const QString rel = base.relativeFilePath(f.filePath());
        // fichiers système de Windows sans intérêt sous Linux
        const QString name = f.fileName().toLower();
        if (name == QLatin1String("desktop.ini") || name == QLatin1String("thumbs.db") || rel.startsWith("..")) continue;
        one(f, dst + '/' + rel);
    }
    return copied;
}

}  // namespace Migration

// ── fenêtre ─────────────────────────────────────────────────────────
MigrationDialog::MigrationDialog(bool demo, QWidget* parent)
    : QDialog(parent), m_demo(demo), m_cancel(std::make_shared<std::atomic_bool>(false)) {
    setWindowTitle(L("Venir de Windows"));
    setMinimumSize(620, 520);
    setStyleSheet("QDialog { background: #141629; } QLabel { color: #e6e8f5; }"
                  "QCheckBox { color: #e6e8f5; font-size: 14px; padding: 4px; }"
                  "QComboBox { background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.18);"
                  " border-radius: 10px; padding: 8px 12px; color: white; font-size: 14px; }"
                  "QProgressBar { background: rgba(255,255,255,0.08); border: none; border-radius: 6px; height: 12px; }"
                  "QProgressBar::chunk { border-radius: 6px; background: qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                  " stop:0 #8b5cf6, stop:1 #22d3ee); }");
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(26, 22, 26, 20);
    v->setSpacing(12);
    v->addWidget(makeLabel(L("Venir de Windows"), "h2"));
    v->addWidget(makeLabel(L("Copiez vos fichiers depuis Windows. La partition Windows est ouverte en lecture seule : "
                           "rien n'y est modifié ni supprimé."),
                           "small", true));
    m_pages = new QStackedWidget;
    v->addWidget(m_pages, 1);

    // 1. partition
    auto* p1 = new QWidget;
    auto* l1 = new QVBoxLayout(p1);
    l1->setContentsMargins(0, 8, 0, 0);
    l1->addWidget(makeLabel(L("Partition Windows"), "h3"));
    m_volumes = new QComboBox;
    l1->addWidget(m_volumes);
    l1->addStretch(1);
    m_pages->addWidget(p1);

    // 2. compte et éléments
    auto* p2 = new QWidget;
    auto* l2 = new QVBoxLayout(p2);
    l2->setContentsMargins(0, 8, 0, 0);
    l2->addWidget(makeLabel(L("Compte Windows"), "h3"));
    m_users = new QComboBox;
    l2->addWidget(m_users);
    l2->addSpacing(8);
    l2->addWidget(makeLabel(L("À copier"), "h3"));
    m_itemsBox = new QWidget;
    new QVBoxLayout(m_itemsBox);
    m_itemsBox->layout()->setContentsMargins(0, 0, 0, 0);
    l2->addWidget(m_itemsBox);
    m_itemsHint = makeLabel(QString(), "small", true);
    l2->addWidget(m_itemsHint);
    l2->addStretch(1);
    m_pages->addWidget(p2);

    // 3. copie
    auto* p3 = new QWidget;
    auto* l3 = new QVBoxLayout(p3);
    l3->setContentsMargins(0, 8, 0, 0);
    l3->addWidget(makeLabel(L("Copie en cours"), "h3"));
    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 1000);
    l3->addWidget(m_progress);
    m_progressText = makeLabel(QString(), "small", true);
    l3->addWidget(m_progressText);
    l3->addStretch(1);
    m_pages->addWidget(p3);

    m_status = makeLabel(QString(), "small", true);
    m_status->setStyleSheet("color: #fbbf24;");
    v->addWidget(m_status);
    auto* buttons = new QHBoxLayout;
    QPushButton* close = makeButton("Fermer", "ghost");
    m_next = makeButton("Ouvrir", "primary", "arrow-right");
    buttons->addWidget(close);
    buttons->addStretch(1);
    buttons->addWidget(m_next);
    v->addLayout(buttons);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_users, &QComboBox::currentIndexChanged, this, [this] { showItems(); });
    connect(m_next, &QPushButton::clicked, this, [this] {
        if (m_pages->currentIndex() == 0) openVolume();
        else if (m_pages->currentIndex() == 1) startCopy();
        else accept();
    });
    scanVolumes();
}

MigrationDialog::~MigrationDialog() { *m_cancel = true; }

void MigrationDialog::scanVolumes() {
    m_volumes->clear();
    if (m_demo) {
        m_found = {{"/dev/nvme0n1p3", "Windows", QString(), 476LL * 1000 * 1000 * 1000}};
    } else {
        QProcess p;
        p.start("lsblk", {"-J", "-b", "-o", "PATH,FSTYPE,LABEL,SIZE,MOUNTPOINTS"});
        p.waitForFinished(5000);
        m_found = Migration::parseVolumes(p.readAllStandardOutput());
    }
    for (const Migration::Volume& vol : std::as_const(m_found))
        m_volumes->addItem(QStringLiteral("%1 — %2 (%3)")
                               .arg(vol.label.isEmpty() ? "Windows" : vol.label,
                                    Library::humanSize(vol.size), vol.device));
    if (m_found.isEmpty()) {
        m_status->setText(L("Aucune partition Windows trouvée sur ce PC. Pour copier depuis un autre PC, "
                          "branchez son disque (ou une clé USB) puis rouvrez l'assistant."));
        m_next->setEnabled(false);
    }
}

void MigrationDialog::openVolume() {
    const int i = m_volumes->currentIndex();
    if (i < 0 || i >= m_found.size()) return;
    const Migration::Volume vol = m_found.at(i);
    m_status->clear();
    if (m_demo) {
        m_users->clear();
        m_users->addItem("Marie");
        m_pages->setCurrentIndex(1);
        m_next->setText("Copier");
        showItems();
        return;
    }
    if (!vol.mountPoint.isEmpty()) {
        showUsers(vol.mountPoint);
        return;
    }
    // udisks : montage en lecture seule, mot de passe demandé si le disque est interne
    m_next->setEnabled(false);
    m_status->setText(L("Ouverture de la partition (lecture seule)…"));
    auto* p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code) {
        p->deleteLater();
        m_next->setEnabled(true);
        const QString out = QString::fromUtf8(p->readAllStandardOutput());
        static const QRegularExpression at(" at (/\\S.*?)\\.?$");
        const auto m = at.match(out.trimmed());
        if (code != 0 || !m.hasMatch()) {
            m_status->setText(L("Impossible d'ouvrir la partition. Si Windows utilise le « démarrage rapide » ou la mise "
                              "en veille prolongée, redémarrez Windows avec Maj + Redémarrer, puis réessayez."));
            return;
        }
        showUsers(m.captured(1));
    });
    p->start("udisksctl", {"mount", "-b", vol.device, "-o", "ro"});
}

void MigrationDialog::showUsers(const QString& mountRoot) {
    m_mountRoot = mountRoot;
    const QStringList users = Migration::windowsUsers(mountRoot);
    if (users.isEmpty()) {
        m_status->setText(L("Cette partition ne contient pas de dossier « Users » de Windows."));
        return;
    }
    m_users->blockSignals(true);
    m_users->clear();
    m_users->addItems(users);
    m_users->blockSignals(false);
    m_pages->setCurrentIndex(1);
    m_next->setText("Copier");
    showItems();
}

void MigrationDialog::showItems() {
    clearLayout(m_itemsBox->layout());
    m_checks.clear();
    if (m_demo) {
        const QString home = QDir::homePath();
        m_items = {{"documents", "Documents", {}, home + "/Documents"}, {"pictures", "Images", {}, home + "/Images"},
                   {"music", "Musique", {}, home + "/Musique"},          {"desktop", "Bureau", {}, home + "/Bureau"},
                   {"chrome", L("Favoris de Google Chrome"), {}, {}, true}, {"wallpaper", L("Fond d'écran"), {}, {}, true}};
    } else {
        m_items = Migration::items(m_mountRoot + "/Users/" + m_users->currentText(), QDir::homePath());
    }
    for (const Migration::Item& it : std::as_const(m_items)) {
        auto* cb = new QCheckBox(it.label);
        cb->setChecked(true);
        cb->setAccessibleName(it.label);
        m_itemsBox->layout()->addWidget(cb);
        m_checks << cb;
        if (m_demo || it.file) continue;
        // taille calculée en arrière-plan
        QPointer<QCheckBox> guard(cb);
        const QString src = it.source, label = it.label;
        const auto cancel = m_cancel;
        QThreadPool::globalInstance()->start([guard, src, label, cancel] {
            const qint64 size = Migration::treeSize(src, *cancel);
            QMetaObject::invokeMethod(qApp, [guard, label, size] {
                if (guard) guard->setText(QStringLiteral("%1 — %2").arg(label, Library::humanSize(size)));
            });
        });
    }
    m_itemsHint->setText(m_items.isEmpty() ? L("Rien à copier pour ce compte.")
                                           : L("Les fichiers déjà présents ne sont jamais écrasés : en cas de doublon, "
                                             "la copie s'appelle « nom (Windows) ». Les favoris deviennent un fichier "
                                             "HTML à importer dans Firefox (Marque-pages › Importer)."));
    m_next->setEnabled(!m_items.isEmpty());
}

void MigrationDialog::startCopy() {
    QList<Migration::Item> chosen;
    for (int i = 0; i < m_checks.size(); ++i)
        if (m_checks.at(i)->isChecked()) chosen << m_items.at(i);
    if (chosen.isEmpty()) return;
    m_pages->setCurrentIndex(2);
    m_next->setEnabled(false);
    m_status->clear();
    if (m_demo) {
        m_progress->setValue(1000);
        m_progressText->setText(L("Mode démo : aucune copie."));
        m_next->setText("Terminer");
        m_next->setEnabled(true);
        return;
    }
    QPointer<MigrationDialog> self(this);
    const auto cancel = m_cancel;
    QThreadPool::globalInstance()->start([self, chosen, cancel] {
        qint64 total = 0, done = 0;
        for (const Migration::Item& it : chosen) total += Migration::treeSize(it.source, *cancel);
        int files = 0;
        QStringList errors;
        qint64 lastShown = 0;
        for (const Migration::Item& it : chosen) {
            if (*cancel) break;
            const auto onBytes = [&](qint64 n) {
                done += n;
                if (done - lastShown < (8 << 20) && done < total) return;
                lastShown = done;
                const int permille = total > 0 ? int(done * 1000 / total) : 1000;
                const QString text = L("%1 — %2 sur %3").arg(it.label, Library::humanSize(done), Library::humanSize(total));
                QMetaObject::invokeMethod(qApp, [self, permille, text] {
                    if (!self) return;
                    self->m_progress->setValue(permille);
                    self->m_progressText->setText(text);
                });
            };
            if (it.id == QLatin1String("chrome") || it.id == QLatin1String("edge")) {
                QFile f(it.source);
                const QByteArray html = f.size() < 64 * 1024 * 1024 && f.open(QIODevice::ReadOnly)
                                            ? Migration::chromiumBookmarksToHtml(f.readAll())
                                            : QByteArray();
                QDir().mkpath(QFileInfo(it.dest).absolutePath());
                QFile out(QFileInfo::exists(it.dest) ? Migration::freeName(it.dest) : it.dest);
                if (!html.isEmpty() && out.open(QIODevice::WriteOnly | QIODevice::NewOnly) && out.write(html) == html.size()) ++files;
                onBytes(QFileInfo(it.source).size());
                continue;
            }
            files += Migration::copyTree(it.source, it.dest, *cancel, onBytes, &errors);
            if (it.id == QLatin1String("wallpaper") && QFileInfo::exists(it.dest)) {
                // Hyprland : Caelestia, swww ou hyprpaper ; Plasma : son outil officiel
                const QStringList hypr = session::hyprWallpaper(it.dest);
                if (!hypr.isEmpty()) session::launch(hypr);
                else QProcess::startDetached("plasma-apply-wallpaperimage", {it.dest});
            }
        }
        QMetaObject::invokeMethod(qApp, [self, files, errors, cancelled = bool(*cancel)] {
            if (!self) return;
            self->m_progress->setValue(1000);
            self->m_progressText->setText(
                cancelled ? L("Copie interrompue (%1 fichier(s) copié(s)).").arg(files)
                          : L("Terminé : %1 fichier(s) copié(s).").arg(files) +
                                (errors.isEmpty() ? QString()
                                                  : L(" %1 fichier(s) illisible(s), ignoré(s).").arg(errors.size())));
            self->m_next->setText("Terminer");
            self->m_next->setIcon(QIcon());
            self->m_next->setEnabled(true);
        });
    });
}
