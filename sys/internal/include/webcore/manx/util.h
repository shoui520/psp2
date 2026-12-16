#ifndef MANX_UTIL_H
#define MANX_UTIL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void gp_trace(void);
void pa_push_marker(const char *label, unsigned int color);
void pa_pop_marker(void);
void pa_sync(void);

void sfmt19937_init_by_array(unsigned long init_key[], int key_length);
double sfmt19937_genrand_res53(void);
void sfmt19937_genrand_buffer(unsigned char *buffer, size_t length);

#ifdef __cplusplus
}

namespace Manx {

int atomicAdd(volatile int *ptr, int delta);

} // namespace Manx
#endif

#endif /* MANX_UTIL_H */
