#include "g729_internal.h"

void g729DecLag3(int32_t index, int32_t pitMin, int32_t pitMax, int32_t subfr,
                 int32_t *pitchLag, int32_t *pitchFrac, int32_t rateFlag)
{
	if (subfr == 0) {
		if (index < 197) {
			int32_t lag = (index + 2) / 3 + 19;
			*pitchLag = lag;
			*pitchFrac = index - lag * 3 + 58;
		} else {
			*pitchLag = index - 112;
			*pitchFrac = 0;
		}
	} else {
		int32_t lo = *pitchLag - 5;
		if (lo < pitMin)
			lo = pitMin;
		int32_t hi = lo + 9;
		if (hi > pitMax)
			lo = pitMax - 9;

		if (rateFlag != 0) {
			int32_t delta = (index + 2) / 3 - 1;
			*pitchLag = delta + lo;
			*pitchFrac = index - 2 - delta * 3;
		} else {
			int32_t masked = index & 15;
			if (masked <= 3) {
				*pitchLag = lo + masked;
				*pitchFrac = 0;
			} else if (masked <= 11) {
				*pitchFrac = masked % 3;
				*pitchLag = (masked - *pitchFrac) / 3 + lo + 2;
				if (*pitchFrac == 2) {
					*pitchFrac = -1;
					(*pitchLag)++;
				}
			} else {
				*pitchLag = lo + masked - 6;
				*pitchFrac = 0;
			}
		}
	}
}
