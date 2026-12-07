#pragma once

#include <QDBusAbstractAdaptor>
#include <QDBusObjectPath>
#include <QObject>
#include <QString>
#include <QVariantMap>

class MediaViewer;

class MprisRootAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2")
    Q_PROPERTY(bool CanQuit         READ canQuit)
    Q_PROPERTY(bool CanRaise        READ canRaise)
    Q_PROPERTY(bool HasTrackList    READ hasTrackList)
    Q_PROPERTY(QString Identity     READ identity)
    Q_PROPERTY(QString DesktopEntry READ desktopEntry)
    Q_PROPERTY(QStringList SupportedUriSchemes READ supportedUriSchemes)
    Q_PROPERTY(QStringList SupportedMimeTypes  READ supportedMimeTypes)
public:
    explicit MprisRootAdaptor(QObject *parent);
    bool        canQuit()            const { return false; }
    bool        canRaise()           const { return false; }
    bool        hasTrackList()       const { return false; }
    QString     identity()           const { return QStringLiteral("MediaFinder"); }
    QString     desktopEntry()       const { return QStringLiteral("mediafinder"); }
    QStringList supportedUriSchemes() const { return {}; }
    QStringList supportedMimeTypes()  const { return {}; }
public slots:
    void Quit()  {}
    void Raise() {}
};

class MprisPlayerAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.mpris.MediaPlayer2.Player")
    Q_PROPERTY(QString     PlaybackStatus READ playbackStatus)
    Q_PROPERTY(double      Rate           READ rate           WRITE setRate)
    Q_PROPERTY(QVariantMap Metadata       READ metadata)
    Q_PROPERTY(double      Volume         READ volume         WRITE setVolume)
    Q_PROPERTY(qlonglong   Position       READ position)
    Q_PROPERTY(double      MinimumRate    READ minimumRate)
    Q_PROPERTY(double      MaximumRate    READ maximumRate)
    Q_PROPERTY(bool        CanGoNext      READ canGoNext)
    Q_PROPERTY(bool        CanGoPrevious  READ canGoPrevious)
    Q_PROPERTY(bool        CanPlay        READ canPlay)
    Q_PROPERTY(bool        CanPause       READ canPause)
    Q_PROPERTY(bool        CanSeek        READ canSeek)
    Q_PROPERTY(bool        CanControl     READ canControl)
public:
    explicit MprisPlayerAdaptor(QObject *parent);

    MediaViewer *viewer = nullptr;

    QString     playbackStatus() const;
    double      rate()           const { return 1.0; }
    void        setRate(double)        {}
    QVariantMap metadata()       const;
    double      volume()         const;
    void        setVolume(double v);
    qlonglong   position()       const;
    double      minimumRate()    const { return 1.0; }
    double      maximumRate()    const { return 1.0; }
    bool canGoNext()     const { return false; }
    bool canGoPrevious() const { return false; }
    bool canPlay()       const { return viewer != nullptr; }
    bool canPause()      const { return viewer != nullptr; }
    bool canSeek()       const { return false; }
    bool canControl()    const { return true; }

signals:
    void Seeked(qlonglong Position);

public slots:
    void Next()     {}
    void Previous() {}
    void Pause();
    void PlayPause();
    void Stop();
    void Play();
    void Seek(qlonglong) {}
    void SetPosition(QDBusObjectPath, qlonglong) {}
    void OpenUri(const QString &) {}
};

class MprisPlayer : public QObject {
    Q_OBJECT
public:
    explicit MprisPlayer(QObject *parent = nullptr);
    ~MprisPlayer() override;

    void setViewer(MediaViewer *viewer);
    void notifyPlaying();   // call when playback actually starts

private:
    void notifyPropertiesChanged();
    MprisRootAdaptor   *rootAdaptor   = nullptr;
    MprisPlayerAdaptor *playerAdaptor = nullptr;
    bool registered = false;
    QMetaObject::Connection viewerConn;
};
