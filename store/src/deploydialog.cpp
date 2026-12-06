#include "deploydialog.h"
#include "i18n.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QTimeZone>
#include <QVBoxLayout>

#include "backend.h"
#include "deploy.h"
#include "desktop.h"
#include "library.h"
#include "widgets.h"

namespace {

// « Élève Dupont » → « elevedupont » (identifiant proposé, modifiable)
QString loginFrom(const QString& name) {
    QString out;
    for (const QChar ch : name.normalized(QString::NormalizationForm_D).toLower())
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) out += ch;
    if (!out.isEmpty() && out.front().isDigit()) out.prepend('u');
    return out.left(32);
}

QString zoneinfoRoot() {
    return QDir(QStringLiteral("/usr/share/zoneinfo")).exists() ? QStringLiteral("/usr/share/zoneinfo") : QString();
}

bool writeAll(const QString& path, const QByteArray& data) {
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
}

}  // namespace

DeployDialog::DeployDialog(Backend* backend, Desktop* desktop, QWidget* parent)
    : QDialog(parent), m_backend(backend), m_desktop(desktop) {
    setWindowTitle(L("Préparer un déploiement"));
    setMinimumSize(600, 560);
    setStyleSheet("QDialog { background: #141629; } QLabel { color: #e6e8f5; }"
                  "QCheckBox { color: #e6e8f5; font-size: 14px; padding: 4px; }"
                  "QLineEdit, QComboBox { background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.18);"
                  " border-radius: 10px; padding: 8px 12px; color: white; font-size: 14px; }");
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(26, 22, 26, 20);
    v->setSpacing(10);
    v->addWidget(makeLabel(L("Préparer un déploiement"), "h2"));
    v->addWidget(makeLabel(L("Installez Nébula OS sur plusieurs PC à l'identique : branchez cette clé USB en même temps "
                           "que la clé d'installation. L'installateur proposera ce compte et ce fuseau horaire, puis, "
                           "au premier démarrage, Nébula Store proposera ces applications et ce thème."),
                           "small", true));

    v->addWidget(makeLabel(L("Compte proposé"), "h3"));
    m_fullName = new QLineEdit;
    m_fullName->setPlaceholderText(L("Nom affiché (ex. Élève)"));
    m_fullName->setMaxLength(64);
    m_login = new QLineEdit;
    m_login->setPlaceholderText(L("Identifiant (minuscules, ex. eleve)"));
    m_login->setMaxLength(32);
    v->addWidget(m_fullName);
    v->addWidget(m_login);
    m_editable = new QCheckBox(L("Modifiable pendant l'installation"));
    m_editable->setChecked(true);
    v->addWidget(m_editable);

    v->addWidget(makeLabel(L("Fuseau horaire"), "h3"));
    m_zone = new QLineEdit(QString::fromUtf8(QTimeZone::systemTimeZoneId()));
    if (!Deploy::validZone(m_zone->text(), zoneinfoRoot())) m_zone->setText("Europe/Paris");
    v->addWidget(m_zone);

    v->addWidget(makeLabel(L("Premier démarrage"), "h3"));
    m_apps = new QCheckBox(L("Mes applications (%1)").arg(backend->installed().size()));
    m_apps->setChecked(!backend->installed().isEmpty());
    m_apps->setEnabled(!backend->installed().isEmpty());
    m_theme = new QCheckBox(L("Mon apparence (thème, couleurs, fond d'écran)"));
    m_theme->setChecked(true);
    v->addWidget(m_apps);
    v->addWidget(m_theme);

    v->addWidget(makeLabel(L("Clé USB (FAT ou exFAT)"), "h3"));
    m_volume = new QComboBox;
    for (const QString& vol : Backend::usbVolumes()) m_volume->addItem(vol);
    v->addWidget(m_volume);
    m_status = makeLabel(m_volume->count() ? QString() : L("Branchez une clé USB, puis rouvrez cette fenêtre."),
                         "small", true);
    m_status->setStyleSheet("color: #fbbf24;");
    v->addWidget(m_status);
    v->addStretch(1);

    auto* buttons = new QHBoxLayout;
    QPushButton* close = makeButton("Fermer", "ghost");
    QPushButton* ok = makeButton(L("Créer sur la clé"), "primary", "usb");
    ok->setEnabled(m_volume->count() > 0);
    buttons->addWidget(close);
    buttons->addStretch(1);
    buttons->addWidget(ok);
    v->addLayout(buttons);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    connect(ok, &QPushButton::clicked, this, &DeployDialog::create);
    connect(m_fullName, &QLineEdit::textChanged, this, [this](const QString& t) {
        if (!m_loginTouched) m_login->setText(loginFrom(t));
    });
    connect(m_login, &QLineEdit::textEdited, this, [this] { m_loginTouched = true; });
}

void DeployDialog::create() {
    Deploy::Config c;
    c.fullName = m_fullName->text().trimmed();
    c.login = m_login->text().trimmed();
    c.editable = m_editable->isChecked();
    c.zone = m_zone->text().trimmed();
    if (!Deploy::validFullName(c.fullName)) {
        m_status->setText(L("Nom affiché : lettres, chiffres, espaces, - ' et . (64 caractères au plus)."));
        return;
    }
    if (!Deploy::validLogin(c.login)) {
        m_status->setText(L("Identifiant : minuscules sans accent, chiffres, - et _ ; pas « root » ni un nom système."));
        return;
    }
    if (!Deploy::validZone(c.zone, zoneinfoRoot())) {
        m_status->setText(L("Fuseau horaire inconnu (forme Région/Ville, ex. Europe/Paris)."));
        return;
    }
    const QString vol = m_volume->currentText();
    if (!Backend::usbVolumes().contains(vol)) {
        m_status->setText(L("La clé USB n'est plus branchée."));
        return;
    }
    const QString dir = vol + '/' + Deploy::kDir;
    if (m_backend->demo()) {
        m_status->setText(L("Mode démo : rien n'est écrit sur la clé."));
        return;
    }
    QString err;
    bool ok = QDir().mkpath(dir) && writeAll(dir + "/deploy.conf", Deploy::toConf(c));
    QFile::remove(dir + "/apps.nebula-apps");
    QFile::remove(dir + "/theme.nebula-theme");
    if (ok && m_apps->isChecked()) ok = Library::exportApps(dir + "/apps.nebula-apps", m_backend->installed(), &err);
    if (ok && m_theme->isChecked()) ok = m_desktop->exportTo(dir + "/theme.nebula-theme");
    if (!ok) {
        m_status->setText(L("Écriture impossible sur la clé") + (err.isEmpty() ? QString() : " : " + err));
        return;
    }
    m_status->setStyleSheet("color: #34d399;");
    m_status->setText(L("Clé prête ✓ Branchez-la avec la clé d'installation sur chaque PC."));
}

void offerDeployImport(Backend* backend, Desktop* desktop, QWidget* parent, const QString& dir) {
    QSettings s("Nebula", "store");
    if (s.value("deployDone", false).toBool()) return;
    const QString appsFile = dir + "/apps.nebula-apps", themeFile = dir + "/theme.nebula-theme";
    const bool hasTheme = QFileInfo(themeFile).isFile();
    QString err;
    QMap<QString, QString> todo;
    if (QFileInfo(appsFile).isFile()) todo = Library::importApps(appsFile, &err);
    for (auto it = todo.begin(); it != todo.end();)
        it = backend->state(it.key()) == QLatin1String("available") ? std::next(it) : todo.erase(it);
    if (todo.isEmpty() && !hasTheme) return;
    QStringList what;
    if (!todo.isEmpty()) what << L("installer %1 application(s) depuis Flathub").arg(todo.size());
    if (hasTheme) what << L("appliquer l'apparence choisie");
    s.setValue("deployDone", true);  // une seule proposition, même si on refuse
    if (!askConfirm(parent, "Déploiement",
                    L("Ce PC a été installé avec une clé de déploiement.\n\nVoulez-vous ") + what.join(" et ") + " ?",
                    "Appliquer"))
        return;
    for (auto it = todo.cbegin(); it != todo.cend(); ++it) backend->install(it.key(), it.value());
    if (hasTheme) desktop->importFrom(themeFile);
}
