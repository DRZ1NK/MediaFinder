#include "mediastream.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTcpServer>
#include <QTcpSocket>
#include <memory>

MediaStream::MediaStream(const QNetworkRequest &request) : request(request), worker(new QObject) {
    worker->moveToThread(&thread);
    connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
    thread.start();
}

MediaStream::~MediaStream() {
    thread.quit();
    thread.wait();
}

QUrl MediaStream::start() {
    quint16 port = 0;
    QMetaObject::invokeMethod(worker, [this, &port] {
        auto *server = new QTcpServer(worker);
        nam = new QNetworkAccessManager(worker);   // after the server: destroyed after its sockets
        if (!server->listen(QHostAddress::LocalHost)) return;
        port = server->serverPort();
        connect(server, &QTcpServer::newConnection, server, [this, server] {
            serve(server->nextPendingConnection());
        });
    }, Qt::BlockingQueuedConnection);
    if (!port) return request.url();
    return QUrl(QString("http://127.0.0.1:%1/%2").arg(port).arg(request.url().fileName()));
}

void MediaStream::setFullSize(qint64 size) {
    QMutexLocker lock(&mutex);
    fullSize = size;
}

void MediaStream::append(const QByteArray &chunk) {
    {
        QMutexLocker lock(&mutex);
        buffer += chunk;
    }
    emit grew();
}

void MediaStream::finish(bool ok) {
    {
        QMutexLocker lock(&mutex);
        done = true;
        failed = !ok;
        if (ok) fullSize = buffer.size();
    }
    emit grew();
}

QByteArray MediaStream::data() const {
    QMutexLocker lock(&mutex);
    return buffer;
}

// The player cannot send our headers itself, so each of its requests is answered
// from the background copy or forwarded to the site as the bytes arrive.
void MediaStream::serve(QTcpSocket *sock) {
    connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
    connect(sock, &QTcpSocket::readyRead, sock, [this, sock] {
        if (sock->property("started").toBool() || !sock->peek(16384).contains("\r\n\r\n")) return;
        sock->setProperty("started", true);

        QNetworkRequest req = request;
        req.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
        req.setRawHeader("Accept-Encoding", "identity");
        const QList<QByteArray> lines = sock->readAll().split('\n');
        for (const QByteArray &line : lines)
            if (line.toLower().startsWith("range:")) req.setRawHeader("Range", line.mid(6).trimmed());

        // Serve from the background copy unless the player wants a part far ahead of it.
        const QByteArray range = req.rawHeader("Range");   // "bytes=123-"
        const qint64 from = range.mid(6, range.indexOf('-') - 6).toLongLong();
        QMutexLocker lock(&mutex);
        const qint64 size = fullSize;
        const bool local = size > 0 && from < size && !failed && (done || from <= buffer.size() + 2000000);
        lock.unlock();

        if (local) {
            sock->write("HTTP/1.1 206 Partial Content\r\nConnection: close\r\nAccept-Ranges: bytes\r\n"
                        "Content-Length: " + QByteArray::number(size - from) +
                        "\r\nContent-Range: bytes " + QByteArray::number(from) + "-" +
                        QByteArray::number(size - 1) + "/" + QByteArray::number(size) + "\r\n\r\n");
            auto pos = std::make_shared<qint64>(from);
            auto pump = [this, sock, pos, size] {
                while (sock->state() == QAbstractSocket::ConnectedState && sock->bytesToWrite() < 1000000) {
                    QByteArray chunk;
                    {
                        QMutexLocker lock(&mutex);
                        if (*pos < buffer.size()) chunk = buffer.mid(*pos, 262144);
                    }
                    if (chunk.isEmpty()) break;
                    sock->write(chunk);
                    *pos += chunk.size();
                }
                QMutexLocker lock(&mutex);
                const bool finished = *pos >= size || (done && *pos >= buffer.size());
                lock.unlock();
                if (finished) sock->disconnectFromHost();
            };
            connect(sock, &QTcpSocket::bytesWritten, sock, pump);
            connect(this, &MediaStream::grew, sock, pump);
            pump();
            return;
        }

        QNetworkReply *r = nam->get(req);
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
}
