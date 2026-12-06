// Plugin QML des widgets Nébula (org.nebula.widgets) : toute la logique est ici, en C++.
// Les widgets Plasma (QML) ne font qu'afficher ces propriétés.
//   - capteurs lus directement dans /sys et /proc (aucune commande externe) ;
//   - mode de performance lu dans ~/.config/nebula/perf.json, changé par « nebula-perf set ».
#pragma once
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class NebulaSensors : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString cpuText READ cpuText NOTIFY updated)
    Q_PROPERTY(QString gpuText READ gpuText NOTIFY updated)
    Q_PROPERTY(QString ramText READ ramText NOTIFY updated)
    Q_PROPERTY(int cpuLoad READ cpuLoad NOTIFY updated)
    Q_PROPERTY(int gpuLoad READ gpuLoad NOTIFY updated)
    Q_PROPERTY(int ramLoad READ ramLoad NOTIFY updated)
    Q_PROPERTY(bool hasGpu READ hasGpu NOTIFY updated)
    Q_PROPERTY(QString perfMode READ perfMode NOTIFY updated)
    Q_PROPERTY(QString perfModeName READ perfModeName NOTIFY updated)
    Q_PROPERTY(QString perfModeIcon READ perfModeIcon NOTIFY updated)
    Q_PROPERTY(QVariantList modes READ modes CONSTANT)
    Q_PROPERTY(int interval READ interval WRITE setInterval NOTIFY intervalChanged)

public:
    explicit NebulaSensors(QObject* parent = nullptr);

    QString cpuText() const;
    QString gpuText() const;
    QString ramText() const;
    int cpuLoad() const { return m_cpuLoad; }
    int gpuLoad() const { return m_gpuLoad; }
    int ramLoad() const { return m_ramLoad; }
    bool hasGpu() const { return m_gpuTemp > -100 || m_gpuLoad >= 0; }
    QString perfMode() const { return m_mode; }
    QString perfModeName() const;
    QString perfModeIcon() const;
    QVariantList modes() const;
    int interval() const { return m_timer.interval(); }
    void setInterval(int ms);

    Q_INVOKABLE void setPerfMode(const QString& id);
    Q_INVOKABLE void openStore();
    Q_INVOKABLE void refresh();  // relit les capteurs (appelé par le minuteur)

    // Racine du faux /sys pour les tests (vide = vrai système)
    static void setRootForTests(const QString& root);

signals:
    void updated();
    void intervalChanged();

private:
    QString m_mode;
    double m_cpuTemp = -1000, m_gpuTemp = -1000;
    int m_cpuLoad = -1, m_gpuLoad = -1, m_ramLoad = -1;
    quint64 m_lastIdle = 0, m_lastTotal = 0;
    QTimer m_timer;
};
