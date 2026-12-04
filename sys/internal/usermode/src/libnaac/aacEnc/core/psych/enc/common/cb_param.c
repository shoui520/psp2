#include "../../../../../naac_internal.h"

static float naacFreqToBark(float freqHz)
{
	float fKhz = freqHz * 0.001f;
	float highRatio = freqHz / 7500.0f;
	return 13.0f * naacAtanf(0.76f * fKhz) + 3.5f * naacAtanf(highRatio * highRatio);
}

/* Compute adaptive Bark-scale critical band partition widths for long blocks */
void CalculateBarcCbWidthVal(int32_t sampleRate, int32_t numLines, float *outWidths, int32_t *outNumCb)
{
	if (outWidths == NULL || outNumCb == NULL || sampleRate <= 0 || numLines <= 0)
		return;

	float binStep = (float)sampleRate / (float)(2 * numLines);
	int32_t cbCount = 0;
	int32_t curLine = 0;

	while (curLine < numLines && cbCount < NAAC_MAX_CB) {
		float startBark = naacFreqToBark((float)curLine * binStep);
		float targetBark = startBark + 0.33f;
		int32_t nextLine = curLine + 1;
		while (nextLine < numLines) {
			float curBark = naacFreqToBark((float)nextLine * binStep);
			if (curBark >= targetBark)
				break;
			nextLine++;
		}
		outWidths[cbCount] = naacFreqToBark((float)nextLine * binStep) - startBark;
		if (outWidths[cbCount] < 0.05f)
			outWidths[cbCount] = 0.05f;
		cbCount++;
		curLine = nextLine;
	}
	*outNumCb = cbCount;
}

/* Compute fixed Bark-scale partition widths for short blocks */
void CalculateFixedBarcCbWidthVal(int32_t sampleRate, int32_t numLines, float *outWidths, int32_t *outNumCb)
{
	if (outWidths == NULL || outNumCb == NULL || sampleRate <= 0 || numLines <= 0)
		return;

	float binStep = (float)sampleRate / (float)(2 * numLines);
	int32_t cbCount = 0;
	int32_t curLine = 0;

	while (curLine < numLines && cbCount < NAAC_MAX_CB) {
		float startBark = naacFreqToBark((float)curLine * binStep);
		float targetBark = startBark + 0.5f;
		int32_t nextLine = curLine + 1;
		while (nextLine < numLines) {
			float curBark = naacFreqToBark((float)nextLine * binStep);
			if (curBark >= targetBark)
				break;
			nextLine++;
		}
		outWidths[cbCount] = naacFreqToBark((float)nextLine * binStep) - startBark;
		if (outWidths[cbCount] < 0.1f)
			outWidths[cbCount] = 0.1f;
		cbCount++;
		curLine = nextLine;
	}
	*outNumCb = cbCount;
}

/* Compute normalized ISO/IEC 13818-7 asymmetric Bark spreading energy factors */
void CalculateSpreadingFunction(int32_t numCb, const float *widths, float *outSpread)
{
	if (widths == NULL || outSpread == NULL || numCb <= 0)
		return;

	float barkPos[NAAC_MAX_CB];
	float accBark = 0.0f;
	for (int32_t i = 0; i < numCb && i < NAAC_MAX_CB; i++) {
		barkPos[i] = accBark + 0.5f * widths[i];
		accBark += widths[i];
	}

	for (int32_t i = 0; i < numCb && i < NAAC_MAX_CB; i++) {
		float sumWeight = 0.0f;
		for (int32_t j = 0; j < numCb && j < NAAC_MAX_CB; j++) {
			float dz = barkPos[j] - barkPos[i];
			float temp = (dz >= 0.0f) ? (1.5f * dz) : (-3.0f * dz);
			float tmpx = (dz >= 0.0f) ? (1.05f * dz) : (2.5f * dz);
			float val = 15.811389f + 7.5f * (tmpx + 0.474f)
			            - 17.5f * naacSqrtf(1.0f + (tmpx + 0.474f) * (tmpx + 0.474f));
			if (val > -60.0f && temp < 30.0f)
				sumWeight += naacPowf(10.0f, 0.1f * val);
		}
		outSpread[i] = (sumWeight > 1e-6f) ? (1.0f / sumWeight) : 1.0f;
	}
}
