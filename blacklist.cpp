#include "blacklist.h"

#include "config.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QVBoxLayout>

void Blacklist::load() {
    const Config &cfg = Config::instance();
    setText(cfg.blacklistText);
    isEnabled = cfg.blacklistEnabled;
}

bool Blacklist::save() const {
    Config &cfg = Config::instance();
    cfg.blacklistText = rawText;
    cfg.blacklistEnabled = isEnabled;
    return cfg.save();   // encrypted along with everything else
}

void Blacklist::setText(const QString &text) {
    rawText = text;
    rules.clear();

    const QStringList lines = text.split('\n');
    for (QString line : lines) {
        const int hash = line.indexOf('#');
        if (hash >= 0) line.truncate(hash);

        Rule rule;
        bool hasPositive = false;

        for (const QString &token : line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
            QString tok = token.toLower();
            Term t;
            if (tok.startsWith('-')) {
                t.negated = true;
                tok.remove(0, 1);
            }
            if (tok.isEmpty()) continue;

            if (tok.startsWith("rating:")) {
                const QString v = tok.mid(7);
                t.isRating = true;
                if (v.startsWith('e'))      t.ratingValue = "e";
                else if (v.startsWith('q')) t.ratingValue = "q";
                else if (v.startsWith('s')) t.ratingValue = "s";
                else continue;   // unknown rating value: ignore the term
            } else {
                QStringList parts = tok.split('*');
                for (QString &p : parts) p = QRegularExpression::escape(p);
                t.rx = QRegularExpression("^" + parts.join(".*") + "$",
                                          QRegularExpression::CaseInsensitiveOption);
            }

            if (!t.negated) hasPositive = true;
            rule.append(t);
        }

        // A rule made only of "-tag" terms would hide almost everything. Skip it.
        if (hasPositive) rules.append(rule);
    }
}

// Sexual content involving minors is hidden whatever the user's settings say.
static bool sexualMinor(const QStringList &tags, const QString &rating) {
    static const QStringList always{"loli", "lolicon", "shota", "shotacon", "toddlercon"};
    static const QStringList unlessSafe{"child", "young", "cub", "toddler", "baby", "infant",
                                        "underage", "preteen", "teen", "teenager"};
    for (const QString &tag : tags) {
        const QString t = tag.toLower();
        if (always.contains(t) || (rating != "s" && unlessSafe.contains(t))) return true;
    }
    return false;
}

bool Blacklist::blocks(const QStringList &tags, const QString &rating) const {
    const QString r = rating.toLower();
    if (sexualMinor(tags, r)) return true;
    if (!isEnabled) return false;

    for (const Rule &rule : rules) {
        bool allMatch = true;
        for (const Term &t : rule) {
            bool match = false;
            if (t.isRating) {
                match = (r == t.ratingValue);
            } else {
                for (const QString &tag : tags) {
                    if (t.rx.match(tag).hasMatch()) {
                        match = true;
                        break;
                    }
                }
            }
            // Normal term must match, "-term" must NOT match.
            if (t.negated ? match : !match) {
                allMatch = false;
                break;
            }
        }
        if (allMatch) return true;
    }
    return false;
}

// ------------------------------------------------------------------- dialog

BlacklistDialog::BlacklistDialog(Blacklist &bl, QWidget *parent)
    : QDialog(parent), blacklist(bl) {
    setWindowTitle("Blacklist");
    resize(480, 460);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    auto *help = new QLabel(
        "One rule per line. A post is hidden when it matches every term of a rule.\n"
        "-tag = must not have the tag, tag* = wildcard, rating:e / rating:q / rating:s, "
        "# = comment.");
    help->setObjectName("statusLabel");
    help->setWordWrap(true);

    enabledBox = new QCheckBox("Enable blacklist");
    enabledBox->setChecked(blacklist.enabled());

    edit = new QPlainTextEdit;
    edit->setPlainText(blacklist.text());
    edit->setPlaceholderText("Examples:\nrating:e\nscat\ncat dog\ncat -female   # comment");

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);

    layout->addWidget(help);
    layout->addWidget(enabledBox);
    layout->addWidget(edit, 1);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &BlacklistDialog::saveAndClose);
    connect(buttons, &QDialogButtonBox::rejected, this, &BlacklistDialog::reject);
}

void BlacklistDialog::saveAndClose() {
    blacklist.setText(edit->toPlainText());
    blacklist.setEnabled(enabledBox->isChecked());
    if (!blacklist.save()) {
        QMessageBox::warning(this, "Blacklist",
                             "Could not write " + Config::filePath() +
                             "\nThe rules apply for this session only.");
    }
    accept();
}
