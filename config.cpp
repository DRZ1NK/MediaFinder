#include "config.h"

#include <QtGlobal>
#if defined(Q_OS_ANDROID)
#include "sodium_stub.h"
#else
#include <sodium.h>
#endif

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QtEndian>
#include <cstring>

// File layout of config.dat
//   0  "MFC1"                       magic
//   4  mode                         0 = legacy plain, 1 = password (Argon2id), 2 = auto keyfile
//  -- mode 1 (password) --
//   5  opslimit (u64 LE)
//  13  memlimit (u64 LE)
//  21  salt (16 bytes)
//  37  nonce (24 bytes)
//  61  ciphertext + 16-byte tag
//  -- mode 2 (auto keyfile) --
//   5  nonce (24 bytes)
//  29  ciphertext + 16-byte tag
// Header bytes before nonce are authenticated as associated data.

namespace {

constexpr char MAGIC[4] = {'M', 'F', 'C', '1'};
constexpr char MODE_PLAIN = 0;
constexpr char MODE_PASSWORD = 1;
constexpr char MODE_AUTO = 2;

constexpr int OPS_OFFSET = 5;
constexpr int MEM_OFFSET = 13;
constexpr int SALT_OFFSET = 21;
constexpr int SALT_LEN = int(crypto_pwhash_SALTBYTES);
constexpr int PW_HEADER_LEN = SALT_OFFSET + SALT_LEN;   // 37
constexpr int AUTO_HEADER_LEN = 5;
constexpr int NONCE_LEN = int(crypto_aead_xchacha20poly1305_ietf_NPUBBYTES);
constexpr int KEY_LEN = int(crypto_aead_xchacha20poly1305_ietf_KEYBYTES);
constexpr int TAG_LEN = int(crypto_aead_xchacha20poly1305_ietf_ABYTES);

// Reject absurd parameters from a damaged or hostile file (memory/CPU bomb).
constexpr quint64 MAX_OPS = 20;
constexpr quint64 MIN_MEM = 8 * 1024;
constexpr quint64 MAX_MEM = 1024ull * 1024 * 1024;

bool sodiumReady() {
#if defined(Q_OS_ANDROID)
    return false; // shortcut: Android omits libsodium; unencrypted config only, upgrade when NDK bundle added
#else
    static const bool ok = (sodium_init() >= 0);
    return ok;
#endif
}

QByteArray deriveKey(const QString &password, const QByteArray &salt, quint64 ops, quint64 mem) {
    if (!sodiumReady() || salt.size() != SALT_LEN) return {};

    QByteArray pw = password.toUtf8();
    QByteArray key(KEY_LEN, 0);
    const int rc = crypto_pwhash(
        reinterpret_cast<unsigned char *>(key.data()), key.size(),
        pw.constData(), static_cast<unsigned long long>(pw.size()),
        reinterpret_cast<const unsigned char *>(salt.constData()),
        static_cast<unsigned long long>(ops), static_cast<size_t>(mem),
        crypto_pwhash_ALG_ARGON2ID13);
    sodium_memzero(pw.data(), static_cast<size_t>(pw.size()));

    if (rc != 0) return {};
    return key;
}

void appendU64(QByteArray &out, quint64 v) {
    char buf[8];
    qToLittleEndian<quint64>(v, buf);
    out.append(buf, 8);
}

void clearBuf(QByteArray &b) {
    if (!b.isEmpty()) sodium_memzero(b.data(), static_cast<size_t>(b.size()));
    b.clear();
}

} // namespace

Config::~Config() {
    clearBuf(key);
}

Config &Config::instance() {
    static Config config;
    return config;
}

QString Config::dir() {
    const QString appDir = QCoreApplication::applicationDirPath();
    if (QFile::exists(appDir + "/config.dat") || QFile::exists(appDir + "/config.ini")) {
        return appDir;   // portable mode
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
}

QString Config::filePath() { return dir() + "/config.dat"; }
QString Config::keyFilePath() { return dir() + "/config.key"; }
bool Config::exists() { return QFile::exists(filePath()); }

Config::FileState Config::fileState() {
    QFile f(filePath());
    if (!f.exists()) return FileState::Missing;
    if (!f.open(QIODevice::ReadOnly)) return FileState::Invalid;

    const QByteArray head = f.read(5);
    if (head.size() < 5 || std::memcmp(head.constData(), MAGIC, 4) != 0) return FileState::Invalid;
    if (head[4] == MODE_PLAIN) return FileState::Plain;
    if (head[4] == MODE_PASSWORD) return FileState::Encrypted;
    if (head[4] == MODE_AUTO) return FileState::Plain;   // unlocks without password prompt
    return FileState::Invalid;
}

bool Config::ensureAutoKey(QByteArray &outKey) const {
    if (!sodiumReady()) return false;
    if (!QDir().mkpath(dir())) return false;

    const QString kp = keyFilePath();
    QFile f(kp);
    if (f.exists()) {
        if (!f.open(QIODevice::ReadOnly)) return false;
        outKey = f.readAll();
        f.close();
        if (outKey.size() == KEY_LEN) return true;
        clearBuf(outKey);
        return false;
    }

    QByteArray generated(KEY_LEN, 0);
    randombytes_buf(generated.data(), static_cast<size_t>(generated.size()));

    QSaveFile sf(kp);
    if (!sf.open(QIODevice::WriteOnly)) {
        clearBuf(generated);
        return false;
    }
    sf.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (sf.write(generated) != generated.size() || !sf.commit()) {
        clearBuf(generated);
        return false;
    }

    outKey = generated;
    return true;
}

Config::LoadResult Config::load(const QString &password) {
    QFile f(filePath());
    if (!f.open(QIODevice::ReadOnly)) return LoadResult::Missing;
    const QByteArray data = f.readAll();
    f.close();

    if (data.size() < 5 || std::memcmp(data.constData(), MAGIC, 4) != 0) return LoadResult::Invalid;

    QByteArray plain;
    QByteArray newKey, newSalt;
    quint64 newOps = 0, newMem = 0;
    bool newUsesPw = false;

    const char mode = data[4];
    if (mode == MODE_PLAIN) {
        plain = data.mid(5);
    } else if (mode == MODE_PASSWORD) {
        if (data.size() < PW_HEADER_LEN + NONCE_LEN + TAG_LEN) return LoadResult::Invalid;
        if (password.isEmpty()) return LoadResult::NeedsPassword;
        if (!sodiumReady()) return LoadResult::Invalid;

        newOps = qFromLittleEndian<quint64>(data.constData() + OPS_OFFSET);
        newMem = qFromLittleEndian<quint64>(data.constData() + MEM_OFFSET);
        if (newOps < 1 || newOps > MAX_OPS || newMem < MIN_MEM || newMem > MAX_MEM) {
            return LoadResult::Invalid;
        }
        newSalt = data.mid(SALT_OFFSET, SALT_LEN);

        newKey = deriveKey(password, newSalt, newOps, newMem);
        if (newKey.isEmpty()) return LoadResult::Invalid;
        newUsesPw = true;

        const unsigned char *nonce =
            reinterpret_cast<const unsigned char *>(data.constData()) + PW_HEADER_LEN;
        const unsigned char *cipher = nonce + NONCE_LEN;
        const unsigned long long cipherLen = static_cast<unsigned long long>(
            data.size() - PW_HEADER_LEN - NONCE_LEN);

        plain.resize(static_cast<qsizetype>(cipherLen) - TAG_LEN);
        unsigned long long plainLen = 0;
        if (crypto_aead_xchacha20poly1305_ietf_decrypt(
                reinterpret_cast<unsigned char *>(plain.data()), &plainLen, nullptr,
                cipher, cipherLen,
                reinterpret_cast<const unsigned char *>(data.constData()), PW_HEADER_LEN,
                nonce,
                reinterpret_cast<const unsigned char *>(newKey.constData())) != 0) {
            clearBuf(newKey);
            return LoadResult::WrongPassword;
        }
        plain.resize(static_cast<qsizetype>(plainLen));
    } else if (mode == MODE_AUTO) {
        if (data.size() < AUTO_HEADER_LEN + NONCE_LEN + TAG_LEN) return LoadResult::Invalid;
        if (!ensureAutoKey(newKey)) return LoadResult::Invalid;
        newUsesPw = false;

        const unsigned char *nonce =
            reinterpret_cast<const unsigned char *>(data.constData()) + AUTO_HEADER_LEN;
        const unsigned char *cipher = nonce + NONCE_LEN;
        const unsigned long long cipherLen = static_cast<unsigned long long>(
            data.size() - AUTO_HEADER_LEN - NONCE_LEN);

        plain.resize(static_cast<qsizetype>(cipherLen) - TAG_LEN);
        unsigned long long plainLen = 0;
        if (crypto_aead_xchacha20poly1305_ietf_decrypt(
                reinterpret_cast<unsigned char *>(plain.data()), &plainLen, nullptr,
                cipher, cipherLen,
                reinterpret_cast<const unsigned char *>(data.constData()), AUTO_HEADER_LEN,
                nonce,
                reinterpret_cast<const unsigned char *>(newKey.constData())) != 0) {
            clearBuf(newKey);
            return LoadResult::Invalid;
        }
        plain.resize(static_cast<qsizetype>(plainLen));
    } else {
        return LoadResult::Invalid;
    }

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(plain, &err);
    clearBuf(plain);
    if (!doc.isObject()) {
        clearBuf(newKey);
        return LoadResult::Invalid;
    }

    clearBuf(key);
    key = newKey;
    salt = newSalt;
    opsLimit = newOps;
    memLimit = newMem;
    usesPassword = newUsesPw;

    const QJsonObject o = doc.object();
    const QJsonObject r34 = o.value("rule34").toObject();
    const QJsonObject e6 = o.value("e621").toObject();
    const QJsonObject bl = o.value("blacklist").toObject();

    r34UserId = r34.value("user_id").toString().trimmed();
    r34ApiKey = r34.value("api_key").toString().trimmed();
    e621User = e6.value("username").toString().trimmed();
    e621ApiKey = e6.value("api_key").toString().trimmed();
    blacklistText = bl.value("text").toString();
    blacklistEnabled = bl.value("enabled").toBool(true);
    favorites = o.value("favorites").toArray();
    mediaKey = QByteArray::fromBase64(o.value("media_key").toString().toLatin1());
    return LoadResult::Ok;
}

bool Config::save() const {
    if (!QDir().mkpath(dir())) return false;

    const QJsonObject obj{
        {"version", 1},
        {"rule34", QJsonObject{{"user_id", r34UserId}, {"api_key", r34ApiKey}}},
        {"e621", QJsonObject{{"username", e621User}, {"api_key", e621ApiKey}}},
        {"blacklist", QJsonObject{{"enabled", blacklistEnabled}, {"text", blacklistText}}},
        {"favorites", favorites},
        {"media_key", QString::fromLatin1(mediaKey.toBase64())},
    };
    QByteArray plain = QJsonDocument(obj).toJson(QJsonDocument::Compact);

    if (!sodiumReady()) {
        QByteArray out;
        out.append(MAGIC, 4);
        out.append(MODE_PLAIN);
        out.append(plain);
        clearBuf(plain);
        QSaveFile f(filePath());
        if (!f.open(QIODevice::WriteOnly)) return false;
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        if (f.write(out) != out.size()) return false;
        return f.commit();
    }

    QByteArray activeKey = key;
    bool tempKey = false;
    if (!usesPassword) {
        if (activeKey.size() != KEY_LEN) {
            if (!ensureAutoKey(activeKey)) {
                clearBuf(plain);
                return false;
            }
            tempKey = true;
        }
    } else if (activeKey.size() != KEY_LEN || salt.size() != SALT_LEN) {
        clearBuf(plain);
        return false;
    }

    QByteArray out;
    out.append(MAGIC, 4);

    int aadLen = 0;
    if (usesPassword) {
        out.append(MODE_PASSWORD);
        appendU64(out, opsLimit);
        appendU64(out, memLimit);
        out.append(salt);
        aadLen = PW_HEADER_LEN;
    } else {
        out.append(MODE_AUTO);
        aadLen = AUTO_HEADER_LEN;
    }

    QByteArray nonce(NONCE_LEN, 0);
    randombytes_buf(nonce.data(), static_cast<size_t>(nonce.size()));

    QByteArray cipher(plain.size() + TAG_LEN, 0);
    unsigned long long cipherLen = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_encrypt(
        reinterpret_cast<unsigned char *>(cipher.data()), &cipherLen,
        reinterpret_cast<const unsigned char *>(plain.constData()),
        static_cast<unsigned long long>(plain.size()),
        reinterpret_cast<const unsigned char *>(out.data()),
        static_cast<size_t>(aadLen),
        nullptr,
        reinterpret_cast<const unsigned char *>(nonce.data()),
        reinterpret_cast<const unsigned char *>(activeKey.data()));

    clearBuf(plain);
    if (tempKey) clearBuf(activeKey);
    if (rc != 0) return false;

    out.append(nonce);
    out.append(cipher.constData(), static_cast<qsizetype>(cipherLen));

    QSaveFile f(filePath());
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    if (f.write(out) != out.size()) return false;
    return f.commit();
}

bool Config::setPassword(const QString &password) {
    if (!sodiumReady()) {
        if (password.isEmpty()) {
            usesPassword = false;
            key.clear();
            salt.clear();
            opsLimit = memLimit = 0;
            return true;
        }
        return false;
    }

    if (password.isEmpty()) {
        QByteArray autoKey;
        if (!ensureAutoKey(autoKey)) return false;
        clearBuf(key);
        key = autoKey;
        salt.clear();
        opsLimit = memLimit = 0;
        usesPassword = false;
        return true;
    }

    QByteArray newSalt(SALT_LEN, 0);
    randombytes_buf(newSalt.data(), static_cast<size_t>(newSalt.size()));
    const quint64 ops = crypto_pwhash_OPSLIMIT_MODERATE;
    const quint64 mem = crypto_pwhash_MEMLIMIT_MODERATE;

    const QByteArray newKey = deriveKey(password, newSalt, ops, mem);
    if (newKey.isEmpty()) return false;

    clearBuf(key);
    key = newKey;
    salt = newSalt;
    opsLimit = ops;
    memLimit = mem;
    usesPassword = true;
    return true;
}

// ----------------------------------------------------------- offline favorites

// Output layout: nonce, then ciphertext + tag.
QByteArray Config::seal(const QByteArray &plain) {
    if (!sodiumReady()) return {};
    if (mediaKey.size() != KEY_LEN) {
        mediaKey.resize(KEY_LEN);
        randombytes_buf(mediaKey.data(), KEY_LEN);
        if (!save()) { clearBuf(mediaKey); return {}; }   // never encrypt with a key we could lose
    }
    QByteArray out(NONCE_LEN + plain.size() + TAG_LEN, 0);
    auto *p = reinterpret_cast<unsigned char *>(out.data());
    randombytes_buf(p, NONCE_LEN);
    if (crypto_aead_xchacha20poly1305_ietf_encrypt(
            p + NONCE_LEN, nullptr, reinterpret_cast<const unsigned char *>(plain.constData()),
            plain.size(), nullptr, 0, nullptr, p,
            reinterpret_cast<const unsigned char *>(mediaKey.constData())) != 0)
        return {};
    return out;
}

QByteArray Config::unseal(const QByteArray &sealed) const {
    if (!sodiumReady() || mediaKey.size() != KEY_LEN || sealed.size() < NONCE_LEN + TAG_LEN) return {};
    QByteArray plain(sealed.size() - NONCE_LEN - TAG_LEN, 0);
    const auto *p = reinterpret_cast<const unsigned char *>(sealed.constData());
    if (crypto_aead_xchacha20poly1305_ietf_decrypt(
            reinterpret_cast<unsigned char *>(plain.data()), nullptr, nullptr, p + NONCE_LEN,
            sealed.size() - NONCE_LEN, nullptr, 0, p,
            reinterpret_cast<const unsigned char *>(mediaKey.constData())) != 0)
        return {};
    return plain;
}

// ----------------------------------------------------------- legacy (v1) files

QString Config::legacyIniPath() { return dir() + "/config.ini"; }
QString Config::legacyBlacklistPath() { return dir() + "/blacklist.txt"; }

bool Config::legacyExists() { return QFile::exists(legacyIniPath()); }

bool Config::importLegacy() {
    if (!legacyExists()) return false;

    QSettings s(legacyIniPath(), QSettings::IniFormat);
    r34UserId = s.value("rule34/user_id").toString().trimmed();
    r34ApiKey = s.value("rule34/api_key").toString().trimmed();
    e621User = s.value("e621/username").toString().trimmed();
    e621ApiKey = s.value("e621/api_key").toString().trimmed();
    blacklistEnabled = s.value("blacklist/enabled", true).toBool();

    QFile bl(legacyBlacklistPath());
    if (bl.open(QIODevice::ReadOnly | QIODevice::Text)) {
        blacklistText = QString::fromUtf8(bl.readAll());
    }
    return true;
}

void Config::removeLegacyFiles() {
    QFile::remove(legacyIniPath());
    QFile::remove(legacyBlacklistPath());
}
