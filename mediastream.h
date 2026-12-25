#pragma once

#include <QByteArray>
#include <QMutex>
#include <QNetworkRequest>
#include <QObject>
#include <QThread>
#include <QUrl>

// A local address the video player reads from. It runs on its own thread, so it
// keeps answering even while the window is busy (for example closing the player).
class MediaStream : public QObject {
    Q_OBJECT
public:
    explicit MediaStream(const QNetworkRequest &request);
    ~MediaStream() override;   // closes every connection, then stops the thread

    QUrl start();              // the local URL, or the original one if that fails

    // Fed by the background download.
    void setFullSize(qint64 size);
    void append(const QByteArray &chunk);
    void finish(bool ok);
    QByteArray data() const;

signals:
    void grew();

private:
    void serve(class QTcpSocket *sock);   // runs on the stream thread

    const QNetworkRequest request;
    mutable QMutex mutex;      // guards the four fields below
    QByteArray buffer;
    qint64 fullSize = -1;
    bool done = false;
    bool failed = false;

    QThread thread;
    QObject *worker;           // lives on `thread`, owns the server and requests
    class QNetworkAccessManager *nam = nullptr;
};
