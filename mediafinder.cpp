#include "mediafinder.h"
#include "devmenu.h"
#include <QAbstractNetworkCache>

#include <QMenu>
#include <QTabWidget>
#include <QClipboard>
#include <QGraphicsBlurEffect>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>
#include <QComboBox>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPair>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRect>
#include <QScreen>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStackedWidget>
#include <QShortcut>
#include <QDialog>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QXmlStreamReader>
#include <utility>

#include "blacklist.h"
#if !defined(Q_OS_ANDROID)
#include "mpris.h"
#endif
#include "config.h"
#include "mediaviewer.h"
#include "setupdialog.h"
#include "style.h"
#include "util.h"
#include "widgets.h"

namespace {

    QString snippet(const QByteArray &body) {
        return QString::fromUtf8(body.left(150)).simplified();
    }

    QString extractArtistFromSource(const QString &source) {
        if (source.isEmpty()) return QString();
        QUrl u(source);
        if (!u.isValid() || u.host().isEmpty()) return QString();
        QString host = u.host().toLower();
        if (host.startsWith("www.")) host = host.mid(4);

        QString path = u.path();
        QStringList parts = path.split('/', Qt::SkipEmptyParts);

        // Twitter / X / FxTwitter
        if (host == "twitter.com" || host == "x.com" || host == "mobile.twitter.com" || host == "fxtwitter.com" || host == "vxtwitter.com") {
            if (!parts.isEmpty()) {
                QString p0 = parts[0].toLower();
                if (p0 != "status" && p0 != "intent" && p0 != "search" && p0 != "explore" && p0 != "home" && p0 != "share" && p0 != "i") {
                    return parts[0];
                }
            }
        }
        // Pixiv
        else if (host.contains("pixiv.net")) {
            for (int i = 0; i < parts.size() - 1; ++i) {
                if (parts[i].toLower() == "users") {
                    return "pixiv:" + parts[i+1];
                }
            }
            QUrlQuery q(u);
            if (q.hasQueryItem("id")) {
                return "pixiv:" + q.queryItemValue("id");
            }
        }
        // ArtStation
        else if (host.contains("artstation.com")) {
            if (!parts.isEmpty()) {
                QString p0 = parts[0].toLower();
                if (p0 == "artwork" || p0 == "artists" || p0 == "projects") {
                    if (parts.size() > 1) return parts[1];
                } else {
                    return parts[0];
                }
            }
        }
        // DeviantArt, Instagram, Skeb, Fantia, Pawoo
        else if (host.contains("deviantart.com") || host.contains("instagram.com") || host.contains("skeb.jp") || host.contains("fantia.jp") || host.contains("pawoo.net")) {
            if (!parts.isEmpty()) {
                QString p0 = parts[0].toLower();
                if (p0 != "art" && p0 != "p" && p0 != "explore" && p0 != "posts") {
                    return parts[0];
                }
            }
        }

        return QString();
    }

    QString formatStructuredTags(const QStringList &allTags, const QString &source = QString(), const QStringList &explicitArtists = QStringList(), const QStringList &explicitCharacters = QStringList(), const QStringList &explicitCopyrights = QStringList(), const QStringList &explicitSpecies = QStringList(), const QStringList &explicitMeta = QStringList()) {
        QStringList creators;
        for (const QString &a : explicitArtists) {
            creators.append(a.toHtmlEscaped());
        }
        QStringList characters;
        for (const QString &c : explicitCharacters) {
            characters.append(c.toHtmlEscaped());
        }
        QStringList copyrights;
        for (const QString &cp : explicitCopyrights) {
            copyrights.append(cp.toHtmlEscaped());
        }
        QStringList speciesList;
        for (const QString &s : explicitSpecies) {
            speciesList.append(s.toHtmlEscaped());
        }
        QStringList metaTags;
        for (const QString &m : explicitMeta) {
            metaTags.append(m.toHtmlEscaped());
        }
        QStringList generalTags;

        for (const QString &t : allTags) {
            const QString lower = t.toLower();
            if (lower.startsWith("artist:") || lower.startsWith("creator:") || lower.startsWith("author:") || lower.startsWith("by:")) {
                creators.append(t.section(':', 1).trimmed().toHtmlEscaped());
            } else if (lower.endsWith("_(artist)")) {
                QString name = t.left(t.length() - 9).trimmed();
                creators.append(name.toHtmlEscaped());
            } else if (lower.endsWith("(artist)")) {
                QString name = t.left(t.length() - 8).trimmed();
                creators.append(name.toHtmlEscaped());
            } else if (lower.startsWith("char:") || lower.startsWith("character:")) {
                characters.append(t.section(':', 1).trimmed().toHtmlEscaped());
            } else if (lower.startsWith("copyright:") || lower.startsWith("series:")) {
                copyrights.append(t.section(':', 1).trimmed().toHtmlEscaped());
            } else if (lower.startsWith("species:")) {
                speciesList.append(t.section(':', 1).trimmed().toHtmlEscaped());
            } else if (explicitMeta.isEmpty() && (lower.contains("meta") || lower == "watermark" || lower == "censored" ||
                       lower == "signature" || lower == "commentary" || lower == "translated" ||
                       lower == "text" || lower == "sketch" || lower == "lineart" ||
                       lower == "monochrome" || lower == "greyscale" || lower == "comic")) {
                metaTags.append(t.toHtmlEscaped());
            } else if (explicitArtists.contains(t) || explicitCharacters.contains(t) || explicitCopyrights.contains(t) || explicitSpecies.contains(t)) {
                // already handled via explicit lists
            } else {
                generalTags.append(t.toHtmlEscaped());
            }
        }

        if (creators.isEmpty() && !source.isEmpty()) {
            QString extracted = extractArtistFromSource(source);
            if (!extracted.isEmpty()) {
                creators.append(extracted.toHtmlEscaped());
            }
        }

        if (creators.isEmpty()) {
            creators.append("unknown");
        }

        QStringList sections;
        sections.append("<b>Creator:</b> " + creators.join(", "));
        if (!characters.isEmpty()) sections.append("<b>Character:</b> " + characters.join(", "));
        if (!copyrights.isEmpty()) sections.append("<b>Copyright:</b> " + copyrights.join(", "));
        if (!speciesList.isEmpty()) sections.append("<b>Species:</b> " + speciesList.join(", "));
        sections.append("<b>Tags:</b> " + (generalTags.isEmpty() ? QString("none") : generalTags.join(", ")));
        sections.append("<b>Meta:</b> " + (metaTags.isEmpty() ? QString("none") : metaTags.join(", ")));
        if (!source.isEmpty()) {
            sections.append("<b>Source:</b> " + source.toHtmlEscaped());
        }

        return sections.join("<br>");
    }

    // Rule34 dapi: XML like <posts count="N"><post id=".." tags=".." .../></posts>
    ParsedPage parseRule34(const QByteArray &body) {
        ParsedPage out;

        const QByteArray head = body.trimmed().left(15).toLower();
        if (head.startsWith("<!doctype html") || head.startsWith("<html")) {
            out.error = "Got an HTML page instead of API data "
            "(Cloudflare check, bad parameters or missing auth).";
            return out;
        }

        QXmlStreamReader xml(body);
        bool sawPosts = false;
        QString apiReason;

        while (!xml.atEnd()) {
            xml.readNext();
            if (!xml.isStartElement()) continue;
            const QXmlStreamAttributes attrs = xml.attributes();

            if (xml.name() == u"posts") {
                sawPosts = true;
                out.total = attrs.value(QStringLiteral("count")).toInt();
            } else if (xml.name() == u"response") {
                apiReason = attrs.value(QStringLiteral("reason")).toString();
            } else if (xml.name() == u"error") {
                apiReason = xml.readElementText();
            } else if (xml.name() == u"post") {
                MediaResult r;
                r.id = attrs.value(QStringLiteral("id")).toString();
                QString rawTags = attrs.value(QStringLiteral("tags")).toString();
                QString source = attrs.value(QStringLiteral("source")).toString();
                r.tags = rawTags.split(' ', Qt::SkipEmptyParts);
                r.tooltip = formatStructuredTags(r.tags, source);
                // Rule34 sends "safe" / "questionable" / "explicit"; keep s / q / e.
                r.rating = attrs.value(QStringLiteral("rating")).toString().left(1);
                r.previewUrl = attrs.value(QStringLiteral("preview_url")).toString();
                r.fileUrl = attrs.value(QStringLiteral("file_url")).toString();
                out.items.append(r);
                ++out.rawCount;
            }
        }

        if (!apiReason.isEmpty()) {
            out.error = "API says: " + apiReason;
        } else if (!sawPosts || xml.hasError()) {
            out.error = "Unexpected API response: " + snippet(body);
        }
        return out;
    }

    // e621: since 2026-11 posts.json is a bare array ([{...}, ...]) with media under
    // "files" and a flat "tags" list. The legacy envelope {"posts":[...]} with
    // "file"/"preview" objects and categorised tags is still understood.
    // Errors come as {"success":false,"reason":"..."}.
    ParsedPage parseE621(const QByteArray &body, int httpStatus) {
        ParsedPage out;

        QJsonParseError perr;
        const QJsonDocument doc = QJsonDocument::fromJson(body, &perr);

        QJsonArray postsArr;
        if (doc.isArray()) {
            postsArr = doc.array();
        } else if (doc.isObject()) {
            const QJsonObject root = doc.object();
            if (!root.contains("posts")) {
                QString reason = root.value("reason").toString();
                if (reason.isEmpty()) reason = root.value("message").toString();
                out.error = QString("e621 says (HTTP %1): %2")
                .arg(httpStatus)
                .arg(reason.isEmpty() ? snippet(body) : reason);
                return out;
            }
            postsArr = root.value("posts").toArray();
        } else {
            out.error = QString("Invalid JSON (HTTP %1, %2 bytes, %3). Body starts: %4")
            .arg(httpStatus)
            .arg(body.size())
            .arg(perr.errorString())
            .arg(snippet(body));
            return out;
        }

        for (const QJsonValue &val : std::as_const(postsArr)) {
            const QJsonObject postObj = val.toObject();
            ++out.rawCount;

            MediaResult r;
            r.id = QString::number(postObj.value("id").toInteger());
            r.rating = postObj.value("rating").toString();

            // New format: files.original / files.preview. Old format: file / preview.
            const QJsonObject files = postObj.value("files").toObject();
            r.fileUrl = files.value("original").toObject().value("url").toString();
            if (r.fileUrl.isEmpty())
                r.fileUrl = postObj.value("file").toObject().value("url").toString();

            // Thumbnail. New format: files.preview.{jpg,webp} (no "url" key).
            // JPEG first because it always decodes; WebP needs Qt's image plugin.
            const QJsonObject prev = files.value("preview").toObject();
            r.previewUrl = prev.value("jpg").toString();
            if (r.previewUrl.isEmpty()) r.previewUrl = prev.value("url").toString();    // old format
            if (r.previewUrl.isEmpty())
                r.previewUrl = postObj.value("preview").toObject().value("url").toString();
            if (r.previewUrl.isEmpty()) r.previewUrl = prev.value("webp").toString();
            if (r.previewUrl.isEmpty())
                r.previewUrl = files.value("sample").toObject().value("jpg").toString();
            if (r.previewUrl.isEmpty()) r.previewUrl = r.fileUrl;   // last resort: full file (slow)

            QString source;
            const QJsonValue sourcesVal = postObj.value("sources");
            if (sourcesVal.isArray() && !sourcesVal.toArray().isEmpty()) {
                source = sourcesVal.toArray().at(0).toString();
            }
            if (source.isEmpty()) {
                source = postObj.value("source").toString();
            }

            const QJsonValue tagsVal = postObj.value("tags");
            if (tagsVal.isArray()) {
                // New format: one flat list, no categories.
                const QJsonArray tagArr = tagsVal.toArray();
                QStringList flatList;
                for (const QJsonValue &t : tagArr) {
                    flatList.append(t.toString());
                }
                r.tags = flatList;
                r.tooltip = formatStructuredTags(flatList, source);
            } else {
                // Categorized object format: tags grouped by category.
                const QJsonObject tagsObj = tagsVal.toObject();
                QStringList explicitArtists;
                QStringList explicitCharacters;
                QStringList explicitCopyrights;
                QStringList explicitSpecies;
                QStringList explicitMeta;
                QStringList allTags;

                auto extract = [&](const QString &key, QStringList &target) {
                    const QJsonArray arr = tagsObj.value(key).toArray();
                    for (const QJsonValue &t : arr) {
                        QString str = t.toString();
                        r.tags.append(str);
                        target.append(str);
                    }
                };

                extract("artist", explicitArtists);
                extract("character", explicitCharacters);
                extract("copyright", explicitCopyrights);
                extract("species", explicitSpecies);
                extract("general", allTags);
                extract("meta", explicitMeta);
                extract("invalid", allTags);
                extract("lore", allTags);

                r.tooltip = formatStructuredTags(allTags, source, explicitArtists, explicitCharacters, explicitCopyrights, explicitSpecies, explicitMeta);
            }

            out.items.append(r);
        }
        return out;
    }

    // Is there another API page after this one?
    bool hasMoreAfter(int api, int apiPage, const ParsedPage &raw) {
        if (api == 0 && raw.total > 0) return (apiPage + 1) * PAGE_SIZE < raw.total;
        // No total available (e621). A short page is not proof that the results have
        // ended, so only an EMPTY page ends them. Costs one extra request at the very end.
        return raw.rawCount > 0;
    }

    // Safety cap: never fetch more than this many API pages to fill one displayed
    // page (protects against a blacklist that hides nearly everything).
    constexpr int MAX_RAW_PAGES_PER_PAGE = 8;

} // namespace

MediaFinder::MediaFinder() {
    setWindowTitle("MEDIAFINDER // TTY0");
    resize(1060, 740);
    watchNetwork(&nam);
    installEventFilter(this);

    // On-disk HTTP cache (thumbnails and full images). Revisiting a page or
    // re-opening an image no longer downloads it again.
    auto *diskCache = new QNetworkDiskCache;
    diskCache->setCacheDirectory(
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/http");
    diskCache->setMaximumCacheSize(500LL * 1024 * 1024);   // 500 MB
    nam.setCache(diskCache);                               // nam takes ownership

    apiSelector = new QComboBox;
    apiSelector->addItem("Rule34", 0);
    apiSelector->addItem("e621", 1);
    apiSelector->setFixedWidth(110);
    apiSelector->setToolTip("Select image board API (Rule34 or e621)");

    searchBar = new QLineEdit;
    searchBar->setMinimumWidth(420);
    searchBar->setPlaceholderText("Search tags (space-separated, -tag to exclude, rating:s/q/e)");
    searchBar->setToolTip("Search tags (space-separated, -tag to exclude, tag* wildcard, rating:s/q/e). Press Enter to search. Shortcut: Ctrl+F or /");

    suggestionList = new SmoothListWidget(this);
    suggestionList->setObjectName("suggestionPopup");
    suggestionList->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
    suggestionList->hide();

    searchBtn = new QPushButton("Search");
    searchBtn->setObjectName("primaryBtn");
    searchBtn->setCursor(Qt::PointingHandCursor);
    searchBtn->setToolTip("Run search (Enter)");

    blacklist.load();
    blacklistBtn = new QPushButton;
    blacklistBtn->setCursor(Qt::PointingHandCursor);
    blacklistBtn->setToolTip("Hide posts matching your blacklist rules (Ctrl+B)");
    updateBlacklistButton();

    settingsBtn = new QPushButton("Settings");
    settingsBtn->setCursor(Qt::PointingHandCursor);
    settingsBtn->setToolTip("Rule34 / e621 accounts and password lock (Ctrl+,)");

    results = new SmoothListWidget;
    results->setViewMode(QListView::IconMode);
    results->setIconSize(THUMB_SIZE);
    results->setGridSize(QSize(THUMB_SIZE.width() + 24, THUMB_SIZE.height() + 38));
    results->setSpacing(8);
    results->setResizeMode(QListView::Adjust);
    results->setMovement(QListView::Static);
    results->setUniformItemSizes(true);
    results->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    results->setAttribute(Qt::WA_OpaquePaintEvent, true);
    results->setAttribute(Qt::WA_NoSystemBackground, true);

    prevBtn = new QPushButton("Previous");
    nextBtn = new QPushButton("Next");
    prevBtn->setCursor(Qt::PointingHandCursor);
    nextBtn->setCursor(Qt::PointingHandCursor);
    prevBtn->setToolTip("Previous page (Left arrow)");
    nextBtn->setToolTip("Next page (Right arrow)");

    pageBox = new PageBox;
    pageBox->setObjectName("pageLabel");

    status = new QLabel("Ready");
    status->setObjectName("statusLabel");
    status->setWordWrap(true);

    promptLabel = new QLabel(">_");
    promptLabel->setObjectName("promptLabel");
    promptLabel->setFixedWidth(22);

    auto *headerSys = new QLabel("SYS // MEDIAFINDER [TTY0]");
    headerSys->setObjectName("headerSysLabel");

    telemetryLabel = new QLabel;
    telemetryLabel->setObjectName("headerMetaLabel");
    telemetryLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    auto *headerLayout = new QHBoxLayout;
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->addWidget(headerSys);
    headerLayout->addStretch();
    headerLayout->addWidget(telemetryLabel);

    auto *terminalHeader = new QFrame;
    terminalHeader->setObjectName("terminalHeader");
    terminalHeader->setLayout(headerLayout);

    auto *top = new QHBoxLayout;
    top->setSpacing(8);
    top->addWidget(apiSelector);
    top->addWidget(promptLabel);
    top->addWidget(searchBar, 1);
    top->addWidget(searchBtn);
    favoritesBtn = new QPushButton("Favorites");
    favoritesBtn->setCursor(Qt::PointingHandCursor);
    connect(favoritesBtn, &QPushButton::clicked, this, &MediaFinder::openFavorites);
    top->addWidget(favoritesBtn);
    top->addWidget(blacklistBtn);
    top->addWidget(settingsBtn);

    auto *topCard = new QFrame;
    topCard->setObjectName("toolbarCard");
    topCard->setLayout(top);

    auto *nav = new QHBoxLayout;
    nav->setSpacing(12);
    nav->addWidget(status, 1);
    nav->addWidget(prevBtn);
    nav->addWidget(pageBox);
    nav->addWidget(nextBtn);

    auto *navCard = new QFrame;
    navCard->setObjectName("toolbarCard");
    navCard->setLayout(nav);

    auto *shortcutBar = new QLabel("[Ctrl+F /]: Search   [Ctrl+R / F5]: Refresh   [<- / ->]: Page   [Ctrl+B]: Blacklist   [Ctrl+,]: Settings");
    shortcutBar->setObjectName("shortcutBar");

    searchPageWidget = new QWidget;
    auto *searchLayout = new QVBoxLayout(searchPageWidget);
    searchLayout->setContentsMargins(14, 12, 14, 10);
    searchLayout->setSpacing(8);
    searchLayout->addWidget(terminalHeader);
    searchLayout->addWidget(topCard);
    searchLayout->addWidget(results, 1);
    searchLayout->addWidget(navCard);
    searchLayout->addWidget(shortcutBar);

    rootStack = new QStackedWidget;
    rootStack->layout()->setSizeConstraint(QLayout::SetNoConstraint);

    mediaTabWidget = new QTabWidget(this);
    mediaTabWidget->setTabsClosable(true);
    mediaTabWidget->setDocumentMode(true);
    mediaTabWidget->addTab(searchPageWidget, "Search");   // Search stays as the permanent first tab
    connect(mediaTabWidget, &QTabWidget::tabCloseRequested, this, [this](int index) {
        if (index == 0) return;   // never close the Search tab
        QWidget *w = mediaTabWidget->widget(index);
        mediaTabWidget->removeTab(index);
        if (w) w->deleteLater();
        if (mediaTabWidget->count() <= 1) {   // only the Search tab remains
            if (viewerFromFavorites && favoritesPage) {
                for (int i = favoritesList->count() - 1; i >= 0; --i) {
                    const QString url = favoritesList->item(i)->data(Qt::UserRole).toJsonObject().value("url").toString();
                    bool kept = false;
                    for (const auto &f : std::as_const(Config::instance().favorites))
                        kept = kept || f.toObject().value("url").toString() == url;
                    if (!kept) delete favoritesList->takeItem(i);
                }
                showListPage(favoritesPage, favoritesList, favoritesScroll);
            } else {
                showListPage(searchPageWidget, results, resultsScroll);
            }
#if !defined(Q_OS_ANDROID)
            mpris.setViewer(nullptr);
#endif
        }
    });
    connect(mediaTabWidget, &QTabWidget::currentChanged, this, [this](int index) {
        if (index >= 0) {
            auto *viewer = qobject_cast<MediaViewer *>(mediaTabWidget->widget(index));
            activeViewer = viewer;
#if !defined(Q_OS_ANDROID)
            mpris.setViewer(viewer);
#endif
        } else {
            activeViewer = nullptr;
#if !defined(Q_OS_ANDROID)
            mpris.setViewer(nullptr);
#endif
        }
    });
    rootStack->addWidget(mediaTabWidget);

    results->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(results, &QListWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QListWidgetItem *item = results->itemAt(pos);
        if (!item) return;
        const QString urlStr = item->data(Qt::UserRole).toString();
        if (urlStr.isEmpty()) return;
        const QString title = item->text();
        const QString previewUrl = item->data(Qt::UserRole + 1).toString();

        QMenu menu(this);
        menu.addAction("Open", [this, urlStr, title, previewUrl]() {
            openInCurrentTab(QUrl(urlStr), title, previewUrl, activeApi);
        });
        menu.addAction("Open in New Tab", [this, urlStr, title, previewUrl]() {
            openInNewTab(QUrl(urlStr), title, previewUrl, activeApi);
        });
        menu.addAction("Copy URL", [this, urlStr]() {
            QGuiApplication::clipboard()->setText(urlStr);
            status->setText("Media URL copied to clipboard.");
        });
        menu.exec(results->mapToGlobal(pos));
    });

    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);
    outerLayout->addWidget(rootStack);

    setupAutocompleteList();

    connect(searchBtn, &QPushButton::clicked, this, &MediaFinder::newSearch);
    connect(blacklistBtn, &QPushButton::clicked, this, &MediaFinder::openBlacklistDialog);
    connect(settingsBtn, &QPushButton::clicked, this, &MediaFinder::openSettings);
    connect(searchBar, &QLineEdit::returnPressed, this, &MediaFinder::newSearch);
    connect(apiSelector, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { newSearch(); });

    // Pagination always uses the site/query of what is on screen, not whatever
    // the combo box or search bar currently show.
    connect(prevBtn, &QPushButton::clicked, this, [this] { load(page - 1, query, activeApi); });
    connect(nextBtn, &QPushButton::clicked, this, [this] { load(page + 1, query, activeApi); });

    connect(pageBox, &PageBox::jumpRequested, this, &MediaFinder::jumpTo);

    connect(results, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        const QString urlStr = it->data(Qt::UserRole).toString();
        if (urlStr.isEmpty()) {
            status->setText("This post has no media URL (it may be hidden or deleted).");
            return;
        }
        openInlineViewer(QUrl(urlStr), it->text(), it->data(Qt::UserRole + 1).toString(), activeApi);
    });

    loadingTimer = new QTimer(this);
    loadingTimer->setInterval(200);
    connect(loadingTimer, &QTimer::timeout, this, [this]() {
        if (!loading) {
            loadingTimer->stop();
            return;
        }
        const char *spinners[] = {
            "[ / ] Loading query data…",
            "[ — ] Loading query data…",
            "[ \\ ] Loading query data…",
            "[ | ] Loading query data…"
        };
        loadingFrame = (loadingFrame + 1) % 4;
        status->setText(QString::fromUtf8(spinners[loadingFrame]));
    });

    clockTimer = new QTimer(this);
    clockTimer->setInterval(650);
    connect(clockTimer, &QTimer::timeout, this, [this]() {
        cursorOn = !cursorOn;
        if (promptLabel) {
            promptLabel->setText(cursorOn ? ">_" : "> ");
        }
        updateTelemetry();
    });
    clockTimer->start();
    updateTelemetry();

    setNav(false);

    // Forward media keys to the active viewer so the keyboard play/pause
    // button works even when focus is on the search page.
    for (auto key : {Qt::Key_MediaPlay, Qt::Key_MediaTogglePlayPause}) {
        auto *sc = new QShortcut(key, this);
        sc->setContext(Qt::ApplicationShortcut);
        connect(sc, &QShortcut::activated, this, [this]() {
            if (activeViewer) activeViewer->togglePlayPause();
        });
    }

    // Application shortcuts
    auto *findSc = new QShortcut(QKeySequence("Ctrl+F"), this);
    connect(findSc, &QShortcut::activated, this, [this]() {
        if (searchPageWidget->isVisible()) {
            searchBar->setFocus();
            searchBar->selectAll();
        }
    });

    auto *slashSc = new QShortcut(QKeySequence("/"), this);
    connect(slashSc, &QShortcut::activated, this, [this]() {
        if (!searchBar->hasFocus() && searchPageWidget->isVisible()) {
            searchBar->setFocus();
            searchBar->selectAll();
        }
    });

    auto *refreshSc = new QShortcut(QKeySequence("Ctrl+R"), this);
    connect(refreshSc, &QShortcut::activated, this, [this]() {
        if (searchPageWidget->isVisible()) newSearch();
    });
    auto *f5Sc = new QShortcut(QKeySequence(Qt::Key_F5), this);
    connect(f5Sc, &QShortcut::activated, this, [this]() {
        if (searchPageWidget->isVisible()) newSearch();
    });

    auto *settingsSc = new QShortcut(QKeySequence("Ctrl+,"), this);
    connect(settingsSc, &QShortcut::activated, this, [this]() {
        if (searchPageWidget->isVisible()) openSettings();
    });

    auto *blacklistSc = new QShortcut(QKeySequence("Ctrl+B"), this);
    connect(blacklistSc, &QShortcut::activated, this, [this]() {
        if (searchPageWidget->isVisible()) openBlacklistDialog();
    });
}

void MediaFinder::animatePageTransition(QWidget *widget, int durationMs) {
    if (!widget) return;
    auto *effect = new QGraphicsBlurEffect(widget);
    effect->setBlurHints(QGraphicsBlurEffect::PerformanceHint);
    widget->setGraphicsEffect(effect);
    auto *anim = new QPropertyAnimation(effect, "blurRadius", widget);
    anim->setDuration(durationMs);
    anim->setStartValue(10.0);
    anim->setEndValue(0.0);
    anim->setEasingCurve(QEasingCurve::OutQuart);
    connect(anim, &QPropertyAnimation::finished, widget, [widget]() {
        widget->setGraphicsEffect(nullptr);
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void MediaFinder::updateTelemetry() {
    if (!telemetryLabel) return;
    const int apiIdx = apiSelector ? apiSelector->currentIndex() : activeApi;
    const QString net = (apiIdx == 1) ? QStringLiteral("E621") : QStringLiteral("R34");
    const QString items = QString("%1").arg(currentItems.size(), 2, 10, QChar('0'));
    const QString clock = QTime::currentTime().toString("HH:mm:ss");
    telemetryLabel->setText(QString("[ NET: %1 | ITEMS: %2 | %3 ]").arg(net, items, clock));
}

void MediaFinder::setupViewer(MediaViewer *viewer) {
    connect(viewer, &MediaViewer::backRequested, this, [this, viewer]() {
        int idx = mediaTabWidget->indexOf(viewer);
        if (idx != -1) {
            mediaTabWidget->removeTab(idx);
            viewer->deleteLater();
            if (mediaTabWidget->count() <= 1) {   // only the Search tab remains
                if (viewerFromFavorites && favoritesPage) {
                    for (int i = favoritesList->count() - 1; i >= 0; --i) {
                        const QString url = favoritesList->item(i)->data(Qt::UserRole).toJsonObject().value("url").toString();
                        bool kept = false;
                        for (const auto &f : std::as_const(Config::instance().favorites))
                            kept = kept || f.toObject().value("url").toString() == url;
                        if (!kept) delete favoritesList->takeItem(i);
                    }
                    showListPage(favoritesPage, favoritesList, favoritesScroll);
                } else {
                    showListPage(searchPageWidget, results, resultsScroll);
                }
#if !defined(Q_OS_ANDROID)
                mpris.setViewer(nullptr);
#endif
            }
        }
    });
#if !defined(Q_OS_ANDROID)
    connect(viewer, &MediaViewer::playbackStarted, this, [this]() {
        mpris.notifyPlaying();
    });
#endif
}

void MediaFinder::openInNewTab(const QUrl &url, const QString &title, const QString &previewUrl, int api) {
    suggestionList->hide();

    viewerFromFavorites = favoritesPage && rootStack->currentWidget() == favoritesPage;
    if (viewerFromFavorites)
        favoritesScroll = favoritesList->verticalScrollBar()->value();
    else
        resultsScroll = results->verticalScrollBar()->value();

    auto *viewer = new MediaViewer(url, title, &nam, api, previewUrl, this);
    setupViewer(viewer);
    int idx = mediaTabWidget->addTab(viewer, title.isEmpty() ? "Media" : title);
    mediaTabWidget->setCurrentIndex(idx);
    rootStack->setCurrentWidget(mediaTabWidget);
    animatePageTransition(mediaTabWidget);
    activeViewer = viewer;
#if !defined(Q_OS_ANDROID)
    mpris.setViewer(viewer);
#endif
}

void MediaFinder::openInCurrentTab(const QUrl &url, const QString &title, const QString &previewUrl, int api) {
    suggestionList->hide();

    viewerFromFavorites = favoritesPage && rootStack->currentWidget() == favoritesPage;
    if (viewerFromFavorites)
        favoritesScroll = favoritesList->verticalScrollBar()->value();
    else
        resultsScroll = results->verticalScrollBar()->value();

    auto *viewer = new MediaViewer(url, title, &nam, api, previewUrl, this);
    setupViewer(viewer);
    int idx = mediaTabWidget->currentIndex();
    if (idx == -1 || idx == 0) {
        // No tabs yet, or currently on the permanent Search tab: add a new media tab
        idx = mediaTabWidget->addTab(viewer, title.isEmpty() ? "Media" : title);
    } else {
        // Replace the current media tab (never the Search tab)
        QWidget *old = mediaTabWidget->widget(idx);
        mediaTabWidget->removeTab(idx);
        if (old) old->deleteLater();
        mediaTabWidget->insertTab(idx, viewer, title.isEmpty() ? "Media" : title);
    }
    mediaTabWidget->setCurrentIndex(idx);
    rootStack->setCurrentWidget(mediaTabWidget);
    animatePageTransition(mediaTabWidget);
    activeViewer = viewer;
#if !defined(Q_OS_ANDROID)
    mpris.setViewer(viewer);
#endif
}

void MediaFinder::openInlineViewer(const QUrl &url, const QString &title, const QString &previewUrl, int api) {
    openInCurrentTab(url, title, previewUrl, api);
}

void MediaFinder::closeInlineViewer() {
    if (activeViewer) {
        int idx = mediaTabWidget->indexOf(activeViewer);
        if (idx != -1) {
            mediaTabWidget->removeTab(idx);
            activeViewer->deleteLater();
            activeViewer = nullptr;
        }
    }
    if (mediaTabWidget->count() <= 1) {   // only the Search tab remains
        if (viewerFromFavorites) {
            for (int i = favoritesList->count() - 1; i >= 0; --i) {
                const QString url = favoritesList->item(i)->data(Qt::UserRole).toJsonObject().value("url").toString();
                bool kept = false;
                for (const auto &f : std::as_const(Config::instance().favorites))
                    kept = kept || f.toObject().value("url").toString() == url;
                if (!kept) delete favoritesList->takeItem(i);
            }
            showListPage(favoritesPage, favoritesList, favoritesScroll);
        } else {
            showListPage(searchPageWidget, results, resultsScroll);
        }
#if !defined(Q_OS_ANDROID)
        mpris.setViewer(nullptr);
#endif
    }
}

bool MediaFinder::eventFilter(QObject *obj, QEvent *event) {
    if (event->type() == QEvent::MouseButtonPress && activeViewer) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::BackButton) {
            closeInlineViewer();
            return true;
        }
    }
    if (event->type() == QEvent::MouseButtonPress && favoritesList && obj == favoritesList->viewport()
        && static_cast<QMouseEvent *>(event)->button() == Qt::BackButton) {
        closeFavorites();
        return true;
    }
    if (obj == searchBar) {
        if (event->type() == QEvent::FocusOut) {
            QTimer::singleShot(150, this, [this]() {
                if (!suggestionList->hasFocus() && !searchBar->hasFocus()) {
                    suggestionList->hide();
                }
            });
        } else if (event->type() == QEvent::KeyPress) {
            auto *ke = static_cast<QKeyEvent *>(event);
            if (ke->key() == Qt::Key_Escape) {
                suggestionList->hide();
                return true;
            }
            if (suggestionList->isVisible() && suggestionList->count() > 0) {
                if (ke->key() == Qt::Key_Down) {
                    const int next = qMin(suggestionList->count() - 1, suggestionList->currentRow() + 1);
                    suggestionList->setCurrentRow(next);
                    return true;
                }
                if (ke->key() == Qt::Key_Up) {
                    const int prev = qMax(0, suggestionList->currentRow() - 1);
                    suggestionList->setCurrentRow(prev);
                    return true;
                }
                if (ke->key() == Qt::Key_Tab) {
                    QListWidgetItem *cur = suggestionList->currentItem();
                    if (!cur) cur = suggestionList->item(0);
                    if (cur) {
                        emit suggestionList->itemClicked(cur);
                        return true;
                    }
                }
            }
        }
    }
    return QWidget::eventFilter(obj, event);
}

// ---------------------------------------------------------------- autocomplete

void MediaFinder::setupAutocompleteList() {
    searchBar->installEventFilter(this);

    acTimer = new QTimer(this);
    acTimer->setSingleShot(true);
    acTimer->setInterval(140);

    connect(searchBar, &QLineEdit::textEdited, acTimer, qOverload<>(&QTimer::start));
    connect(acTimer, &QTimer::timeout, this, &MediaFinder::fetchAutocomplete);

    connect(suggestionList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        QString tag = item->data(Qt::UserRole).toString();
        if (tag.isEmpty()) tag = item->text().section(" (", 0, 0).trimmed();

        const QString text = searchBar->text();
        const int lastSpace = text.lastIndexOf(' ');
        QString prefix = (lastSpace >= 0) ? text.left(lastSpace + 1) : QString();
        const QString lastToken = (lastSpace >= 0) ? text.mid(lastSpace + 1) : text;
        if (lastToken.startsWith('-')) prefix += '-';   // keep the exclusion marker

    searchBar->setText(prefix + tag + " ");
        searchBar->setFocus();
        searchBar->setCursorPosition(searchBar->text().length());
        suggestionList->hide();
    });
}

void MediaFinder::cancelAutocomplete() {
    if (!acReply) return;
    acReply->disconnect(this);
    acReply->abort();
    acReply->deleteLater();
    acReply = nullptr;
}

void MediaFinder::fetchAutocomplete() {
    const QString text = searchBar->text();
    const int lastSpace = text.lastIndexOf(' ');
    QString token = (lastSpace >= 0) ? text.mid(lastSpace + 1) : text;
    if (token.startsWith('-')) token.remove(0, 1);

    if (token.length() < 2) {
        suggestionList->hide();
        return;
    }

    cancelAutocomplete();

    const int apiType = apiSelector->currentData().toInt();
    QNetworkRequest req;

    if (apiType == 0) {
        // Endpoint taken from the site's own page source (window.autocompleteUrl).
        QUrl url("https://ac.rule34.xxx/public/autocomplete.php");
        QUrlQuery q;
        q.addQueryItem("q", token);
        url.setQuery(q);
        req.setUrl(url);
        applyBrowserHeaders(req);
    } else {
        QUrl url("https://e621.net/tags.json");
        QUrlQuery q;
        q.addQueryItem("search[name_matches]", "*" + token + "*");
        q.addQueryItem("search[order]", "count");
        q.addQueryItem("limit", "10");
        url.setQuery(q);
        req.setUrl(url);
        applyE621ApiHeaders(req);
    }

    req.setTransferTimeout(5000);
    acReply = nam.get(req);

    connect(acReply, &QNetworkReply::finished, this, [this, apiType]() {
        QNetworkReply *r = acReply;
        acReply = nullptr;
        r->deleteLater();

        if (r->error() != QNetworkReply::NoError) {
            suggestionList->hide();
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(r->readAll());
        // e621 returns [] normally but {"tags":[]} when nothing matches.
        const QJsonArray arr = doc.isArray() ? doc.array()
        : doc.object().value("tags").toArray();

        QList<QPair<QString, QString>> entries;   // display text, tag value
        for (const QJsonValue &val : arr) {
            const QJsonObject obj = val.toObject();
            if (apiType == 0) {
                const QString label = obj.value("label").toString();
                const QString value = obj.value("value").toString();
                const QString display = label.isEmpty() ? value : label;
                if (!display.isEmpty()) entries.append({display, value});
            } else {
                const QString name = obj.value("name").toString();
                const int count = obj.value("post_count").toInt();
                if (!name.isEmpty()) entries.append({QString("%1 (%2)").arg(name).arg(count), name});
            }
        }

        suggestionList->clear();
        for (const auto &e : std::as_const(entries)) {
            auto *item = new QListWidgetItem(e.first);
            item->setData(Qt::UserRole, e.second);
            suggestionList->addItem(item);
        }

        if (suggestionList->count() > 0 && searchBar->hasFocus()) {
            const bool wasVisible = suggestionList->isVisible();
            const QPoint globalPos = searchBar->mapToGlobal(QPoint(0, searchBar->height() + 4));
            const int rowH = qMax(28, suggestionList->sizeHintForRow(0));
            suggestionList->setGeometry(globalPos.x(), globalPos.y(), searchBar->width(),
                                        qMin(220, rowH * suggestionList->count() + 10));
            suggestionList->show();
            if (!wasVisible) {
                animatePageTransition(suggestionList, 110);
            }
        } else {
            suggestionList->hide();
        }
    });
}

// ------------------------------------------------------------ search / paging

void MediaFinder::newSearch() {
    closeInlineViewer();
    // Stop any pending suggestion popup from appearing after the search starts.
    acTimer->stop();
    cancelAutocomplete();
    suggestionList->hide();

    if (searchBar->text().trimmed() == "!dev") {
        searchBar->clear();
        showDevMenu(this, &nam);
        return;
    }

    // refresh = true: pressing Search always starts over and refetches.
    load(0, searchBar->text().trimmed(), apiSelector->currentData().toInt(), true);
}

// Loads displayed page p. The page is assembled from the raw result stream:
// blacklisted posts are skipped and replaced by the next posts in the stream,
// fetching more API pages when needed, so the page comes out full.
void MediaFinder::load(int p, const QString &tags, int api, bool refresh) {
    if (reply) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
        reply = nullptr;
    }

    pendingPage = qMax(0, p);
    pendingQuery = tags;
    pendingApi = api;
    pendingFresh = refresh || !haveResults || tags != query || api != activeApi;
    if (pendingFresh) pendingPage = 0;

    // Where to start reading the raw stream.
    cursor = Cursor();
    if (!pendingFresh && pendingPage < pageStarts.size()) cursor = pageStarts.at(pendingPage);

    // Raw pages already downloaded for this search are reused (no refetch).
    workRaw = pendingFresh ? QHash<int, ParsedPage>() : rawPages;
    workTotal = -1;
    workApiPages = 0;
    assembled.clear();
    assembledHidden = 0;
    rawPagesUsed = 0;

    loading = true;
    loadingFrame = 0;
    if (loadingTimer) loadingTimer->start();
    status->setText(QStringLiteral("Loading…"));
    setNav(hasNext);   // loading == true, so both buttons are disabled

    assemble();        // may finish immediately if everything is cached
}

void MediaFinder::requestRawPage(int apiPage) {
    requestedApiPage = apiPage;

    const Config &cfg = Config::instance();
    if (pendingApi == 0 && (cfg.r34UserId.isEmpty() || cfg.r34ApiKey.isEmpty())) {
        fail("Rule34 needs a user ID and API key. Click Settings to add them.");
        return;
    }

    if (assembledHidden > 0) {
        status->setText(QString("Loading… (%1 hidden by blacklist, fetching more)")
        .arg(assembledHidden));
    }

    const QString finalTags = buildTags(pendingQuery);
    QNetworkRequest req;

    if (pendingApi == 0) {
        QUrlQuery q;
        q.addQueryItem("page", "dapi");
        q.addQueryItem("s", "post");
        q.addQueryItem("q", "index");
        if (!finalTags.isEmpty()) q.addQueryItem("tags", finalTags);
        q.addQueryItem("limit", QString::number(PAGE_SIZE));
        q.addQueryItem("pid", QString::number(apiPage));
        q.addQueryItem("user_id", cfg.r34UserId);
        q.addQueryItem("api_key", cfg.r34ApiKey);
        QUrl url("https://api.rule34.xxx/index.php");
        url.setQuery(q);
        req.setUrl(url);
        applyBrowserHeaders(req);
    } else {
        QUrlQuery q;
        if (!finalTags.isEmpty()) q.addQueryItem("tags", finalTags);
        q.addQueryItem("limit", QString::number(PAGE_SIZE));
        q.addQueryItem("page", QString::number(apiPage + 1));   // e621 pages start at 1
        QUrl url("https://e621.net/posts.json");
        url.setQuery(q);
        req.setUrl(url);
        applyE621ApiHeaders(req);
    }

    req.setTransferTimeout(15000);
    reply = nam.get(req);
    connect(reply, &QNetworkReply::finished, this, &MediaFinder::onFinished);
}

void MediaFinder::onFinished() {
    QNetworkReply *r = reply;
    reply = nullptr;
    r->deleteLater();

    const QByteArray body = r->readAll();
    const int httpStatus = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    if (r->error() != QNetworkReply::NoError) {
        // For HTTP errors the body often explains why (e621 sends a JSON reason).
        QString msg = QString("Network error (HTTP %1): %2").arg(httpStatus).arg(r->errorString());
        if (!body.isEmpty()) msg += " — " + snippet(body);
        fail(msg);
        return;
    }

    const ParsedPage parsed = (pendingApi == 0) ? parseRule34(body)
    : parseE621(body, httpStatus);
    if (!parsed.error.isEmpty()) {
        fail(parsed.error);   // the page on screen is left untouched
        return;
    }

    workRaw.insert(requestedApiPage, parsed);
    assemble();   // carry on filling the page
}

// Reads the raw stream from `cursor`, skipping blacklisted posts, until the page
// has PAGE_SIZE posts, the results run out, or the fetch cap is reached.
void MediaFinder::assemble() {
    const bool useBlacklist = blacklist.enabled();

    while (true) {
        const auto it = workRaw.constFind(cursor.apiPage);
        if (it == workRaw.constEnd()) {
            requestRawPage(cursor.apiPage);
            return;   // continues in onFinished() when the page arrives
        }

        const ParsedPage &raw = it.value();
        if (raw.total >= 0) workTotal = raw.total;
        ++workApiPages;

        for (int i = cursor.offset; i < raw.items.size(); ++i) {
            const MediaResult &m = raw.items.at(i);
            if (useBlacklist && blacklist.blocks(m.tags, m.rating)) {
                ++assembledHidden;
                continue;
            }
            assembled.append(m);

            if (assembled.size() == PAGE_SIZE) {
                if (i + 1 < raw.items.size()) {
                    // More posts left in this API page: the next page starts right here.
                    finishAssembly(Cursor{cursor.apiPage, i + 1}, true);
                } else {
                    finishAssembly(Cursor{cursor.apiPage + 1, 0},
                                   hasMoreAfter(pendingApi, cursor.apiPage, raw));
                }
                return;
            }
        }

        // This API page is used up and the page still isn't full.
        if (!hasMoreAfter(pendingApi, cursor.apiPage, raw)) {
            finishAssembly(Cursor{cursor.apiPage + 1, 0}, false);   // end of results
            return;
        }

        cursor = Cursor{cursor.apiPage + 1, 0};
        if (++rawPagesUsed >= MAX_RAW_PAGES_PER_PAGE) {
            finishAssembly(cursor, true);   // blacklist hides a lot: show what we have
            return;
        }
    }
}

// Commits the assembled page. State only changes here, on success, so a failed
// request never leaves the page counter out of sync with what is on screen.
void MediaFinder::finishAssembly(const Cursor &end, bool nextAvailable) {
    // A direct jump that lands beyond the last result: stay where we are.
    if (!pendingFresh && pendingPage > page + 1 && assembled.isEmpty() && assembledHidden == 0) {
        fail(QString("Page %1 is past the end.").arg(pendingPage + 1));
        return;
    }

    QList<Cursor> starts = pendingFresh ? QList<Cursor>{Cursor()} : pageStarts;

    page = pendingPage;
    query = pendingQuery;
    activeApi = pendingApi;

    starts.resize(page + 1);   // forget the starts of pages after this one
    starts.append(end);        // where the next page begins
    pageStarts = starts;

    rawPages = workRaw;
    currentItems = assembled;
    currentHidden = assembledHidden;
    currentTotal = workTotal;
    currentApiPages = workApiPages;
    haveResults = true;
    hasNext = nextAvailable;
    loading = false;
    if (loadingTimer) loadingTimer->stop();

    pageBox->setPage(page + 1);
    showPage();
    setNav(hasNext);
}

// A page reached before keeps its exact start. A new one starts at API page N, so
// one far jump needs no earlier pages (with a blacklist, boundaries are approximate).
void MediaFinder::jumpTo(int pageNumber) {
    int target = qMin(pageNumber - 1, 100000);
    if (activeApi == 0 && currentTotal > 0)
        target = qMin(target, (currentTotal - 1) / PAGE_SIZE);
    if (loading || !haveResults || target == page) return;

    if (!blacklist.enabled() || target >= pageStarts.size()) {
        pageStarts.clear();
        for (int i = 0; i <= target; ++i) pageStarts.append(Cursor{i, 0});
    }
    load(target, query, activeApi);
}

void MediaFinder::showPage() {
    // Cancel old thumbnail downloads BEFORE clearing, so no callback touches a deleted item.
    cancelPendingThumbnails();
    results->clear();
    results->verticalScrollBar()->setValue(0);
    results->setFocus();

    QPixmap placeholder(THUMB_SIZE);
    placeholder.fill(QColor("#0d0003"));
    const QIcon placeholderIcon(placeholder);

    for (const MediaResult &m : std::as_const(currentItems)) {
        QString label = "#" + m.id;
        if (m.fileUrl.isEmpty()) {
            label += "  •  unavailable";
        } else if (isVideoUrl(QUrl(m.fileUrl))) {
            label += "  •  VIDEO";
        }

        auto *item = new QListWidgetItem(placeholderIcon, label);
        item->setTextAlignment(Qt::AlignCenter);
        item->setToolTip(m.tooltip);
        item->setData(Qt::UserRole, m.fileUrl);
        item->setData(Qt::UserRole + 1, m.previewUrl);
        results->addItem(item);

        fetchThumbnail(m.previewUrl, item, activeApi);
    }

    QString text;
    if (activeApi == 0 && currentTotal > 0) {
        text = QString("%1 results shown (%2 total)").arg(currentItems.size()).arg(currentTotal);
    } else if (currentItems.isEmpty() && currentHidden == 0) {
        text = QStringLiteral("No results.");
    } else {
        text = QString("%1 results shown").arg(currentItems.size());
    }
    if (currentHidden > 0) {
        text += QString(" — %1 hidden by blacklist (read %2 API page%3)")
        .arg(currentHidden)
        .arg(currentApiPages)
        .arg(currentApiPages == 1 ? "" : "s");
    }
    if (currentItems.size() < PAGE_SIZE && hasNext) {
        text += " — fetch limit reached, press Next for more";
    }
    status->setText(text);
    updateTelemetry();
    animatePageTransition(results, 180);
}

void MediaFinder::updateBlacklistButton() {
    blacklistBtn->setText(blacklist.enabled()
    ? QString("Blacklist (%1)").arg(blacklist.ruleCount())
    : QStringLiteral("Blacklist: Off"));
}

void MediaFinder::openBlacklistDialog() {
    BlacklistDialog dlg(blacklist, this);
    if (dlg.exec() == QDialog::Accepted) {
        updateBlacklistButton();
        // Rebuild the current page with the new rules. Raw pages are cached, so
        // hidden posts are replaced right away without downloading again.
        if (haveResults) load(page, query, activeApi);
    }
}

// Saved posts, newest first. Double-click opens one in the normal viewer.
void MediaFinder::openFavorites() {
    resultsScroll = results->verticalScrollBar()->value();
    suggestionList->hide();
    delete favoritesPage;   // rebuilt each time, so it is always up to date

    favoritesPage = new QWidget;
    auto *back = new QPushButton("Back");
    back->setCursor(Qt::PointingHandCursor);
    connect(back, &QPushButton::clicked, this, &MediaFinder::closeFavorites);
    auto *esc = new QShortcut(QKeySequence(Qt::Key_Escape), favoritesPage);
    esc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(esc, &QShortcut::activated, this, &MediaFinder::closeFavorites);

    auto *header = new QHBoxLayout;
    header->addWidget(back);
    header->addWidget(new QLabel("Favorites"), 1);

    auto *list = favoritesList = new SmoothListWidget;
    list->setViewMode(QListView::IconMode);
    list->setIconSize(THUMB_SIZE);
    list->setGridSize(QSize(THUMB_SIZE.width() + 24, THUMB_SIZE.height() + 38));
    list->setResizeMode(QListView::Adjust);
    list->setMovement(QListView::Static);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->viewport()->installEventFilter(this);   // mouse Back button

    auto *layout = new QVBoxLayout(favoritesPage);
    layout->setContentsMargins(14, 12, 14, 10);
    const QJsonArray favorites = Config::instance().favorites;
    layout->addLayout(header);
    if (favorites.isEmpty())
        layout->addWidget(new QLabel("No favorites yet. Open an image or video and press Favorite."));
    layout->addWidget(list);

    QPixmap placeholder(THUMB_SIZE);
    placeholder.fill(QColor("#0d0003"));
    for (int i = favorites.size() - 1; i >= 0; --i) {
        const QJsonObject f = favorites.at(i).toObject();
        auto *item = new QListWidgetItem(QIcon(placeholder), f.value("title").toString(), list);
        item->setData(Qt::UserRole, f);

        const QString preview = f.value("preview").toString();
        if (preview.isEmpty()) continue;
        QNetworkRequest req{QUrl(preview)};
        if (f.value("api").toInt() == 0) applyBrowserHeaders(req);
        else applyE621UserAgent(req);
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        QNetworkReply *r = nam.get(req);
        connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
        connect(r, &QNetworkReply::finished, list, [r, item] {   // dropped if the window closes
            QPixmap pix;
            if (pix.loadFromData(r->readAll()))
                item->setIcon(QIcon(pix.scaled(THUMB_SIZE, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        });
    }

    connect(list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        const QJsonObject f = item->data(Qt::UserRole).toJsonObject();
        openInlineViewer(QUrl(f.value("url").toString()), f.value("title").toString(),
                         f.value("preview").toString(), f.value("api").toInt());
    });

    list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(list, &QListWidget::customContextMenuRequested, this, [this, list](const QPoint &pos) {
        QListWidgetItem *item = list->itemAt(pos);
        if (!item) return;
        const QJsonObject f = item->data(Qt::UserRole).toJsonObject();
        const QString urlStr = f.value("url").toString();
        if (urlStr.isEmpty()) return;
        const QString title = f.value("title").toString();
        const QString previewUrl = f.value("preview").toString();
        const int api = f.value("api").toInt();

        QMenu menu(this);
        menu.addAction("Open", [this, urlStr, title, previewUrl, api]() {
            openInCurrentTab(QUrl(urlStr), title, previewUrl, api);
        });
        menu.addAction("Open in New Tab", [this, urlStr, title, previewUrl, api]() {
            openInNewTab(QUrl(urlStr), title, previewUrl, api);
        });
        menu.addAction("Copy URL", [this, urlStr]() {
            QGuiApplication::clipboard()->setText(urlStr);
            status->setText("Media URL copied to clipboard.");
        });
        menu.exec(list->mapToGlobal(pos));
    });

    rootStack->addWidget(favoritesPage);
    rootStack->setCurrentWidget(favoritesPage);
    list->setFocus();
    animatePageTransition(favoritesPage);
}

void MediaFinder::closeFavorites() {
    showListPage(searchPageWidget, results, resultsScroll);
}

// Returns to a list page at the scroll position it was left at.
void MediaFinder::showListPage(QWidget *target, QListWidget *list, int scroll) {
    if (target == searchPageWidget) {
        mediaTabWidget->setCurrentIndex(0);
        rootStack->setCurrentWidget(mediaTabWidget);
    } else {
        rootStack->setCurrentWidget(target);
    }
    animatePageTransition(target);
    list->setFocus();
    QTimer::singleShot(0, list, [list, scroll] {   // after the list has its size again
        list->doItemsLayout();
        list->verticalScrollBar()->setValue(scroll);
    });
}

void MediaFinder::openSettings() {
    SetupDialog dlg(Config::instance(), SetupDialog::Settings, this);
    dlg.exec();   // saves itself; new credentials are used by the next request
}

void MediaFinder::fail(const QString &msg) {
    loading = false;
    if (loadingTimer) loadingTimer->stop();
    status->setText("Error: " + msg);
    setNav(hasNext);   // restore buttons to match the page that is still on screen
}

void MediaFinder::setNav(bool hasNextPage) {
    const bool idle = !loading;
    prevBtn->setEnabled(idle && page > 0);
    nextBtn->setEnabled(idle && hasNextPage);
    pageBox->setEnabled(idle && haveResults && (page > 0 || hasNextPage));
}

// ------------------------------------------------------------------ thumbnails

void MediaFinder::cancelPendingThumbnails() {
    for (QNetworkReply *tr : std::as_const(thumbReplies)) {
        tr->disconnect(this);
        tr->abort();
        tr->deleteLater();
    }
    thumbReplies.clear();
}

void MediaFinder::fetchThumbnail(const QString &urlStr, QListWidgetItem *item, int api) {
    if (urlStr.isEmpty()) return;

    QNetworkRequest req{QUrl(urlStr)};
    if (api == 0) {
        applyBrowserHeaders(req);
    } else {
        applyE621UserAgent(req);
    }
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                     QNetworkRequest::PreferCache);
    req.setTransferTimeout(15000);

    QNetworkReply *tReply = nam.get(req);
    thumbReplies.insert(tReply);

    connect(tReply, &QNetworkReply::finished, this, [this, tReply, item]() {
        thumbReplies.remove(tReply);
        tReply->deleteLater();

        if (tReply->error() != QNetworkReply::NoError) return;

        QPixmap pix;
        if (pix.loadFromData(tReply->readAll())) {
            constexpr int padding = 10;
            QSize innerSize(THUMB_SIZE.width() - padding * 2, THUMB_SIZE.height() - padding * 2);
            QPixmap scaled = pix.scaled(innerSize, Qt::KeepAspectRatio,
                                              Qt::SmoothTransformation);

            QPixmap padded(THUMB_SIZE);
            padded.fill(QColor("#020408"));

            QPainter painter(&padded);
            int x = (THUMB_SIZE.width() - scaled.width()) / 2;
            int y = (THUMB_SIZE.height() - scaled.height()) / 2;
            painter.drawPixmap(x, y, scaled);
            painter.end();

            item->setIcon(QIcon(padded));
        }
    });
}
