#include "g729_internal.h"

__attribute__((noinline))
void g729DecPulses(uint32_t index, int32_t track, uint32_t numPulses, float *codeVec)
{
	float sign = ((index & 8U) != 0U) ? -1.0f : 1.0f;
	uint32_t posFirst = 5U * (index & 7U) + (uint32_t)track;

	codeVec[posFirst] = sign;
	if (numPulses > 1U) {
		uint32_t posSecond = 5U * ((index >> 4) & 7U) + (uint32_t)track;
		if (posFirst < posSecond)
			sign = -sign;
		codeVec[posSecond] += sign;
		if (numPulses == 3U) {
			uint32_t posThird = 5U * ((index >> 7) & 7U) + (uint32_t)track;
			if (posSecond < posThird)
				sign = -sign;
			codeVec[posThird] += sign;
		}
	}
}

void g729DecAcelp4p(uint32_t signBits, uint32_t posBits, float *codeVec)
{
	uint32_t pos[4];

	pos[0] = 5U * (posBits & 7U);
	pos[1] = 5U * ((posBits >> 3) & 7U) + 1U;
	pos[2] = 5U * ((posBits >> 6) & 7U) + 2U;
	pos[3] = 5U * ((posBits >> 10) & 7U) + (((posBits >> 9) & 1U) + 3U);

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;

	for (int32_t j = 0; j < 4; j++) {
		if ((signBits & 1U) != 0U)
			codeVec[pos[j]] = 1.0f;
		else
			codeVec[pos[j]] = -1.0f;
		signBits >>= 1;
	}
}

void g729DecAcelp10p(const uint32_t *indices, float *codeVec)
{
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;
	g729DecPulses(indices[0], 0, 2U, codeVec);
	g729DecPulses(indices[1], 1, 2U, codeVec);
	g729DecPulses(indices[2], 2, 2U, codeVec);
	g729DecPulses(indices[3], 3, 2U, codeVec);
	g729DecPulses(indices[4], 4, 2U, codeVec);
}

void g729DecAcelp12p(const uint32_t *indices, float *codeVec)
{
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;

	uint32_t track = (indices[0] >> 10) & 7U;
	if (track > 4U)
		track = 4U;

	g729DecPulses(indices[0], (int32_t)track, 3U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[1], (int32_t)track, 3U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[2], (int32_t)track, 2U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[3], (int32_t)track, 2U, codeVec);
	track++;
	if (track >= 5U)
		track = 0U;
	g729DecPulses(indices[4], (int32_t)track, 2U, codeVec);
}

void g729DecAcelp2p(uint32_t signBits, uint32_t posBits, float *codeVec)
{
	int32_t pos[2];

	pos[0] = g_g729TrackTable0[g_g729Gray[posBits & 0xFU]];
	pos[1] = g_g729TrackTable1[g_g729Gray[(posBits >> 4) & 0x1FU]];

	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = 0.0f;

	for (int32_t j = 0; j < 2; j++) {
		if ((signBits & 1U) != 0U)
			codeVec[pos[j]] += 1.0f;
		else
			codeVec[pos[j]] -= 1.0f;
		signBits >>= 1;
	}
}
