#pragma once
// Android has no libsodium here. sodiumReady() returns false there, so none of
// these ever run; they only let config.cpp compile and link.
#include <cstddef>
#define crypto_pwhash_SALTBYTES 16
#define crypto_pwhash_ALG_ARGON2ID13 2
#define crypto_pwhash_OPSLIMIT_MODERATE 3
#define crypto_pwhash_MEMLIMIT_MODERATE 268435456
#define crypto_aead_xchacha20poly1305_ietf_NPUBBYTES 24
#define crypto_aead_xchacha20poly1305_ietf_KEYBYTES 32
#define crypto_aead_xchacha20poly1305_ietf_ABYTES 16
inline void sodium_memzero(void *, size_t) {}
inline void randombytes_buf(void *, size_t) {}
template <class... A> int crypto_pwhash(A...) { return -1; }
template <class... A> int crypto_aead_xchacha20poly1305_ietf_encrypt(A...) { return -1; }
template <class... A> int crypto_aead_xchacha20poly1305_ietf_decrypt(A...) { return -1; }
