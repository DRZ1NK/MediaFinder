#include "passworddialog.h"

#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "config.h"

PasswordDialog::PasswordDialog(Config &cfg, QWidget *parent) : QDialog(parent), config(cfg) {
    setWindowTitle("Unlock MediaFinder");
    setFixedSize(380, 200);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);

    auto *label = new QLabel("Enter your password to unlock your settings:", this);
    label->setStyleSheet("font-weight: 600; font-size: 14px;");
    label->setWordWrap(true);

    passEdit = new QLineEdit(this);
    passEdit->setEchoMode(QLineEdit::Password);
    passEdit->setPlaceholderText("Password");

    message = new QLabel(this);
    message->setObjectName("statusLabel");
    message->setWordWrap(true);

    loginBtn = new QPushButton("Unlock", this);
    loginBtn->setObjectName("primaryBtn");
    loginBtn->setDefault(true);

    layout->addWidget(label);
    layout->addWidget(passEdit);
    layout->addWidget(message);
    layout->addWidget(loginBtn);

    connect(loginBtn, &QPushButton::clicked, this, &PasswordDialog::verify);
    connect(passEdit, &QLineEdit::returnPressed, this, &PasswordDialog::verify);
}

void PasswordDialog::verify() {
    if (passEdit->text().isEmpty()) {
        message->setText("Enter your password.");
        return;
    }

    // Checking a password costs about a second on purpose (it slows down guessing).
    loginBtn->setEnabled(false);
    passEdit->setEnabled(false);
    message->setText("Unlocking…");
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QApplication::processEvents();

    const Config::LoadResult result = config.load(passEdit->text());

    QApplication::restoreOverrideCursor();
    loginBtn->setEnabled(true);
    passEdit->setEnabled(true);

    switch (result) {
    case Config::LoadResult::Ok:
        accept();
        return;
    case Config::LoadResult::WrongPassword:
        passEdit->clear();
        passEdit->setFocus();
        message->setText("Wrong password (or the settings file was modified). Try again.");
        return;
    default:
        QMessageBox::critical(this, "MediaFinder",
                              "The settings file is damaged or unreadable:\n" + Config::filePath() +
                              "\n\nDelete it to start over with a fresh setup.");
        reject();
        return;
    }
}
