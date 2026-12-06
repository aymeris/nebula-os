// « Préparer un déploiement » : écrit le dossier nebula-deploy sur une clé USB (voir deploy.h).
#pragma once
#include <QDialog>

class Backend;
class Desktop;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;

class DeployDialog : public QDialog {
public:
    DeployDialog(Backend* backend, Desktop* desktop, QWidget* parent = nullptr);

private:
    void create();

    Backend* m_backend;
    Desktop* m_desktop;
    QLineEdit* m_fullName;
    QLineEdit* m_login;
    QCheckBox* m_editable;
    QLineEdit* m_zone;
    QCheckBox* m_apps;
    QCheckBox* m_theme;
    QComboBox* m_volume;
    QLabel* m_status;
    bool m_loginTouched = false;
};

// Premier démarrage d'un PC déployé : propose d'installer les applications et le thème de la clé
// (copiés par nebula-system firstboot dans /var/lib/nebula/deploy). Une seule fois par compte.
void offerDeployImport(Backend* backend, Desktop* desktop, QWidget* parent,
                       const QString& dir = QStringLiteral("/var/lib/nebula/deploy"));
