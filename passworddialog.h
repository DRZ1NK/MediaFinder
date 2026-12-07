#pragma once

#include <QDialog>

class Config;
class QLabel;
class QLineEdit;
class QPushButton;

// Unlocks a password-protected config.dat. The password is never compared
// against a stored value: it either decrypts the file or it doesn't.
class PasswordDialog : public QDialog {
    Q_OBJECT
public:
    explicit PasswordDialog(Config &config, QWidget *parent = nullptr);

private:
    void verify();

    Config &config;
    QLineEdit *passEdit;
    QPushButton *loginBtn;
    QLabel *message;
};
