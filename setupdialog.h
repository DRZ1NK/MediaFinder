#pragma once

#include <QDialog>

class Config;
class QCheckBox;
class QLineEdit;

// First-run setup, migration from the old config format, and the later
// "Settings" window. Asks for the Rule34 and e621 account details and an
// optional password that encrypts everything.
class SetupDialog : public QDialog {
    Q_OBJECT
public:
    enum Mode { FirstRun, Settings, Migrate };

    SetupDialog(Config &config, Mode mode, QWidget *parent = nullptr);

private:
    void saveAndClose();
    void splitPastedRule34(QLineEdit *source);   // handles "&api_key=…&user_id=…" pastes

    Config &config;
    QLineEdit *r34UserEdit;
    QLineEdit *r34KeyEdit;
    QLineEdit *e621UserEdit;
    QLineEdit *e621KeyEdit;
    QLineEdit *pwEdit;
    QLineEdit *pw2Edit;
    QCheckBox *showKeysBox;
    QCheckBox *hwDecodeBox;
    QCheckBox *blurBox;
    QCheckBox *removePwBox = nullptr;
};
