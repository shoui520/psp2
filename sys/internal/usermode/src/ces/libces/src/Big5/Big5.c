#include <stdint.h>
#include "ces_big5_profile.h"

uint16_t _sceCesBig5GetIndex(uint16_t big5Code)
{
	uint8_t low = (uint8_t)big5Code;
	uint8_t high = (uint8_t)(big5Code >> 8);
	int col = (low <= 0x7e) ? (low - 0x40) : (low - 0x62);
	return (uint16_t)(col + 157 * high - 0x4f1d);
}

uint16_t _sceCesBig5GetIndexCode(int index)
{
	int row = index / 157 + 0x81;
	int col = index % 157;
	int low = (col < 0x3f) ? (col + 0x40) : (col + 0x62);
	return (uint16_t)((row << 8) + low);
}
