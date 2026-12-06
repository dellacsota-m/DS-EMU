#pragma once
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QNetworkAccessManager;
class QQmlEngine;
class QJSEngine;

// Vérifie s'il existe une version plus récente publiée sur GitHub (Releases).
// Silencieux en cas d'échec (hors ligne, dépôt privé...).
class Updater : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY changed)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY changed)
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)

public:
    static Updater *instance();
    static Updater *create(QQmlEngine *, QJSEngine *);

    QString currentVersion() const;
    QString latestVersion() const { return m_latest; }
    bool updateAvailable() const { return m_available; }
    bool checking() const { return m_checking; }
    QString message() const { return m_message; }

    Q_INVOKABLE void check(bool silent = true);
    Q_INVOKABLE void openReleases();

signals:
    void changed();
    void updateFound(const QString &version);

private:
    Updater();
    QNetworkAccessManager *m_net = nullptr;
    QString m_latest, m_message, m_url;
    bool m_available = false, m_checking = false;
};
