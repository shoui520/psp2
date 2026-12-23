/* The SDK's DES (sys/sdk/target/src/des/des.S): blocks and keys are big-endian 64-bit values. */
#ifndef _LIBDES_H_
#define _LIBDES_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int sceDesSetKey(uint32_t *schedule, uint64_t key);
uint64_t sceDesEncryptBlock(const uint32_t *schedule, uint64_t block);
uint64_t sceDesDecryptBlock(const uint32_t *schedule, uint64_t block);

#ifdef __cplusplus
}
#endif

#endif
