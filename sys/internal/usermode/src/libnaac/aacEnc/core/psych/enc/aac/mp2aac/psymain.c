#include "../../../../../../naac_internal.h"

int32_t __f98CreatePsychoacoustic(NaacPsychoacoustic *psy, int32_t numChannels, int32_t sampleRate)
{
	if (psy == NULL || numChannels <= 0 || numChannels > NAAC_MAX_CHANNELS)
		return NAAC_ERR_INVALID_PARAM;

	sceClibMemset(psy, 0, sizeof(NaacPsychoacoustic));
	psy->numChannels = numChannels;

	int32_t err = __f98CreatePsyParam(&psy->psyParam, sampleRate);
	if (err != NAAC_OK)
		return err;

	for (int32_t ch = 0; ch < numChannels; ch++) {
		err = __f98CreatePsyChannel(&psy->channels[ch], &psy->psyParam);
		if (err != NAAC_OK)
			return err;
		err = __f98CreateCodChannel(&psy->codChannels[ch], &psy->psyParam);
		if (err != NAAC_OK)
			return err;
	}

	for (int32_t elem = 0; elem < NAAC_MAX_ELEMENTS; elem++)
		__f98CreateMSChannel(&psy->msChannels[elem]);

	return NAAC_OK;
}

/* Synchronize window sequences across a CPE pair to enable common_window + M/S coding */
static void naacSyncCommonWindowPair(NaacPsyChannel *left, NaacPsyChannel *right)
{
	int32_t leftWin = left->switchCtrl.currentWindow;
	int32_t rightWin = right->switchCtrl.currentWindow;
	if (leftWin == rightWin)
		return;

	/* Promote conservative long window toward transient window when paired */
	int32_t chosenWin = leftWin;
	if (leftWin == NAAC_SHORT_WINDOW || rightWin == NAAC_SHORT_WINDOW)
		chosenWin = NAAC_SHORT_WINDOW;
	else if (leftWin == NAAC_START_WINDOW || rightWin == NAAC_START_WINDOW)
		chosenWin = NAAC_START_WINDOW;
	else if (leftWin == NAAC_STOP_WINDOW || rightWin == NAAC_STOP_WINDOW)
		chosenWin = NAAC_STOP_WINDOW;

	int32_t chosenShape = (chosenWin == NAAC_LONG_WINDOW) ? NAAC_SHAPE_KBD : NAAC_SHAPE_SINE;
	__f98SetWindow(left, chosenWin, chosenShape);
	__f98SetWindow(right, chosenWin, chosenShape);
}

/* Compute short-block energy-similarity window grouping (ISO/IEC 13818-7 scale_factor_grouping) */
static void naacComputeShortWindowGrouping(NaacCodChannel *cod)
{
	if (cod->blockType != NAAC_SHORT_WINDOW) {
		cod->numWindowGroups = 1;
		cod->windowGroupLength[0] = 1;
		return;
	}

	float blockEnergy[8];
	for (int32_t blk = 0; blk < 8; blk++) {
		float sum = 1e-4f;
		int32_t base = blk * NAAC_SHORT_SAMPLES;
		for (int32_t k = 0; k < NAAC_SHORT_SAMPLES; k++)
			sum += cod->spectrum[base + k] * cod->spectrum[base + k];
		blockEnergy[blk] = sum;
	}

	int32_t grpCount = 0;
	int32_t curLen = 1;
	float grpRefEnergy = blockEnergy[0];

	for (int32_t blk = 1; blk < 8; blk++) {
		float ratio = blockEnergy[blk] / grpRefEnergy;
		if (ratio >= 0.35f && ratio <= 2.85f && curLen < 4) {
			curLen++;
			grpRefEnergy = 0.5f * (grpRefEnergy + blockEnergy[blk]);
		} else {
			cod->windowGroupLength[grpCount++] = curLen;
			curLen = 1;
			grpRefEnergy = blockEnergy[blk];
		}
	}
	cod->windowGroupLength[grpCount++] = curLen;
	cod->numWindowGroups = grpCount;
}

/* Apply LFE low-pass cutoff (ISO/IEC 13818-7 LFE restricted to first 12 spectral lines) */
static void naacLimitLfeBandwidth(NaacCodChannel *cod)
{
	cod->blockType = NAAC_LONG_WINDOW;
	cod->windowShape = NAAC_SHAPE_SINE;
	cod->numWindowGroups = 1;
	cod->windowGroupLength[0] = 1;
	if (cod->maxSfb > 3)
		cod->maxSfb = 3;
	for (int32_t i = 12; i < NAAC_FRAME_SAMPLES; i++)
		cod->spectrum[i] = 0.0f;
}

/* Apply psychoacoustic preset bandwidth limiting and threshold slope shaping */
static void naacApplyPresetShaping(NaacCodChannel *cod, const NaacPsyParam *param,
                                   const NaacPsyTunePreset *preset)
{
	if (preset == NULL)
		return;

	int32_t isShort = (cod->blockType == NAAC_SHORT_WINDOW) ? 1 : 0;
	float bwHz = (isShort != 0) ? preset->shortBandwidthHz : preset->longBandwidthHz;
	const float *slopes = (isShort != 0) ? preset->shortMaskSlope : preset->longMaskSlope;
	int32_t numLines = (isShort != 0) ? NAAC_SHORT_SAMPLES : NAAC_FRAME_SAMPLES;
	int32_t numSfb = (isShort != 0) ? param->numSfbShort : param->numSfbLong;
	const int32_t *offsets = (isShort != 0) ? param->sfbOffsetShort : param->sfbOffsetLong;

	float binStepHz = (float)param->sampleRate / (float)(2 * numLines);
	int32_t cutoffLine = (int32_t)(bwHz / (binStepHz > 1e-3f ? binStepHz : 1.0f));
	if (cutoffLine < 16)
		cutoffLine = 16;
	if (cutoffLine > numLines)
		cutoffLine = numLines;

	int32_t effectiveSfb = 0;
	for (int32_t sfb = 0; sfb < numSfb; sfb++) {
		if (offsets[sfb] < cutoffLine)
			effectiveSfb = sfb + 1;

		/* Scale masking threshold gently by preset's low/high frequency SNR slope */
		int32_t slopeIdx = (int32_t)(((float)(sfb * 8)) / (float)(numSfb > 0 ? numSfb : 1));
		if (slopeIdx > 7)
			slopeIdx = 7;
		float gainMod = 1.0f + slopes[slopeIdx] * 0.25f;
		if (gainMod < 0.5f)
			gainMod = 0.5f;
		if (gainMod > 2.0f)
			gainMod = 2.0f;
		cod->threshold[sfb] *= gainMod;
	}
	if (effectiveSfb < cod->maxSfb)
		cod->maxSfb = effectiveSfb;

	if (isShort == 0) {
		for (int32_t i = cutoffLine; i < NAAC_FRAME_SAMPLES; i++)
			cod->spectrum[i] = 0.0f;
	} else {
		for (int32_t blk = 0; blk < 8; blk++) {
			int32_t base = blk * NAAC_SHORT_SAMPLES;
			for (int32_t i = cutoffLine; i < NAAC_SHORT_SAMPLES; i++)
				cod->spectrum[base + i] = 0.0f;
		}
	}
}

int32_t naacAdvancePsychoacoustic(NaacPsychoacoustic *psy, const float *interleavedPcm,
	const NaacChannelMap *map, int32_t enableMs, int32_t enableTns)
{
	if (psy == NULL || interleavedPcm == NULL || map == NULL)
		return NAAC_ERR_INVALID_PARAM;

	int32_t channels = map->numChannels;
	if (channels <= 0 || channels > NAAC_MAX_CHANNELS)
		return NAAC_ERR_INVALID_PARAM;

	float chanBuf[NAAC_FRAME_SAMPLES];
	const NaacPsyTunePreset *preset = naacSelectPsyTunePreset(channels, psy->psyParam.sampleRate, 64000 * channels);

	/* Pass 1: per-channel lowpass pre-filter, transient detection, MDCT & Polar Model 2 */
	float filteredBuf[NAAC_FRAME_SAMPLES];
	float normCutoff = (preset != NULL && psy->psyParam.sampleRate > 0)
	                   ? ((2.0f * preset->longBandwidthHz) / (float)psy->psyParam.sampleRate)
	                   : 1.0f;
	for (int32_t ch = 0; ch < channels; ch++) {
		for (int32_t i = 0; i < NAAC_FRAME_SAMPLES; i++)
			chanBuf[i] = interleavedPcm[i * channels + ch];
		naacApplyFirLowpass(chanBuf, filteredBuf, NAAC_FRAME_SAMPLES, normCutoff);
		naacAdvancePsyChannel(&psy->channels[ch], filteredBuf, &psy->psyParam);
		naacComputePolarModel2(ch, psy->channels[ch].timeSignal,
		                       &psy->channels[ch].thrChan, &psy->psyParam);
	}

	/* Pass 2: synchronize common window across CPE stereo pairs */
	for (int32_t e = 0; e < map->numElements; e++) {
		const NaacChannelElement *elem = &map->elements[e];
		if (elem->elementType == NAAC_ELEM_CPE) {
			naacSyncCommonWindowPair(&psy->channels[elem->firstChannel],
			                         &psy->channels[elem->secondChannel]);
		}
	}

	/* Pass 3: TNS, coding channel transfer, grouping, LFE & preset shaping */
	for (int32_t ch = 0; ch < channels; ch++) {
		if (enableTns != 0)
			naacApplyTns(&psy->channels[ch].tns, psy->channels[ch].mdctSpectrum, NAAC_FRAME_SAMPLES);
		naacFillCodChannel(&psy->codChannels[ch], &psy->channels[ch], &psy->psyParam);
		naacComputeShortBlockPsy(&psy->codChannels[ch], psy->channels[ch].timeSignal, &psy->psyParam);
		naacComputeShortWindowGrouping(&psy->codChannels[ch]);
		naacApplyPresetShaping(&psy->codChannels[ch], &psy->psyParam, preset);
	}

	for (int32_t e = 0; e < map->numElements; e++) {
		const NaacChannelElement *elem = &map->elements[e];
		if (elem->elementType == NAAC_ELEM_LFE)
			naacLimitLfeBandwidth(&psy->codChannels[elem->firstChannel]);
	}

	/* Pass 4: Mid/Side stereo analysis on CPE pairs */
	if (enableMs != 0) {
		int32_t cpeIndex = 0;
		for (int32_t e = 0; e < map->numElements; e++) {
			const NaacChannelElement *elem = &map->elements[e];
			if (elem->elementType == NAAC_ELEM_CPE) {
				__f98AdvanceMSChannel(&psy->msChannels[cpeIndex++],
				                      &psy->codChannels[elem->firstChannel],
				                      &psy->codChannels[elem->secondChannel],
				                      &psy->psyParam);
			}
		}
	}

	return NAAC_OK;
}
