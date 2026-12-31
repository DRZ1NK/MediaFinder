#pragma once

#include <QHash>
#include <QList>
#include <QNetworkAccessManager>
#include <QSet>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>

#include "blacklist.h"
#if defined(Q_OS_LINUX)
#include "mpris.h"
#endif

class MediaViewer;
class QComboBox;
class QEvent;
class QLabel;
class PageBox;
class QShortcut;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QNetworkReply;
class QPushButton;
class QStackedWidget;
class QTabWidget;
class QTimer;
class SmoothListWidget;

// One search hit, independent of which site it came from.
struct MediaResult {
    QString id;
    QString previewUrl;
    QString fileUrl;
    QString tooltip;
    QStringList tags;   // all tags (used by the blacklist)
    QString rating;     // "s", "q", "e" (e621 only)
};

// Result of parsing one API response.
struct ParsedPage {
    QList<MediaResult> items;
    int rawCount = 0;     // posts the API returned (used for "is there a next page")
    int total = -1;       // total hit count if the API reports it, else -1
    QString error;        // non-empty = parsing failed
};

class MediaFinder : public QWidget {
    Q_OBJECT
public:
    MediaFinder();
    ~MediaFinder() override;

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    // Position in the raw (unfiltered) result stream: which API page, and which
    // post inside it. Each displayed page remembers where it starts, so pages
    // stay full even when the blacklist hides posts.
    struct Cursor {
        int apiPage = 0;
        int offset = 0;
    };

    // search / pagination
    void newSearch();
    void load(int page, const QString &tags, int api, bool refresh = false);
    void requestRawPage(int apiPage);                       // starts one API request
    void onFinished();                                      // one API page arrived
    void assemble();                                        // collects posts until the page is full
    void finishAssembly(const Cursor &end, bool nextAvailable);
    void showPage();                                        // draws the committed page
    void fail(const QString &msg);
    void setNav(bool hasNextPage);
    void jumpTo(int pageNumber);                            // 1-based, from the page box

    // inline viewer
    void openViewer(const QUrl &url, const QString &title, const QString &previewUrl, int api, bool newTab);
    void closeViewer();
    void showTabs();
    void updateTabs();
    void showList();
    void setActiveViewer(MediaViewer *viewer);
    MediaViewer *currentViewer() const;
    void openFavorites();
    void closeFavorites();
    void showListPage(QWidget *target, QListWidget *list, int scroll);

    // blacklist
    void updateBlacklistButton();
    void openBlacklistDialog();
    void openSettings();

    // thumbnails
    void fetchThumbnail(const QString &urlStr, QListWidgetItem *item, int api);
    void cancelPendingThumbnails();

    // autocomplete
    void setupAutocompleteList();
    void fetchAutocomplete();
    void cancelAutocomplete();

    // animation & transitions
    void animatePageTransition(QWidget *widget, int durationMs = 220);
    void updateTelemetry();

    QNetworkAccessManager nam;
    QNetworkReply *reply = nullptr;
    QNetworkReply *acReply = nullptr;
    QSet<QNetworkReply *> thumbReplies;

    QComboBox *apiSelector;
    QLineEdit *searchBar;
    QListWidget *suggestionList;
    QTimer *acTimer = nullptr;
    QPushButton *searchBtn, *prevBtn, *nextBtn, *blacklistBtn, *settingsBtn, *favoritesBtn;
    QStackedWidget *rootStack;
    QTabWidget *mediaTabWidget;
    QWidget *searchPageWidget;
    QWidget *favoritesPage = nullptr;
    QListWidget *favoritesList = nullptr;
    QWidget *listPage = nullptr;      // list to return to from the viewers
    QWidget *preview = nullptr;       // the viewer a normal open reuses
    QPushButton *tabsBtn = nullptr;
    int resultsScroll = 0, favoritesScroll = 0;
    SmoothListWidget *results;
    MediaViewer *activeViewer = nullptr;
    QSize savedWindowSize;
    bool viewerExpanded = false;
    PageBox *pageBox;
    QLabel *status;
    QLabel *promptLabel = nullptr;
    QLabel *telemetryLabel = nullptr;
    QTimer *clockTimer = nullptr;
    bool cursorOn = true;

    // State of what is currently on screen. Only updated after a request succeeds,
    // so a failed request never leaves the page counter out of sync with the list.
    QString query;
    int page = 0;
    int activeApi = 0;
    bool hasNext = false;
    bool haveResults = false;
    QList<MediaResult> currentItems;   // what is on screen (already filtered)
    int currentHidden = 0;             // posts hidden by the blacklist on this page
    int currentTotal = -1;             // Rule34 total hit count, if known
    int currentApiPages = 0;           // API pages read to build this page (for the status bar)
    QList<Cursor> pageStarts;          // pageStarts[n] = where displayed page n starts
    QHash<int, ParsedPage> rawPages;   // raw API pages of this search (never refetched)
    Blacklist blacklist;
#if defined(Q_OS_LINUX)
    MprisPlayer mpris;
#endif

    // State of the page currently being loaded.
    bool loading = false;
    QTimer *loadingTimer = nullptr;
    int loadingFrame = 0;
    bool pendingFresh = false;         // true = new search, false = paging / re-filtering
    QString pendingQuery;
    int pendingPage = 0;
    int pendingApi = 0;
    Cursor cursor;                     // next raw post to read
    QHash<int, ParsedPage> workRaw;    // raw pages available to this load
    QList<MediaResult> assembled;      // visible posts collected so far
    int assembledHidden = 0;
    int rawPagesUsed = 0;
    int requestedApiPage = 0;
    int workTotal = -1;
    int workApiPages = 0;
};
