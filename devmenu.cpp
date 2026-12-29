#include "devmenu.h"
#include "config.h"

#include <QtWidgets>
#include <QtMultimedia>
#include <QtNetwork>
#include <functional>

namespace {
    QMutex logMutex;   // messages arrive from several threads
    QStringList logLines, netLines;
    QtMessageHandler previousHandler = nullptr;

    QString redact(QString s) {
        static const QRegularExpression secret("(api_key|user_id|login|password)=[^&\\s\"]+");
        return s.replace(secret, "\\1=***");
    }

    void remember(QStringList &list, const QString &line) {
        QMutexLocker lock(&logMutex);
        list << QTime::currentTime().toString("HH:mm:ss ") + redact(line);
        if (list.size() > 500) list.removeFirst();
    }

    void keepMessage(QtMsgType type, const QMessageLogContext &context, const QString &message) {
        static const char *const names[] = {"debug", "warning", "critical", "fatal", "info"};
        remember(logLines, QString(names[type]) + ": " + message);
        if (previousHandler) previousHandler(type, context, message);
    }

    QString joined(const QStringList &list) {
        QMutexLocker lock(&logMutex);
        return list.join('\n');
    }

    QString mb(qint64 bytes) { return QString::number(bytes / 1048576.0, 'f', 1) + " MB"; }

    qint64 folderSize(const QString &path) {
        qint64 total = 0;
        QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) { it.next(); total += it.fileInfo().size(); }
        return total;
    }

    QString overview() {
        return QString("Qt %1\nSystem: %2, kernel %3, %4\nPlatform: %5\nProgram: %6\nBuilt: %7 %8\nPID: %9\n")
            .arg(qVersion(), QSysInfo::prettyProductName(), QSysInfo::kernelVersion(),
                 QSysInfo::currentCpuArchitecture(), QGuiApplication::platformName(),
                 QCoreApplication::applicationFilePath(), __DATE__, __TIME__)
            .arg(QCoreApplication::applicationPid());
    }

    QString process() {   // Linux only
        QFile f("/proc/self/status");
        if (!f.open(QIODevice::ReadOnly)) return "Not available on this system.";
        QString out;
        const auto lines = f.readAll().split('\n');
        for (const QByteArray &l : lines)
            if (l.startsWith("Vm") || l.startsWith("Threads")) out += l + '\n';
        return out + "Open files: " + QString::number(QDir("/proc/self/fd").entryList(QDir::NoDotAndDotDot | QDir::AllEntries | QDir::System).size());
    }

    QString storage(QNetworkAccessManager *nam) {
        const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        return "Config folder: " + Config::dir() + "  " + mb(folderSize(Config::dir()))
            + "\nFavorites: " + mb(folderSize(Config::dir() + "/favorites"))
            + "\nCache folder: " + cache + "  " + mb(folderSize(cache))
            + "\nNetwork cache in use: " + mb(nam->cache() ? nam->cache()->cacheSize() : 0)
            + "\nFree disk space: " + mb(QStorageInfo(Config::dir()).bytesAvailable());
    }

    QString favorites() {
        QString out;
        const auto list = Config::instance().favorites;
        for (const auto &value : list) {
            const QUrl url(value.toObject().value("url").toString());
            QFile f(Config::dir() + "/favorites/"
                    + QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha1).toHex() + ".enc");
            QString state = "not saved";
            if (f.open(QIODevice::ReadOnly))
                state = Config::instance().unseal(f.readAll()).isEmpty() ? "DAMAGED" : "OK " + mb(f.size());
            out += state + "  " + url.toString() + '\n';
        }
        return QString::number(list.size()) + " favorites\n\n" + out;
    }

    QString formats() {
        QString out = "Images: " + QImageReader::supportedImageFormats().join(", ") + "\n\nVideo containers:";
        for (auto f : QMediaFormat().supportedFileFormats(QMediaFormat::Decode))
            out += "\n  " + QMediaFormat::fileFormatName(f);
        out += "\n\nVideo codecs:";
        for (auto c : QMediaFormat().supportedVideoCodecs(QMediaFormat::Decode))
            out += "\n  " + QMediaFormat::videoCodecName(c);
        return out + "\n\nTLS: " + QSslSocket::sslLibraryVersionString();
    }

    QString devices() {
        QString out;
        for (QScreen *s : QGuiApplication::screens())
            out += QString("Screen %1: %2x%3, scale %4, %5 Hz\n").arg(s->name())
                       .arg(s->size().width()).arg(s->size().height()).arg(s->devicePixelRatio()).arg(s->refreshRate());
        for (const QAudioDevice &d : QMediaDevices::audioOutputs())
            out += "Audio output: " + d.description() + (d.isDefault() ? " (default)\n" : "\n");
        return out;
    }

    QString widgetTree(const QObject *object, int depth = 0) {
        QString out;
        if (auto *w = qobject_cast<const QWidget *>(object))
            out = QString(depth * 2, ' ') + w->metaObject()->className() + " " + w->objectName()
                + QString(" %1x%2%3\n").arg(w->width()).arg(w->height()).arg(w->isVisible() ? "" : " (hidden)");
        for (const QObject *child : object->children()) out += widgetTree(child, depth + 1);
        return out;
    }
}

void installDevLog() {
    previousHandler = qInstallMessageHandler(keepMessage);
}

void watchNetwork(QNetworkAccessManager *nam) {
    QObject::connect(nam, &QNetworkAccessManager::finished, nam, [](QNetworkReply *r) {
        remember(netLines, QString("%1 %2 %3 %4")
            .arg(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt())
            .arg(r->attribute(QNetworkRequest::SourceIsFromCacheAttribute).toBool() ? "cache" : "net",
                 r->error() == QNetworkReply::NoError ? QString("ok") : r->errorString(),
                 r->url().toString()));
    });
}

void showDevMenu(QWidget *parent, QNetworkAccessManager *nam) {
    static QPointer<QDialog> open;
    if (open) { open->raise(); return; }
    auto *dialog = new QDialog(parent);   // not modal: the app stays usable
    open = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("Developer menu");
    dialog->resize(900, 560);

    auto *tabs = new QTabWidget;
    auto *filter = new QLineEdit;
    filter->setPlaceholderText("Filter lines…");
    auto *live = new QCheckBox("Live");
    QHash<QWidget *, std::function<QString()>> sources;

    auto addTab = [&](const QString &name, std::function<QString()> source) {
        auto *view = new QPlainTextEdit;
        view->setReadOnly(true);
        view->setLineWrapMode(QPlainTextEdit::NoWrap);
        sources.insert(view, source);
        tabs->addTab(view, name);
    };
    addTab("Overview", overview);
    addTab("Log", [] { return joined(logLines); });
    addTab("Network", [] { return joined(netLines); });
    addTab("Process", process);
    addTab("Storage", [nam] { return storage(nam); });
    addTab("Favorites", favorites);
    addTab("Formats", formats);
    addTab("Devices", devices);
    addTab("Widgets", [parent] { return widgetTree(parent->window()); });
    addTab("Qt env", [] {
        QString out;
        const auto env = QProcessEnvironment::systemEnvironment();
        for (const QString &key : env.keys())
            if (key.startsWith("QT_") || key.startsWith("XDG_")) out += key + "=" + env.value(key) + '\n';
        return out;
    });

    auto update = [=] {
        auto *view = qobject_cast<QPlainTextEdit *>(tabs->currentWidget());
        if (!view || !sources.contains(view)) return;
        QStringList lines = sources.value(view)().split('\n');
        if (!filter->text().isEmpty()) lines = lines.filter(filter->text(), Qt::CaseInsensitive);
        const int scroll = view->verticalScrollBar()->value();
        view->setPlainText(lines.join('\n'));
        view->verticalScrollBar()->setValue(scroll);
    };

    // Stylesheet tab: try changes live; they are gone after a restart.
    auto *styleTab = new QWidget;
    auto *css = new QPlainTextEdit(qApp->styleSheet());
    auto *apply = new QPushButton("Apply");
    const QString original = qApp->styleSheet();
    auto *reset = new QPushButton("Reset");
    auto *styleLayout = new QVBoxLayout(styleTab);
    styleLayout->addWidget(css);
    styleLayout->addWidget(apply);
    styleLayout->addWidget(reset);
    tabs->addTab(styleTab, "Style");
    QObject::connect(apply, &QPushButton::clicked, dialog, [css] { qApp->setStyleSheet(css->toPlainText()); });
    QObject::connect(reset, &QPushButton::clicked, dialog, [css, original] {
        qApp->setStyleSheet(original);
        css->setPlainText(original);
    });

    // Actions tab
    auto *actions = new QWidget;
    auto *grid = new QVBoxLayout(actions);
    auto *result = new QLabel;
    result->setWordWrap(true);
    auto action = [&](const QString &name, std::function<void()> run) {
        auto *button = new QPushButton(name);
        QObject::connect(button, &QPushButton::clicked, dialog, run);
        grid->addWidget(button);
    };
    action("Clear network cache", [nam, result] {
        if (nam->cache()) nam->cache()->clear();
        result->setText("Cache cleared.");
    });
    action("Clear log and network history", [result] {
        QMutexLocker lock(&logMutex);
        logLines.clear();
        netLines.clear();
        result->setText("Cleared.");
    });
    action("Test connection to both sites", [nam, result, dialog] {
        result->clear();
        for (const char *site : {"https://rule34.xxx", "https://e621.net"}) {
            auto timer = std::make_shared<QElapsedTimer>();
            timer->start();
            QNetworkRequest request{QUrl(site)};
            request.setHeader(QNetworkRequest::UserAgentHeader, "MediaFinder dev menu");
            request.setTransferTimeout(10000);
            QNetworkReply *r = nam->head(request);
            QObject::connect(r, &QNetworkReply::finished, dialog, [r, result, timer, site] {
                result->setText(result->text() + QString("%1: HTTP %2 in %3 ms\n").arg(site)
                    .arg(r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()).arg(timer->elapsed()));
                r->deleteLater();
            });
        }
    });
    action("Open config folder", [] { QDesktopServices::openUrl(QUrl::fromLocalFile(Config::dir())); });
    action("Save screenshot of the app", [parent, result] {
        const QString path = QDir::homePath() + "/mediafinder-"
            + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png";
        result->setText(parent->window()->grab().save(path) ? "Saved " + path : "Could not save.");
    });
    action("Copy current tab", [tabs] {
        if (auto *view = qobject_cast<QPlainTextEdit *>(tabs->currentWidget()))
            QGuiApplication::clipboard()->setText(view->toPlainText());
    });
    grid->addWidget(result);
    grid->addStretch();
    tabs->insertTab(0, actions, "Actions");

    auto *bar = new QHBoxLayout;
    bar->addWidget(filter, 1);
    bar->addWidget(live);
    auto *layout = new QVBoxLayout(dialog);
    layout->addLayout(bar);
    layout->addWidget(tabs);

    auto *ticker = new QTimer(dialog);
    QObject::connect(ticker, &QTimer::timeout, dialog, update);
    QObject::connect(live, &QCheckBox::toggled, dialog, [ticker](bool on) {
        if (on) ticker->start(1000);
        else ticker->stop();
    });
    QObject::connect(tabs, &QTabWidget::currentChanged, dialog, update);
    QObject::connect(filter, &QLineEdit::textChanged, dialog, update);
    tabs->setCurrentIndex(1);   // Overview
    update();
    dialog->show();
}
