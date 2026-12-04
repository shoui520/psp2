#include "../../../../../naac_internal.h"

int32_t __f98CreateThrData(NaacThrData *thr)
{
	if (thr == NULL)
		return NAAC_ERR_INVALID_PARAM;
	sceClibMemset(thr, 0, sizeof(NaacThrData));
	for (int32_t i = 0; i < NAAC_MAX_SFB_LONG; i++)
		thr->sfbMinSnr[i] = 0.5f;
	return NAAC_OK;
}

int32_t __f98CreateThrChannel(NaacThrChannel *chan)
{
	if (chan == NULL)
		return NAAC_ERR_INVALID_PARAM;
	sceClibMemset(chan, 0, sizeof(NaacThrChannel));
	return __f98CreateThrData(&chan->thr);
}

/* Compute ISO/IEC 13818-7 absolute threshold in quiet (ATH) in linear energy domain */
static float naacAbsoluteThresholdQuiet(float freqHz)
{
	float fKhz = freqHz * 0.001f;
	if (fKhz < 0.05f)
		fKhz = 0.05f;
	float termA = 3.64f * naacPowf(fKhz, -0.8f);
	float diff = fKhz - 3.3f;
	float termB = -6.5f * naacPowf(2.7182818f, -0.6f * diff * diff);
	float termC = 0.001f * fKhz * fKhz * fKhz * fKhz;
	float athDb = termA + termB + termC;
	if (athDb < -10.0f)
		athDb = -10.0f;
	if (athDb > 90.0f)
		athDb = 90.0f;
	return naacPowf(10.0f, (athDb - 40.0f) * 0.1f);
}

/* Full ISO/IEC 13818-7 Psychoacoustic Model 2 masking threshold and PE calculation */
void naacComputeThresholds(NaacThrChannel *chan, const float *spectrum, const NaacPsyParam *param)
{
	if (chan == NULL || spectrum == NULL || param == NULL)
		return;

	int32_t numSfb = param->numSfbLong;
	if (numSfb > NAAC_MAX_SFB_LONG)
		numSfb = NAAC_MAX_SFB_LONG;

	float bandEnergy[NAAC_MAX_SFB_LONG];
	float bandTonality[NAAC_MAX_SFB_LONG];
	float spreadEnergy[NAAC_MAX_SFB_LONG];
	float spreadTonality[NAAC_MAX_SFB_LONG];
	float barkCenter[NAAC_MAX_SFB_LONG];
	float binStepHz = (float)param->sampleRate / (float)(2 * NAAC_FRAME_SAMPLES);

	/* Step 1: Per-SFB energy, geometric/arithmetic flatness tonality, and Bark center */
	for (int32_t sfb = 0; sfb < numSfb; sfb++) {
		int32_t start = param->sfbOffsetLong[sfb];
		int32_t end = param->sfbOffsetLong[sfb + 1];
		int32_t width = end - start;
		if (width <= 0)
			width = 1;

		float sumEnergy = 0.0f;
		float peakEnergy = 0.0f;
		float logSum = 0.0f;
		for (int32_t k = start; k < end; k++) {
			float magSq = spectrum[k] * spectrum[k];
			sumEnergy += magSq;
			if (magSq > peakEnergy)
				peakEnergy = magSq;
			logSum += naacLog10f(magSq + 1e-6f);
		}
		bandEnergy[sfb] = sumEnergy;
		chan->thr.energy[sfb] = sumEnergy;

		/* Spectral flatness -> tonality index in [0..1] */
		float meanArith = sumEnergy / (float)width;
		float meanGeom = naacPowf(10.0f, logSum / (float)width);
		float sfm = (meanArith > 1e-6f) ? (meanGeom / meanArith) : 1.0f;
		float sfmDb = 10.0f * naacLog10f(sfm + 1e-6f);
		float tonality = sfmDb / (-60.0f);
		if (tonality < 0.0f)
			tonality = 0.0f;
		if (tonality > 1.0f)
			tonality = 1.0f;
		bandTonality[sfb] = tonality;

		float centerHz = 0.5f * (float)(start + end) * binStepHz;
		float fKhz = centerHz * 0.001f;
		float ratio = centerHz / 7500.0f;
		barkCenter[sfb] = 13.0f * naacAtanf(0.76f * fKhz) + 3.5f * naacAtanf(ratio * ratio);
	}

	/* Step 2: Asymmetric Bark-domain spreading function convolution */
	for (int32_t dst = 0; dst < numSfb; dst++) {
		float accEnergy = 0.0f;
		float accTone = 0.0f;
		float normWeight = 1e-6f;
		for (int32_t src = 0; src < numSfb; src++) {
			float dBark = barkCenter[dst] - barkCenter[src];
			if (dBark < -3.0f || dBark > 8.0f)
				continue;
			float slope = (dBark >= 0.0f) ? (-1.5f * dBark) : (3.0f * dBark);
			float spreadWeight = naacPowf(10.0f, slope);
			if (src < param->numCbLong && param->spreadingLong[src] > 0.0f)
				spreadWeight *= param->spreadingLong[src];
			accEnergy += bandEnergy[src] * spreadWeight;
			accTone += bandEnergy[src] * bandTonality[src] * spreadWeight;
			normWeight += spreadWeight;
		}
		spreadEnergy[dst] = accEnergy / normWeight;
		spreadTonality[dst] = (accEnergy > 1e-6f) ? (accTone / accEnergy) : 0.0f;
	}

	/* Step 3: Tonality-dependent SNR masking offset (TMN/NMT), ATH floor, and pre-echo control */
	float peSum = 0.0f;
	for (int32_t sfb = 0; sfb < numSfb; sfb++) {
		int32_t start = param->sfbOffsetLong[sfb];
		int32_t end = param->sfbOffsetLong[sfb + 1];
		float centerHz = 0.5f * (float)(start + end) * binStepHz;

		float alpha = spreadTonality[sfb];
		if (alpha < 0.0f)
			alpha = 0.0f;
		if (alpha > 1.0f)
			alpha = 1.0f;

		/* TMN = 18 dB (tone masking noise), NMT = 6 dB (noise masking tone) */
		float snrDb = alpha * 18.0f + (1.0f - alpha) * 6.0f;
		float minSnr = naacPowf(10.0f, -snrDb * 0.1f);
		chan->thr.sfbMinSnr[sfb] = minSnr;

		float maskThr = spreadEnergy[sfb] * minSnr;
		float athFloor = naacAbsoluteThresholdQuiet(centerHz) * (float)(end - start);
		if (maskThr < athFloor)
			maskThr = athFloor;

		/* Pre-echo prevention: clamp sudden threshold jumps vs previous frame */
		if (chan->prevEnergy[sfb] > 0.0f) {
			float prevLimit = chan->prevEnergy[sfb] * 2.0f;
			if (maskThr > prevLimit)
				maskThr = prevLimit;
		}
		if (maskThr < 1e-4f)
			maskThr = 1e-4f;

		chan->thr.threshold[sfb] = maskThr;
		chan->prevEnergy[sfb] = bandEnergy[sfb];

		if (bandEnergy[sfb] > maskThr) {
			float ratioLog = naacLog10f(bandEnergy[sfb] / maskThr) / 0.30103f;
			peSum += (float)(end - start) * ratioLog;
		}
	}
	chan->thr.perceptualEntropy = peSum;
}
