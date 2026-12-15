#ifndef GAIKAI_UTILS_CRYPT_H
#define GAIKAI_UTILS_CRYPT_H

#include "CriticalSection.h"
#include "GaikaiCondition.h"
#include "GaikaiLog.h"
#include "Thread.h"

#include <stddef.h>
#include <stdint.h>
#include <map>
#include <openssl/evp.h>

typedef void (*CryptEncryptFunc)(unsigned char *buf, unsigned int len, const unsigned char *key);

class CryptWorker : public GaikaiRunnable {
public:
	CryptWorker(unsigned char *buf, unsigned int bufSize, unsigned int blockSize,
		CryptEncryptFunc encryptFunc, const unsigned char *key, const unsigned char *iv);
	virtual ~CryptWorker();
	virtual void run();

	void requestUpTo(uint64_t pos);
	uint64_t waitFor(uint64_t pos);
	void incrementCounter();

	unsigned char *m_buf;
	unsigned int m_bufSize;
	unsigned int m_blockSize;
	CryptEncryptFunc m_encryptFunc;
	uint64_t m_generatedPos;
	uint64_t m_targetPos;
	GaikaiThread *m_thread;
	CriticalSection m_requestCs;
	GaikaiCondition m_requestCond;
	CriticalSection m_doneCs;
	GaikaiCondition m_doneCond;
	bool m_stop;
	unsigned char m_key[16];
	unsigned char m_counter[16];
};

class Crypt {
public:
	struct KeyHistoryEntry {
		uint64_t pos;
		unsigned char key[16];
	};

	typedef bool (*HmacFunc)(unsigned char *out, const unsigned char *in, int inLen, const void *key, int outLen);

	Crypt(unsigned int bufSize, unsigned int reservedBufSize, unsigned int blockSize,
		CryptEncryptFunc encryptFunc, const unsigned char *key, const unsigned char *iv);
	~Crypt();

	void xorBytes(unsigned char *dst, const unsigned char *src, unsigned int len);
	void xorFromRing(unsigned char *data, unsigned int len, unsigned int offset);
	void ensureKeystream(uint64_t requiredPos);
	void alignKeyPos();

	bool encrypt(unsigned char *data, unsigned int dataSize, uint64_t *outKeyPos);
	bool decrypt(unsigned char *data, unsigned int dataSize, uint64_t keyPos);
	bool calculateSha256(const void *data, size_t len, unsigned char *out16);
	bool init();

	static bool deriveKeys(unsigned char *outKey, unsigned char *outIv, unsigned char type,
		const unsigned char *handshakeKey, const void *secret, HmacFunc hmacFunc);

	void getKeyPos(uint64_t *outKeyPos);
	bool getKeyPos(uint32_t keyPos32, uint64_t *outKeyPos);
	uint64_t advanceKeyPos32(uint32_t keyPos32);
	uint64_t getGmacKeyPos(uint32_t keyPos32);
	void advanceAndAlignKeyPos(unsigned int delta);

	bool setupGmacContext(uint32_t protocolVersion);
	void calculateIv(uint64_t blockIndex, unsigned char *outIv);
	void calculateIvFromKeyPos(uint64_t keyPos, unsigned char *outIv);
	bool generateNewKey(uint64_t blockIndex, unsigned char *outKey);
	bool calculateGmac(const void *data, size_t dataSize, uint64_t keyPos,
		unsigned char *outGmac, const unsigned char *expectedGmac, int *outCmpResult);

	unsigned char *m_buf;
	unsigned int m_bufSize;
	unsigned int m_reservedBufSize;
	unsigned int m_blockSize;
	CryptEncryptFunc m_encryptFunc;
	uint64_t m_keyPos;
	uint64_t m_generatedPos;
	uint64_t m_requestedPos;
	unsigned char m_key[16];
	unsigned char m_iv[16];
	CryptWorker *m_worker;
	GaikaiLog *m_logger;
	CriticalSection m_cs;
	EVP_CIPHER_CTX *m_gmacCtx;
	uint32_t m_keyPosLast;
	uint32_t m_keyPosRollover;
	uint32_t m_gmacKeyPosLast;
	uint32_t m_gmacKeyPosRollover;
	uint32_t m_protocolVersion;
	uint64_t m_keyIndex;
	uint64_t m_lastKeyChangePos;
	std::map<uint64_t, KeyHistoryEntry> m_keyHistory;
	unsigned char m_baseKey[16];
};

#endif
