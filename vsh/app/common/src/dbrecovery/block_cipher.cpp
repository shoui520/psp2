/*
 * SceDbRecoveryPlugin: what the ciphers of an enciphered value share: the master key the
 * system makes of a seed, and whole buffers enciphered block by block.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <vshbridge/vshbridge.h>
#include "value_cipher.h"

BlockCipher::BlockCipher()
{
	m_hasMasterKey = false;
}

BlockCipher::~BlockCipher()
{
}

bool BlockCipher::Init(const void *seed, SceSize size)
{
	if (m_hasMasterKey)
		return true;

	AppKeyBlock source;
	AppKeyBlock key;

	sce_paf_memset(&source, 0, sizeof(source));
	sce_paf_memset(&key, 0, sizeof(key));
	source.size = size;
	sce_paf_memcpy(source.data, seed, size);
	if (vshSblSsGenerateAppKey(&source, &key) < 0)
		return false;
	if (SetMasterKey(key.data) < 0)
		return false;
	m_hasMasterKey = true;
	return true;
}

bool BlockCipher::Encrypt(int keyKind, SceSize srcSize, const unsigned char *src, SceSize dstSize,
			  unsigned char *dst)
{
	SceSize blockSize = GetBlockSize();
	unsigned char srcBlock[blockSize];
	unsigned char dstBlock[blockSize];

	if (!m_hasMasterKey)
		return false;
	if (srcSize != dstSize)
		return false;

	SceSize count = srcSize / blockSize;

	if (srcSize % blockSize != 0)
		return false;

	SceSize i = 0;
	bool failed = false;

	if (count != 0) {
		const unsigned char *in = src;
		unsigned char *out = dst;

		do {
			sce_paf_memset(srcBlock, 0, blockSize);
			sce_paf_memset(dstBlock, 0, blockSize);
			sce_paf_memcpy(srcBlock, in, blockSize);

			int ret = -1;

			switch (keyKind) {
			case BLOCK_CIPHER_KEY_MASTER:
				ret = EncryptWithMasterKey(srcBlock, dstBlock);
				break;
			case BLOCK_CIPHER_KEY_SESSION:
				ret = EncryptWithSessionKey(srcBlock, dstBlock);
				break;
			}
			if (ret < 0)
				return failed;
			sce_paf_memcpy(out, dstBlock, blockSize);
			i++;
			in += blockSize;
			out += blockSize;
		} while (i < count);
	}
	return true;
}

bool BlockCipher::Decrypt(int keyKind, SceSize srcSize, const unsigned char *src, SceSize dstSize,
			  unsigned char *dst)
{
	SceSize blockSize = GetBlockSize();
	unsigned char srcBlock[blockSize];
	unsigned char dstBlock[blockSize];

	if (!m_hasMasterKey)
		return false;
	if (srcSize != dstSize)
		return false;

	SceSize count = srcSize / blockSize;

	if (srcSize % blockSize != 0)
		return false;

	SceSize i = 0;
	bool failed = false;

	if (count != 0) {
		const unsigned char *in = src;
		unsigned char *out = dst;

		do {
			sce_paf_memset(srcBlock, 0, blockSize);
			sce_paf_memset(dstBlock, 0, blockSize);
			sce_paf_memcpy(srcBlock, in, blockSize);
			if (DecryptWithSessionKey(srcBlock, dstBlock) < 0)
				return failed;
			sce_paf_memcpy(out, dstBlock, blockSize);
			i++;
			in += blockSize;
			out += blockSize;
		} while (i < count);
	}
	return true;
}
