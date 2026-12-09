#include "g729_internal.h"

int32_t g729ParityPitch(int32_t pitchIndex)
{
	int32_t shifted = pitchIndex >> 1;
	int32_t sum = 1;
	for (int i = 0; i <= 5; i++) {
		shifted >>= 1;
		sum += (shifted & 1);
	}
	return sum & 1;
}

int32_t g729CheckParityPitch(int32_t pitchIndex, int32_t parityBit)
{
	int32_t shifted = pitchIndex >> 1;
	int32_t sum = 1;
	for (int i = 0; i <= 5; i++) {
		shifted >>= 1;
		sum += (shifted & 1);
	}
	sum += parityBit;
	return sum & 1;
}
