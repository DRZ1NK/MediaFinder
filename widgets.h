#pragma once

#include <cmath>

#include <QGraphicsBlurEffect>

#include "config.h"
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QStyle>
#include <QTimer>
#include <QWheelEvent>

// Shows "Page N"; click it, type a number and press Enter to jump there.
class PageBox : public QLineEdit {
    Q_OBJECT
public:
    explicit PageBox(QWidget *parent = nullptr) : QLineEdit(parent) {
        setAlignment(Qt::AlignCenter);
        setFixedWidth(110);
        setFocusPolicy(Qt::ClickFocus);
        setContextMenuPolicy(Qt::NoContextMenu);
        setToolTip("Click to jump to a page");
        setAccessibleName("Page number");
        setPage(1);
        connect(this, &QLineEdit::returnPressed, this, [this] {
            const int n = text().trimmed().toInt();   // 0 if not a number
            clearFocus();
            if (n > 0) emit jumpRequested(n);
        });
    }

    void setPage(int n) {
        number = n;
        setText(QString("Page %1").arg(n));
    }

signals:
    void jumpRequested(int page);

protected:
    void focusInEvent(QFocusEvent *event) override {
        QLineEdit::focusInEvent(event);
        setText(QString::number(number));
        QTimer::singleShot(0, this, &QLineEdit::selectAll);   // after the click places the cursor
    }
    void focusOutEvent(QFocusEvent *event) override {
        QLineEdit::focusOutEvent(event);
        setPage(number);
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Escape) clearFocus();
        else QLineEdit::keyPressEvent(event);
    }

private:
    int number = 1;
};

// Slider that jumps to the clicked position and keeps dragging from there.
// (Calling the base press handler after jumping makes Qt apply a page-step
// on top of the jump, so dragging is handled here instead.)
class ClickableSlider : public QSlider {
    Q_OBJECT
public:
    explicit ClickableSlider(Qt::Orientation orientation, QWidget *parent = nullptr)
        : QSlider(orientation, parent) {}

protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton) {
            setSliderDown(true);
            moveToEvent(event);
            event->accept();
            return;
        }
        QSlider::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override {
        if (isSliderDown()) {
            moveToEvent(event);
            event->accept();
            return;
        }
        QSlider::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && isSliderDown()) {
            setSliderDown(false);
            event->accept();
            return;
        }
        QSlider::mouseReleaseEvent(event);
    }

private:
    void moveToEvent(const QMouseEvent *event) {
        const QPoint p = event->position().toPoint();
        int value = 0;
        if (orientation() == Qt::Horizontal) {
            value = QStyle::sliderValueFromPosition(minimum(), maximum(), p.x(), width());
        } else {
            value = QStyle::sliderValueFromPosition(minimum(), maximum(), p.y(), height(), true);
        }
        setValue(value);
        emit sliderMoved(value);
    }
};

// List widget with 120Hz exponential-smoothing wheel scrolling and velocity motion blur.
class SmoothListWidget : public QListWidget {
public:
    explicit SmoothListWidget(QWidget *parent = nullptr) : QListWidget(parent) {
        blurEffect = new QGraphicsBlurEffect(viewport());
        blurEffect->setBlurHints(QGraphicsBlurEffect::PerformanceHint);
        blurEffect->setBlurRadius(0.0);
        blurEffect->setEnabled(false);
        viewport()->setGraphicsEffect(blurEffect);

        scrollTimer = new QTimer(this);
        scrollTimer->setInterval(8);
        connect(scrollTimer, &QTimer::timeout, this, [this]() {
            auto *bar = verticalScrollBar();
            const double diff = targetScroll - currentScroll;
            if (std::abs(diff) < 0.5) {
                currentScroll = targetScroll;
                bar->setValue(qRound(targetScroll));
                blurEffect->setBlurRadius(0.0);
                blurEffect->setEnabled(false);
                scrollTimer->stop();
                return;
            }
            currentScroll += diff * 0.22;
            bar->setValue(qRound(currentScroll));

            const double radius = qMin(5.0, std::abs(diff) * 0.025);
            if (radius > 0.35 && Config::instance().blur) {
                blurEffect->setEnabled(true);
                blurEffect->setBlurRadius(radius);
            } else {
                blurEffect->setBlurRadius(0.0);
                blurEffect->setEnabled(false);
            }
        });
    }

protected:
    void wheelEvent(QWheelEvent *event) override {
        double step = 0.0;
        if (!event->pixelDelta().isNull()) {
            step = event->pixelDelta().y() * 1.6;
        } else {
            step = event->angleDelta().y() * 1.45;
        }
        if (qFuzzyIsNull(step)) return;

        auto *bar = verticalScrollBar();
        if (!scrollTimer->isActive()) {
            currentScroll = bar->value();
            targetScroll = bar->value();
        }

        targetScroll = qBound<double>(bar->minimum(), targetScroll - step, bar->maximum());
        if (!scrollTimer->isActive()) {
            scrollTimer->start();
        }
        event->accept();
    }

private:
    QGraphicsBlurEffect *blurEffect = nullptr;
    QTimer *scrollTimer = nullptr;
    double currentScroll = 0.0;
    double targetScroll = 0.0;
};

// Scroll area with 120Hz exponential-smoothing wheel scrolling and velocity motion blur.
class SmoothScrollArea : public QScrollArea {
public:
    explicit SmoothScrollArea(QWidget *parent = nullptr) : QScrollArea(parent) {
        blurEffect = new QGraphicsBlurEffect(viewport());
        blurEffect->setBlurHints(QGraphicsBlurEffect::PerformanceHint);
        blurEffect->setBlurRadius(0.0);
        blurEffect->setEnabled(false);
        viewport()->setGraphicsEffect(blurEffect);

        scrollTimer = new QTimer(this);
        scrollTimer->setInterval(8);
        connect(scrollTimer, &QTimer::timeout, this, [this]() {
            auto *bar = verticalScrollBar();
            const double diff = targetV - currentV;
            if (std::abs(diff) < 0.5) {
                currentV = targetV;
                bar->setValue(qRound(targetV));
                blurEffect->setBlurRadius(0.0);
                blurEffect->setEnabled(false);
                scrollTimer->stop();
                return;
            }
            currentV += diff * 0.22;
            bar->setValue(qRound(currentV));

            const double radius = qMin(5.0, std::abs(diff) * 0.025);
            if (radius > 0.35 && Config::instance().blur) {
                blurEffect->setEnabled(true);
                blurEffect->setBlurRadius(radius);
            } else {
                blurEffect->setBlurRadius(0.0);
                blurEffect->setEnabled(false);
            }
        });
    }

protected:
    void wheelEvent(QWheelEvent *event) override {
        auto *bar = verticalScrollBar();
        if (!bar || bar->maximum() == bar->minimum()) {
            QScrollArea::wheelEvent(event);
            return;
        }

        double step = 0.0;
        if (!event->pixelDelta().isNull()) {
            step = event->pixelDelta().y() * 1.4;
        } else {
            step = event->angleDelta().y() * 1.25;
        }
        if (qFuzzyIsNull(step)) {
            QScrollArea::wheelEvent(event);
            return;
        }

        if (!scrollTimer->isActive()) {
            currentV = bar->value();
            targetV = bar->value();
        }
        targetV = qBound<double>(bar->minimum(), targetV - step, bar->maximum());
        if (!scrollTimer->isActive()) {
            scrollTimer->start();
        }
        event->accept();
    }

private:
    QGraphicsBlurEffect *blurEffect = nullptr;
    QTimer *scrollTimer = nullptr;
    double currentV = 0.0;
    double targetV = 0.0;
};
