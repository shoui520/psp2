#ifndef SKYHOOK_RIJNDAEL_ALG_FST_H
#define SKYHOOK_RIJNDAEL_ALG_FST_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAXKC (256 / 32)
#define MAXKB (256 / 8)
#define MAXNR 14

int rijndaelKeySetupEnc(uint32_t rk[/*4*(Nr + 1)*/], const uint8_t cipherKey[], int keyBits);
int rijndaelKeySetupDec(uint32_t rk[/*4*(Nr + 1)*/], const uint8_t cipherKey[], int keyBits);
void rijndaelEncrypt(const uint32_t rk[/*4*(Nr + 1)*/], int Nr, const uint8_t pt[16], uint8_t ct[16]);
void rijndaelDecrypt(const uint32_t rk[/*4*(Nr + 1)*/], int Nr, const uint8_t ct[16], uint8_t pt[16]);

#ifdef __cplusplus
}
#endif

#endif /* SKYHOOK_RIJNDAEL_ALG_FST_H */
