#pragma once

#include <QDialog>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

class QCheckBox;
class QPlainTextEdit;

// e621-style blacklist, applied client-side to search results.
//
// One rule per line. A post is hidden if it matches ALL terms of any rule.
//   cat dog          hide posts tagged both "cat" and "dog"
//   cat -female      hide posts tagged "cat" that are NOT tagged "female"
//   rating:e         hide explicit posts (also rating:q, rating:s)
//   foo*             * is a wildcard inside a tag
//   # text           comment
class Blacklist {
public:
    void load();                 // takes the rules + enabled flag from the Config
    bool save() const;           // stores them in the Config and writes config.dat

    QString text() const { return rawText; }
    void setText(const QString &text);   // parses the rules

    bool enabled() const { return isEnabled; }
    void setEnabled(bool on) { isEnabled = on; }
    int ruleCount() const { return rules.size(); }

    // tags: all tags of the post. rating: "s", "q" or "e" (may be empty).
    bool blocks(const QStringList &tags, const QString &rating) const;

private:
    struct Term {
        bool negated = false;
        bool isRating = false;
        QString ratingValue;     // "s", "q" or "e"
        QRegularExpression rx;   // tag pattern (anchored, case-insensitive)
    };
    using Rule = QList<Term>;

    QString rawText;
    QList<Rule> rules;
    bool isEnabled = true;
};

class BlacklistDialog : public QDialog {
    Q_OBJECT
public:
    explicit BlacklistDialog(Blacklist &blacklist, QWidget *parent = nullptr);

private:
    void saveAndClose();

    Blacklist &blacklist;
    QPlainTextEdit *edit;
    QCheckBox *enabledBox;
};
