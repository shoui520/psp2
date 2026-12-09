#ifndef ABBY_TYPES_H
#define ABBY_TYPES_H

/*
 * Fundamental fixed-width types and bit/endian helpers for Abby (TI bq27520 / CoolRISC-816).
 * c816-elf-gcc uses 8-bit char, 16-bit big-endian int/ptr, 32-bit long,
 * 24-bit float, and 32-bit double (native TI F4 floating-point format).
 */
#ifdef ABBY_HOST_BUILD
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#else
typedef unsigned char       uint8_t;
typedef signed char         int8_t;
typedef unsigned short      uint16_t;
typedef signed short        int16_t;
typedef unsigned long       uint32_t;
typedef signed long         int32_t;
typedef uint16_t            uintptr_t;
typedef uint16_t            size_t;

#ifndef __cplusplus
typedef uint8_t             bool;
#define true                ((bool)1)
#define false               ((bool)0)
#endif

#ifndef NULL
#define NULL                ((void *)0)
#endif
#endif /* ABBY_HOST_BUILD */

typedef uint32_t            f4_t;
typedef double              f4_real_t;

#define BIT(n)              (1U << (n))
#define BIT8(n)             ((uint8_t)(1U << (n)))
#define ARRAY_SIZE(a)       (sizeof(a) / sizeof((a)[0]))

static inline uint16_t bswap16(uint16_t v)
{
    return (uint16_t)(((v & 0x00ffU) << 8) | ((v >> 8) & 0x00ffU));
}

static inline uint16_t read_be16(const volatile void *p)
{
    const volatile uint8_t *b = (const volatile uint8_t *)p;
    return (uint16_t)(((uint16_t)b[0] << 8) | (uint16_t)b[1]);
}

static inline void write_be16(volatile void *p, uint16_t v)
{
    volatile uint8_t *b = (volatile uint8_t *)p;
    b[0] = (uint8_t)(v >> 8);
    b[1] = (uint8_t)(v & 0xffU);
}

static inline uint16_t read_le16(const volatile void *p)
{
    const volatile uint8_t *b = (const volatile uint8_t *)p;
    return (uint16_t)((uint16_t)b[0] | ((uint16_t)b[1] << 8));
}

static inline void write_le16(volatile void *p, uint16_t v)
{
    volatile uint8_t *b = (volatile uint8_t *)p;
    b[0] = (uint8_t)(v & 0xffU);
    b[1] = (uint8_t)(v >> 8);
}

#endif /* ABBY_TYPES_H */
