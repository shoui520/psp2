#include "g729_internal.h"

/* ITU-T G.729D Annex D anti-sparseness phase dispersion impulse responses */
static const float kPhImpLow[G729_SUBFRAME_LEN] = {
	 0.562500f,  0.340179f, -0.371216f, -0.351074f,  0.004639f,
	 0.130768f, -0.107269f, -0.025208f,  0.087097f, -0.020966f,
	-0.023071f,  0.072571f,  0.059662f, -0.079376f, -0.008026f,
	 0.043945f, -0.083740f,  0.015686f,  0.056213f, -0.006714f,
	-0.022675f,  0.030975f, -0.001740f, -0.068085f,  0.058807f,
	-0.007904f, -0.039825f,  0.029449f,  0.065948f, -0.066315f,
	-0.000183f,  0.059631f, -0.070679f, -0.021851f,  0.037292f,
	-0.036560f,  0.014404f,  0.041443f, -0.150208f,  0.348907f
};

static const float kPhImpMid[G729_SUBFRAME_LEN] = {
	 0.873230f,  0.296661f, -0.102173f, -0.132294f, -0.060455f,
	 0.019501f,  0.047211f,  0.024628f, -0.012421f, -0.026855f,
	-0.015442f,  0.006714f,  0.016968f,  0.010834f, -0.003601f,
	-0.011261f, -0.007843f,  0.001953f,  0.007721f,  0.005676f,
	-0.000977f, -0.005371f, -0.004059f,  0.000488f,  0.003723f,
	 0.002869f, -0.000244f, -0.002533f, -0.001984f,  0.000122f,
	 0.001678f,  0.001312f, -0.000061f, -0.001068f, -0.000854f,
	 0.000031f,  0.000641f,  0.000519f, -0.045776f,  0.179443f
};

/* ITU-T G.729 Taming Procedure: check if worst-case pitch error exceeds threshold */
int32_t g729TestExcErr(const float *excErr, int32_t pitchLag, int32_t pitchFrac)
{
	int32_t zoneStart = (pitchLag - 1 + G729_SUBFRAME_LEN) / G729_SUBFRAME_LEN;
	int32_t zoneEnd = (pitchLag + G729_INTERPOL_LEN + G729_SUBFRAME_LEN - 1) / G729_SUBFRAME_LEN;
	if (pitchFrac > 0)
		zoneEnd = (pitchLag + G729_INTERPOL_LEN + G729_SUBFRAME_LEN) / G729_SUBFRAME_LEN;

	if (zoneStart < 0)
		zoneStart = 0;
	if (zoneStart > 3)
		zoneStart = 3;
	if (zoneEnd < zoneStart)
		zoneEnd = zoneStart;
	if (zoneEnd > 3)
		zoneEnd = 3;

	float maxErr = -1.0f;
	for (int32_t z = zoneStart; z <= zoneEnd; z++) {
		if (excErr[z] > maxErr)
			maxErr = excErr[z];
	}

	return (maxErr > 60000.0f) ? 1 : 0;
}

/* ITU-T G.729 Taming Procedure: propagate worst-case pitch excitation error across 4 zones */
void g729UpdateExcErr(float *excErr, float gainPitch, int32_t pitchLag)
{
	float worst = 0.01f;
	if (pitchLag < G729_SUBFRAME_LEN) {
		for (int step = 0; step < 2; step++) {
			int32_t zone = (pitchLag * (step + 1)) / G729_SUBFRAME_LEN;
			if (zone > 3)
				zone = 3;
			float candidate = 0.01f + gainPitch * excErr[zone];
			if (candidate > worst)
				worst = candidate;
		}
		float firstSub = 0.01f + gainPitch * worst;
		if (firstSub > worst)
			worst = firstSub;
	} else {
		int32_t zoneA = (pitchLag - G729_SUBFRAME_LEN) / G729_SUBFRAME_LEN;
		int32_t zoneB = (pitchLag - 1) / G729_SUBFRAME_LEN;
		if (zoneA < 0)
			zoneA = 0;
		if (zoneA > 3)
			zoneA = 3;
		if (zoneB < 0)
			zoneB = 0;
		if (zoneB > 3)
			zoneB = 3;
		for (int32_t z = zoneA; z <= zoneB; z++) {
			float candidate = 0.01f + gainPitch * excErr[z];
			if (candidate > worst)
				worst = candidate;
		}
	}

	for (int i = 3; i > 0; i--)
		excErr[i] = excErr[i - 1];
	excErr[0] = worst;
}

/* ITU-T G.729D Annex D anti-sparseness phase dispersion filter (Phdisp) */
void g729PhdispFilter(float *codeVec, float gainPitch, float gainCode,
                      float *prevPitchHist, float *prevCodeHist,
                      float *prevOnsetGain, int32_t bfi, uint32_t rate)
{
	/* Update 5-subframe pitch/code gain history */
	for (int i = 4; i > 0; i--) {
		prevPitchHist[i] = prevPitchHist[i - 1];
		prevCodeHist[i] = prevCodeHist[i - 1];
	}
	prevPitchHist[0] = gainPitch;
	prevCodeHist[0] = gainCode;

	if (rate != G729_RATE_6400 || bfi != 0) {
		*prevOnsetGain = gainCode;
		return;
	}

	/* Determine dispersion strength (0 = strong, 1 = medium, 2 = none) */
	int32_t stateLevel = 2;
	if (gainPitch < 0.6f)
		stateLevel = 0;
	else if (gainPitch < 0.9f)
		stateLevel = 1;

	/* Hysteresis with median of recent pitch gains and onset detection */
	float sortedPitch[5];
	for (int i = 0; i < 5; i++)
		sortedPitch[i] = prevPitchHist[i];
	for (int i = 0; i < 4; i++) {
		for (int j = i + 1; j < 5; j++) {
			if (sortedPitch[j] < sortedPitch[i]) {
				float swapTmp = sortedPitch[i];
				sortedPitch[i] = sortedPitch[j];
				sortedPitch[j] = swapTmp;
			}
		}
	}
	float medianPitch = sortedPitch[2];
	if (medianPitch < 0.6f && stateLevel > 0)
		stateLevel--;
	if (gainCode > 2.0f * (*prevOnsetGain) && stateLevel < 2)
		stateLevel++;
	*prevOnsetGain = gainCode;

	if (stateLevel >= 2)
		return;

	const float *impFilter = (stateLevel == 0) ? kPhImpLow : kPhImpMid;
	float dispersed[G729_SUBFRAME_LEN];
	sceClibMemset(dispersed, 0, sizeof(dispersed));

	/* Circular convolution of sparse algebraic code vector with phase dispersion impulse */
	for (int n = 0; n < G729_SUBFRAME_LEN; n++) {
		float pulse = codeVec[n];
		if (g729Fabsf(pulse) < 1e-6f)
			continue;
		for (int k = 0; k < G729_SUBFRAME_LEN; k++) {
			int32_t outIdx = n + k;
			if (outIdx >= G729_SUBFRAME_LEN)
				outIdx -= G729_SUBFRAME_LEN;
			dispersed[outIdx] += pulse * impFilter[k];
		}
	}

	/* Preserve innovation energy across dispersion */
	float origEnergy = 0.01f;
	float dispEnergy = 0.01f;
	for (int i = 0; i < G729_SUBFRAME_LEN; i++) {
		origEnergy += codeVec[i] * codeVec[i];
		dispEnergy += dispersed[i] * dispersed[i];
	}
	float normScale = g729Sqrtf(origEnergy / dispEnergy);
	for (int i = 0; i < G729_SUBFRAME_LEN; i++)
		codeVec[i] = dispersed[i] * normScale;
}

/* ITU-T G.729B Itakura-Saito spectral distortion test (Cmp_filt) */
int32_t g729CmpFiltItakura(const float *rCoeff, const float *autoCorr, float threshold)
{
	float sum = rCoeff[0] * autoCorr[0];
	for (int i = 1; i <= G729_LPC_ORDER; i++)
		sum += 2.0f * rCoeff[i] * autoCorr[i];

	if (sum < 0.0f)
		sum = 0.0f;
	return (sum > threshold * autoCorr[0]) ? 1 : 0;
}

/* ITU-T G.729B multi-pulse + Gaussian lag-randomized comfort noise excitation (Calc_exc_rand) */
void g729GaussExcCng(float curGain, float *exc, const float *pastExc,
                     uint32_t *seed, int32_t length)
{
	if (curGain <= 1e-5f) {
		sceClibMemset(exc, 0, sizeof(float) * (size_t)length);
		return;
	}

	/* Select random pseudo-pitch lag in [40..103] and mix past excitation + 4 random pulses */
	int32_t randLag = 40 + (int32_t)(g729PrngNext(seed) & 63U);
	float pitchWeight = 0.25f + 0.25f * ((float)(g729PrngNext(seed) & 255U) / 256.0f);

	float adaptivePart[G729_SUBFRAME_LEN];
	float innovPart[G729_SUBFRAME_LEN];
	float adaptEnergy = 0.01f;
	float innovEnergy = 0.01f;

	for (int i = 0; i < length; i++) {
		adaptivePart[i] = pastExc[i - randLag];
		adaptEnergy += adaptivePart[i] * adaptivePart[i];

		int32_t drawA = (int16_t)g729PrngNext(seed);
		int32_t drawB = (int16_t)g729PrngNext(seed);
		int32_t drawC = (int16_t)g729PrngNext(seed);
		int32_t drawD = (int16_t)g729PrngNext(seed);
		float gauss = (float)(drawA + drawB + drawC + drawD) / 131072.0f;
		innovPart[i] = gauss;
		innovEnergy += gauss * gauss;
	}

	/* Inject 4 random-track ACELP-like comfort noise pulses */
	for (int track = 0; track < 4; track++) {
		uint16_t bits = g729PrngNext(seed);
		int32_t pos = ((int32_t)(bits & 7U)) * 5 + track;
		float sign = ((bits & 8U) != 0U) ? 1.0f : -1.0f;
		if (pos < length) {
			innovPart[pos] += sign * 0.5f;
			innovEnergy += 0.25f;
		}
	}

	float adaptScale = pitchWeight * curGain * g729Sqrtf((float)length / adaptEnergy);
	float innovScale = (1.0f - pitchWeight) * curGain * g729Sqrtf((float)length / innovEnergy);
	float mixEnergy = 0.01f;
	for (int i = 0; i < length; i++) {
		float val = adaptScale * adaptivePart[i] + innovScale * innovPart[i];
		exc[i] = val;
		mixEnergy += val * val;
	}

	float finalScale = curGain * g729Sqrtf((float)length / mixEnergy);
	for (int i = 0; i < length; i++)
		exc[i] *= finalScale;
}

/* ITU-T G.729E 30th-order backward LPC stability verification and bandwidth expansion */
void g729BwdLpcStabilize(float *lpcBwd, const float *lpcPrev, int32_t order)
{
	float work[G729_LPC_ORDER_BWD + 1];
	float nextWork[G729_LPC_ORDER_BWD + 1];
	int32_t unstable = 0;

	/* Apply mild bandwidth expansion gamma = 0.988 before Schur-Cohn stability test */
	g729WeightAz(lpcBwd, 0.988f, order, work);
	for (int i = 0; i <= order; i++)
		lpcBwd[i] = work[i];

	/* Backward Schur-Cohn step-down checking |k_m| < 0.998 */
	for (int m = order; m >= 1; m--) {
		float rc = work[m];
		if (rc >= 0.998f || rc <= -0.998f) {
			unstable = 1;
			break;
		}
		float denom = 1.0f - rc * rc;
		if (denom < 1e-4f) {
			unstable = 1;
			break;
		}
		float invDen = 1.0f / denom;
		nextWork[0] = 1.0f;
		for (int i = 1; i < m; i++)
			nextWork[i] = (work[i] - rc * work[m - i]) * invDen;
		for (int i = 0; i < m; i++)
			work[i] = nextWork[i];
	}

	if (unstable != 0) {
		for (int i = 0; i <= order; i++)
			lpcBwd[i] = lpcPrev[i];
	}
}

/* ITU-T G.729E high-rate bad frame erasure concealment (Decod_ld8e BFI handling) */
void g729ConcealHighRate(G729DecoderCoreState *state, float *subExc, float *codeVec,
                         int32_t lag, int32_t isBwdMode)
{
	/* Compute smoothed median pitch gain and attenuated innovation gain */
	float sumPitch = 0.0f;
	float sumCode = 0.0f;
	for (int i = 0; i < 5; i++) {
		sumPitch += state->prevPitchGainHist[i];
		sumCode += state->prevCodeGainHist[i];
	}
	float avgPitch = sumPitch * 0.2f;
	float avgCode = sumCode * 0.2f;

	float decayPitch = (state->prevBfi != 0) ? 0.85f : 0.92f;
	float decayCode = (state->prevBfi != 0) ? 0.80f : 0.94f;
	if (isBwdMode != 0) {
		decayPitch *= 0.95f;
		decayCode *= 0.95f;
	}

	state->gainPitch = avgPitch * decayPitch;
	if (state->gainPitch > 0.9f)
		state->gainPitch = 0.9f;
	state->gainCode = avgCode * decayCode;

	/* Determine periodic vs unvoiced erasure synthesis */
	if (state->voicingFlag != 0 || avgPitch > 0.65f) {
		g729PredLt3Full(subExc, lag, 0);
		for (int i = 0; i < G729_SUBFRAME_LEN; i++)
			codeVec[i] = 0.0f;
		state->gainCode *= 0.25f;
	} else {
		g729GaussExcCng(1.0f, codeVec, subExc, &state->prngSeed, G729_SUBFRAME_LEN);
		for (int i = 0; i < G729_SUBFRAME_LEN; i++)
			subExc[i] *= 0.5f;
		state->gainPitch *= 0.5f;
	}
}

/* ITU-T G.729E backward-to-forward LSF MA-predictor history synchronization (Lsp_decw_resete) */
void g729LspDecwResetE(const float *bwdLpc, float *lspOld,
                       float freqPrev[G729_MA_NP][G729_LPC_ORDER])
{
	/* Truncate 30th-order backward LPC via autocorrelation/Levinson down to 10th-order */
	float imp[40];
	float zeroMem[G729_LPC_ORDER_BWD];
	float unit[40];
	sceClibMemset(zeroMem, 0, sizeof(zeroMem));
	sceClibMemset(unit, 0, sizeof(unit));
	unit[0] = 1.0f;
	g729SynFilt(bwdLpc, unit, imp, 40, zeroMem, 0, G729_LPC_ORDER_BWD);

	float corr[G729_LPC_ORDER + 1];
	for (int lag = 0; lag <= G729_LPC_ORDER; lag++) {
		float sum = 0.0f;
		for (int i = 0; i < 40 - lag; i++)
			sum += imp[i] * imp[i + lag];
		corr[lag] = sum;
	}
	if (corr[0] < 1.0f)
		corr[0] = 1.0f;

	float lpcTen[G729_LPC_ORDER + 1];
	float refl[G729_LPC_ORDER];
	float lspTen[G729_LPC_ORDER];
	float lsfTen[G729_LPC_ORDER];
	g729LagWindow(G729_LPC_ORDER, corr);
	g729Levinson(corr, lpcTen, refl, G729_LPC_ORDER);
	g729AzLsp(lpcTen, lspTen, lspOld);
	g729LspLsf(lspTen, lsfTen, G729_LPC_ORDER);

	for (int i = 0; i < G729_LPC_ORDER; i++) {
		lspOld[i] = lspTen[i];
		for (int k = 0; k < G729_MA_NP; k++)
			freqPrev[k][i] = lsfTen[i];
	}
}
