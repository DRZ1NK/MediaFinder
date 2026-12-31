#pragma once

#include "mediaviewer.h"

#include <QHideEvent>
#include <QPointer>
#include <QShowEvent>
#include <QVBoxLayout>
#include <functional>

// A tab that only holds its viewer (download, player, decoded image) while it is on
// screen. Leaving it frees all of that; coming back reloads and resumes.
class MediaTab : public QWidget {
public:
    MediaTab(std::function<MediaViewer *(QWidget *)> create, QWidget *parent = nullptr)
        : QWidget(parent), create(std::move(create)) {
        (new QVBoxLayout(this))->setContentsMargins(0, 0, 0, 0);
    }
    MediaViewer *viewer() const { return current; }

protected:
    void showEvent(QShowEvent *event) override {
        QWidget::showEvent(event);
        if (current) return;
        current = create(this);
        current->resumeFrom(position, paused);
        layout()->addWidget(current);
        current->show();
    }
    void hideEvent(QHideEvent *event) override {
        QWidget::hideEvent(event);
        // Keep it when only minimised, or while a favorite's offline copy is still downloading.
        if (event->spontaneous() || !current || current->favoritePending()) return;
        position = current->positionMs();
        paused = current->pausedByUser();
        current->hide();
        current->deleteLater();
        current = nullptr;
    }

private:
    std::function<MediaViewer *(QWidget *)> create;
    QPointer<MediaViewer> current;
    qint64 position = 0;
    bool paused = false;
};
