#ifndef SKYHOOK_RIJNDAEL_API_FST_H
#define SKYHOOK_RIJNDAEL_API_FST_H

#include "rijndael-alg-fst.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DIR_ENCRYPT 0
#define DIR_DECRYPT 1

#define MODE_ECB 1
#define MODE_CBC 2
#define MODE_CFB1 3

#define BAD_KEY_DIR -1
#define BAD_KEY_MAT -2
#define BAD_KEY_INSTANCE -3
#define BAD_CIPHER_MODE -4
#define BAD_CIPHER_STATE -5
#define BAD_BLOCK_LENGTH -6
#define BAD_CIPHER_INSTANCE -7
#define BAD_DATA -8

#define MAX_KEY_SIZE 64
#define MAX_IV_SIZE 16

typedef unsigned char BYTE;

typedef struct {
	BYTE direction;
	int keyLen;
	char keyMaterial[MAX_KEY_SIZE + 1];
	int Nr;
	uint32_t rk[4 * (MAXNR + 1)];
	uint32_t ek[4 * (MAXNR + 1)];
} keyInstance;

typedef struct {
	BYTE mode;
	BYTE IV[MAX_IV_SIZE];
} cipherInstance;

/* 0x81016418 */
int makeKey(keyInstance *key, BYTE direction, int keyLen, char *keyMaterial);

/* 0x81016562 */
int cipherInit(cipherInstance *cipher, BYTE mode, char *IV);

/* 0x81016624 */
int padEncrypt(cipherInstance *cipher, keyInstance *key, BYTE *input, int inputOctets, BYTE *outBuffer);

/* 0x810167ac */
int padDecrypt(cipherInstance *cipher, keyInstance *key, BYTE *input, int inputOctets, BYTE *outBuffer);

#ifdef __cplusplus
}
#endif

#endif /* SKYHOOK_RIJNDAEL_API_FST_H */
