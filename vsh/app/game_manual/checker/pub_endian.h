/* Byte orders. */
#ifndef CHECKER_PUB_ENDIAN_H
#define CHECKER_PUB_ENDIAN_H

#include <stdint.h>

static inline uint16_t PubSwap16(uint16_t value)
{
	return ((value & 0xff00) >> 8) | ((value & 0xff) << 8);
}

static inline uint32_t PubSwap32(uint32_t value)
{
	return ((value & 0xff000000) >> 24) | ((value & 0xff0000) >> 8) |
	       ((value & 0xff00) << 8) | ((value & 0xff) << 24);
}

static inline uint64_t PubSwap64(uint64_t value)
{
	return ((value & 0xff00000000000000ULL) >> 56) | ((value & 0xff000000000000ULL) >> 40) |
	       ((value & 0xff0000000000ULL) >> 24) | ((value & 0xff00000000ULL) >> 8) |
	       ((value & 0xff000000) << 8) | ((value & 0xff0000) << 24) |
	       ((value & 0xff00) << 40) | ((value & 0xff) << 56);
}

/* a big endian value; one of a little endian file is turned to big endian first */
static inline uint16_t PubToHost16(uint16_t value, bool isLittle)
{
	if (isLittle)
		value = PubSwap16(value);
	return PubSwap16(value);
}

static inline uint32_t PubToHost32(uint32_t value, bool isLittle)
{
	if (isLittle)
		value = PubSwap32(value);
	return PubSwap32(value);
}

static inline uint64_t PubToHost64(uint64_t value, bool isLittle)
{
	if (isLittle)
		value = PubSwap64(value);
	return PubSwap64(value);
}

#endif
