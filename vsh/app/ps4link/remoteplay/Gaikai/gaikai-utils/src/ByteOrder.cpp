#include "ByteOrder.h"

#include <net.h>
#include <string.h>

static uint16_t s_endianTest = 1;

static inline uint32_t swap32Bits(uint32_t v)
{
	return ((v >> 24) & 0x000000FFU) |
		((v >> 8) & 0x0000FF00U) |
		((v << 8) & 0x00FF0000U) |
		((v << 24) & 0xFF000000U);
}

bool gk_isBigEndian()
{
	return (*(const uint8_t *)&s_endianTest) == 1;
}

void gk_writeBE16(uint8_t *dst, uint16_t val)
{
	uint16_t net = sceNetHtons(val);
	dst[0] = (uint8_t)(net & 0xFF);
	dst[1] = (uint8_t)((net >> 8) & 0xFF);
}

void gk_writeBE24(uint8_t *dst, uint32_t val)
{
	uint32_t net = sceNetHtonl(val);
	dst[0] = (uint8_t)((net >> 8) & 0xFF);
	dst[1] = (uint8_t)((net >> 16) & 0xFF);
	dst[2] = (uint8_t)((net >> 24) & 0xFF);
}

void gk_writeBE32(uint8_t *dst, uint32_t val)
{
	uint32_t net = sceNetHtonl(val);
	dst[0] = (uint8_t)(net & 0xFF);
	dst[1] = (uint8_t)((net >> 8) & 0xFF);
	dst[2] = (uint8_t)((net >> 16) & 0xFF);
	dst[3] = (uint8_t)((net >> 24) & 0xFF);
}

void gk_writeBE64(uint8_t *dst, uint64_t val)
{
	uint32_t lo = swap32Bits((uint32_t)(val & 0xFFFFFFFFULL));
	uint32_t hi = swap32Bits((uint32_t)(val >> 32));
	dst[0] = (uint8_t)(hi & 0xFF);
	dst[1] = (uint8_t)((hi >> 8) & 0xFF);
	dst[2] = (uint8_t)((hi >> 16) & 0xFF);
	dst[3] = (uint8_t)((hi >> 24) & 0xFF);
	dst[4] = (uint8_t)(lo & 0xFF);
	dst[5] = (uint8_t)((lo >> 8) & 0xFF);
	dst[6] = (uint8_t)((lo >> 16) & 0xFF);
	dst[7] = (uint8_t)((lo >> 24) & 0xFF);
}

void gk_writeBEDouble(uint8_t *dst, double val)
{
	uint64_t bits;
	memcpy(&bits, &val, sizeof(bits));
	uint32_t lo = swap32Bits((uint32_t)(bits & 0xFFFFFFFFULL));
	uint32_t hi = swap32Bits((uint32_t)(bits >> 32));
	dst[0] = (uint8_t)(hi & 0xFF);
	dst[1] = (uint8_t)((hi >> 8) & 0xFF);
	dst[2] = (uint8_t)((hi >> 16) & 0xFF);
	dst[3] = (uint8_t)((hi >> 24) & 0xFF);
	dst[4] = (uint8_t)(lo & 0xFF);
	dst[5] = (uint8_t)((lo >> 8) & 0xFF);
	dst[6] = (uint8_t)((lo >> 16) & 0xFF);
	dst[7] = (uint8_t)((lo >> 24) & 0xFF);
}

void gk_writeLE16(uint8_t *dst, uint16_t val)
{
	dst[0] = (uint8_t)(val & 0xFF);
	dst[1] = (uint8_t)((val >> 8) & 0xFF);
}

void gk_writeLE32(uint8_t *dst, uint32_t val)
{
	dst[0] = (uint8_t)(val & 0xFF);
	dst[1] = (uint8_t)((val >> 8) & 0xFF);
	dst[2] = (uint8_t)((val >> 16) & 0xFF);
	dst[3] = (uint8_t)((val >> 24) & 0xFF);
}

int16_t gk_readBE16(const uint8_t *src)
{
	uint16_t net = (uint16_t)(src[0] | ((uint16_t)src[1] << 8));
	return (int16_t)sceNetNtohs(net);
}

uint32_t gk_readBE24(const uint8_t *src)
{
	uint32_t net = ((uint32_t)src[0] << 8) | ((uint32_t)src[1] << 16) | ((uint32_t)src[2] << 24);
	return sceNetNtohl(net);
}

uint32_t gk_readBE32(const uint8_t *src)
{
	uint32_t net = (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
	return sceNetNtohl(net);
}

uint64_t gk_readBE64(const uint8_t *src)
{
	uint32_t hi = (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
	uint32_t lo = (uint32_t)src[4] | ((uint32_t)src[5] << 8) | ((uint32_t)src[6] << 16) | ((uint32_t)src[7] << 24);
	return ((uint64_t)swap32Bits(hi) << 32) | (uint64_t)swap32Bits(lo);
}

double gk_readBEDouble(const uint8_t *src)
{
	uint32_t hi = (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
	uint32_t lo = (uint32_t)src[4] | ((uint32_t)src[5] << 8) | ((uint32_t)src[6] << 16) | ((uint32_t)src[7] << 24);
	uint64_t bits = ((uint64_t)swap32Bits(hi) << 32) | (uint64_t)swap32Bits(lo);
	double val;
	memcpy(&val, &bits, sizeof(val));
	return val;
}

int16_t gk_readLE16(const uint8_t *src)
{
	return (int16_t)(src[0] | ((uint16_t)src[1] << 8));
}

uint32_t gk_readLE32(const uint8_t *src)
{
	return (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

int16_t gk_hton16(uint16_t val)
{
	return (int16_t)sceNetHtons(val);
}

uint32_t gk_hton32(uint32_t val)
{
	return sceNetHtonl(val);
}

uint64_t gk_hton64(uint64_t val)
{
	uint32_t lo = swap32Bits((uint32_t)(val & 0xFFFFFFFFULL));
	uint32_t hi = swap32Bits((uint32_t)(val >> 32));
	return ((uint64_t)lo << 32) | (uint64_t)hi;
}

double gk_htonDouble(double val)
{
	uint64_t bits;
	memcpy(&bits, &val, sizeof(bits));
	bits = gk_hton64(bits);
	double out;
	memcpy(&out, &bits, sizeof(out));
	return out;
}
