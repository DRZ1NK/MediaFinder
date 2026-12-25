#include "devmenu.h"
#include "config.h"

#include <QAbstractNetworkCache>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMutex>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QStringList>
#include <QSysInfo>
#include <QTime>
#include <QUrl>
#include <QVBoxLayout>

namespace {
    QMutex logMutex;   // messages arrive from several threads
    QStringList logLines;
    QtMessageHandler previousHandler = nullptr;

    void keepMessage(QtMsgType type, const QMessageLogContext &context, const QString &message) {
        static const char *const names[] = {"debug", "warning", "critical", "fatal", "info"};
        static const QRegularExpression secret("(api_key|user_id|login)=[^&\\s\"]+");
        {
            QMutexLocker lock(&logMutex);
            logLines << QTime::currentTime().toString("HH:mm:ss ") + names[type] + ": "
                            + QString(message).replace(secret, "\\1=***");
            if (logLines.size() > 500) logLines.removeFirst();
        }
        if (previousHandler) previousHandler(type, context, message);
    }

    QString report(QAbstractNetworkCache *cache) {
        qint64 favorites = 0;
        const auto files = QDir(Config::dir() + "/favorites").entryInfoList(QDir::Files);
        for (const QFileInfo &f : files) favorites += f.size();

        QMutexLocker lock(&logMutex);
        return QString("Qt %1, %2\nConfig folder: %3\nSaved favorites: %4 files, %5 MB\n"
                       "Network cache: %6 MB\n\n--- Log ---\n")
                   .arg(qVersion(), QSysInfo::prettyProductName(), Config::dir())
                   .arg(files.size())
                   .arg(favorites / 1048576.0, 0, 'f', 1)
                   .arg((cache ? cache->cacheSize() : 0) / 1048576.0, 0, 'f', 1)
               + logLines.join('\n');
    }
}

void installDevLog() {
    previousHandler = qInstallMessageHandler(keepMessage);
}

void showDevMenu(QWidget *parent, QAbstractNetworkCache *cache) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Developer menu");
    dialog.resize(720, 480);

    auto *text = new QPlainTextEdit;
    text->setReadOnly(true);
    auto *refresh = new QPushButton("Refresh");
    auto *copy = new QPushButton("Copy");
    auto *clear = new QPushButton("Clear cache");
    auto *folder = new QPushButton("Open config folder");

    auto update = [text, cache] { text->setPlainText(report(cache)); };
    QObject::connect(refresh, &QPushButton::clicked, &dialog, update);
    QObject::connect(copy, &QPushButton::clicked, &dialog,
                     [text] { QGuiApplication::clipboard()->setText(text->toPlainText()); });
    QObject::connect(clear, &QPushButton::clicked, &dialog, [cache, update] {
        if (cache) cache->clear();
        update();
    });
    QObject::connect(folder, &QPushButton::clicked, &dialog,
                     [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Config::dir())); });

    auto *buttons = new QHBoxLayout;
    for (auto *b : {refresh, copy, clear, folder}) {
        b->setAutoDefault(false);
        buttons->addWidget(b);
    }
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(text);
    layout->addLayout(buttons);
    update();
    dialog.exec();
}
