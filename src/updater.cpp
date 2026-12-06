#include "updater.h"

#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlEngine>
#include <QUrl>
#include <QVersionNumber>

#ifndef GLASSDS_VERSION
#define GLASSDS_VERSION "0.0.0"
#endif

static const char *kRepo = "dellacsota-m/DS-EMU";

Updater *Updater::instance() {
    static Updater *u = new Updater;
    return u;
}
Updater *Updater::create(QQmlEngine *, QJSEngine *) {
    QQmlEngine::setObjectOwnership(instance(), QQmlEngine::CppOwnership);
    return instance();
}

Updater::Updater() {
    m_net = new QNetworkAccessManager(this);
    m_url = QStringLiteral("https://github.com/%1/releases/latest").arg(QLatin1String(kRepo));
}

QString Updater::currentVersion() const { return QStringLiteral(GLASSDS_VERSION); }

static QVersionNumber parseVersion(QString tag) {
    if (tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive)) tag.remove(0, 1);
    return QVersionNumber::fromString(tag);
}

void Updater::check(bool silent) {
    if (m_checking) return;
    QUrl url(qEnvironmentVariable("GLASSDS_UPDATE_URL",
                                  QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(QLatin1String(kRepo))));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("GlassDS/") + currentVersion());
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(8000);
    m_checking = true;
    if (!silent) m_message = QStringLiteral("Vérification en cours…");
    emit changed();

    QNetworkReply *reply = m_net->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, silent] {
        reply->deleteLater();
        m_checking = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError && status != 404) {
            if (!silent) m_message = QStringLiteral("Impossible de vérifier (pas de connexion ?).");
            emit changed();
            return;
        }
        if (status == 404) {
            if (!silent) m_message = QStringLiteral("Aucune version publiée trouvée (dépôt privé ou pas encore de « Release »).");
            emit changed();
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = o.value(QLatin1String("tag_name")).toString();
        if (tag.isEmpty()) {
            if (!silent) m_message = QStringLiteral("Réponse inattendue du serveur.");
            emit changed();
            return;
        }
        const QString html = o.value(QLatin1String("html_url")).toString();
        if (!html.isEmpty()) m_url = html;
        m_latest = tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive) ? tag.mid(1) : tag;
        const bool newer = parseVersion(tag) > parseVersion(currentVersion());
        const bool wasAvailable = m_available;
        m_available = newer;
        m_message = newer ? QStringLiteral("Nouvelle version disponible : %1 (vous avez la %2).").arg(m_latest, currentVersion())
                          : QStringLiteral("GlassDS est à jour (version %1).").arg(currentVersion());
        emit changed();
        if (newer && !wasAvailable) emit updateFound(m_latest);
    });
}

void Updater::openReleases() { QDesktopServices::openUrl(QUrl(m_url)); }
