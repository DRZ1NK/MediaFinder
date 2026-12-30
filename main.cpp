#include <QApplication>
#include <QImageReader>
#include <QMessageBox>
#include <QPixmapCache>
#include <QStyleFactory>

#include "config.h"
#include "devmenu.h"
#include "mediafinder.h"
#include "passworddialog.h"
#include "setupdialog.h"
#include "style.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("mediafinder");
    installDevLog();
    app.setStyle(QStyleFactory::create("Fusion"));
    app.setStyleSheet(QString::fromUtf8(CYBER_RED_TERMINAL_STYLESHEET));
    app.setProperty("_q_mpris", true); // hint to Qt to register as media app

    // Max size (in MB) of a single decoded image. Raise it if big images
    // show "Unsupported or corrupted image format".
    QImageReader::setAllocationLimit(2048);
    QPixmapCache::setCacheLimit(16384);   // KB

    Config &config = Config::instance();

    switch (Config::fileState()) {
    case Config::FileState::Missing: {
        // Either a brand-new install, or an upgrade from the old config.ini format.
        const bool migrating = Config::legacyExists() && config.importLegacy();
        SetupDialog setup(config, migrating ? SetupDialog::Migrate : SetupDialog::FirstRun);
        if (setup.exec() != QDialog::Accepted) {
            return 0;
        }
        if (migrating && Config::exists()) {
            Config::removeLegacyFiles();   // only once the new file is safely written
        }
        break;
    }
    case Config::FileState::Plain:
        if (config.load() != Config::LoadResult::Ok) {
            QMessageBox::critical(nullptr, "MediaFinder",
                                  "The settings file is damaged:\n" + Config::filePath() +
                                  "\n\nDelete it to start over with a fresh setup.");
            return 1;
        }
        break;
    case Config::FileState::Encrypted: {
        PasswordDialog pwdDlg(config);
        if (pwdDlg.exec() != QDialog::Accepted) {
            return 0;
        }
        break;
    }
    case Config::FileState::Invalid:
        QMessageBox::critical(nullptr, "MediaFinder",
                              "The settings file is damaged or not a MediaFinder file:\n" +
                              Config::filePath() +
                              "\n\nDelete it to start over with a fresh setup.");
        return 1;
    }

    // "," = no hardware decoder. Must be set before the first video is opened.
    if (!config.hwDecode) qputenv("QT_FFMPEG_DECODING_HW_DEVICE_TYPES", ",");

    MediaFinder w;
    w.show();
    return app.exec();
}
