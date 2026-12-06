// Assistant « Venir de Windows » : copie des fichiers personnels depuis la partition Windows,
// ouverte en lecture seule (rien n'est jamais modifié côté Windows).
#pragma once
#include <QByteArray>
#include <QDialog>
#include <QList>
#include <QString>
#include <QStringList>
#include <atomic>
#include <functional>
#include <memory>

class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;

namespace Migration {

struct Volume {
    QString device, label, mountPoint;  // mountPoint vide = pas encore ouvert
    qint64 size = 0;
};
// Partitions NTFS d'après la sortie JSON de « lsblk -J -b -o PATH,FSTYPE,LABEL,SIZE,MOUNTPOINTS »
QList<Volume> parseVolumes(const QByteArray& lsblkJson);
// Comptes Windows d'une partition montée (dossier Users), sans Public, Default…
QStringList windowsUsers(const QString& mountRoot);

struct Item {
    QString id, label, source, dest;  // source : dossier (ou fichier) côté Windows ; dest : dossier Linux
    bool file = false;                // fond d'écran, favoris : un seul fichier converti ou copié
};
// Ce qui peut être copié pour ce compte (seulement ce qui existe)
QList<Item> items(const QString& userDir, const QString& home);

// Favoris Chrome / Edge (JSON « Bookmarks ») → fichier HTML importable dans Firefox. Vide si illisible.
QByteArray chromiumBookmarksToHtml(const QByteArray& json);

// Nom libre à côté d'un fichier existant : « photo (Windows).jpg », « photo (Windows 2).jpg »…
QString freeName(const QString& path);
// Taille d'un dossier (liens symboliques et raccourcis de dossier ignorés)
qint64 treeSize(const QString& path, const std::atomic_bool& cancel);
// Copie sans jamais écraser : un fichier existant différent est copié sous « nom (Windows).ext ».
// onBytes reçoit les octets copiés au fur et à mesure. Renvoie le nombre de fichiers copiés.
int copyTree(const QString& src, const QString& dst, const std::atomic_bool& cancel,
             const std::function<void(qint64)>& onBytes, QStringList* errors);

}  // namespace Migration

class MigrationDialog : public QDialog {
    Q_OBJECT
public:
    explicit MigrationDialog(bool demo, QWidget* parent = nullptr);
    ~MigrationDialog() override;

private:
    void scanVolumes();
    void openVolume();
    void showUsers(const QString& mountRoot);
    void showItems();
    void startCopy();

    bool m_demo;
    QStackedWidget* m_pages;
    QComboBox* m_volumes;
    QComboBox* m_users;
    QLabel* m_status;
    QLabel* m_itemsHint;
    QWidget* m_itemsBox;
    QList<QCheckBox*> m_checks;
    QList<Migration::Item> m_items;
    QProgressBar* m_progress;
    QLabel* m_progressText;
    QPushButton* m_next;
    QList<Migration::Volume> m_found;
    QString m_mountRoot;
    std::shared_ptr<std::atomic_bool> m_cancel;
};
