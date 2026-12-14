/*
 * SceDbRecoveryPlugin: the AES ciphers of an enciphered value, block by block and chained.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <sbl/libaes.h>
#include "value_cipher.h"

#define AES_CIPHER_BLOCK_BITS		128
#define AES_CIPHER_BLOCK_SIZE		16
#define AES_CIPHER_KEY_BITS		128
#define AES_CHAIN_CIPHER_KEY_BITS	256

/* the block the first one of a chain is chained to */
static const unsigned char s_chainStart[AES_CIPHER_BLOCK_SIZE] = {
	0x37, 0xfa, 0x4e, 0xd2, 0xb6, 0x61, 0x8b, 0x59,
	0xb3, 0x4f, 0x77, 0x0f, 0xbb, 0x92, 0x94, 0x7b,
};

AesCipher::AesCipher()
{
	m_masterContext = NULL;
	m_sessionContext = NULL;
}

AesCipher::~AesCipher()
{
	if (m_masterContext != NULL) {
		delete m_masterContext;
		m_masterContext = NULL;
	}
	if (m_sessionContext != NULL) {
		delete m_sessionContext;
		m_sessionContext = NULL;
	}
}

SceSize AesCipher::GetBlockSize()
{
	return AES_CIPHER_BLOCK_SIZE;
}

int AesCipher::SetSessionKey(const unsigned char *key)
{
	if (m_sessionContext == NULL)
		m_sessionContext = new SceAesContext();
	return ScheduleKey(m_sessionContext, key);
}

int AesCipher::SetMasterKey(const unsigned char *key)
{
	if (m_masterContext == NULL)
		m_masterContext = new SceAesContext();
	return ScheduleKey(m_masterContext, key);
}

int AesCipher::ScheduleKey(SceAesContext *context, const unsigned char *key)
{
	if (sceAesScheduleKey(context, AES_CIPHER_BLOCK_BITS, AES_CIPHER_KEY_BITS, key) < 0)
		return 0;
	return 1;
}

int AesCipher::EncryptWithMasterKey(const unsigned char *src, unsigned char *dst)
{
	return sceAesEncrypt(m_masterContext, src, dst);
}

int AesCipher::EncryptWithSessionKey(const unsigned char *src, unsigned char *dst)
{
	return sceAesEncrypt(m_sessionContext, src, dst);
}

int AesCipher::DecryptWithSessionKey(const unsigned char *src, unsigned char *dst)
{
	return sceAesDecrypt(m_sessionContext, src, dst);
}

AesChainCipher::AesChainCipher()
{
	m_masterContext = NULL;
	m_sessionContext = NULL;
}

AesChainCipher::~AesChainCipher()
{
	if (m_masterContext != NULL) {
		delete m_masterContext;
		m_masterContext = NULL;
	}
	if (m_sessionContext != NULL) {
		delete m_sessionContext;
		m_sessionContext = NULL;
	}
}

SceSize AesChainCipher::GetBlockSize()
{
	return AES_CIPHER_BLOCK_SIZE;
}

int AesChainCipher::SetSessionKey(const unsigned char *key)
{
	if (m_sessionContext == NULL)
		m_sessionContext = new AesChainContext();
	return ScheduleKey(m_sessionContext, key);
}

int AesChainCipher::SetMasterKey(const unsigned char *key)
{
	if (m_masterContext == NULL)
		m_masterContext = new AesChainContext();
	return ScheduleKey(m_masterContext, key);
}

int AesChainCipher::ScheduleKey(AesChainContext *context, const unsigned char *key)
{
	if (sceAesScheduleKey(&context->aes, AES_CIPHER_BLOCK_BITS, AES_CHAIN_CIPHER_KEY_BITS, key) < 0)
		return 0;
	for (SceUInt32 i = 0; i < context->aes.blockWords * 4; i++)
		context->chain[i] = s_chainStart[i];
	return 1;
}

int AesChainCipher::EncryptWithMasterKey(const unsigned char *src, unsigned char *dst)
{
	AesChainContext *context = m_masterContext;
	unsigned char block[32];

	for (SceUInt32 i = 0; i < context->aes.blockWords * 4; i++)
		block[i] = src[i] ^ context->chain[i];
	sceAesEncrypt(&context->aes, block, dst);
	for (SceUInt32 i = 0; i < context->aes.blockWords * 4; i++)
		context->chain[i] = dst[i];
	return 0;
}

int AesChainCipher::EncryptWithSessionKey(const unsigned char *src, unsigned char *dst)
{
	AesChainContext *context = m_sessionContext;
	unsigned char block[32];

	for (SceUInt32 i = 0; i < context->aes.blockWords * 4; i++)
		block[i] = src[i] ^ context->chain[i];
	sceAesEncrypt(&context->aes, block, dst);
	for (SceUInt32 i = 0; i < context->aes.blockWords * 4; i++)
		context->chain[i] = dst[i];
	return 0;
}

int AesChainCipher::DecryptWithSessionKey(const unsigned char *src, unsigned char *dst)
{
	AesChainContext *context = m_sessionContext;
	unsigned char block[32];

	sceAesDecrypt(&context->aes, src, block);
	for (SceUInt32 i = 0; i < context->aes.blockWords * 4; i++) {
		unsigned char plain = context->chain[i] ^ block[i];

		context->chain[i] = src[i];
		dst[i] = plain;
	}
	return 0;
}
