#pragma once

#include <QString>
#include <QUrl>

class QNetworkRequest;

// True if the URL path ends in a known video extension.
bool isVideoUrl(const QUrl &url);

// Applies the SAFE_ONLY switch from style.h: strips any user-typed rating:
// tokens and appends rating:safe when enabled. Otherwise returns the input.
QString buildTags(const QString &raw);

// Browser-like User-Agent + redirect policy (Rule34 and its CDN).
void applyBrowserHeaders(QNetworkRequest &req);

// e621 requires a unique, non-browser User-Agent. Use for media/thumbnails.
void applyE621UserAgent(QNetworkRequest &req);

// e621 API calls: User-Agent + Basic auth + Accept: application/json.
void applyE621ApiHeaders(QNetworkRequest &req);
