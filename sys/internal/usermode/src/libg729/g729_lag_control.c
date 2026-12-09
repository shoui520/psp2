#include "g729_internal.h"

void g729LagControl(int32_t *curLag, int32_t *curFrac, int32_t *prevLag, int32_t *smoothCount,
                    int32_t *savedLag, int32_t *savedFrac)
{
	int32_t lagVal = *curLag;
	int32_t prevVal = *prevLag;
	int32_t diff = lagVal - prevVal;
	int32_t lagLarger = 1;

	if (diff < 0) {
		diff = -diff;
		lagLarger = 0;
	}

	if (diff <= 4) {
		int32_t count = *smoothCount + 1;
		if (count >= 7)
			count = 7;
		*smoothCount = count;
		*savedLag = *curLag;
		*savedFrac = *curFrac;
	} else {
		if (lagLarger != 0) {
			for (int32_t mult = 2; mult <= 4; mult++) {
				int32_t prod = mult * prevVal;
				int32_t delta = prod - lagVal;
				if (delta < 0)
					delta = -prod - lagVal;
				if (delta < diff)
					diff = delta;
			}
		} else {
			for (int32_t mult = 2; mult <= 4; mult++) {
				int32_t prod = mult * lagVal;
				int32_t delta = prod - prevVal;
				if (delta < 0)
					delta = -prod - prevVal;
				if (delta < diff)
					diff = delta;
			}
		}

		if (diff > 4) {
			*smoothCount = 0;
			*savedLag = *curLag;
			*savedFrac = *curFrac;
		} else {
			if (*smoothCount > 0) {
				*curLag = *savedLag;
				*curFrac = *savedFrac;
			}
			(*smoothCount)--;
			if (*smoothCount < 0)
				*smoothCount = 0;
		}
	}

	*prevLag = *curLag;
}
