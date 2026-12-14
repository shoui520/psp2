/*
 * The stream library's AES-128 plugin: CBC decryption of encrypted HLS segments with SceLibAes,
 * removing the padding the playlist names.
 */
#include <sbl/libaes.h>
#include <string.h>
#include "be_os.h"
#include "ls_plugin.h"

#define LS_AES_PLUGIN_VERSION	1
#define LS_AES_BLOCK_SIZE	16
#define LS_AES_BLOCK_BITS	128

/* Padding byte values PKCS#7 can end a block with. */
static SceUInt8 s_pkcs7PadBytes[LS_AES_BLOCK_SIZE] = {
	1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
};

/* Whether the last count bytes of data all hold value. */
static inline bool lsAesIsPadded(const SceUInt8 *data, int length, int count, SceUInt8 value)
{
	int index;

	for (index = length - count; index < length; index++) {
		if (data[index] != value)
			return false;
	}
	return true;
}

static LsCryptoPlugin s_aesPlugin = {
	lsAesGetVersion,
	lsAesOpen,
	lsAesDecrypt,
	lsAesEncrypt,
	lsAesClose,
};

int lsAesGetVersion(void)
{
	return LS_AES_PLUGIN_VERSION;
}

int lsAesOpen(int *handle)
{
	if (handle == 0)
		return -2;
	*handle = 1;
	return 0;
}

int lsAesDecrypt(int handle, const SceUInt8 *source, SceUInt32 size, const void *key, SceUInt32 keySize,
	const SceUInt8 *iv, SceUInt32 nextIvSize, int padding, SceUInt8 *destination, SceUInt32 destinationSize,
	SceUInt32 *decryptedSize, void *nextIv)
{
	SceUInt8 block[LS_AES_BLOCK_SIZE * 2];
	LsAesState state;
	SceUInt32 blockCount;
	SceUInt32 blockIndex;
	SceUInt32 byteIndex;
	int length;
	int pad;
	int candidate;

	if (handle == 0)
		return -3;
	memset(&state, 0, sizeof(state));
	if (sceAesScheduleKey(&state.context, LS_AES_BLOCK_BITS, keySize * 8, key) < 0)
		return -1;
	for (byteIndex = 0; byteIndex < state.context.blockWords * 4; byteIndex++)
		state.iv[byteIndex] = iv[byteIndex];
	if ((size & (LS_AES_BLOCK_SIZE - 1)) != 0)
		return -5;
	length = 0;
	blockCount = size / LS_AES_BLOCK_SIZE;
	for (blockIndex = 0; blockIndex < blockCount; blockIndex++) {
		sceAesDecrypt(&state.context, source + length, block);
		for (byteIndex = 0; byteIndex < state.context.blockWords * 4; byteIndex++) {
			SceUInt8 plain = state.iv[byteIndex] ^ block[byteIndex];

			state.iv[byteIndex] = source[length + byteIndex];
			destination[length + byteIndex] = plain;
		}
		length += LS_AES_BLOCK_SIZE;
	}
	*decryptedSize = length;
	if (padding != LS_AES_PADDING_NONE) {
		if (padding == LS_AES_PADDING_WORDS) {
			if (lsAesIsPadded(destination, length, 4, 4))
				pad = 4;
			else if (lsAesIsPadded(destination, length, 8, 8))
				pad = 8;
			else if (lsAesIsPadded(destination, length, 12, 12))
				pad = 12;
			else if (lsAesIsPadded(destination, length, 16, 16))
				pad = 16;
			else
				pad = 0;
		} else if (padding == LS_AES_PADDING_PKCS7) {
			for (candidate = 0;; candidate++) {
				pad = candidate + 1;
				if (lsAesIsPadded(destination, length, pad, s_pkcs7PadBytes[candidate]))
					break;
				if (pad >= LS_AES_BLOCK_SIZE - 1) {
					pad = 0;
					break;
				}
			}
		} else {
			return -18;
		}
		length -= pad;
		*decryptedSize = length;
	}
	if (nextIv != 0)
		g_beClibMemcpy(nextIv, source + length - nextIvSize, nextIvSize);
	return 0;
}

int lsAesEncrypt(int handle)
{
	(void)handle;
	return -17;
}

int lsAesClose(int *handle)
{
	if (handle == 0)
		return -2;
	if (*handle == 0)
		return -3;
	*handle = 0;
	return 0;
}

int lsAesPluginRegister(void)
{
	return lsCryptoRegisterPlugin("AES-128", &s_aesPlugin);
}

int lsAesPluginUnregister(void)
{
	return lsCryptoRegisterPlugin("AES-128", 0);
}
