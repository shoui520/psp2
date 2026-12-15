#ifndef GAIKAI_UTILS_BYTE_ORDER_H
#define GAIKAI_UTILS_BYTE_ORDER_H

#include <stdint.h>

bool gk_isBigEndian();
void gk_writeBE16(uint8_t *dst, uint16_t val);
void gk_writeBE24(uint8_t *dst, uint32_t val);
void gk_writeBE32(uint8_t *dst, uint32_t val);
void gk_writeBE64(uint8_t *dst, uint64_t val);
void gk_writeBEDouble(uint8_t *dst, double val);
void gk_writeLE16(uint8_t *dst, uint16_t val);
void gk_writeLE32(uint8_t *dst, uint32_t val);
int16_t gk_readBE16(const uint8_t *src);
uint32_t gk_readBE24(const uint8_t *src);
uint32_t gk_readBE32(const uint8_t *src);
uint64_t gk_readBE64(const uint8_t *src);
double gk_readBEDouble(const uint8_t *src);
int16_t gk_readLE16(const uint8_t *src);
uint32_t gk_readLE32(const uint8_t *src);
int16_t gk_hton16(uint16_t val);
uint32_t gk_hton32(uint32_t val);
uint64_t gk_hton64(uint64_t val);
double gk_htonDouble(double val);

#endif
