#ifndef NGP_TOUCH_ATMEL_MAXTOUCH_CFG_H
#define NGP_TOUCH_ATMEL_MAXTOUCH_CFG_H

#include <stddef.h>
#include <stdint.h>

/*
 * Atmel maXTouch configuration stream format (peri2 type 0x11):
 *   A flat sequence of 3-byte little-endian register-write records:
 *     uint16_t reg_addr;   // 16-bit maXTouch object-table register address
 *     uint8_t  reg_value;  // byte value written to reg_addr
 *
 * Contiguous register address ranges are stored cleanly as MxtRegRun entries
 * and expanded into the exact 3-byte record stream by mkcfg.
 */

typedef struct MxtRegRun {
	uint16_t start_addr;
	uint16_t count;
	const uint8_t *values;
} MxtRegRun;

typedef struct MxtConfigImage {
	const char *filename;
	uint16_t chip_id;        /* (family << 8) | variant, e.g. 0x800A */
	uint16_t config_version; /* T38 header / PUP version word */
	uint8_t panel;           /* 0 = front, 1 = rear */
	uint8_t run_count;
	const MxtRegRun *runs;
} MxtConfigImage;

/* Atmel maXTouch encrypted bootloader frame header (.enc files, peri2 type 0x10) */
typedef struct MxtEncSummary {
	size_t file_size;
	size_t bytes_consumed;
	uint32_t frame_count;
	uint16_t min_frame_len;
	uint16_t max_frame_len;
	int exact_fit;
} MxtEncSummary;

#endif /* NGP_TOUCH_ATMEL_MAXTOUCH_CFG_H */
