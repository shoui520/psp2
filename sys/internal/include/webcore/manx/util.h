#ifndef MANX_UTIL_H
#define MANX_UTIL_H

#include <stddef.h>

#define PA_COLOR_RED     0x800000ffU
#define PA_COLOR_GREEN   0x8000ff00U
#define PA_COLOR_BLUE    0x80ff0000U
#define PA_COLOR_YELLOW  0x8000ffffU
#define PA_COLOR_MAGENTA 0x80ff00ffU
#define PA_COLOR_CYAN    0x80ffff00U
#define PA_COLOR_WHITE   0x80ffffffU
#define PA_COLOR_BLACK   0x80000000U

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
