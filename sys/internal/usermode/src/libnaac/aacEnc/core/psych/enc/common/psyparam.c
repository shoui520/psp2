#include "../../../../../naac_internal.h"

static const int32_t g_naacSampleRates[13] = {
	96000, 88200, 64000, 48000, 44100, 32000,
	24000, 22050, 16000, 12000, 11025, 8000, 7350
};

/* ISO/IEC 13818-7 scalefactor band widths (long blocks) per sampling rate family */
static const int32_t g_naacSfbLong96k[41] = {
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	8, 8, 8, 8, 8, 12, 12, 12, 12, 12, 16, 16, 24, 28,
	36, 44, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64
};

static const int32_t g_naacSfbLong64k[47] = {
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	8, 8, 8, 8, 12, 12, 12, 16, 16, 16, 20, 24, 24, 28,
	36, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40
};

static const int32_t g_naacSfbLong48k[49] = {
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 8, 8, 8, 8, 8, 8,
	12, 12, 12, 12, 12, 16, 16, 20, 20, 24, 24, 28, 28, 32, 32, 32,
	32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 96
};

static const int32_t g_naacSfbLong32k[51] = {
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 8, 8, 8, 8, 8, 8, 8,
	12, 12, 12, 12, 16, 16, 20, 20, 24, 24, 28, 28, 32, 32, 32,
	32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32
};

static const int32_t g_naacSfbLong24k[47] = {
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
	12, 12, 12, 12, 16, 16, 16, 20, 20, 24, 24, 28, 28, 32, 36, 36,
	40, 44, 48, 52, 52, 64, 64, 64, 64, 64
};

static const int32_t g_naacSfbLong16k[43] = {
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 12, 12, 12, 12, 12, 12, 12, 12, 12,
	16, 16, 16, 16, 20, 20, 20, 24, 24, 28, 28, 32, 36, 40, 40, 44, 48,
	52, 56, 60, 64, 64, 64
};

static const int32_t g_naacSfbLong8k[40] = {
	12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 16, 16, 16, 16, 16, 16, 16,
	20, 20, 20, 20, 24, 24, 24, 28, 28, 32, 36, 36, 40, 44, 48, 52, 56, 60, 64, 80
};

/* ISO/IEC 13818-7 scalefactor band widths (short blocks) */
static const int32_t g_naacSfbShort96k[12] = { 4, 4, 4, 4, 4, 4, 8, 8, 12, 16, 28, 36 };
static const int32_t g_naacSfbShort48k[14] = { 4, 4, 4, 4, 4, 4, 8, 8, 8, 12, 12, 16, 20, 20 };
static const int32_t g_naacSfbShort24k[15] = { 4, 4, 4, 4, 4, 4, 4, 8, 8, 8, 12, 12, 16, 16, 20 };
static const int32_t g_naacSfbShort16k[15] = { 4, 4, 4, 4, 4, 4, 4, 4, 8, 8, 12, 12, 16, 20, 20 };

int32_t naacSampleRateToIndex(int32_t sampleRate)
{
	for (int32_t i = 0; i < 13; i++) {
		if (g_naacSampleRates[i] == sampleRate)
			return i;
	}
	return -1;
}

const NaacPsyTunePreset *naacSelectPsyTunePreset(int32_t numChannels, int32_t sampleRate, int32_t bitRate)
{
	int32_t targetMode = (numChannels >= 2) ? 2 : 0;
	int32_t bestIdx = 0;
	float bestScore = 1e30f;

	for (int32_t i = 0; i < NAAC_PSY_TUNE_PRESET_COUNT; i++) {
		const NaacPsyTunePreset *cur = &g_naacPsyTunePresets[i];
		if ((float)sampleRate >= cur->sampleRateMin && (float)sampleRate <= cur->sampleRateMax &&
		    bitRate >= cur->minBitrate && bitRate <= cur->maxBitrate) {
			if (cur->channelMode == targetMode)
				return cur;
		}
		float srDist = naacFabsf((float)sampleRate - cur->sampleRateMin);
		float midRate = 0.5f * (float)(cur->minBitrate + cur->maxBitrate);
		float brDist = naacFabsf((float)bitRate - midRate);
		float modePenalty = (cur->channelMode == targetMode) ? 0.0f : 50000.0f;
		float score = srDist * 4.0f + brDist + modePenalty;
		if (score < bestScore) {
			bestScore = score;
			bestIdx = i;
		}
	}
	return &g_naacPsyTunePresets[bestIdx];
}

int32_t __f98CreatePsyParam(NaacPsyParam *param, int32_t sampleRate)
{
	if (param == NULL)
		return NAAC_ERR_INVALID_PARAM;

	int32_t srIdx = naacSampleRateToIndex(sampleRate);
	if (srIdx < 0)
		return NAAC_ERR_INVALID_PARAM;

	sceClibMemset(param, 0, sizeof(NaacPsyParam));
	param->sampleRate = sampleRate;
	param->sampleRateIndex = srIdx;

	const int32_t *longWidths = g_naacSfbLong48k;
	int32_t longCount = 49;
	const int32_t *shortWidths = g_naacSfbShort48k;
	int32_t shortCount = 14;

	if (sampleRate >= 88200) {
		longWidths = g_naacSfbLong96k;
		longCount = 41;
		shortWidths = g_naacSfbShort96k;
		shortCount = 12;
	} else if (sampleRate >= 64000) {
		longWidths = g_naacSfbLong64k;
		longCount = 47;
		shortWidths = g_naacSfbShort96k;
		shortCount = 12;
	} else if (sampleRate >= 44100) {
		longWidths = g_naacSfbLong48k;
		longCount = 49;
		shortWidths = g_naacSfbShort48k;
		shortCount = 14;
	} else if (sampleRate >= 32000) {
		longWidths = g_naacSfbLong32k;
		longCount = 51;
		shortWidths = g_naacSfbShort48k;
		shortCount = 14;
	} else if (sampleRate >= 22050) {
		longWidths = g_naacSfbLong24k;
		longCount = 47;
		shortWidths = g_naacSfbShort24k;
		shortCount = 15;
	} else if (sampleRate >= 11025) {
		longWidths = g_naacSfbLong16k;
		longCount = 43;
		shortWidths = g_naacSfbShort16k;
		shortCount = 15;
	} else {
		longWidths = g_naacSfbLong8k;
		longCount = 40;
		shortWidths = g_naacSfbShort16k;
		shortCount = 15;
	}

	if (longCount > NAAC_MAX_SFB_LONG)
		longCount = NAAC_MAX_SFB_LONG;
	if (shortCount > NAAC_MAX_SFB_SHORT)
		shortCount = NAAC_MAX_SFB_SHORT;

	param->numSfbLong = longCount;
	int32_t offset = 0;
	for (int32_t i = 0; i < longCount; i++) {
		param->sfbOffsetLong[i] = offset;
		offset += longWidths[i];
		if (offset > NAAC_FRAME_SAMPLES)
			offset = NAAC_FRAME_SAMPLES;
	}
	param->sfbOffsetLong[longCount] = NAAC_FRAME_SAMPLES;

	param->numSfbShort = shortCount;
	offset = 0;
	for (int32_t i = 0; i < shortCount; i++) {
		param->sfbOffsetShort[i] = offset;
		offset += shortWidths[i];
		if (offset > NAAC_SHORT_SAMPLES)
			offset = NAAC_SHORT_SAMPLES;
	}
	param->sfbOffsetShort[shortCount] = NAAC_SHORT_SAMPLES;

	CalculateBarcCbWidthVal(sampleRate, NAAC_FRAME_SAMPLES, param->cbWidthLong, &param->numCbLong);
	CalculateFixedBarcCbWidthVal(sampleRate, NAAC_SHORT_SAMPLES, param->cbWidthShort, &param->numCbShort);
	CalculateSpreadingFunction(param->numCbLong, param->cbWidthLong, param->spreadingLong);
	CalculateSpreadingFunction(param->numCbShort, param->cbWidthShort, param->spreadingShort);
	return NAAC_OK;
}

int32_t GetPsyBlockParam(const NaacPsyParam *param, int32_t blockType, int32_t *outSfbCount)
{
	if (param == NULL || outSfbCount == NULL)
		return NAAC_ERR_INVALID_PARAM;
	*outSfbCount = (blockType == NAAC_SHORT_WINDOW) ? param->numSfbShort : param->numSfbLong;
	return NAAC_OK;
}

int32_t GetAdaptBlockParam(const NaacPsyParam *param, int32_t blockType, int32_t *outCbCount)
{
	if (param == NULL || outCbCount == NULL)
		return NAAC_ERR_INVALID_PARAM;
	*outCbCount = (blockType == NAAC_SHORT_WINDOW) ? param->numCbShort : param->numCbLong;
	return NAAC_OK;
}
