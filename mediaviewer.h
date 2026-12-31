#pragma once

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>

#include <QPixmap>
#include <QSize>
#include <QUrl>
#include <QWidget>

class QAudioOutput;
class QBuffer;
class QEvent;
class QHideEvent;
class QLabel;
class QMediaPlayer;
class QMovie;
class QNetworkAccessManager;
class QNetworkReply;
class QPushButton;
class QResizeEvent;
class QScrollArea;
class QShowEvent;
class QVBoxLayout;
class QVideoWidget;

class MediaViewer : public QWidget {
    Q_OBJECT
public:
    enum ZoomMode { FitWindow, FitWidth, OriginalSize };

    MediaViewer(const QUrl &mediaUrl, const QString &title, QNetworkAccessManager *nam,
                int apiType, const QString &previewUrl = QString(), QWidget *parent = nullptr);
    ~MediaViewer() override;

    void togglePlayPause();
    void play();
    void pause();
    bool isPlaying() const;
    double volume() const;
    void setVolume(double v);
    qint64 positionMs() const;
    bool pausedByUser() const { return userPaused; }
    void resumeFrom(qint64 ms, bool paused) { startMs = ms; userPaused = paused; }
    bool favoritePending() const;

signals:
    void backRequested();
    void playbackStarted();  // emitted when video actually begins playing
    void playbackStateChanged();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void goBack();
    void downloadMedia();
    void saveFavorite();
    void showImage(const QByteArray &data);
    void setupVideoPlayer(const QUrl &videoUrl, QNetworkAccessManager *nam, int apiType,
                          QVBoxLayout *layout);
    void setupImageViewer(const QUrl &imageUrl, QNetworkAccessManager *nam, int apiType,
                          QVBoxLayout *layout);
    void setZoomMode(ZoomMode mode);
    QSize computeTargetSize(const QSize &nativeSize, const QSize &viewportSize) const;
    void updateImageDisplay();
    QString formatTime(qint64 ms) const;

    QUrl mediaUrl;
    QNetworkReply *imageReply = nullptr;

    QScrollArea *scrollArea = nullptr;
    QLabel *imageLabel = nullptr;
    QPushButton *fitWinBtn = nullptr;
    QPushButton *fitWidthBtn = nullptr;
    QPushButton *origBtn = nullptr;
    QPushButton *downloadBtn = nullptr;
    ZoomMode zoomMode = FitWindow;

    QPixmap fullPixmap;
    QBuffer *gifBuffer = nullptr;
    QMovie *movie = nullptr;
    QSize nativeGifSize;
    QByteArray rawMediaData;
    QNetworkAccessManager *mediaNam = nullptr;   // set for videos only
    QNetworkRequest mediaRequest;
    QPointer<QNetworkReply> fullReply;   // background download of a video
    class MediaStream *stream = nullptr; // what the player reads from

    QMediaPlayer *player = nullptr;
    QAudioOutput *audioOutput = nullptr;
    QVideoWidget *videoWidget = nullptr;
    QPushButton *playPauseBtn = nullptr;
    bool userPaused = false;
    qint64 startMs = 0;   // seek here once loaded
};
