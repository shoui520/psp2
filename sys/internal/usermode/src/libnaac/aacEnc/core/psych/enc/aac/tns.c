#include "../../../../../naac_internal.h"

int32_t __f98CreateTnsData(NaacTnsData *tns)
{
	if (tns == NULL)
		return NAAC_ERR_INVALID_PARAM;
	sceClibMemset(tns, 0, sizeof(NaacTnsData));
	return NAAC_OK;
}

/* Quantize reflection coefficient to 3-bit or 4-bit TNS index via arcsin mapping */
static int32_t naacQuantizeTnsCoeff(float rc, int32_t bitsRes, float *outDequant)
{
	const float pi = 3.141592653589793f;
	float clamped = rc;
	if (clamped > 0.99f)
		clamped = 0.99f;
	if (clamped < -0.99f)
		clamped = -0.99f;

	float denom = naacSqrtf(1.0f - clamped * clamped);
	float angle = (denom > 1e-5f) ? naacAtanf(clamped / denom)
	                              : ((clamped >= 0.0f) ? (0.5f * pi) : (-0.5f * pi));

	int32_t maxPos = (bitsRes == 3) ? 3 : 7;
	int32_t minNeg = (bitsRes == 3) ? -4 : -8;
	float posDiv = (bitsRes == 3) ? 7.0f : 15.0f;
	float negDiv = (bitsRes == 3) ? 9.0f : 17.0f;

	float step = (angle >= 0.0f) ? (pi / posDiv) : (pi / negDiv);
	int32_t qIdx = (int32_t)((angle / step) + (angle >= 0.0f ? 0.5f : -0.5f));
	if (qIdx > maxPos)
		qIdx = maxPos;
	if (qIdx < minNeg)
		qIdx = minNeg;

	float deqAngle = (float)qIdx * ((qIdx >= 0) ? (pi / posDiv) : (pi / negDiv));
	*outDequant = naacSinf(deqAngle);
	return qIdx;
}

/* Convert reflection coefficients into direct-form LPC analysis filter taps */
static void naacReflToLpc(const float *refl, float *lpc, int32_t order)
{
	float prev[NAAC_MAX_TNS_ORDER + 1];
	lpc[0] = 1.0f;
	for (int32_t m = 1; m <= order; m++) {
		float km = refl[m - 1];
		for (int32_t i = 1; i < m; i++)
			prev[i] = lpc[i] + km * lpc[m - i];
		for (int32_t i = 1; i < m; i++)
			lpc[i] = prev[i];
		lpc[m] = km;
	}
}

/* Run Levinson-Durbin LPC analysis over [startLine..endLine) in forward or backward direction */
static float naacAnalyzeTnsSubband(const float *spectrum, int32_t startLine, int32_t endLine,
                                   int32_t maxOrder, int32_t backward, float *outRefl)
{
	float autoCorr[NAAC_MAX_TNS_ORDER + 1];
	int32_t span = endLine - startLine;
	if (span <= maxOrder + 4)
		return 1.0f;

	/* Weight spectrum by inverse local energy envelope for flat LPC modeling */
	float weighted[NAAC_FRAME_SAMPLES];
	float smoothEng = 1e-4f;
	for (int32_t i = 0; i < span; i++) {
		int32_t idx = (backward != 0) ? (endLine - 1 - i) : (startLine + i);
		float sample = spectrum[idx];
		smoothEng = 0.85f * smoothEng + 0.15f * (sample * sample);
		weighted[i] = sample / naacSqrtf(smoothEng + 1e-4f);
	}

	for (int32_t lag = 0; lag <= maxOrder; lag++) {
		float sum = 0.0f;
		for (int32_t i = 0; i < span - lag; i++)
			sum += weighted[i] * weighted[i + lag];
		autoCorr[lag] = sum;
	}

	if (autoCorr[0] <= 1e-6f)
		return 1.0f;

	autoCorr[0] *= 1.0005f;
	for (int32_t lag = 1; lag <= maxOrder; lag++) {
		float w = 1.0f - 0.004f * (float)(lag * lag);
		if (w < 0.5f)
			w = 0.5f;
		autoCorr[lag] *= w;
	}

	float lpc[NAAC_MAX_TNS_ORDER + 1];
	float prevLpc[NAAC_MAX_TNS_ORDER + 1];
	float predErr = autoCorr[0];
	lpc[0] = 1.0f;
	for (int32_t i = 1; i <= maxOrder; i++)
		lpc[i] = 0.0f;

	for (int32_t m = 1; m <= maxOrder; m++) {
		float acc = autoCorr[m];
		for (int32_t j = 1; j < m; j++)
			acc += lpc[j] * autoCorr[m - j];
		float km = -acc / predErr;
		if (km > 0.98f)
			km = 0.98f;
		if (km < -0.98f)
			km = -0.98f;
		outRefl[m - 1] = km;

		for (int32_t j = 1; j < m; j++)
			prevLpc[j] = lpc[j] + km * lpc[m - j];
		for (int32_t j = 1; j < m; j++)
			lpc[j] = prevLpc[j];
		lpc[m] = km;

		predErr *= (1.0f - km * km);
		if (predErr <= 1e-6f) {
			predErr = 1e-6f;
			break;
		}
	}

	return autoCorr[0] / predErr;
}

/* Apply all-zero TNS analysis FIR filter across [startLine..endLine) */
static void naacFilterTnsSubband(float *spectrum, int32_t startLine, int32_t endLine,
                                 const float *firLpc, int32_t order, int32_t backward)
{
	float stateBuf[NAAC_MAX_TNS_ORDER];
	sceClibMemset(stateBuf, 0, sizeof(stateBuf));
	int32_t span = endLine - startLine;

	for (int32_t i = 0; i < span; i++) {
		int32_t idx = (backward != 0) ? (endLine - 1 - i) : (startLine + i);
		float inSample = spectrum[idx];
		float outSample = inSample;
		for (int32_t tap = 0; tap < order; tap++)
			outSample += firLpc[tap + 1] * stateBuf[tap];
		for (int32_t tap = order - 1; tap > 0; tap--)
			stateBuf[tap] = stateBuf[tap - 1];
		stateBuf[0] = inSample;
		spectrum[idx] = outSample;
	}
}

/* Full ISO/IEC 13818-7 multi-band forward/backward Temporal Noise Shaping */
void naacApplyTns(NaacTnsData *tns, float *spectrum, int32_t length)
{
	if (tns == NULL || spectrum == NULL || length <= 32)
		return;

	/* Analyze two spectral bands (mid-band and high-band) in both forward and backward directions */
	int32_t bandBounds[3];
	bandBounds[0] = length / 8;
	bandBounds[1] = length / 2;
	bandBounds[2] = (length * 7) / 8;

	int32_t activeFilters = 0;
	int32_t bestOrder = 0;
	int32_t bestDir = 0;
	float bestGain = 1.41f;

	for (int32_t band = 0; band < 2; band++) {
		float reflFwd[NAAC_MAX_TNS_ORDER];
		float reflBwd[NAAC_MAX_TNS_ORDER];
		int32_t maxOrder = (band == 0) ? NAAC_MAX_TNS_ORDER : 8;

		float gainFwd = naacAnalyzeTnsSubband(spectrum, bandBounds[band], bandBounds[band + 1],
		                                      maxOrder, 0, reflFwd);
		float gainBwd = naacAnalyzeTnsSubband(spectrum, bandBounds[band], bandBounds[band + 1],
		                                      maxOrder, 1, reflBwd);

		int32_t useBwd = (gainBwd > gainFwd * 1.05f) ? 1 : 0;
		float chosenGain = (useBwd != 0) ? gainBwd : gainFwd;
		const float *chosenRefl = (useBwd != 0) ? reflBwd : reflFwd;

		if (chosenGain < 1.41f)
			continue;

		float dequantRefl[NAAC_MAX_TNS_ORDER];
		int32_t quantIdx[NAAC_MAX_TNS_ORDER];
		int32_t bitsRes = (band == 0) ? 4 : 3;
		int32_t activeOrder = maxOrder;
		for (int32_t i = 0; i < maxOrder; i++)
			quantIdx[i] = naacQuantizeTnsCoeff(chosenRefl[i], bitsRes, &dequantRefl[i]);
		while (activeOrder > 0 && naacFabsf(dequantRefl[activeOrder - 1]) < 0.1f)
			activeOrder--;

		if (activeOrder <= 0)
			continue;

		float firLpc[NAAC_MAX_TNS_ORDER + 1];
		naacReflToLpc(dequantRefl, firLpc, activeOrder);
		naacFilterTnsSubband(spectrum, bandBounds[band], bandBounds[band + 1],
		                     firLpc, activeOrder, useBwd);

		activeFilters++;
		if (chosenGain > bestGain) {
			bestGain = chosenGain;
			bestOrder = activeOrder;
			bestDir = useBwd;
			for (int32_t i = 0; i < activeOrder; i++) {
				tns->coeffs[i] = dequantRefl[i];
				tns->quantCoeffs[i] = quantIdx[i];
			}
		}
	}

	tns->tnsActive = (activeFilters > 0) ? 1 : 0;
	tns->numFilters = activeFilters;
	tns->filterOrder = bestOrder;
	tns->direction = bestDir;
}
