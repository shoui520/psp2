#include "rijndael-api-fst.h"

#include <string.h>

/* 0x81016418 */
int makeKey(keyInstance *key, BYTE direction, int keyLen, char *keyMaterial)
{
	int i;
	char *keyMat;
	uint8_t cipherKey[MAXKB];

	if (key == NULL)
		return BAD_KEY_INSTANCE;

	if ((direction == DIR_ENCRYPT) || (direction == DIR_DECRYPT))
		key->direction = direction;
	else
		return BAD_KEY_DIR;

	if ((keyLen == 128) || (keyLen == 192) || (keyLen == 256))
		key->keyLen = keyLen;
	else
		return BAD_KEY_MAT;

	if (keyMaterial != NULL)
		strncpy(key->keyMaterial, keyMaterial, keyLen / 4);

	keyMat = key->keyMaterial;
	for (i = 0; i < key->keyLen / 8; i++) {
		int t, v;

		t = *keyMat++;
		if ((t >= '0') && (t <= '9'))
			v = (t - '0') << 4;
		else if ((t >= 'a') && (t <= 'f'))
			v = (t - 'a' + 10) << 4;
		else if ((t >= 'A') && (t <= 'F'))
			v = (t - 'A' + 10) << 4;
		else
			return BAD_KEY_MAT;

		t = *keyMat++;
		if ((t >= '0') && (t <= '9'))
			v ^= (t - '0');
		else if ((t >= 'a') && (t <= 'f'))
			v ^= (t - 'a' + 10);
		else if ((t >= 'A') && (t <= 'F'))
			v ^= (t - 'A' + 10);
		else
			return BAD_KEY_MAT;

		cipherKey[i] = (uint8_t)v;
	}

	if (direction == DIR_ENCRYPT)
		key->Nr = rijndaelKeySetupEnc(key->rk, cipherKey, keyLen);
	else
		key->Nr = rijndaelKeySetupDec(key->rk, cipherKey, keyLen);

	rijndaelKeySetupEnc(key->ek, cipherKey, keyLen);
	return 1;
}

/* 0x81016562 */
int cipherInit(cipherInstance *cipher, BYTE mode, char *IV)
{
	if ((mode == MODE_ECB) || (mode == MODE_CBC) || (mode == MODE_CFB1))
		cipher->mode = mode;
	else
		return BAD_CIPHER_MODE;

	if (IV != NULL) {
		int i;
		for (i = 0; i < MAX_IV_SIZE; i++) {
			int t, j;

			t = IV[2 * i];
			if ((t >= '0') && (t <= '9'))
				j = (t - '0') << 4;
			else if ((t >= 'a') && (t <= 'f'))
				j = (t - 'a' + 10) << 4;
			else if ((t >= 'A') && (t <= 'F'))
				j = (t - 'A' + 10) << 4;
			else
				return BAD_CIPHER_INSTANCE;

			t = IV[2 * i + 1];
			if ((t >= '0') && (t <= '9'))
				j ^= (t - '0');
			else if ((t >= 'a') && (t <= 'f'))
				j ^= (t - 'a' + 10);
			else if ((t >= 'A') && (t <= 'F'))
				j ^= (t - 'A' + 10);
			else
				return BAD_CIPHER_INSTANCE;

			cipher->IV[i] = (uint8_t)j;
		}
	} else {
		memset(cipher->IV, 0, MAX_IV_SIZE);
	}
	return 1;
}

/* 0x81016608 */
static void xorBlock(const uint8_t *a, const uint8_t *b, uint8_t *out)
{
	int i;
	for (i = 0; i < 16; i++)
		out[i] = a[i] ^ b[i];
}

/* 0x81016624 */
int padEncrypt(cipherInstance *cipher, keyInstance *key, BYTE *input, int inputOctets, BYTE *outBuffer)
{
	int i, numBlocks, padLen;
	uint8_t block[16], *iv;

	if (cipher == NULL || key == NULL || key->direction == DIR_DECRYPT)
		return BAD_CIPHER_STATE;

	if (input == NULL || inputOctets <= 0)
		return 0;

	numBlocks = inputOctets / 16;

	switch (cipher->mode) {
	case MODE_ECB:
		for (i = numBlocks; i > 0; i--) {
			rijndaelEncrypt(key->rk, key->Nr, input, outBuffer);
			input += 16;
			outBuffer += 16;
		}
		padLen = 16 - (inputOctets - 16 * numBlocks);
		memcpy(block, input, 16 - padLen);
		memset(block + 16 - padLen, padLen, padLen);
		rijndaelEncrypt(key->rk, key->Nr, block, outBuffer);
		break;

	case MODE_CBC:
		iv = cipher->IV;
		for (i = numBlocks; i > 0; i--) {
			xorBlock(input, iv, block);
			rijndaelEncrypt(key->rk, key->Nr, block, outBuffer);
			iv = outBuffer;
			input += 16;
			outBuffer += 16;
		}
		padLen = 16 - (inputOctets - 16 * numBlocks);
		for (i = 0; i < 16 - padLen; i++)
			block[i] = (uint8_t)(input[i] ^ iv[i]);
		for (i = 16 - padLen; i < 16; i++)
			block[i] = (uint8_t)((BYTE)padLen ^ iv[i]);
		rijndaelEncrypt(key->rk, key->Nr, block, outBuffer);
		break;

	default:
		return BAD_CIPHER_STATE;
	}

	return 16 * (numBlocks + 1);
}

/* 0x810167ac */
int padDecrypt(cipherInstance *cipher, keyInstance *key, BYTE *input, int inputOctets, BYTE *outBuffer)
{
	int i, numBlocks, padLen;
	uint8_t block[16];

	if (cipher == NULL || key == NULL || key->direction == DIR_ENCRYPT)
		return BAD_CIPHER_STATE;

	if (input == NULL || inputOctets <= 0)
		return 0;

	if (inputOctets % 16 != 0)
		return BAD_DATA;

	numBlocks = inputOctets / 16;

	switch (cipher->mode) {
	case MODE_ECB:
		for (i = numBlocks - 1; i > 0; i--) {
			rijndaelDecrypt(key->rk, key->Nr, input, outBuffer);
			input += 16;
			outBuffer += 16;
		}
		rijndaelDecrypt(key->rk, key->Nr, input, block);
		padLen = block[15];
		if (padLen >= 16)
			return BAD_DATA;
		for (i = 16 - padLen; i < 16; i++) {
			if (block[i] != padLen)
				return BAD_DATA;
		}
		memcpy(outBuffer, block, 16 - padLen);
		break;

	case MODE_CBC:
		for (i = numBlocks - 1; i > 0; i--) {
			rijndaelDecrypt(key->rk, key->Nr, input, block);
			xorBlock(block, cipher->IV, block);
			memcpy(cipher->IV, input, 16);
			memcpy(outBuffer, block, 16);
			input += 16;
			outBuffer += 16;
		}
		rijndaelDecrypt(key->rk, key->Nr, input, block);
		xorBlock(block, cipher->IV, block);
		padLen = block[15];
		if (padLen <= 0 || padLen > 16)
			return BAD_DATA;
		for (i = 16 - padLen; i < 16; i++) {
			if (block[i] != padLen)
				return BAD_DATA;
		}
		memcpy(outBuffer, block, 16 - padLen);
		break;

	default:
		return BAD_CIPHER_STATE;
	}

	return 16 * numBlocks - padLen;
}
