/*
 * SceDbRecoveryPlugin: values a database keeps enciphered. A ValueCipher holds one value in
 * the clear; its BlockCipher has a master key, made by the system from a seed, and a session
 * key the master key enciphers out of a second seed (the classes' and members' names ours).
 */
#ifndef DBRECOVERY_VALUE_CIPHER_H
#define DBRECOVERY_VALUE_CIPHER_H

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <sbl/libaes.h>

/* the keys a BlockCipher works with */
#define BLOCK_CIPHER_KEY_MASTER		0
#define BLOCK_CIPHER_KEY_SESSION	1

/* the ciphers of ValueCipher */
#define VALUE_CIPHER_AES		0
#define VALUE_CIPHER_AES_CHAIN		1

/* the seed vshSblSsGenerateAppKey makes a key of, and the key it makes */
#define APP_KEY_SIZE			32

struct AppKeyBlock {
	SceSize size;
	unsigned char data[APP_KEY_SIZE];
};

class Cipher {
public:
	virtual ~Cipher() {}
	virtual bool Init(const void *seed, SceSize size) = 0;
	virtual SceSize GetBlockSize() = 0;
	virtual int SetSessionKey(const unsigned char *key) = 0;
	virtual bool Encrypt(int keyKind, SceSize srcSize, const unsigned char *src, SceSize dstSize,
			     unsigned char *dst) = 0;
	virtual bool Decrypt(int keyKind, SceSize srcSize, const unsigned char *src, SceSize dstSize,
			     unsigned char *dst) = 0;
};

class BlockCipher : public Cipher {
public:
	BlockCipher();
	virtual ~BlockCipher();
	virtual bool Init(const void *seed, SceSize size);
	virtual SceSize GetBlockSize() = 0;
	virtual int SetSessionKey(const unsigned char *key) = 0;
	virtual bool Encrypt(int keyKind, SceSize srcSize, const unsigned char *src, SceSize dstSize,
			     unsigned char *dst);
	virtual bool Decrypt(int keyKind, SceSize srcSize, const unsigned char *src, SceSize dstSize,
			     unsigned char *dst);
	virtual int SetMasterKey(const unsigned char *key) = 0;
	virtual int EncryptWithMasterKey(const unsigned char *src, unsigned char *dst) = 0;
	virtual int EncryptWithSessionKey(const unsigned char *src, unsigned char *dst) = 0;
	virtual int DecryptWithSessionKey(const unsigned char *src, unsigned char *dst) = 0;

protected:
	bool m_hasMasterKey;
};

class AesCipher : public BlockCipher {
public:
	AesCipher();
	virtual ~AesCipher();
	virtual SceSize GetBlockSize();
	virtual int SetSessionKey(const unsigned char *key);
	virtual int SetMasterKey(const unsigned char *key);
	virtual int EncryptWithMasterKey(const unsigned char *src, unsigned char *dst);
	virtual int EncryptWithSessionKey(const unsigned char *src, unsigned char *dst);
	virtual int DecryptWithSessionKey(const unsigned char *src, unsigned char *dst);
	virtual int ScheduleKey(SceAesContext *context, const unsigned char *key);

private:
	SceAesContext *m_masterContext;
	SceAesContext *m_sessionContext;
};

/* an AES context with the block the next one is chained to */
struct AesChainContext {
	SceAesContext aes;
	unsigned char chain[32];
};

class AesChainCipher : public BlockCipher {
public:
	AesChainCipher();
	virtual ~AesChainCipher();
	virtual SceSize GetBlockSize();
	virtual int SetSessionKey(const unsigned char *key);
	virtual int SetMasterKey(const unsigned char *key);
	virtual int EncryptWithMasterKey(const unsigned char *src, unsigned char *dst);
	virtual int EncryptWithSessionKey(const unsigned char *src, unsigned char *dst);
	virtual int DecryptWithSessionKey(const unsigned char *src, unsigned char *dst);
	virtual int ScheduleKey(AesChainContext *context, const unsigned char *key);

private:
	AesChainContext *m_masterContext;
	AesChainContext *m_sessionContext;
};

class ValueCipher {
public:
	ValueCipher(const void *seed, SceSize size, int kind);
	virtual ~ValueCipher();
	bool Decode(const paf::string &value, const paf::string &sessionSeed);
#ifdef VALUE_CIPHER_WITH_DECRYPT
	bool Decrypt(const void *src, SceSize *size, const paf::string &sessionSeed);
#endif
	const unsigned char *GetData(SceSize *size);

private:
	Cipher *CreateCipher(int kind) __attribute__((noinline));
	SceSize Allocate(SceSize size, SceSize blockSize);

	unsigned char *m_data;
	SceSize m_size;
	Cipher *m_cipher;
};

#endif
