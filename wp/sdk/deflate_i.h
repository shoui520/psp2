#ifndef WP_DEFLATE_I_H
#define WP_DEFLATE_I_H

#include <stdint.h>

typedef union {
	int i;
	uint16_t *p;
} count_t;

/* The decoder reuses the length histogram for its 8-bit prefix table.
 * Fixed codes have two extra distance and literal symbols each.
 */
typedef struct {
	union {
		uint16_t ft[256];
		struct {
			uint32_t flags[16];
			count_t count[15];
			uint8_t len[286];
		} s;
	} u;
	union {
		struct {
			uint16_t distsym[30];
			uint32_t distmaxinfo[15];
		} d;
		uint16_t distsym_fix[32];
	} dist;
	uint32_t litmaxinfo[7];
	union {
		struct {
			union {
				uint16_t lit[286];
				int8_t len[128];
			} sym;
			uint16_t litmaxcode[8];
		} s;
		uint16_t lit_fix[288];
	} tail;
} deflateInternalData_t;

#endif
