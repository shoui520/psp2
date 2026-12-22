#ifndef ABBY_ROM_API_H
#define ABBY_ROM_API_H

#include "types.h"

/*
 * TI bq27520 Mask ROM API entry points (0x8004..0x8046 in CoolRISC-816 code space).
 * Resolved by ld816.py via rom_bq27520.syms.
 */

/* Bootloader / Communications */
extern void     rom_enter_rom_mode(void);
extern void     rom_comm_engine(uint16_t validate_cb, uint16_t read_cb, uint16_t write_cb);
extern void     rom_comm_init(void);
extern void     rom_comm_poll_rw(void);
extern void     rom_read_rom_ver(uint16_t zero, uint8_t idx, uint8_t flag, uint16_t *out_ver);
extern void     rom_get_reset_data(uint16_t zero, uint8_t subcmd, uint8_t flag, uint16_t *out_val);

/* Data Flash programming, trim & crypto */
extern uint8_t  rom_df_prog_bytes(uint8_t row, uint8_t off, uint8_t len, uint16_t src);
extern void     rom_df_prog_byte(uint16_t df_addr, uint8_t val);
extern void     rom_df_row_op(uint8_t row);
extern uint32_t rom_read_dev_id32(void);
extern uint16_t rom_read_trim_word(uint8_t idx);
extern void     rom_memcpy(uint16_t dst, uint16_t src, uint16_t len);
extern void     rom_sha1_hmac(uint16_t key_ptr, uint16_t msg_ptr);
extern uint16_t rom_get_rom_version(void);
extern void     rom_mem_zero_u8(uint16_t dst, uint8_t len);
extern uint16_t rom_read_if_word(uint8_t word_idx);

/* Fixed-point & TI F4 math primitives */
extern int16_t  rom_q16_mul_s16(int16_t q16_slope, int16_t x);
extern double   rom_exp_f4(double x);
extern double   rom_sqrt_f4(double x);
extern void     rom_cc_frac_add(uint16_t *acc, double delta_f4);
extern uint32_t rom_labs32(int32_t x);
extern int16_t  rom_abs16(int16_t x);
extern int16_t  rom_round_f4_s16(double x);
extern int16_t  rom_muldiv_s16(int16_t a, int16_t b, int16_t c);
extern uint16_t rom_muldiv_u16(uint16_t a, uint16_t b, uint16_t c);
extern int16_t  rom_poly_eval_s16(const int16_t *coeffs, int16_t x, uint16_t order);
extern int16_t  rom_interp32_s16(int32_t a, int16_t scale, int32_t b);
extern uint16_t rom_soc_pct_u16(uint16_t rem_cap, uint16_t full_cap);
extern uint16_t rom_pct_of_u16(uint16_t pct, uint16_t base);

/* ROM-shared Page-0 communication mailbox registers (0x0093..0x0096) */
#define ROM_COMM_WAKE_FLAG  (*(volatile uint8_t *)0x0093)
#define ROM_I2C_CMD_REG     (*(volatile uint8_t *)0x0095)
#define ROM_I2C_RW_FLAG     (*(volatile uint8_t *)0x0096)

#endif /* ABBY_ROM_API_H */
