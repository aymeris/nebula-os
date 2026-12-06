#include "i18n.h"

#include <QAbstractButton>
#include <QApplication>
#include <QEvent>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QSettings>

namespace I18n {
namespace {

QHash<QString, QString>& table() {
    static QHash<QString, QString> t;
    return t;
}
QString& current() {
    static QString lang = QStringLiteral("fr");
    return lang;
}

// Traduit le texte des widgets simples à leur première apparition (événement Polish).
class Filter : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() != QEvent::Polish || !o->isWidgetType()) return false;
        auto* w = static_cast<QWidget*>(o);
        const auto tr = [](const QString& s, auto set) {
            if (s.isEmpty()) return;
            const auto it = table().constFind(s);
            if (it != table().constEnd()) set(*it);
        };
        if (auto* l = qobject_cast<QLabel*>(w)) tr(l->text(), [l](const QString& v) { l->setText(v); });
        else if (auto* b = qobject_cast<QAbstractButton*>(w)) {
            QString t = b->text();
            t.replace(QLatin1String("&&"), QLatin1String("&"));
            tr(t, [b](QString v) { b->setText(v.replace('&', QLatin1String("&&"))); });
        } else if (auto* f = qobject_cast<QLineEdit*>(w))
            tr(f->placeholderText(), [f](const QString& v) { f->setPlaceholderText(v); });
        tr(w->toolTip(), [w](const QString& v) { w->setToolTip(v); });
        tr(w->accessibleName(), [w](const QString& v) { w->setAccessibleName(v); });
        if (w->isWindow()) tr(w->windowTitle(), [w](const QString& v) { w->setWindowTitle(v); });
        return false;
    }
};

QSettings prefs() { return QSettings(QStringLiteral("Nebula"), QStringLiteral("store")); }

}  // namespace

QString setting() {
    const QString v = prefs().value("language", "system").toString();
    return v == QLatin1String("fr") || v == QLatin1String("en") ? v : QStringLiteral("system");
}

void setSetting(const QString& lang) {
    prefs().setValue("language", lang == QLatin1String("fr") || lang == QLatin1String("en") ? lang : QStringLiteral("system"));
}

QString systemLanguage() {
    // Langue source : le français (aussi pour la locale « C » des conteneurs et des tests)
    const QLocale::Language l = QLocale::system().language();
    return l == QLocale::French || l == QLocale::C ? QStringLiteral("fr") : QStringLiteral("en");
}

QString active() { return current(); }

bool load(const QByteArray& json) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject o = doc.object();
    QHash<QString, QString> t;
    t.reserve(o.size());
    for (auto it = o.begin(); it != o.end(); ++it)
        if (it.value().isString() && !it.value().toString().isEmpty()) t.insert(it.key(), it.value().toString());
    table() = std::move(t);
    return true;
}

void init() {
    QString lang = qEnvironmentVariable("NEBULA_LANG");
    if (lang != QLatin1String("fr") && lang != QLatin1String("en")) {
        lang = setting();
        if (lang == QLatin1String("system")) lang = systemLanguage();
    }
    current() = lang;
    if (lang == QLatin1String("en")) {
        QFile f(QStringLiteral(":/i18n/en.json"));
        if (f.open(QIODevice::ReadOnly)) load(f.readAll());
    } else {
        table().clear();
    }
}

const QHash<QString, QString>& dict() { return table(); }

void installFilter() {
    if (current() == QLatin1String("en") && qApp) qApp->installEventFilter(new Filter(qApp));
}

}  // namespace I18n

QString L(const QString& fr) {
    if (I18n::dict().isEmpty()) return fr;
    const auto it = I18n::dict().constFind(fr);
    return it != I18n::dict().constEnd() ? *it : fr;
}
