#ifndef GAIKAI_CRYPT_OPENSSL_H
#define GAIKAI_CRYPT_OPENSSL_H

#include <stddef.h>

bool gk_aes128EcbEncrypt(unsigned char *data, unsigned int len, const unsigned char *key);
bool gk_hmacSha256(unsigned char *out, const unsigned char *data, int dataLen, const void *key, int keyLen);
bool gk_ecdhGenerateKeyPair(unsigned char *privOut, unsigned char *pubOut);
bool gk_ecdhComputeSharedSecret(unsigned char *secretOut, const unsigned char *privKey, const unsigned char *peerPub);

#endif
