#include "mediaviewer.h"
#include "config.h"
#include <QAbstractNetworkCache>

#include <QAudioOutput>
#include <QBuffer>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QEvent>
#include <QFileDialog>
#include <QFile>
#include <QJsonObject>
#include <QJsonArray>
#include <QTcpServer>
#include <QTcpSocket>
#include <memory>
#include <QGraphicsBlurEffect>
#include <QGraphicsOpacityEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QMovie>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSettings>
#include <QShowEvent>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <QMessageBox>

#include "util.h"
#include "widgets.h"

namespace {

    void fadeInWidget(QWidget *w, int durationMs = 200) {
        if (!w) return;
        auto *effect = new QGraphicsBlurEffect(w);
        effect->setBlurHints(QGraphicsBlurEffect::PerformanceHint);
        w->setGraphicsEffect(effect);
        auto *anim = new QPropertyAnimation(effect, "blurRadius", w);
        anim->setDuration(durationMs);
        anim->setStartValue(10.0);
        anim->setEndValue(0.0);
        anim->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(anim, &QPropertyAnimation::finished, w, [w]() {
            w->setGraphicsEffect(nullptr);
        });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
    constexpr const char *kAudioVolumeKey = "video/audioVolume";
    constexpr const char *kAudioMutedKey  = "video/audioMuted";

    // Offline copy of a favorite, named by a hash of its URL.
    QString favoritePath(const QUrl &url) {
        return Config::dir() + "/favorites/"
            + QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha1).toHex()
            + ".enc";
    }

    bool isFavorite(const QUrl &url) {
        for (const auto &f : std::as_const(Config::instance().favorites))
            if (f.toObject().value("url").toString() == url.toString()) return true;
        return false;
    }
} // namespace

MediaViewer::MediaViewer(const QUrl &mediaUrl, const QString &title, QNetworkAccessManager *nam,
                         int apiType, const QString &previewUrl, QWidget *parent)
: QWidget(parent), mediaUrl(mediaUrl) {
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(10);

    auto *headerBar = new QHBoxLayout;
    headerBar->setSpacing(8);

    auto *backBtn = new QPushButton("Back");
    backBtn->setCursor(Qt::PointingHandCursor);
    backBtn->setToolTip("Back to search (or mouse Back button)");
    connect(backBtn, &QPushButton::clicked, this, &MediaViewer::goBack);

    auto *titleLabel = new QLabel(title);
    titleLabel->setStyleSheet("font-weight: bold;");
    titleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    downloadBtn = new QPushButton("Download");
    downloadBtn->setCursor(Qt::PointingHandCursor);
    downloadBtn->setToolTip("Save media file to disk (Ctrl+S)");
    connect(downloadBtn, &QPushButton::clicked, this, &MediaViewer::downloadMedia);

    headerBar->addWidget(backBtn);
    headerBar->addWidget(titleLabel, 1);
    // Favorites live in the encrypted config file, matched by media URL.
    auto indexOfThis = [url = mediaUrl.toString()] {
        const QJsonArray &list = Config::instance().favorites;
        for (int i = 0; i < list.size(); ++i)
            if (list.at(i).toObject().value("url").toString() == url) return i;
        return -1;
    };
    auto *favBtn = new QPushButton(indexOfThis() < 0 ? "Favorite" : "Unfavorite");
    favBtn->setCursor(Qt::PointingHandCursor);
    connect(favBtn, &QPushButton::clicked, this, [=, url = mediaUrl.toString()] {
        Config &cfg = Config::instance();
        const QJsonArray before = cfg.favorites;
        const int i = indexOfThis();
        if (i >= 0)
            cfg.favorites.removeAt(i);
        else
            cfg.favorites.append(QJsonObject{{"url", url}, {"preview", previewUrl},
                                             {"title", title}, {"api", apiType}});
        if (!cfg.save()) {
            cfg.favorites = before;
            QMessageBox::warning(this, "Favorites", "Could not write " + Config::filePath());
        }
        favBtn->setText(indexOfThis() < 0 ? "Favorite" : "Unfavorite");
        saveFavorite();
    });

    headerBar->addWidget(favBtn);
    headerBar->addWidget(downloadBtn);

    auto *headerCard = new QFrame;
    headerCard->setObjectName("toolbarCard");
    headerCard->setLayout(headerBar);
    layout->addWidget(headerCard);

    mediaCache = nam->cache();
    // A saved favorite is decrypted into memory only; if unreadable, it is fetched again.
    QFile saved(favoritePath(mediaUrl));
    if (saved.open(QIODevice::ReadOnly))
        rawMediaData = Config::instance().unseal(saved.readAll());
    if (isVideoUrl(mediaUrl)) {
        setupVideoPlayer(mediaUrl, nam, apiType, layout);
    } else {
        setupImageViewer(mediaUrl, nam, apiType, layout);
    }
}

MediaViewer::~MediaViewer() {
    if (imageReply) {
        imageReply->disconnect(this);
        imageReply->abort();
        imageReply->deleteLater();
        imageReply = nullptr;
    }
    if (movie) movie->stop();
    // Close the download and local stream before stopping the player: stopping can
    // wait on a player thread that is itself waiting for this stream.
    if (fullReply) {
        fullReply->disconnect();
        fullReply->abort();
        fullReply->deleteLater();
    }
    qDeleteAll(findChildren<QTcpServer *>(Qt::FindDirectChildrenOnly));
    if (player) {
        player->stop();
        player->setSource(QUrl());
    }
    // Removed on close, not on click, so the open viewer can still use the file.
    if (!isFavorite(mediaUrl)) QFile::remove(favoritePath(mediaUrl));
}

// Does nothing until the media has fully arrived; called again when it has.
void MediaViewer::saveFavorite() {
#if !defined(Q_OS_ANDROID)   // no libsodium there, so no offline copies
    if (!isFavorite(mediaUrl)) return;
    if (mediaCache) mediaCache->remove(mediaUrl);   // drop the unencrypted cached copy
    const QString path = favoritePath(mediaUrl);
    if (rawMediaData.isEmpty() || Config::instance().unseal([&path] {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        }()) == rawMediaData) return;
    const QByteArray sealed = Config::instance().seal(rawMediaData);
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);   // never leaves a half-written copy
    if (!file.open(QIODevice::WriteOnly) || sealed.isEmpty() || file.write(sealed) != sealed.size() || !file.commit())
        QMessageBox::warning(this, "Favorites", "Could not save an offline copy:\n" + file.errorString());
#endif
}

void MediaViewer::goBack() {
    if (imageReply) {
        imageReply->disconnect(this);
        imageReply->abort();
        imageReply->deleteLater();
        imageReply = nullptr;
    }
    if (movie) movie->stop();
    if (player) player->stop();
    emit backRequested();
}

void MediaViewer::downloadMedia() {
    if (rawMediaData.isEmpty()) {
        if (!mediaNam) return;   // image still loading
        downloadBtn->setEnabled(false);
        downloadBtn->setText("Downloading…");
        auto *r = mediaNam->get(mediaRequest);
        connect(r, &QNetworkReply::finished, this, [this, r] {
            r->deleteLater();
            downloadBtn->setEnabled(true);
            downloadBtn->setText("Download");
            if (r->error() == QNetworkReply::NoError) rawMediaData = r->readAll();
            if (rawMediaData.isEmpty())
                QMessageBox::warning(this, "Save Error", "Download failed:\n" + r->errorString());
            else
                downloadMedia();
        });
        return;
    }
    QString defaultName = mediaUrl.fileName();
    if (defaultName.isEmpty()) defaultName = "media_download";

#if defined(Q_OS_ANDROID)
    const QString dirPath = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QDir().mkpath(dirPath);
    const QString filePath = dirPath + "/" + defaultName;
#else
    const QString filePath = QFileDialog::getSaveFileName(
        this, "Save Media", QDir::homePath() + "/" + defaultName);
    if (filePath.isEmpty()) return;
#endif

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, "Save Error", "Could not open file for writing:\n" + file.errorString());
        return;
    }

    if (file.write(rawMediaData) != rawMediaData.size()) {
        QMessageBox::warning(this, "Save Error", "Failed to write complete data to file:\n" + file.errorString());
    } else {
        QMessageBox::information(this, "Success", "Media saved successfully to:\n" + filePath);
    }
    file.close();
}

void MediaViewer::togglePlayPause() {
    if (!player || !playPauseBtn) return;
    playPauseBtn->click();
}

void MediaViewer::play() {
    if (!player) return;
    userPaused = false;
    if (player->playbackState() == QMediaPlayer::StoppedState) {
        player->setPosition(0);
    }
    player->play();
    emit playbackStateChanged();
}

void MediaViewer::pause() {
    if (!player) return;
    userPaused = true;
    player->pause();
    emit playbackStateChanged();
}

bool MediaViewer::isPlaying() const {
    return player && player->playbackState() == QMediaPlayer::PlayingState;
}

double MediaViewer::volume() const {
    return audioOutput ? audioOutput->volume() : 1.0;
}

void MediaViewer::setVolume(double v) {
    if (audioOutput) audioOutput->setVolume(static_cast<float>(v));
}

qint64 MediaViewer::positionMs() const {
    return player ? player->position() : 0;
}

bool MediaViewer::eventFilter(QObject *obj, QEvent *event) {
    if (event->type() == QEvent::MouseButtonPress) {
        auto *me = static_cast<QMouseEvent *>(event);
        if (me->button() == Qt::BackButton) {
            goBack();
            return true;
        }
        // Click on the video widget toggles play/pause.
        if (videoWidget && obj == videoWidget && me->button() == Qt::LeftButton) {
            togglePlayPause();
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}

void MediaViewer::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::BackButton) {
        goBack();
        return;
    }
    QWidget::mousePressEvent(event);
}

void MediaViewer::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Space) {
        togglePlayPause();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_MediaPlay || event->key() == Qt::Key_MediaTogglePlayPause) {
        togglePlayPause();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Backspace) {
        goBack();
        event->accept();
        return;
    }
    if (event->modifiers() & Qt::ControlModifier) {
        if (event->key() == Qt::Key_S) {
            downloadMedia();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_C) {
            if (QGuiApplication::clipboard()) {
                QGuiApplication::clipboard()->setText(mediaUrl.toString());
            }
            event->accept();
            return;
        }
    }
    if (event->key() == Qt::Key_F || event->key() == Qt::Key_F11) {
        if (windowState() & Qt::WindowFullScreen)
            setWindowState(windowState() & ~Qt::WindowFullScreen);
        else
            setWindowState(windowState() | Qt::WindowFullScreen);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_M && audioOutput) {
        audioOutput->setMuted(!audioOutput->isMuted());
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void MediaViewer::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    QTimer::singleShot(0, this, &MediaViewer::updateImageDisplay);
    if (player) setFocus();
}

void MediaViewer::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    if (zoomMode != OriginalSize) updateImageDisplay();
}

QString MediaViewer::formatTime(qint64 ms) const {
    const qint64 totalSecs = ms / 1000;
    const qint64 secs = totalSecs % 60;
    const qint64 mins = totalSecs / 60;
    return QString("%1:%2").arg(mins, 2, 10, QChar('0')).arg(secs, 2, 10, QChar('0'));
}

void MediaViewer::setupVideoPlayer(const QUrl &videoUrl, QNetworkAccessManager *nam,
                                   int apiType, QVBoxLayout *layout) {
    QSettings settings;
    const int savedVolPercent = qBound(0, settings.value(kAudioVolumeKey, 75).toInt(), 100);
    const bool savedMuted = settings.value(kAudioMutedKey, false).toBool();

    if (!nam->cache()) {
        auto *cache = new QNetworkDiskCache(nam);
        cache->setCacheDirectory(
            QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/http");
        cache->setMaximumCacheSize(512LL * 1024 * 1024);
        nam->setCache(cache);
    }

    videoWidget = new QVideoWidget(this);
    videoWidget->installEventFilter(this);
    videoWidget->setCursor(Qt::PointingHandCursor);
    videoWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    videoWidget->setMinimumSize(1, 1);

    player = new QMediaPlayer(this);
    audioOutput = new QAudioOutput(this);
    audioOutput->setVolume(savedVolPercent / 100.0f);
    audioOutput->setMuted(savedMuted);

    player->setAudioOutput(audioOutput);
    player->setVideoOutput(videoWidget);
    player->setLoops(QMediaPlayer::Infinite);

    playPauseBtn = new QPushButton("Pause");
    auto *muteBtn = new QPushButton(savedMuted ? "Unmute" : "Mute");
    muteBtn->setCheckable(true);
    muteBtn->setChecked(savedMuted);

    auto *seekSlider = new ClickableSlider(Qt::Horizontal, this);
    seekSlider->setRange(0, 0);

    auto *timeLabel = new QLabel("00:00 / 00:00", this);
    timeLabel->setObjectName("statusLabel");
    timeLabel->setMinimumWidth(85);
    timeLabel->setAlignment(Qt::AlignCenter);

    auto *volumeSlider = new ClickableSlider(Qt::Horizontal, this);
    volumeSlider->setRange(0, 100);
    volumeSlider->setValue(savedVolPercent);
    volumeSlider->setFixedWidth(100);
    volumeSlider->setToolTip("Volume");

    auto *statusLbl = new QLabel("Buffering…");
    statusLbl->setObjectName("statusLabel");
    statusLbl->setWordWrap(true);

    auto *controls = new QHBoxLayout;
    controls->setSpacing(10);
    controls->addWidget(playPauseBtn);
    controls->addWidget(seekSlider, 1);
    controls->addWidget(timeLabel);
    controls->addWidget(muteBtn);
    controls->addWidget(volumeSlider);

    auto *controlsCard = new QFrame;
    controlsCard->setObjectName("playerControlsCard");
    controlsCard->setLayout(controls);

    layout->addWidget(videoWidget, 1);
    layout->addWidget(controlsCard);
    layout->addWidget(statusLbl);

    connect(playPauseBtn, &QPushButton::clicked, this, [this]() {
        if (player->playbackState() == QMediaPlayer::PlayingState) {
            userPaused = true;
            player->pause();
            playPauseBtn->setText("Play");
        } else {
            userPaused = false;
            player->play();
            playPauseBtn->setText("Pause");
        }
    });

    connect(muteBtn, &QPushButton::toggled, this, [this, muteBtn](bool muted) {
        audioOutput->setMuted(muted);
        muteBtn->setText(muted ? "Unmute" : "Mute");
        QSettings s;
        s.setValue(kAudioMutedKey, muted);
    });

    connect(volumeSlider, &QSlider::valueChanged, this, [this, muteBtn](int value) {
        audioOutput->setVolume(value / 100.0f);
        QSettings s;
        s.setValue(kAudioVolumeKey, value);
        if (value > 0 && muteBtn->isChecked()) muteBtn->setChecked(false);
    });

        connect(player, &QMediaPlayer::durationChanged, this,
                [seekSlider, timeLabel, this](qint64 duration) {
                    seekSlider->setMaximum(static_cast<int>(duration));
                    timeLabel->setText(formatTime(player->position()) + " / " + formatTime(duration));
                });

        connect(player, &QMediaPlayer::positionChanged, this,
                [seekSlider, timeLabel, this](qint64 pos) {
                    if (!seekSlider->isSliderDown())
                        seekSlider->setValue(static_cast<int>(pos));
                    timeLabel->setText(formatTime(pos) + " / " + formatTime(player->duration()));
                });

        connect(seekSlider, &QSlider::sliderMoved, this, [this](int pos) {
            player->setPosition(pos);
        });

        connect(player, &QMediaPlayer::mediaStatusChanged, this,
                [this, statusLbl](QMediaPlayer::MediaStatus st) {
                    if (st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia) {
                        if (!userPaused && player->playbackState() != QMediaPlayer::PlayingState)
                            player->play();
                        statusLbl->setText("Playing");
                        playPauseBtn->setText(
                            player->playbackState() == QMediaPlayer::PlayingState ? "Pause" : "Play");
                        emit playbackStarted();
                    } else if (st == QMediaPlayer::BufferingMedia) {
                        statusLbl->setText("Buffering…");
                    } else if (st == QMediaPlayer::StalledMedia) {
                        statusLbl->setText("Stalled — waiting for data…");
                    }
                });

        connect(player, &QMediaPlayer::playbackStateChanged, this,
                [this](QMediaPlayer::PlaybackState st) {
                    if (playPauseBtn)
                        playPauseBtn->setText(st == QMediaPlayer::PlayingState ? "Pause" : "Play");
                });

        connect(player, &QMediaPlayer::errorOccurred, this,
                [statusLbl](QMediaPlayer::Error, const QString &message) {
                    statusLbl->setText("Playback error: " + message);
                });

        // Stream straight from the URL so playback starts while the file is still arriving.
    // The Download button fetches its own copy when asked (see downloadMedia).
    mediaNam = nam;
    mediaRequest = QNetworkRequest(videoUrl);
    if (apiType == 0) {
        applyBrowserHeaders(mediaRequest);
    } else {
        applyE621UserAgent(mediaRequest);
    }
    mediaRequest.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
    if (!rawMediaData.isEmpty()) {   // saved favorite: play it from memory
        videoData = rawMediaData;
        fullSize = videoData.size();
        player->setSource(streamThroughApp(videoUrl));
        player->play();
        return;
    }
    // Download the whole file in the background and play from that copy as it
    // grows, so skipping around needs no network once it is complete.
    QNetworkReply *full = nam->get(mediaRequest);
    fullReply = full;
    downloadBtn->setEnabled(false);   // re-enabled when the copy is ready
    auto start = [this, videoUrl] {
        if (player->source().isEmpty()) {
            player->setSource(streamThroughApp(videoUrl));
            player->play();
        }
    };
    connect(full, &QNetworkReply::metaDataChanged, this, [this, full, start] {
        const int code = full->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (code != 200) return;
        fullSize = full->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        start();
    });
    connect(full, &QNetworkReply::readyRead, this, [this, full] { videoData += full->readAll(); });
    connect(full, &QNetworkReply::downloadProgress, this, [this, statusLbl](qint64 got, qint64 total) {
        if (total > 0 && got < total)
            statusLbl->setText(QString("Downloading in background… %1%").arg(got * 100 / total));
    });
    connect(full, &QNetworkReply::finished, this, [this, full, start, statusLbl] {
        full->deleteLater();
        downloadBtn->setEnabled(true);
        if (full->error() != QNetworkReply::NoError) {
            statusLbl->setText("Download error: " + full->errorString());
        } else {
            videoData += full->readAll();
            fullSize = videoData.size();
            rawMediaData = videoData;   // shared, not a second copy
            statusLbl->setText("Fully downloaded");
            saveFavorite();
        }
        start();
    });
    // Viewer closed: stop downloading.
    connect(this, &QObject::destroyed, full, [full] { full->disconnect(); full->abort(); full->deleteLater(); });
}

// The player cannot send our headers itself, so it reads from a local address and
// each of its requests is forwarded to the site as the bytes arrive.
QUrl MediaViewer::streamThroughApp(const QUrl &url) {
    auto *server = new QTcpServer(this);
    if (!server->listen(QHostAddress::LocalHost)) return url;

    connect(server, &QTcpServer::newConnection, this, [this, server] {
        QTcpSocket *sock = server->nextPendingConnection();
        connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        connect(sock, &QTcpSocket::readyRead, sock, [this, sock] {
            if (sock->property("started").toBool() || !sock->peek(16384).contains("\r\n\r\n")) return;
            sock->setProperty("started", true);

            QNetworkRequest req = mediaRequest;
            req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
            req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
            req.setRawHeader("Accept-Encoding", "identity");
            const QList<QByteArray> lines = sock->readAll().split('\n');
            for (const QByteArray &line : lines)
                if (line.toLower().startsWith("range:")) req.setRawHeader("Range", line.mid(6).trimmed());

            // Serve from the background copy unless the player wants a part far ahead of it.
            const QByteArray range = req.rawHeader("Range");   // "bytes=123-"
            const qint64 from = range.mid(6, range.indexOf('-') - 6).toLongLong();
            const bool haveAll = !rawMediaData.isEmpty();
            if (fullSize > 0 && from < fullSize && (haveAll || (fullReply && from <= videoData.size() + 2000000))) {
                sock->write("HTTP/1.1 206 Partial Content\r\nConnection: close\r\nAccept-Ranges: bytes\r\n"
                            "Content-Length: " + QByteArray::number(fullSize - from) +
                            "\r\nContent-Range: bytes " + QByteArray::number(from) + "-" +
                            QByteArray::number(fullSize - 1) + "/" + QByteArray::number(fullSize) + "\r\n\r\n");
                auto pos = std::make_shared<qint64>(from);
                auto pump = [this, sock, pos] {
                    while (*pos < videoData.size() && sock->bytesToWrite() < 1000000) {
                        const QByteArray chunk = videoData.mid(*pos, 262144);
                        sock->write(chunk);
                        *pos += chunk.size();
                    }
                    if (*pos >= fullSize || (!fullReply && *pos >= videoData.size())) sock->disconnectFromHost();
                };
                connect(sock, &QTcpSocket::bytesWritten, sock, pump);
                if (fullReply) {
                    connect(fullReply, &QNetworkReply::readyRead, sock, pump);
                    connect(fullReply, &QNetworkReply::finished, sock, pump);
                }
                pump();
                return;
            }

            QNetworkReply *r = mediaNam->get(req);
            auto sendHead = [sock, r] {
                const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                if (sock->property("head").toBool() || code == 0 || (code >= 300 && code < 400)) return;
                sock->setProperty("head", true);
                QByteArray head = "HTTP/1.1 " + QByteArray::number(code) + " OK\r\nConnection: close\r\n";
                for (const char *name : {"Content-Type", "Content-Length", "Content-Range", "Accept-Ranges"})
                    if (r->hasRawHeader(name)) head += QByteArray(name) + ": " + r->rawHeader(name) + "\r\n";
                sock->write(head + "\r\n");
            };
            connect(r, &QNetworkReply::readyRead, sock, [sock, r, sendHead] {
                sendHead();
                sock->write(r->readAll());
            });
            connect(r, &QNetworkReply::finished, sock, [sock, r, sendHead] {
                sendHead();
                sock->write(r->readAll());
                sock->disconnectFromHost();
            });
            // Player closed the connection (seek or Back): stop downloading.
            connect(sock, &QObject::destroyed, r, [r] { r->disconnect(); r->abort(); r->deleteLater(); });
        });
    });
    return QUrl(QString("http://127.0.0.1:%1/%2").arg(server->serverPort()).arg(url.fileName()));
}

                                   void MediaViewer::setupImageViewer(const QUrl &imageUrl, QNetworkAccessManager *nam,
                                                                      int apiType, QVBoxLayout *layout) {
                                       imageLabel = new QLabel("Loading full image…");
                                       imageLabel->setAlignment(Qt::AlignCenter);
                                       imageLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
                                       imageLabel->installEventFilter(this);

                                       scrollArea = new SmoothScrollArea;
                                       scrollArea->setWidget(imageLabel);
                                       scrollArea->setWidgetResizable(true);
                                       scrollArea->setAlignment(Qt::AlignCenter);
                                       scrollArea->setFrameShape(QFrame::StyledPanel);
                                       scrollArea->installEventFilter(this);
                                       if (scrollArea->viewport())
                                           scrollArea->viewport()->installEventFilter(this);

                                       fitWinBtn  = new QPushButton("Fit Window");
                                       fitWidthBtn = new QPushButton("Fit Width");
                                       origBtn    = new QPushButton("Original (100%)");

                                       for (auto *btn : {fitWinBtn, fitWidthBtn, origBtn})
                                           btn->setCheckable(true);
                                           fitWinBtn->setChecked(true);

                                           connect(fitWinBtn,   &QPushButton::clicked, this, [this]() { setZoomMode(FitWindow); });
                                           connect(fitWidthBtn, &QPushButton::clicked, this, [this]() { setZoomMode(FitWidth); });
                                           connect(origBtn,     &QPushButton::clicked, this, [this]() { setZoomMode(OriginalSize); });

                                           auto *topBar = new QHBoxLayout;
                                           topBar->setSpacing(8);
                                           topBar->addStretch();
                                           topBar->addWidget(fitWinBtn);
                                           topBar->addWidget(fitWidthBtn);
                                           topBar->addWidget(origBtn);

                                           layout->addLayout(topBar);
                                           layout->addWidget(scrollArea, 1);

    if (!rawMediaData.isEmpty()) {   // saved favorite
        QTimer::singleShot(0, this, [this] { showImage(rawMediaData); });
        return;
    }

                                           QNetworkRequest req(imageUrl);
                                           if (apiType == 0) {
                                               applyBrowserHeaders(req);
                                           } else {
                                               applyE621UserAgent(req);
                                           }
                                           req.setTransferTimeout(30000);

                                           imageReply = nam->get(req);
                                           imageReply->setParent(this);

                                           connect(imageReply, &QNetworkReply::finished, this, [this]() {
                                               QNetworkReply *reply = imageReply;
                                               imageReply = nullptr;
                                               if (!reply) return;
                                               reply->deleteLater();

                                               if (reply->error() != QNetworkReply::NoError) {
                                                   imageLabel->setText("Failed to load image: " + reply->errorString());
                                                   return;
                                               }

    showImage(reply->readAll());
    });
}

void MediaViewer::showImage(const QByteArray &data) {
    rawMediaData = data;
                                               saveFavorite();
                                               if (mediaUrl.path().endsWith(".gif", Qt::CaseInsensitive)) {
                                                   gifBuffer = new QBuffer(this);
                                                   gifBuffer->setData(data);
                                                   gifBuffer->open(QIODevice::ReadOnly);

                                                   movie = new QMovie(gifBuffer, QByteArray(), this);
                                                   if (!movie->isValid()) {
                                                       delete movie;
                                                       movie = nullptr;
                                                       imageLabel->setText("Invalid GIF data.");
                                                       return;
                                                   }
                                                   movie->jumpToFrame(0);
                                                   nativeGifSize = movie->currentPixmap().size();
                                                   imageLabel->setMovie(movie);
                                                   movie->start();
                                                   updateImageDisplay();
                                                   fadeInWidget(imageLabel);
                                                   return;
                                               }

                                               if (!fullPixmap.loadFromData(data)) {
                                                   imageLabel->setText("Unsupported or corrupted image format "
                                                   "(or larger than the image allocation limit).");
                                                   return;
                                               }

                                               if (fullPixmap.height() > fullPixmap.width() * 2.2)
                                                   setZoomMode(FitWidth);
                                               else
                                                   updateImageDisplay();
                                               fadeInWidget(imageLabel);
}

                                                                      void MediaViewer::setZoomMode(ZoomMode mode) {
                                                                          zoomMode = mode;
                                                                          if (fitWinBtn)   fitWinBtn->setChecked(mode == FitWindow);
                                                                          if (fitWidthBtn) fitWidthBtn->setChecked(mode == FitWidth);
                                                                          if (origBtn)     origBtn->setChecked(mode == OriginalSize);
                                                                          updateImageDisplay();
                                                                      }

                                                                      QSize MediaViewer::computeTargetSize(const QSize &nativeSize, const QSize &viewportSize) const {
                                                                          if (zoomMode == OriginalSize || nativeSize.isEmpty()) return nativeSize;
                                                                          if (zoomMode == FitWidth) {
                                                                              // Full window height, fixed width (stretches the picture to that shape).
            return nativeSize.scaled(qMin(900, viewportSize.width()), 1000000, Qt::KeepAspectRatio);
                                                                          }
                                                                          const QSize paddedViewport = viewportSize - QSize(32, 32);
                                                                          return nativeSize.scaled(paddedViewport.expandedTo(QSize(50, 50)), Qt::KeepAspectRatio);
                                                                      }

                                                                      void MediaViewer::updateImageDisplay() {
                                                                          if (!scrollArea || !imageLabel) return;

                                                                          if (zoomMode == FitWindow) {
                                                                              scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
                                                                              scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
                                                                              scrollArea->setWidgetResizable(true);
                                                                          } else {
                                                                              scrollArea->setHorizontalScrollBarPolicy(
                                                                                  zoomMode == FitWidth ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
                                                                              scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
                                                                              scrollArea->setWidgetResizable(false);
                                                                          }

                                                                          const QSize avail = scrollArea->viewport()->size();
                                                                          if (avail.width() <= 0 || avail.height() <= 0) return;


                                                                          if (movie) {
                                                                              const QSize target = computeTargetSize(nativeGifSize, avail);
                                                                              movie->setScaledSize(target);
                                                                              if (zoomMode != FitWindow)
                                                                                  imageLabel->resize(target);
                                                                              return;
                                                                          }

                                                                          if (fullPixmap.isNull()) return;

                                                                          const QSize target = computeTargetSize(fullPixmap.size(), avail);
                                                                          if (zoomMode == OriginalSize) {
                                                                              imageLabel->setPixmap(fullPixmap);
                                                                              imageLabel->resize(fullPixmap.size());
                                                                          } else {
                                                                              const QPixmap scaled =
                                                                              fullPixmap.scaled(target, zoomMode == FitWidth ? Qt::IgnoreAspectRatio : Qt::KeepAspectRatio,
                              Qt::SmoothTransformation);
                                                                              imageLabel->setPixmap(scaled);
                                                                              if (zoomMode != FitWindow)
                                                                                  imageLabel->resize(scaled.size());
                                                                          }
                                                                      }
