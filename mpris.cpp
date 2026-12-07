#include "mpris.h"

#include <QDBusConnection>
#include <QDBusMessage>

#include "mediaviewer.h"

MprisRootAdaptor::MprisRootAdaptor(QObject *parent)
    : QDBusAbstractAdaptor(parent) {}

MprisPlayerAdaptor::MprisPlayerAdaptor(QObject *parent)
    : QDBusAbstractAdaptor(parent) {}

QString MprisPlayerAdaptor::playbackStatus() const {
    if (!viewer) return QStringLiteral("Stopped");
    return viewer->isPlaying() ? QStringLiteral("Playing") : QStringLiteral("Paused");
}

QVariantMap MprisPlayerAdaptor::metadata() const {
    QVariantMap m;
    m["mpris:trackid"] =
        QVariant::fromValue(QDBusObjectPath("/org/mpris/MediaPlayer2/track/1"));
    return m;
}

double MprisPlayerAdaptor::volume() const {
    return viewer ? viewer->volume() : 1.0;
}

void MprisPlayerAdaptor::setVolume(double v) {
    if (viewer) viewer->setVolume(v);
}

qlonglong MprisPlayerAdaptor::position() const {
    return viewer ? viewer->positionMs() * 1000LL : 0;
}

void MprisPlayerAdaptor::PlayPause() {
    if (viewer) viewer->togglePlayPause();
}

void MprisPlayerAdaptor::Play() {
    if (viewer) viewer->play();
}

void MprisPlayerAdaptor::Pause() {
    if (viewer) viewer->pause();
}

void MprisPlayerAdaptor::Stop() {
    if (viewer) viewer->pause();
}

// MprisPlayer ----------------------------------------------------------------

MprisPlayer::MprisPlayer(QObject *parent) : QObject(parent) {
    rootAdaptor   = new MprisRootAdaptor(this);
    playerAdaptor = new MprisPlayerAdaptor(this);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected()) {
        if (bus.registerService("org.mpris.MediaPlayer2.mediafinder")) {
            bus.registerObject("/org/mpris/MediaPlayer2", this);
            registered = true;
        }
    }
}

MprisPlayer::~MprisPlayer() {
    if (!registered) return;
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.unregisterObject("/org/mpris/MediaPlayer2");
    bus.unregisterService("org.mpris.MediaPlayer2.mediafinder");
}

void MprisPlayer::notifyPropertiesChanged() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusMessage sig = QDBusMessage::createSignal(
        "/org/mpris/MediaPlayer2",
        "org.freedesktop.DBus.Properties",
        "PropertiesChanged");
    QVariantMap changed;
    changed["PlaybackStatus"] = playerAdaptor->playbackStatus();
    changed["CanPlay"]        = playerAdaptor->canPlay();
    changed["CanPause"]       = playerAdaptor->canPause();
    sig << "org.mpris.MediaPlayer2.Player" << changed << QStringList();
    bus.send(sig);
}

void MprisPlayer::setViewer(MediaViewer *viewer) {
    if (viewerConn) {
        QObject::disconnect(viewerConn);
        viewerConn = QMetaObject::Connection();
    }
    playerAdaptor->viewer = viewer;
    if (viewer) {
        viewerConn = connect(viewer, &MediaViewer::playbackStateChanged, this, [this]() {
            notifyPropertiesChanged();
        });
    }
    notifyPropertiesChanged();
}

void MprisPlayer::notifyPlaying() {
    notifyPropertiesChanged();
}
