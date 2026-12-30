#include "setupdialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "config.h"

namespace {

constexpr int MIN_PASSWORD_LENGTH = 6;

QLabel *helpLabel(const QString &text) {
    auto *l = new QLabel(text);
    l->setObjectName("statusLabel");
    l->setWordWrap(true);
    return l;
}

QLabel *titleLabel(const QString &text) {
    auto *l = new QLabel(text);
    l->setStyleSheet("font-weight: 600; font-size: 14px;");
    return l;
}

} // namespace

SetupDialog::SetupDialog(Config &cfg, Mode mode, QWidget *parent)
    : QDialog(parent), config(cfg) {
    setWindowTitle(mode == FirstRun ? "MediaFinder — First-time setup"
                   : mode == Migrate ? "MediaFinder — Upgrade settings"
                                     : "Settings");
    setMinimumWidth(560);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    if (mode == FirstRun) {
        layout->addWidget(helpLabel(
            "Welcome! Enter your account details below. You can leave a site blank and "
            "add it later with the Settings button."));
    } else if (mode == Migrate) {
        layout->addWidget(helpLabel(
            "Your settings are being moved to a new format that is always encrypted. "
            "Check the details below and optionally choose a password to block local "
            "snoopers. The old files are deleted after you save."));
    } else {
        layout->addWidget(helpLabel("Changes are saved to " + Config::filePath()));
    }

    // ---- Rule34
    layout->addSpacing(4);
    layout->addWidget(titleLabel("Rule34"));
    layout->addWidget(helpLabel(
        "On rule34.xxx open My Account → Options → \"API Access Credentials\". "
        "You can paste the whole line (&api_key=…&user_id=…) into either box and it "
        "will be split for you."));

    r34UserEdit = new QLineEdit(config.r34UserId);
    r34UserEdit->setPlaceholderText("User ID, e.g. 6920044");
    r34KeyEdit = new QLineEdit(config.r34ApiKey);
    r34KeyEdit->setPlaceholderText("API key");
    r34KeyEdit->setEchoMode(QLineEdit::Password);

    auto *r34Form = new QFormLayout;
    r34Form->setVerticalSpacing(8);
    r34Form->setHorizontalSpacing(12);
    r34Form->addRow("User ID", r34UserEdit);
    r34Form->addRow("API key", r34KeyEdit);
    layout->addLayout(r34Form);

    // ---- e621
    layout->addSpacing(4);
    layout->addWidget(titleLabel("e621"));
    layout->addWidget(helpLabel(
        "On e621.net open Account → Manage API Access. Browsing works without a key; "
        "the username is also used in the User-Agent e621 asks for."));

    e621UserEdit = new QLineEdit(config.e621User);
    e621UserEdit->setPlaceholderText("Username (not your email)");
    e621KeyEdit = new QLineEdit(config.e621ApiKey);
    e621KeyEdit->setPlaceholderText("API key");
    e621KeyEdit->setEchoMode(QLineEdit::Password);

    auto *e621Form = new QFormLayout;
    e621Form->setVerticalSpacing(8);
    e621Form->setHorizontalSpacing(12);
    e621Form->addRow("Username", e621UserEdit);
    e621Form->addRow("API key", e621KeyEdit);
    layout->addLayout(e621Form);

    showKeysBox = new QCheckBox("Show keys");
    layout->addWidget(showKeysBox);

    // ---- encryption
    layout->addSpacing(4);
    layout->addWidget(titleLabel("Optional password lock"));
    layout->addWidget(helpLabel(
        "Your keys and blacklist are always encrypted with XChaCha20-Poly1305. "
        "Without a password, a key in config.key unlocks automatically. With a "
        "password, Argon2id derives the key each time the app starts to protect "
        "against local snoopers. There is NO recovery if you forget the password. "
        "Minimum length: 6 characters."));

    pwEdit = new QLineEdit;
    pwEdit->setEchoMode(QLineEdit::Password);
    pw2Edit = new QLineEdit;
    pw2Edit->setEchoMode(QLineEdit::Password);
    pwEdit->setPlaceholderText(config.hasPassword() ? "Leave blank to keep the current password"
                                                    : "Leave blank for automatic unlock");
    pw2Edit->setPlaceholderText("Repeat password");

    auto *pwForm = new QFormLayout;
    pwForm->setVerticalSpacing(8);
    pwForm->setHorizontalSpacing(12);
    pwForm->addRow("Password", pwEdit);
    pwForm->addRow("Repeat", pw2Edit);
    layout->addLayout(pwForm);

    if (config.hasPassword()) {
        removePwBox = new QCheckBox("Remove password prompt (use automatic keyfile unlock)");
        layout->addWidget(removePwBox);
    }

    layout->addSpacing(4);
    layout->addWidget(titleLabel("Performance"));
    hwDecodeBox = new QCheckBox("Hardware video decoding (restart to apply)");
    hwDecodeBox->setChecked(config.hwDecode);
    hwDecodeBox->setToolTip("Uses less CPU. Turn off if videos are black, garbled or crash the app.");
    blurBox = new QCheckBox("Blur effects");
    blurBox->setChecked(config.blur);
    blurBox->setToolTip("Motion blur and blurred transitions. Uses more CPU.");
    layout->addWidget(hwDecodeBox);
    layout->addWidget(blurBox);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    if (mode != Settings) buttons->button(QDialogButtonBox::Cancel)->setText("Quit");
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &SetupDialog::saveAndClose);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(showKeysBox, &QCheckBox::toggled, this, [this](bool show) {
        const auto echo = show ? QLineEdit::Normal : QLineEdit::Password;
        r34KeyEdit->setEchoMode(echo);
        e621KeyEdit->setEchoMode(echo);
    });

    connect(r34KeyEdit, &QLineEdit::textChanged, this, [this] { splitPastedRule34(r34KeyEdit); });
    connect(r34UserEdit, &QLineEdit::textChanged, this, [this] { splitPastedRule34(r34UserEdit); });
}

// The Rule34 options page shows "&api_key=KEY&user_id=ID". If that line is pasted
// into either box, put the key and the ID where they belong.
void SetupDialog::splitPastedRule34(QLineEdit *source) {
    const QString text = source->text();
    if (!text.contains("api_key=") && !text.contains("user_id=")) return;

    const auto key = QRegularExpression("api_key=([^&\\s]*)").match(text);
    const auto id = QRegularExpression("user_id=(\\d+)").match(text);

    if (key.hasMatch() && !key.captured(1).isEmpty()) {
        QSignalBlocker block(r34KeyEdit);
        r34KeyEdit->setText(key.captured(1));
    }
    if (id.hasMatch()) {
        QSignalBlocker block(r34UserEdit);
        r34UserEdit->setText(id.captured(1));
    } else if (source == r34UserEdit) {
        QSignalBlocker block(r34UserEdit);
        r34UserEdit->clear();   // the paste had no usable ID in it
    }
}

void SetupDialog::saveAndClose() {
    const QString userId = r34UserEdit->text().trimmed();
    if (!userId.isEmpty() && !QRegularExpression("^\\d+$").match(userId).hasMatch()) {
        QMessageBox::warning(this, "Rule34", "The Rule34 user ID should be a number, e.g. 2425917.");
        return;
    }

    const QString pw = pwEdit->text();
    if (pw != pw2Edit->text()) {
        QMessageBox::warning(this, "Password", "The two passwords don't match.");
        return;
    }
    if (!pw.isEmpty() && pw.size() < MIN_PASSWORD_LENGTH) {
        QMessageBox::warning(this, "Password",
                             QString("Please use at least %1 characters.").arg(MIN_PASSWORD_LENGTH));
        return;
    }

    config.hwDecode = hwDecodeBox->isChecked();
    config.blur = blurBox->isChecked();
    config.r34UserId = userId;
    config.r34ApiKey = r34KeyEdit->text().trimmed();
    config.e621User = e621UserEdit->text().trimmed();
    config.e621ApiKey = e621KeyEdit->text().trimmed();

    // Deriving the encryption key takes about a second on purpose.
    QApplication::setOverrideCursor(Qt::WaitCursor);
    bool passwordOk = true;
    if (removePwBox && removePwBox->isChecked()) {
        passwordOk = config.setPassword(QString());
    } else if (!pw.isEmpty()) {
        passwordOk = config.setPassword(pw);
    }
    const bool saved = passwordOk && config.save();
    QApplication::restoreOverrideCursor();

    if (!passwordOk) {
        QMessageBox::warning(this, "Encryption",
                             "Could not set up encryption (not enough memory?). Nothing was saved.");
        return;
    }
    if (!saved) {
        QMessageBox::warning(this, "Settings",
                             "Could not write " + Config::filePath() +
                             "\nYour settings will only last until you close the app.");
    }
    accept();
}
