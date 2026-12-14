/*
 * SceDbRecoveryPlugin: a value a database keeps enciphered, read into the clear.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "value_cipher.h"

Cipher *ValueCipher::CreateCipher(int kind)
{
	switch (kind) {
	case VALUE_CIPHER_AES:
		return new AesCipher();
	case VALUE_CIPHER_AES_CHAIN:
		return new AesChainCipher();
	}
	return NULL;
}

ValueCipher::ValueCipher(const void *seed, SceSize size, int kind)
{
	m_data = NULL;
	m_size = 0;
	m_cipher = NULL;
	m_cipher = CreateCipher(kind);
	if (m_cipher != NULL)
		m_cipher->Init(seed, size);
}

ValueCipher::~ValueCipher()
{
	if (m_data != NULL) {
		delete[] m_data;
		m_data = NULL;
	}
	if (m_cipher != NULL) {
		delete m_cipher;
		m_cipher = NULL;
	}
}

inline SceSize ValueCipher::Allocate(SceSize size, SceSize blockSize)
{
	if (m_data != NULL) {
		delete[] m_data;
		m_data = NULL;
	}
	if (size == 0)
		return 0;
	SceSize padded = ((blockSize + size - 1) / blockSize) * blockSize;
	m_data = new unsigned char[padded];
	sce_paf_memset(m_data, 0, padded);
	return m_data != NULL ? padded : 0;
}

/* The session key is the session seed's first block under the master key. */
bool ValueCipher::Decode(const paf::string &value, const paf::string &sessionSeed)
{
	if (value.size() == 0) {
		m_size = 0;
		return true;
	}
	if (m_cipher != NULL) {
		SceSize blockSize = m_cipher->GetBlockSize();
		unsigned char seedBlock[blockSize];
		unsigned char sessionKey[blockSize];

		sce_paf_memset(seedBlock, 0, blockSize);
		sce_paf_memset(sessionKey, 0, blockSize);
		if (blockSize > sessionSeed.size())
			sce_paf_memcpy(seedBlock, sessionSeed.c_str(), sessionSeed.size());
		else
			sce_paf_memcpy(seedBlock, sessionSeed.c_str(), blockSize);
		if (!m_cipher->Encrypt(BLOCK_CIPHER_KEY_MASTER, blockSize, seedBlock, blockSize, sessionKey))
			return false;
		if (!m_cipher->SetSessionKey(sessionKey))
			return false;
		m_size = Allocate(value.size(), blockSize);
		if (m_size == 0)
			return false;
		unsigned char *padded = new unsigned char[m_size];
		sce_paf_memset(padded, 0, m_size);
		sce_paf_memcpy(padded, value.c_str(), value.size());
		bool done = m_cipher->Encrypt(BLOCK_CIPHER_KEY_SESSION, m_size, padded, m_size, m_data);
		delete[] padded;
		if (!done)
			return false;
	}
	return true;
}

#ifdef VALUE_CIPHER_WITH_DECRYPT
bool ValueCipher::Decrypt(const void *src, SceSize *size, const paf::string &sessionSeed)
{
	if (*size == 0) {
		m_size = 0;
		return true;
	}
	if (m_cipher != NULL) {
		SceSize blockSize = m_cipher->GetBlockSize();
		unsigned char seedBlock[blockSize];
		unsigned char sessionKey[blockSize];

		sce_paf_memset(seedBlock, 0, blockSize);
		sce_paf_memset(sessionKey, 0, blockSize);
		if (blockSize > sessionSeed.size())
			sce_paf_memcpy(seedBlock, sessionSeed.c_str(), sessionSeed.size());
		else
			sce_paf_memcpy(seedBlock, sessionSeed.c_str(), blockSize);
		if (!m_cipher->Encrypt(BLOCK_CIPHER_KEY_MASTER, blockSize, seedBlock, blockSize, sessionKey))
			return false;
		if (!m_cipher->SetSessionKey(sessionKey))
			return false;
		m_size = Allocate(*size, blockSize);
		if (m_size == 0)
			return false;
		unsigned char *padded = new unsigned char[m_size];
		sce_paf_memset(padded, 0, m_size);
		sce_paf_memcpy(padded, src, *size);
		bool done = m_cipher->Decrypt(BLOCK_CIPHER_KEY_SESSION, m_size, padded, m_size, m_data);
		delete[] padded;
		if (!done)
			return false;
	}
	return true;
}
#endif

const unsigned char *ValueCipher::GetData(SceSize *size)
{
	*size = m_size;
	return m_data;
}
