/* Session keys and the PREMO-Auth header. */
#include <std/string.h>
#include "precli.h"

void precliAuthInit(PrecliAuth *auth, const PrecliRecord *record)
{
	static const uint8_t keyMask[16] = {
		0x08, 0x11, 0x0c, 0xf9, 0x0a, 0xc8, 0xa9, 0x09,
		0x3b, 0x46, 0xcf, 0xbf, 0x5a, 0xea, 0xc7, 0x55
	};
	static const uint8_t ivMask[16] = {
		0xaf, 0x74, 0xb5, 0x4f, 0x38, 0xf8, 0xaf, 0xc8,
		0x75, 0x77, 0xb2, 0xd5, 0x47, 0x76, 0x3b, 0xfd
	};
	int i;

	for (i = 0; i < 16; i++) {
		auth->iv[i] = auth->nonce[i] ^ ivMask[i];
		auth->iv[i] -= i + 61;
	}
	for (i = 0; i < 16; i++) {
		auth->key[i] = record->key[i] ^ auth->nonce[i];
		auth->key[i] -= i + 47;
		auth->key[i] ^= keyMask[i];
	}
}

void precliAuthMakeHeaderWithIv(PrecliAuth *auth, const PrecliClient *client, const void *iv)
{
	uint8_t block[32];
	char cipher;
	int length;

	sce_paf_memset(block, 0, sizeof(block));
	sce_paf_memcpy(block, client->mac, sizeof(client->mac));
	precliCipherInit(&cipher);
	/* The control connection supplies a rolling key and keeps the session IV. */
	precliCipherEncrypt(&cipher, block, 16, iv, auth->iv);
	length = precliBase64Encode(block, auth->header, 16);
	auth->header[length++] = '\r';
	auth->header[length++] = '\n';
	auth->header[length] = '\0';
	precliCipherTerm(&cipher);
}

void precliAuthMakeHeader(PrecliAuth *auth, const PrecliClient *client)
{
	precliAuthMakeHeaderWithIv(auth, client, auth->key);
}
