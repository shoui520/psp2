#ifndef SKYHOOK_MD4_H
#define SKYHOOK_MD4_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MD4Context {
	uint32_t state[4];
	uint32_t count[2];
	unsigned char buffer[64];
} MD4_CTX;

void MD4Init(MD4_CTX *context);
void MD4Update(MD4_CTX *context, const unsigned char *input, unsigned int inputLen);
void MD4Final(unsigned char digest[16], MD4_CTX *context);

#ifdef __cplusplus
}
#endif

#endif /* SKYHOOK_MD4_H */
