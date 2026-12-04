#include "g729_internal.h"

/* Search best integer lag in [lagStart, lagEnd] using decimated weighted speech */
static int32_t g729LagMaxSection(const float *wsp, int32_t length, int32_t lagStart,
                                 int32_t lagEnd, float *outNormCorr)
{
	int32_t bestLag = lagStart;
	float bestCorr = -1e30f;

	for (int32_t lag = lagStart; lag <= lagEnd; lag++) {
		float corr = 0.0f;
		for (int i = 0; i < length; i += 2)
			corr += wsp[i] * wsp[i - lag];
		if (corr > bestCorr) {
			bestCorr = corr;
			bestLag = lag;
		}
	}

	float energy = 0.01f;
	for (int i = 0; i < length; i += 2)
		energy += wsp[i - bestLag] * wsp[i - bestLag];

	*outNormCorr = bestCorr / g729Sqrtf(energy);
	return bestLag;
}

/* ITU-T G.729 three-section open-loop pitch analysis (Pitch_ol) */
int32_t g729PitchOpenLoopFull(const float *wsp, int32_t lagMin, int32_t lagMax)
{
	float corrHi = 0.0f;
	float corrMid = 0.0f;
	float corrLo = 0.0f;

	int32_t lagHi = g729LagMaxSection(wsp, G729_FRAME_LEN, 80, lagMax, &corrHi);
	int32_t lagMid = g729LagMaxSection(wsp, G729_FRAME_LEN, 40, 79, &corrMid);
	int32_t lagLo = g729LagMaxSection(wsp, G729_FRAME_LEN, lagMin, 39, &corrLo);

	/* Favor shorter pitch lags to avoid pitch-doubling artifacts */
	int32_t bestLag = lagHi;
	float bestCorr = corrHi;
	if (corrMid >= 0.85f * bestCorr) {
		bestLag = lagMid;
		bestCorr = corrMid;
	}
	if (corrLo >= 0.85f * bestCorr) {
		bestLag = lagLo;
	}
	return bestLag;
}

/* 1/3-sample sinc interpolation for closed-loop pitch correlation (Interpol_3) */
float g729Interpol3(const float *sig, int32_t frac)
{
	int32_t fNeg = -frac;
	const float *base = sig;
	if (fNeg < 0) {
		fNeg += 3;
		base--;
	}

	float sum = 0.0f;
	for (int k = 0; k < 4; k++) {
		sum += base[-k] * g_g729Inter3[3 * k + fNeg];
		sum += base[k + 1] * g_g729Inter3[3 * k + 3 - fNeg];
	}
	return sum;
}

/* Compute filtered excitation correlation across closed-loop pitch range */
static void g729NormCorr(const float *exc, const float *xn, const float *impulse,
                         int32_t lagMin, int32_t lagMax, float *corrNorm)
{
	float filtered[G729_SUBFRAME_LEN];
	g729Convolve(&exc[-lagMin], impulse, filtered, G729_SUBFRAME_LEN);

	for (int32_t lag = lagMin; lag <= lagMax; lag++) {
		float num = 0.0f;
		float den = 0.01f;
		for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
			num += xn[i] * filtered[i];
			den += filtered[i] * filtered[i];
		}
		corrNorm[lag - lagMin] = num / g729Sqrtf(den);

		/* Incremental convolution update for lag + 1 */
		if (lag < lagMax) {
			float newSample = exc[-(lag + 1)];
			for (int i = G729_SUBFRAME_LEN - 1; i > 0; i--)
				filtered[i] = filtered[i - 1] + newSample * impulse[i];
			filtered[0] = newSample * impulse[0];
		}
	}
}

/* ITU-T G.729 closed-loop fractional pitch search (Pitch_fr3) */
int32_t g729PitchFr3(const float *exc, const float *xn, const float *impulse,
                     int32_t lagMin, int32_t lagMax, int32_t subframeIdx,
                     int32_t *outFrac, uint32_t rate)
{
	float corrBuf[G729_PITCH_MAX + 16];
	int32_t searchMin = lagMin - 4;
	int32_t searchMax = lagMax + 4;
	if (searchMin < 10)
		searchMin = 10;
	if (searchMax > G729_PITCH_MAX + 4)
		searchMax = G729_PITCH_MAX + 4;

	g729NormCorr(exc, xn, impulse, searchMin, searchMax, corrBuf);

	int32_t bestLag = lagMin;
	float bestCorr = corrBuf[lagMin - searchMin];
	for (int32_t lag = lagMin + 1; lag <= lagMax; lag++) {
		float val = corrBuf[lag - searchMin];
		if (val > bestCorr) {
			bestCorr = val;
			bestLag = lag;
		}
	}

	/* Fractional refinement in [-2/3, +2/3] for subframe 0 (< 85) or subframe 1 */
	if (subframeIdx == 0 && bestLag >= 85) {
		*outFrac = 0;
		return bestLag;
	}
	if (rate == G729_RATE_6400 && subframeIdx == 1 && bestLag >= 85) {
		*outFrac = 0;
		return bestLag;
	}

	int32_t fracMin = -2;
	int32_t fracMax = 2;
	if (bestLag == lagMin)
		fracMin = 0;
	if (bestLag == lagMax)
		fracMax = 0;

	int32_t bestFrac = 0;
	float bestInterp = -1e30f;
	for (int32_t frac = fracMin; frac <= fracMax; frac++) {
		float interpVal = g729Interpol3(&corrBuf[bestLag - searchMin], frac);
		if (interpVal > bestInterp) {
			bestInterp = interpVal;
			bestFrac = frac;
		}
	}

	if (bestFrac == -2) {
		bestFrac = 1;
		bestLag--;
	} else if (bestFrac == 2) {
		bestFrac = -1;
		bestLag++;
	}

	*outFrac = bestFrac;
	return bestLag;
}

/* Encode adaptive codebook pitch lag and update subframe-2 search window */
int32_t g729EncLag3(int32_t lag, int32_t frac, int32_t *lagMin, int32_t *lagMax,
                    int32_t subframeIdx, uint32_t rate)
{
	int32_t index;
	if (subframeIdx == 0) {
		if (lag <= 85)
			index = lag * 3 - 58 + frac;
		else
			index = lag + 112;

		int32_t lo = lag - 5;
		if (lo < G729_PITCH_MIN)
			lo = G729_PITCH_MIN;
		int32_t hi = lo + 9;
		if (hi > G729_PITCH_MAX) {
			hi = G729_PITCH_MAX;
			lo = hi - 9;
		}
		*lagMin = lo;
		*lagMax = hi;
	} else if (rate == G729_RATE_6400) {
		int32_t diff = lag - (*lagMin);
		if (diff < 0)
			diff = 0;
		if (diff > 15)
			diff = 15;
		index = diff;
	} else {
		index = (lag - (*lagMin)) * 3 + 2 + frac;
	}
	return index;
}

/* Decode adaptive codebook pitch lag from bitstream index */
void g729DecLag3(int32_t index, int32_t lagMin, int32_t lagMax, int32_t subframeIdx,
                 int32_t *outLag, int32_t *outFrac, uint32_t rate)
{
	if (subframeIdx == 0) {
		if (index < 197) {
			int32_t lag = (index + 2) / 3 + 19;
			int32_t frac = index - lag * 3 + 58;
			*outLag = lag;
			*outFrac = frac;
		} else {
			*outLag = index - 112;
			*outFrac = 0;
		}
	} else if (rate == G729_RATE_6400) {
		int32_t lag = lagMin + (index & 15);
		if (lag > lagMax)
			lag = lagMax;
		*outLag = lag;
		*outFrac = 0;
	} else {
		int32_t step = (index + 2) / 3 - 1;
		int32_t lag = step + lagMin;
		int32_t frac = index - 2 - step * 3;
		if (lag < G729_PITCH_MIN)
			lag = G729_PITCH_MIN;
		if (lag > G729_PITCH_MAX)
			lag = G729_PITCH_MAX;
		*outLag = lag;
		*outFrac = frac;
	}
}

/* Generate adaptive codebook excitation via 1/3-sample sinc interpolation (Pred_lt_3) */
void g729PredLt3Full(float *exc, int32_t lag, int32_t frac)
{
	int32_t baseLag = lag;
	int32_t fNeg = -frac;
	if (fNeg < 0) {
		fNeg += 3;
		baseLag--;
	}

	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		float sum = 0.0f;
		const float *xCur = &exc[i - baseLag];
		for (int k = 0; k < G729_INTERPOL_LEN; k++) {
			sum += xCur[-k] * g_g729Inter3L[3 * k + fNeg];
			sum += xCur[k + 1] * g_g729Inter3L[3 * k + 3 - fNeg];
		}
		exc[i] = sum;
	}
}

/* Compute optimal pitch gain gp and correlation coefficients for gain VQ */
float g729ComputePitchGain(const float *xn, const float *filteredPitch, float *gCoeff)
{
	float xy = 0.0f;
	float yy = 0.01f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		xy += xn[i] * filteredPitch[i];
		yy += filteredPitch[i] * filteredPitch[i];
	}
	gCoeff[0] = yy;
	gCoeff[1] = -2.0f * xy;

	float gp = xy / yy;
	if (gp < 0.0f)
		gp = 0.0f;
	if (gp > 1.2f)
		gp = 1.2f;
	return gp;
}

/* 4th-order MA prediction of fixed-codebook innovation gain (Gain_predict) */
void g729GainPredict(const float *pastQuaEnergy, const float *codeVec, float *outGcode0)
{
	float codeEnergy = 0.01f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		codeEnergy += codeVec[i] * codeVec[i];

	float meanEnergy = 10.0f * g729Log10f(codeEnergy / (float)G729_SUBFRAME_LEN);
	float predEnergy = 36.0f - meanEnergy;
	for (int i = 0; i < 4; i++)
		predEnergy += g_g729GainPred[i] * pastQuaEnergy[i];

	*outGcode0 = g729Powf(10.0f, predEnergy / 20.0f);
}

/* Update MA energy predictor history with quantized gain correction factor */
void g729GainUpdate(float *pastQuaEnergy, float gCode)
{
	for (int i = 3; i > 0; i--)
		pastQuaEnergy[i] = pastQuaEnergy[i - 1];
	float logErr = 20.0f * g729Log10f(gCode > 1e-4f ? gCode : 1e-4f);
	if (logErr < -14.0f)
		logErr = -14.0f;
	pastQuaEnergy[0] = logErr;
}

/* Update MA energy predictor history during bad frame erasure */
void g729GainUpdateErasure(float *pastQuaEnergy)
{
	float avg = 0.0f;
	for (int i = 0; i < 4; i++)
		avg += pastQuaEnergy[i];
	avg = avg * 0.25f - 4.0f;
	if (avg < -14.0f)
		avg = -14.0f;
	for (int i = 3; i > 0; i--)
		pastQuaEnergy[i] = pastQuaEnergy[i - 1];
	pastQuaEnergy[0] = avg;
}

/* Pre-select candidate indices in gbk1 (4 candidates) and gbk2 (8 candidates) */
static void g729GainPreSelect(const float *bestGain, int32_t *candA, int32_t *candB)
{
	float xVal = bestGain[1] * 0.5f;
	float yVal = bestGain[0];

	int32_t idxA = 0;
	for (int i = 0; i < 4; i++) {
		if (xVal > g_g729GainThrA[i])
			idxA++;
	}
	if (idxA > 4)
		idxA = 4;
	*candA = idxA;

	int32_t idxB = 0;
	for (int i = 0; i < 8; i++) {
		if (yVal > g_g729GainThrB[i])
			idxB++;
	}
	if (idxB > 8)
		idxB = 8;
	*candB = idxB;
}

/* ITU-T G.729 conjugate-structured 7-bit gain vector quantizer (Qua_gain) */
int32_t g729QuaGain8k(const float *codeVec, const float *gCoeff, float *outGp,
                      float *outGc, int32_t tameFlag, float *pastQuaEnergy)
{
	float gcode0 = 1.0f;
	g729GainPredict(pastQuaEnergy, codeVec, &gcode0);

	float det = gCoeff[0] * gCoeff[2] - gCoeff[4] * gCoeff[4];
	float bestGain[2];
	if (g729Fabsf(det) > 1e-6f) {
		bestGain[0] = (-0.5f * gCoeff[1] * gCoeff[2] + 0.5f * gCoeff[3] * gCoeff[4]) / det;
		bestGain[1] = (0.5f * gCoeff[1] * gCoeff[4] - 0.5f * gCoeff[3] * gCoeff[0]) / det;
	} else {
		bestGain[0] = 0.5f;
		bestGain[1] = gcode0;
	}
	if (bestGain[0] < 0.0f)
		bestGain[0] = 0.0f;
	if (bestGain[1] < 0.0f)
		bestGain[1] = 0.0f;

	float normBest[2];
	normBest[0] = bestGain[0];
	normBest[1] = bestGain[1] / (gcode0 > 1e-4f ? gcode0 : 1e-4f);

	int32_t startA = 0;
	int32_t startB = 0;
	g729GainPreSelect(normBest, &startA, &startB);

	int32_t bestA = 0;
	int32_t bestB = 0;
	float minDist = 1e30f;

	for (int i = 0; i < 4; i++) {
		int32_t idxA = (startA + i) & 7;
		for (int j = 0; j < 8; j++) {
			int32_t idxB = (startB + j) & 15;
			float gp = g_g729GainCodebookA[idxA][0] + g_g729GainCodebookB[idxB][0];
			if (tameFlag != 0 && gp > 0.9499f)
				continue;
			float gFactor = g_g729GainCodebookA[idxA][1] + g_g729GainCodebookB[idxB][1];
			float gc = gFactor * gcode0;
			float dist = gp * gp * gCoeff[0] + gp * gCoeff[1]
			             + gc * gc * gCoeff[2] + gc * gCoeff[3]
			             + 2.0f * gp * gc * gCoeff[4];
			if (dist < minDist) {
				minDist = dist;
				bestA = idxA;
				bestB = idxB;
			}
		}
	}

	float finalGp = g_g729GainCodebookA[bestA][0] + g_g729GainCodebookB[bestB][0];
	float finalFactor = g_g729GainCodebookA[bestA][1] + g_g729GainCodebookB[bestB][1];
	*outGp = finalGp;
	*outGc = finalFactor * gcode0;
	g729GainUpdate(pastQuaEnergy, finalFactor);

	return (g_g729GainMapA[bestA] << 4) | g_g729GainMapB[bestB];
}

/* ITU-T G.729D 6.4 kbps 6-bit conjugate-structured gain VQ (Qua_gain_6k) */
int32_t g729QuaGain64k(const float *codeVec, const float *gCoeff, float *outGp,
                       float *outGc, int32_t tameFlag, float *pastQuaEnergy)
{
	float gcode0 = 1.0f;
	g729GainPredict(pastQuaEnergy, codeVec, &gcode0);

	int32_t bestA = 0;
	int32_t bestB = 0;
	float minDist = 1e30f;

	for (int idxA = 0; idxA < 4; idxA++) {
		int32_t tableA = idxA * 2;
		for (int idxB = 0; idxB < 16; idxB++) {
			float gp = g_g729GainCodebookA[tableA][0] + g_g729GainCodebookB[idxB][0];
			if (tameFlag != 0 && gp > 0.9499f)
				continue;
			float gFactor = g_g729GainCodebookA[tableA][1] + g_g729GainCodebookB[idxB][1];
			float gc = gFactor * gcode0;
			float dist = gp * gp * gCoeff[0] + gp * gCoeff[1]
			             + gc * gc * gCoeff[2] + gc * gCoeff[3]
			             + 2.0f * gp * gc * gCoeff[4];
			if (dist < minDist) {
				minDist = dist;
				bestA = idxA;
				bestB = idxB;
			}
		}
	}

	float finalGp = g_g729GainCodebookA[bestA * 2][0] + g_g729GainCodebookB[bestB][0];
	float finalFactor = g_g729GainCodebookA[bestA * 2][1] + g_g729GainCodebookB[bestB][1];
	*outGp = finalGp;
	*outGc = finalFactor * gcode0;
	g729GainUpdate(pastQuaEnergy, finalFactor);

	return (bestA << 4) | (g_g729GainMapB[bestB] & 15);
}

/* Decode pitch and innovation gains with MA prediction and BFI concealment */
void g729DecGain(int32_t index, const float *codeVec, int32_t bfi, float *gainPitch,
                 float *gainCode, float *pastQuaEnergy, uint32_t rate)
{
	if (bfi != 0) {
		*gainPitch *= 0.9f;
		if (*gainPitch > 0.9f)
			*gainPitch = 0.9f;
		*gainCode *= 0.98f;
		g729GainUpdateErasure(pastQuaEnergy);
		return;
	}

	float gcode0 = 1.0f;
	g729GainPredict(pastQuaEnergy, codeVec, &gcode0);

	int32_t idxA;
	int32_t idxB;
	if (rate == G729_RATE_6400) {
		idxA = ((index >> 4) & 3) * 2;
		idxB = g_g729GainInvMapB[index & 15] & 15;
	} else {
		idxA = g_g729GainInvMapA[(index >> 4) & 7] & 7;
		idxB = g_g729GainInvMapB[index & 15] & 15;
	}

	float gp = g_g729GainCodebookA[idxA][0] + g_g729GainCodebookB[idxB][0];
	float gFactor = g_g729GainCodebookA[idxA][1] + g_g729GainCodebookB[idxB][1];
	*gainPitch = gp;
	*gainCode = gFactor * gcode0;
	g729GainUpdate(pastQuaEnergy, gFactor);
}
