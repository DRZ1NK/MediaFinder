#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QString>

// All user settings live in ONE file, config.dat: account credentials and the
// blacklist. The file is always encrypted (XChaCha20-Poly1305):
//   - With a password: key = Argon2id(password, salt) (resists snoopers).
//   - Without a password: random key stored in config.key. This is only
//     obfuscation: anyone who copies the folder can decrypt it.
// There is no password recovery. Forget it and the data is gone.
class Config {
public:
    Config() = default;
    ~Config();
    Config(const Config &) = delete;
    Config &operator=(const Config &) = delete;

    static Config &instance();

    // Folder holding config.dat. Normally ~/.config/mediafinder.
    // Portable mode: if a config file already sits next to the executable, that
    // folder is used, so the whole app can live on a USB stick.
    static QString dir();
    static QString filePath();    // dir() + "/config.dat"
    static QString keyFilePath(); // dir() + "/config.key"
    static bool exists();

    enum class FileState { Missing, Plain, Encrypted, Invalid };
    static FileState fileState();   // looks at the file header only, no password needed

    enum class LoadResult { Ok, NeedsPassword, WrongPassword, Invalid, Missing };
    // Reads config.dat. For a password-encrypted file pass the password.
    LoadResult load(const QString &password = QString());
    bool save() const;   // creates the folder/file; encrypts with password or auto key

    // true = protected by a user password. Empty password uses an auto key file.
    bool hasPassword() const { return usesPassword; }
    bool setPassword(const QString &password);   // slow (~1 s) when setting a password

    // Older versions kept settings in config.ini + blacklist.txt.
    static QString legacyIniPath();
    static QString legacyBlacklistPath();
    static bool legacyExists();
    bool importLegacy();             // fills the fields from the old files
    static void removeLegacyFiles();

    QString r34UserId;
    QString r34ApiKey;
    QString e621User;
    QString e621ApiKey;

    QString blacklistText;
    bool blacklistEnabled = true;

    bool hwDecode = true;    // video decoding on the GPU; read once at startup
    bool blur = false;       // motion blur and blur transitions

    QJsonArray favorites;   // objects: url, preview, title, api

    // Encryption for offline favorite files. Both return empty on failure.
    QByteArray seal(const QByteArray &plain);
    QByteArray unseal(const QByteArray &sealed) const;

private:
    bool ensureAutoKey(QByteArray &outKey) const;

    QByteArray key;                  // 32 bytes active encryption key
    QByteArray salt;
    QByteArray mediaKey;             // random; kept in config.dat so password changes keep it
    quint64 opsLimit = 0;
    quint64 memLimit = 0;
    bool usesPassword = false;
};
