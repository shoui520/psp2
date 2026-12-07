#include "naac_front.h"

typedef struct TnsMaxBandsRow {
	SceInt32 sampleRate;
	TnsMaxBands bands;
} TnsMaxBandsRow;

typedef struct TnsRateRow {
	SceUInt32 minBitRate;
	SceUInt32 maxBitRate;
	const TnsRateConfig *mono;
	const TnsRateConfig *stereo;
} TnsRateRow;

#define TNS_MAX_BANDS_ROWS 12
#define TNS_RATE_ROWS 6

static const TnsMaxBandsRow tnsMaxBandsTable[TNS_MAX_BANDS_ROWS] = {
	{ 96000, { 31, 9 } },
	{ 88200, { 31, 9 } },
	{ 64000, { 34, 10 } },
	{ 48000, { 40, 14 } },
	{ 44100, { 42, 14 } },
	{ 32000, { 51, 14 } },
	{ 24000, { 47, 15 } },
	{ 22050, { 47, 15 } },
	{ 16000, { 43, 15 } },
	{ 12000, { 43, 15 } },
	{ 11025, { 43, 15 } },
	{ 8000, { 40, 15 } },
};

static const TnsBlockConfig tnsDefaultLong = { 20, 1.41f, 2.5f, 2500, 16000, 2750 };
static const TnsBlockConfig tnsDefaultShort = { 7, 1.41f, 2.5f, 3750, 16000, 4000 };

const TnsRateConfig tnsRateStereo12001 = { 20, 1, 1, 0.6f, 2.5f, 0.6f };
const TnsRateConfig tnsRateStereo18000 = { 20, 0, 1, 0.5f, 2.5f, 0.5f };
const TnsRateConfig tnsRateMono18000 = { 20, 0, 1, 0.5f, 2.5f, 0.5f };
const TnsRateConfig tnsRateStereo28001 = { 20, 0, 3, 0.5f, 1.5f, 0.3f };
const TnsRateConfig tnsRateMono52001 = { 20, 0, 3, 0.3f, 1.5f, 0.1f };
const TnsRateConfig tnsRateMono4000 = { 12, 0, 1, 0.6f, 2.5f, 0.6f };
const TnsRateConfig tnsRateStereo52001 = { 20, 0, 3, 0.3f, 1.5f, 0.1f };
const TnsRateConfig tnsRateMono28001 = { 15, 0, 3, 0.8f, 1.5f, 0.3f };
const TnsRateConfig tnsRateStereo36001 = { 20, 0, 3, 0.5f, 1.5f, 0.1f };
const TnsRateConfig tnsRateStereo4000 = { 15, 0, 1, 0.6f, 2.5f, 0.6f };
const TnsRateConfig tnsRateMono12001 = { 12, 1, 1, 0.6f, 2.5f, 0.6f };
const TnsRateConfig tnsRateMono36001 = { 15, 0, 3, 0.5f, 1.5f, 0.1f };

static const TnsRateRow tnsRateTable[TNS_RATE_ROWS] = {
	{ 4000, 12000, &tnsRateMono4000, &tnsRateStereo4000 },
	{ 12001, 17999, &tnsRateMono12001, &tnsRateStereo12001 },
	{ 18000, 28000, &tnsRateMono18000, &tnsRateStereo18000 },
	{ 28001, 36000, &tnsRateMono28001, &tnsRateStereo28001 },
	{ 36001, 52000, &tnsRateMono36001, &tnsRateStereo36001 },
	{ 52001, 320000, &tnsRateMono52001, &tnsRateStereo52001 },
};

static const float tnsDequantPos[4] = { 1.0471976f, 0.44879895f, 0.20943952f, 0.10134170f };
static const float tnsQuantNeg[4] = { 1.5915494f, 2.8647890f, 5.4112678f, 10.504226f };
static const float tnsQuantPos[4] = { 0.95492965f, 2.2281692f, 4.7746482f, 9.8676062f };
static const float tnsDequantNeg[4] = { 0.62831855f, 0.34906584f, 0.18479958f, 0.095199779f };

#define TNS_ABS(x) ((x) > 0.0f ? (x) : -(x))

SceInt32 __f98CreateTnsData(TnsData **data)
{
	TnsData *tns = *data;
	int window;

	if (tns == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/tns.c", 295, "__f98CreateTnsData",
					"out of memory");
	tns->tnsActive = 0;
	for (window = 0; window < TNS_MAX_WINDOWS; window++)
		tns->window[window].numFilters = 0;
	return 0;
}

static inline void calcGaussWindow(float *window, SceInt32 sampleRate, SceInt32 frameLength, float timeResolution)
{
	float gaussExp = 3.14159265358979323846f * (float)sampleRate * 0.001f * timeResolution / (float)frameLength;
	int i;

	gaussExp = -0.5f * gaussExp * gaussExp;
	for (i = 0; i < TNS_ACF_WINDOW_SIZE; i++)
		window[i] = expf(gaussExp * ((double)i + 0.5) * ((double)i + 0.5));
}

void getTnsRateConfig(SceInt32 mode, SceUInt32 bitRate, TnsRateConfig *config)
{
	int i;

	for (i = 0; i < TNS_RATE_ROWS; i++) {
		if (tnsRateTable[i].minBitRate <= bitRate && bitRate <= tnsRateTable[i].maxBitRate)
			break;
	}
	if (i == TNS_RATE_ROWS)
		return;
	switch (mode) {
	case 0:
	case 2:
		if (config != NULL)
			__builtin_memcpy(config, tnsRateTable[i].mono, sizeof(*config));
		break;
	case 1:
	case 3:
	case 4:
	case 5:
	case 6:
	case 7:
	case 8:
		if (config != NULL)
			__builtin_memcpy(config, tnsRateTable[i].stereo, sizeof(*config));
		break;
	}
}

void __f98InitTnsConfiguration(TnsConfig *config, SceInt32 sampleRate, SceUInt32 bitRate, SceInt32 mode,
			       SceInt32 frameLength)
{
	int i;

	config->longBlock = tnsDefaultLong;
	config->shortBlock = tnsDefaultShort;
	getTnsRateConfig(mode, bitRate, &config->rate);
	if (config->rate.maxOrder > 12)
		config->rate.maxOrder = 12;
	calcGaussWindow(config->acfWindowLong, sampleRate, frameLength, config->rate.timeResolutionLong);
	calcGaussWindow(config->acfWindowShort, sampleRate, frameLength / 8, config->rate.timeResolutionShort);
	calcGaussWindow(config->acfWindowLongWide, sampleRate, frameLength, config->rate.timeResolutionLongWide);
	config->maxBands.longBlock = -1;
	config->maxBands.shortBlock = -1;
	for (i = 0; i < TNS_MAX_BANDS_ROWS; i++) {
		if (sampleRate == tnsMaxBandsTable[i].sampleRate)
			config->maxBands = tnsMaxBandsTable[i].bands;
	}
}

static void calcWeightedSpectrum(const float *line, float *env, SceInt32 numLines)
{
	float maxEnv, floorEnv;
	int i;

	env[0] = TNS_ABS(line[0]);
	maxEnv = -1.0f;
	if (env[0] > maxEnv)
		maxEnv = env[0];
	env[1] = TNS_ABS(line[1]);
	if (env[1] > maxEnv)
		maxEnv = env[1];
	for (i = 2; i < numLines - 2; i++) {
		env[i] = (TNS_ABS(line[i - 2]) + TNS_ABS(line[i - 1]) + TNS_ABS(line[i]) + TNS_ABS(line[i + 1]) +
			  TNS_ABS(line[i + 2])) * 0.2f;
		if (env[i] > maxEnv)
			maxEnv = env[i];
	}
	env[numLines - 2] = TNS_ABS(line[numLines - 2]);
	if (env[numLines - 2] > maxEnv)
		maxEnv = env[numLines - 2];
	env[numLines - 1] = TNS_ABS(line[numLines - 1]);
	if (env[numLines - 1] > maxEnv)
		maxEnv = env[numLines - 1];
	floorEnv = maxEnv * 0.001f;
	for (i = 0; i < numLines; i++) {
		if (floorEnv > env[i])
			env[i] = floorEnv;
		env[i] = line[i] / (env[i] + 1.0e-30f);
	}
}

static void autoCorrelation(const float *input, float *acf, SceInt32 numLines, SceInt32 order)
{
	int lag, i;

	for (lag = 0; lag <= order; lag++) {
		float sum = 0.0f;

		for (i = 3; i < numLines - 3 - lag; i++)
			sum += input[i] * input[i + lag];
		acf[lag] = sum;
	}
}

static float autoToParcor(const float *acf, float *parcor, SceInt32 order, float *work)
{
	int i, k;

	for (i = 0; i < order; i++) {
		work[i] = acf[i];
		work[order + i] = acf[i + 1];
	}
	for (i = 0; i < order; i++) {
		float refc = 0.0f;

		if (work[0] != 0.0f)
			refc = -(work[order + i] / work[0]);
		parcor[i] = refc;
		for (k = i; k < order; k++) {
			float upper = work[order + k] + refc * work[k - i];
			float lower = work[k - i] + refc * work[order + k];

			work[order + k] = upper;
			work[k - i] = lower;
		}
	}
	return (acf[0] + 1.0e-30f) / (work[0] + 1.0e-30f);
}

static void parcorToIndex(const float *parcor, SceInt16 *index, SceInt32 order, SceInt32 resolution)
{
	float quantNeg = tnsQuantNeg[resolution];
	float quantPos = tnsQuantPos[resolution];
	int i;

	for (i = 0; i < order; i++) {
		float value;

		if (parcor[i] < 0.0f)
			value = asinf(parcor[i]) * quantNeg;
		else
			value = asinf(parcor[i]) * quantPos;
		if (value > 0.0f)
			index[i] = (SceInt16)(value + 0.5f);
		else
			index[i] = (SceInt16)(value - 0.5f);
	}
}

static void indexToParcor(const SceInt16 *index, float *parcor, SceInt32 order, SceInt32 resolution)
{
	float dequantPos = tnsDequantPos[resolution];
	float dequantNeg = tnsDequantNeg[resolution];
	int i;

	for (i = 0; i < order; i++) {
		if (index[i] < 0)
			parcor[i] = naacTrigf(NAAC_TRIG_SIN, dequantNeg * (float)index[i]);
		else
			parcor[i] = naacTrigf(NAAC_TRIG_SIN, dequantPos * (float)index[i]);
	}
}

static SceInt32 reduceOrder(const float *parcor, SceInt32 order)
{
	int i;

	for (i = order - 1; i >= 0; i--) {
		if (parcor[i] > 0.1f || parcor[i] < -0.1f)
			break;
	}
	return i + 1;
}

static void parcorToLpc(const float *parcor, float *lpc, SceInt32 order, float *work)
{
	int i, k;

	lpc[0] = parcor[0];
	for (i = 1; i < order; i++) {
		for (k = 0; k < i; k++)
			work[k] = lpc[i - 1 - k];
		for (k = 0; k < i; k++)
			lpc[k] = lpc[k] + work[k] * parcor[i];
		lpc[i] = parcor[i];
	}
}

static void analysisFilter(float *signal, SceInt32 length, const float *lpc, SceInt32 order, SceInt32 direction)
{
	float state[TNS_MAX_FILTER_ORDER];
	int step = 1;
	int i, k;

	memset(state, 0, sizeof(state));
	if (direction) {
		step = -1;
		signal += length - 1;
	}
	for (i = 0; i < length; i++) {
		float input = *signal;
		float output = input;

		for (k = 0; k < order; k++)
			output += lpc[k] * state[k];
		*signal = output;
		for (k = order - 1; k > 0; k--)
			state[k] = state[k - 1];
		state[0] = input;
		signal += step;
	}
}

void __f98TnsDetect(const TnsConfig *config, TnsData *data, float *spectrum, const SceInt32 *cbOffset, SceInt32 numCb,
		    const SceInt32 *sfbOffset, SceInt32 numSfb, SceInt32 sampleRate, SceInt32 blockType,
		    SceInt32 coefResolution)
{
	float envelope[1024];
	float acf[TNS_MAX_FILTER_ORDER + 1];
	float work[2 * TNS_MAX_FILTER_ORDER];
	const TnsBlockConfig *block;
	const float *acfWindow;
	SceInt32 numWindows, maxBand, maxSfb, order, direction, flags;
	SceInt32 lpcStartBand, lpcStopBand, tnsStartBand;
	SceInt32 cbStop, cbTnsStart, cbHigh, cbLow;
	float fs;
	int w, i;

	if (blockType != BLOCK_SHORT) {
		numWindows = 1;
		block = &config->longBlock;
		acfWindow = config->acfWindowLong;
		data->numWindows = 1;
		maxBand = config->maxBands.longBlock;
		for (i = 0; i < numCb; i++)
			data->weights[0][i] = 1.0f;
	} else {
		numWindows = TNS_MAX_WINDOWS;
		maxBand = config->maxBands.shortBlock;
		block = &config->shortBlock;
		acfWindow = config->acfWindowShort;
		data->numWindows = TNS_MAX_WINDOWS;
		for (w = 0; w < TNS_MAX_WINDOWS; w++) {
			for (i = 0; i < numCb; i++)
				data->weights[w][i] = 1.0f;
		}
	}
	maxSfb = numSfb;
	if (maxBand != -1)
		maxSfb = maxBand;
	data->tnsActive = 0;
	for (w = 0; w < numWindows; w++)
		data->window[w].numFilters = 0;

	fs = (float)sampleRate;
	lpcStartBand = FreqToBandWithRounding((float)block->lpcStartFrequency, fs, numSfb, sfbOffset);
	lpcStopBand = FreqToBandWithRounding((float)block->lpcStopFrequency, fs, numSfb, sfbOffset);
	tnsStartBand = FreqToBandWithRounding((float)block->tnsStartFrequency, fs, numSfb, sfbOffset);
	cbStop = FreqToBandWithRounding(
		(float)((double)sampleRate * 0.5 * (double)sfbOffset[maxSfb] / (double)sfbOffset[numSfb]), fs, numCb,
		cbOffset);
	cbTnsStart = FreqToBandWithRounding((float)block->tnsStartFrequency, fs, numCb, cbOffset);
	cbHigh = FreqToBandWithRounding(2600.0f, fs, numCb, cbOffset);
	cbLow = FreqToBandWithRounding(380.0f, fs, numCb, cbOffset);

	order = block->maxOrder;
	if (order >= config->rate.maxOrder)
		order = config->rate.maxOrder;
	direction = config->rate.direction;
	flags = config->rate.flags;

	for (w = 0; w < data->numWindows; w++) {
		TnsWindowData *win = &data->window[w];
		float *signal = spectrum;
		float *line, *env;
		float gain;
		SceInt32 lpcStart, numLines, resolution, stopBand, start, length, filterOrder, lag;

		if (blockType == BLOCK_SHORT)
			signal = spectrum + w * 128;
		win->maxSfb = maxSfb;
		win->maxOrder = order;
		lpcStart = sfbOffset[lpcStartBand];
		numLines = sfbOffset[lpcStopBand] - lpcStart;
		win->sfbOffset = sfbOffset;
		line = signal + lpcStart;
		env = envelope + lpcStart;

		calcWeightedSpectrum(line, env, numLines);
		autoCorrelation(env, acf, numLines, order);
		for (lag = 0; lag <= order; lag++)
			acf[lag] = acf[lag] * acfWindow[lag];
		gain = autoToParcor(acf, win->parcor, order, work);
		if (block->gainThreshold > gain)
			continue;

		data->tnsActive = 1;
		if (coefResolution > 2) {
			resolution = coefResolution - 2;
			win->coefResolution = coefResolution;
		} else if (blockType == BLOCK_SHORT) {
			resolution = 2;
			win->coefResolution = 4;
		} else if (block->fineResolutionGain >= gain) {
			resolution = 1;
			win->coefResolution = 3;
		} else {
			resolution = 2;
			win->coefResolution = 4;
		}
		win->filter[0].startBand = tnsStartBand;
		win->filter[0].direction = direction;
		win->filter[0].stopBand = numSfb;
		stopBand = win->maxSfb;
		if (numSfb < stopBand)
			stopBand = numSfb;
		win->numFilters = 1;
		start = sfbOffset[tnsStartBand];
		length = sfbOffset[stopBand] - start;

		parcorToIndex(win->parcor, win->filter[0].index, win->maxOrder, resolution);
		indexToParcor(win->filter[0].index, win->parcor, win->maxOrder, resolution);
		filterOrder = reduceOrder(win->parcor, win->maxOrder);
		parcorToLpc(win->parcor, win->lpc, filterOrder, work);
		analysisFilter(signal + start, length, win->lpc, filterOrder, win->filter[0].direction);
		win->filter[0].order = filterOrder;

		if (cbHigh < cbTnsStart)
			cbHigh = cbTnsStart;
		if ((flags & 1) && cbLow < cbTnsStart) {
			for (i = cbLow; i < cbTnsStart; i++)
				data->weights[w][i] = 0.25f;
		}
		if (flags & 2) {
			for (i = cbHigh; i < cbStop; i++)
				data->weights[w][i] = 1.67f;
		}
	}
}
