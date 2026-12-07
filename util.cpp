#include "util.h"

#include <QNetworkRequest>
#include <QStringList>

#include "config.h"
#include "style.h"

bool isVideoUrl(const QUrl &url) {
    const QString path = url.path().toLower();
    return path.endsWith(".mp4") || path.endsWith(".webm") ||
           path.endsWith(".mov") || path.endsWith(".mkv") ||
           path.endsWith(".avi") || path.endsWith(".m4v") ||
           path.endsWith(".ogv");
}

QString buildTags(const QString &raw) {
    if (!SAFE_ONLY) return raw.simplified();

    QStringList parts;
    for (const QString &t : raw.split(' ', Qt::SkipEmptyParts)) {
        if (!t.contains("rating:", Qt::CaseInsensitive)) parts << t;
    }
    parts << "rating:safe";
    return parts.join(' ');
}

void applyBrowserHeaders(QNetworkRequest &req) {
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
                  "(KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
}

void applyE621UserAgent(QNetworkRequest &req) {
    const QString user = Config::instance().e621User;
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QString("MediaFinder/1.0 (by %1 on e621)")
                      .arg(user.isEmpty() ? QStringLiteral("anonymous") : user));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
}

void applyE621ApiHeaders(QNetworkRequest &req) {
    applyE621UserAgent(req);

    // Credentials are optional: e621 browsing works anonymously.
    const Config &cfg = Config::instance();
    if (!cfg.e621User.isEmpty() && !cfg.e621ApiKey.isEmpty()) {
        const QByteArray credentials = (cfg.e621User + ":" + cfg.e621ApiKey).toUtf8().toBase64();
        req.setRawHeader("Authorization", "Basic " + credentials);
    }
    req.setRawHeader("Accept", "application/json");
}
