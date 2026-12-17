#include <stdint.h>
#include "DBCS.h"

int _sceCesUcsArray_search(const uint16_t *ucsTbl, int startIdx, int endIdx,
			   const uint16_t *searchIdx, uint32_t ucs4)
{
	uint32_t highByte = ucs4 >> 8;
	int idx = *searchIdx;

	do {
		if (idx >= startIdx && idx <= endIdx) {
			uint32_t val = ucsTbl[idx - startIdx];
			if (val == ucs4)
				return idx;
			while ((val >> 8) == highByte && idx < endIdx) {
				++idx;
				val = ucsTbl[idx - startIdx];
				if (val == ucs4)
					return idx;
			}
		}
		++searchIdx;
		idx = *searchIdx;
	} while (idx != 0);
	return -1;
}
