#ifndef WP_SDK_WP_MT19937_H
#define WP_SDK_WP_MT19937_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WpMt19937Context {
	uint32_t count;
	uint32_t state[624];
} WpMt19937Context;

int32_t sceMt19937Init(WpMt19937Context *ctx, uint32_t seed);
uint32_t sceMt19937UInt(WpMt19937Context *ctx);

#ifdef __cplusplus
}
#endif

#endif
