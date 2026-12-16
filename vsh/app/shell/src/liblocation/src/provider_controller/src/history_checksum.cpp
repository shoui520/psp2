/*
 * history_checksum.cpp: Checksum helper used by HistoryForGame and HistoryScanManager
 */
#include <stddef.h>
#include <scetypes.h>
#include "history_for_game.h"

SceUInt32 locationCalcChecksum(const void *data, SceSize size, SceUInt32 seed)
{
	const unsigned char *p = (const unsigned char *)data;
	SceUInt32 sum = seed;

	for (SceSize i = 0; i < size; i++, p++) {
		unsigned char b = *p;

		if (b != 0) {
			if ((i & 4) != 0) {
				sum ^= b;
			} else {
				SceUInt32 next = sum + b;

				if ((i & 2) != 0)
					next = sum * b;
				sum = next;
			}
		}
	}
	return sum;
}
