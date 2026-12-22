#pragma once

#include <QSize>

constexpr int PAGE_SIZE = 40;
inline const QSize THUMB_SIZE{170, 170};

// Set to true to force "rating:safe" onto every search (Rule34 and e621).
constexpr bool SAFE_ONLY = false;

inline constexpr const char *DARK_STYLESHEET = R"(
    QWidget {
        background-color: #0b0f19;
        color: #f1f5f9;
        font-family: "Inter", "Segoe UI", sans-serif;
        font-size: 13px;
    }
    QFrame#toolbarCard, QFrame#card {
        background-color: #111827;
        border: 1px solid #1f2937;
        border-radius: 14px;
        padding: 10px;
    }
    QLineEdit, QComboBox {
        background-color: #0f172a;
        border: 1px solid #334155;
        border-radius: 10px;
        padding: 8px 14px;
        font-size: 14px;
        color: #f8fafc;
        selection-background-color: #3b82f6;
    }
    QLineEdit:hover, QComboBox:hover {
        border: 1px solid #475569;
        background-color: #131d31;
    }
    QLineEdit:focus, QComboBox:focus {
        border: 1px solid #38bdf8;
        background-color: #172033;
    }
    QComboBox::drop-down {
        border: 0px;
        width: 24px;
    }
    QComboBox QAbstractItemView {
        background-color: #0f172a;
        border: 1px solid #334155;
        selection-background-color: #3b82f6;
        color: #f8fafc;
        border-radius: 8px;
    }
    QPushButton {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1e293b, stop:1 #0f172a);
        border: 1px solid #334155;
        border-radius: 10px;
        padding: 8px 16px;
        font-weight: 600;
        color: #f1f5f9;
    }
    QPushButton:hover {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #334155, stop:1 #1e293b);
        border: 1px solid #38bdf8;
        color: #ffffff;
    }
    QPushButton:pressed {
        background: #090d16;
        border: 1px solid #2563eb;
    }
    QPushButton:disabled {
        background: #070a12;
        color: #475569;
        border-color: #192338;
    }
    QPushButton#primaryBtn {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #3b82f6, stop:1 #1d4ed8);
        border: 1px solid #60a5fa;
        color: #ffffff;
    }
    QPushButton#primaryBtn:hover {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #60a5fa, stop:1 #2563eb);
        border: 1px solid #93c5fd;
    }
    QPushButton#primaryBtn:pressed {
        background: #1e40af;
        border: 1px solid #1d4ed8;
    }
    QListWidget {
        background-color: #070a12;
        border: 1px solid #1e293b;
        border-radius: 16px;
        padding: 12px;
        outline: 0;
    }
    QListWidget::item {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #131b2e, stop:1 #0f172a);
        border: 1px solid #1e293b;
        border-radius: 12px;
        padding: 8px;
        color: #cbd5e1;
    }
    QListWidget::item:hover {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1e293b, stop:1 #131b2e);
        border: 1px solid #38bdf8;
        color: #ffffff;
    }
    QListWidget::item:selected {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #2563eb, stop:1 #1d4ed8);
        border: 1px solid #60a5fa;
        color: #ffffff;
    }
    QListWidget#suggestionPopup {
        background-color: #0f172a;
        border: 1px solid #38bdf8;
        border-radius: 10px;
        padding: 4px;
    }
    QListWidget#suggestionPopup::item {
        background: transparent;
        border: none;
        border-radius: 6px;
        padding: 6px 10px;
        color: #e2e8f0;
    }
    QListWidget#suggestionPopup::item:hover,
    QListWidget#suggestionPopup::item:selected {
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #3b82f6, stop:1 #2563eb);
        color: #ffffff;
    }
    QPlainTextEdit {
        background-color: #0f172a;
        border: 1px solid #334155;
        border-radius: 10px;
        padding: 8px;
        color: #f8fafc;
        selection-background-color: #3b82f6;
    }
    QPlainTextEdit:focus {
        border: 1px solid #38bdf8;
        background-color: #172033;
    }
    QScrollBar:vertical {
        background: transparent;
        width: 8px;
        margin: 4px 2px 4px 2px;
    }
    QScrollBar::handle:vertical {
        background: #334155;
        min-height: 30px;
        border-radius: 4px;
    }
    QScrollBar::handle:vertical:hover {
        background: #38bdf8;
    }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
    QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
        height: 0px;
        background: none;
    }
    QSlider::groove:horizontal {
        height: 6px;
        background: #1e293b;
        border-radius: 3px;
    }
    QSlider::handle:horizontal {
        background: #3b82f6;
        width: 16px;
        height: 16px;
        margin: -5px 0;
        border-radius: 8px;
        border: 1px solid #60a5fa;
    }
    QLabel#statusLabel {
        color: #94a3b8;
        font-size: 12px;
    }
    QLineEdit#pageLabel {
        font-weight: 600;
        font-size: 13px;
        color: #f8fafc;
        padding: 6px 14px;
        background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #131b2e, stop:1 #0f172a);
        border: 1px solid #334155;
        border-radius: 10px;
    }
    QToolTip {
        background-color: #0f172a;
        color: #f8fafc;
        border: 1px solid #38bdf8;
        border-radius: 8px;
        padding: 6px 10px;
    }
)";

inline constexpr const char *CYBER_RED_TERMINAL_STYLESHEET = R"(
    QWidget {
        background-color: #000000;
        color: #ff2a4d;
        font-family: "JetBrains Mono", "Fira Code", "Terminus", "Courier New", monospace;
        font-size: 13px;
    }
    QDialog, QMessageBox {
        background-color: #000000;
        border: 1px solid #ff0033;
    }
    QGroupBox {
        border: 1px solid #b3002d;
        border-radius: 0px;
        margin-top: 10px;
        padding-top: 10px;
        font-weight: bold;
        color: #ff2a4d;
    }
    QGroupBox::title {
        subcontrol-origin: margin;
        subcontrol-position: top left;
        left: 8px;
        padding: 0 4px;
        background-color: #000000;
        color: #ff6680;
    }
    QFrame#toolbarCard, QFrame#card {
        background-color: #050001;
        border: 1px solid #ff0033;
        border-radius: 0px;
        padding: 6px 8px;
    }
    QFrame#terminalHeader {
        background-color: #050001;
        border: 1px solid #66001a;
        border-radius: 0px;
        padding: 3px 8px;
    }
    QLabel#headerSysLabel {
        color: #ff0033;
        background-color: transparent;
        font-size: 11px;
        font-weight: bold;
    }
    QLabel#headerMetaLabel {
        color: #cc1f3d;
        background-color: transparent;
        font-size: 11px;
    }
    QLabel#shortcutBar {
        color: #800020;
        background-color: transparent;
        font-size: 11px;
        padding: 0px 4px;
    }
    QFrame#playerControlsCard {
        background-color: #050001;
        border: 1px solid #ff2a4d;
        border-radius: 0px;
        padding: 6px 8px;
    }
    QLabel#promptLabel {
        color: #ff0033;
        background-color: transparent;
        font-weight: bold;
        padding: 0px 2px 0px 4px;
    }
    QLineEdit, QComboBox {
        background-color: #000000;
        border: 1px solid #b3002d;
        border-radius: 0px;
        padding: 5px 10px;
        font-size: 13px;
        color: #ff6680;
        selection-background-color: #ff0033;
        selection-color: #000000;
    }
    QLineEdit:hover, QComboBox:hover {
        border: 1px solid #ff2a4d;
        background-color: #0d0003;
    }
    QLineEdit:focus, QComboBox:focus {
        border: 1px solid #ffffff;
        background-color: #140005;
        color: #ffffff;
    }
    QComboBox::drop-down {
        border-left: 1px solid #b3002d;
        width: 22px;
        background-color: #080002;
    }
    QComboBox::down-arrow {
        image: none;
        border-left: 4px solid transparent;
        border-right: 4px solid transparent;
        border-top: 6px solid #ff2a4d;
        width: 0px;
        height: 0px;
    }
    QComboBox QAbstractItemView {
        background-color: #000000;
        border: 1px solid #ff0033;
        selection-background-color: #ff0033;
        selection-color: #000000;
        color: #ff2a4d;
        border-radius: 0px;
        outline: 0;
    }
    QPushButton {
        background-color: #050001;
        border: 1px solid #b3002d;
        border-radius: 0px;
        padding: 5px 12px;
        font-weight: bold;
        color: #ff2a4d;
    }
    QPushButton:hover {
        background-color: #ff0033;
        border: 1px solid #ffffff;
        color: #000000;
    }
    QPushButton:pressed {
        background-color: #800020;
        border: 1px solid #ff2a4d;
        color: #ffffff;
    }
    QPushButton:checked {
        background-color: #ff0033;
        border: 1px solid #ffffff;
        color: #000000;
    }
    QPushButton:disabled {
        background-color: #000000;
        color: #4d0013;
        border-color: #2b000a;
    }
    QPushButton#primaryBtn {
        background-color: #1a0006;
        border: 1px solid #ff0033;
        color: #ff6680;
        font-weight: bold;
    }
    QPushButton#primaryBtn:hover {
        background-color: #ff0033;
        border: 1px solid #ffffff;
        color: #000000;
    }
    QPushButton#primaryBtn:pressed {
        background-color: #800020;
        border: 1px solid #ff0033;
        color: #ffffff;
    }
    QCheckBox {
        spacing: 8px;
        color: #ff2a4d;
    }
    QCheckBox::indicator {
        width: 14px;
        height: 14px;
        border: 1px solid #b3002d;
        background-color: #000000;
        border-radius: 0px;
    }
    QCheckBox::indicator:hover {
        border: 1px solid #ff2a4d;
    }
    QCheckBox::indicator:checked {
        background-color: #ff0033;
        border: 1px solid #ffffff;
    }
    QListWidget {
        background-color: #000000;
        border: 1px solid #ff0033;
        border-radius: 0px;
        padding: 6px;
        outline: 0;
    }
    QListWidget::item {
        background-color: #030001;
        border: 1px solid #4d0013;
        border-radius: 0px;
        padding: 6px;
        color: #ff6680;
    }
    QListWidget::item:hover {
        background-color: #120004;
        border: 1px solid #ff2a4d;
        color: #ffffff;
    }
    QListWidget::item:selected {
        background-color: #ff0033;
        border: 1px solid #ffffff;
        color: #000000;
        font-weight: bold;
    }
    QListWidget#suggestionPopup {
        background-color: #000000;
        border: 1px solid #ff0033;
        border-radius: 0px;
        padding: 2px;
    }
    QListWidget#suggestionPopup::item {
        background: transparent;
        border: none;
        border-radius: 0px;
        padding: 4px 8px;
        color: #ff2a4d;
    }
    QListWidget#suggestionPopup::item:hover,
    QListWidget#suggestionPopup::item:selected {
        background-color: #ff0033;
        color: #000000;
        font-weight: bold;
    }
    QPlainTextEdit {
        background-color: #000000;
        border: 1px solid #b3002d;
        border-radius: 0px;
        padding: 6px;
        color: #ff2a4d;
        selection-background-color: #ff0033;
        selection-color: #000000;
    }
    QPlainTextEdit:focus {
        border: 1px solid #ffffff;
        background-color: #0d0003;
    }
    QScrollArea {
        background-color: #000000;
        border: 1px solid #66001a;
        border-radius: 0px;
    }
    QScrollBar:vertical {
        background: #050001;
        border-left: 1px solid #4d0013;
        width: 10px;
        margin: 0px;
    }
    QScrollBar::handle:vertical {
        background: #b3002d;
        min-height: 20px;
        border-radius: 0px;
    }
    QScrollBar::handle:vertical:hover {
        background: #ff0033;
    }
    QScrollBar:horizontal {
        background: #050001;
        border-top: 1px solid #4d0013;
        height: 10px;
        margin: 0px;
    }
    QScrollBar::handle:horizontal {
        background: #b3002d;
        min-width: 20px;
        border-radius: 0px;
    }
    QScrollBar::handle:horizontal:hover {
        background: #ff0033;
    }
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
    QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical,
    QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal,
    QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
        height: 0px;
        width: 0px;
        background: none;
    }
    QSlider::groove:horizontal {
        height: 6px;
        background: #1a0007;
        border: 1px solid #4d0013;
        border-radius: 0px;
    }
    QSlider::handle:horizontal {
        background: #ff0033;
        width: 12px;
        height: 16px;
        margin: -6px 0;
        border-radius: 0px;
        border: 1px solid #ffffff;
    }
    QLabel#statusLabel {
        color: #ff2a4d;
        font-size: 12px;
        font-weight: bold;
    }
    QLineEdit#pageLabel {
        font-weight: bold;
        font-size: 13px;
        color: #ff2a4d;
        padding: 4px 10px;
        background-color: #050001;
        border: 1px solid #b3002d;
        border-radius: 0px;
    }
    QToolTip {
        background-color: #000000;
        color: #ff6680;
        border: 1px solid #ff0033;
        border-radius: 0px;
        padding: 4px 8px;
    }
)";
