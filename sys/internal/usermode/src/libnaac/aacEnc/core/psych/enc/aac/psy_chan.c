#include "../../../../../naac_internal.h"

int32_t __f98CreatePsyChannel(NaacPsyChannel *chan, const NaacPsyParam *param)
{
	if (chan == NULL || param == NULL)
		return NAAC_ERR_INVALID_PARAM;

	sceClibMemset(chan, 0, sizeof(NaacPsyChannel));
	if (__f98CreateFloatFifoBuffer(&chan->inputFifo, chan->timeSignal, NAAC_FRAME_SAMPLES * 2) != NAAC_OK)
		return NAAC_ERR_INTERNAL;
	if (CreateFloatModuloBuffer(&chan->historyBuf, chan->timeSignal, NAAC_FRAME_SAMPLES) != NAAC_OK)
		return NAAC_ERR_INTERNAL;
	if (__f98CreateSwitchControlChannel(&chan->switchCtrl) != NAAC_OK)
		return NAAC_ERR_INTERNAL;
	if (__f98CreateThrChannel(&chan->thrChan) != NAAC_OK)
		return NAAC_ERR_INTERNAL;
	if (__f98CreateTnsData(&chan->tns) != NAAC_OK)
		return NAAC_ERR_INTERNAL;

	__f98SetWindow(chan, NAAC_LONG_WINDOW, NAAC_SHAPE_KBD);
	return NAAC_OK;
}

/* Apply ISO/IEC 13818-7 block-type transition windowing and forward MDCT */
void naacAdvancePsyChannel(NaacPsyChannel *chan, const float *pcm, const NaacPsyParam *param)
{
	if (chan == NULL || pcm == NULL || param == NULL)
		return;

	/* Shift 1024-sample overlap buffer and append new 1024-sample PCM frame */
	sceClibMemmove(chan->timeSignal, &chan->timeSignal[NAAC_FRAME_SAMPLES],
	               NAAC_FRAME_SAMPLES * sizeof(float));
	sceClibMemcpy_safe(&chan->timeSignal[NAAC_FRAME_SAMPLES], pcm,
	                   NAAC_FRAME_SAMPLES * sizeof(float));

	int32_t blockType = naacAdvanceSwitchControl(&chan->switchCtrl, pcm, NAAC_FRAME_SAMPLES);
	__f98SetWindow(chan, blockType, chan->switchCtrl.windowShape);

	if (blockType == NAAC_SHORT_WINDOW) {
		/* 8 overlapping 256-sample short MDCT sub-blocks centered in the 2048-sample buffer */
		float shortTime[NAAC_SHORT_SAMPLES * 2];
		int32_t shortOffset = 448;
		for (int32_t blk = 0; blk < 8; blk++) {
			const float *src = &chan->timeSignal[shortOffset + blk * NAAC_SHORT_SAMPLES];
			for (int32_t i = 0; i < NAAC_SHORT_SAMPLES; i++) {
				shortTime[i] = src[i] * chan->shortWindowSine[i];
				shortTime[NAAC_SHORT_SAMPLES + i] = src[NAAC_SHORT_SAMPLES + i] *
				                                    chan->shortWindowSine[NAAC_SHORT_SAMPLES - 1 - i];
			}
			naacMdct256Fast(shortTime, &chan->mdctSpectrum[blk * NAAC_SHORT_SAMPLES]);
		}
	} else {
		float windowed[NAAC_FRAME_SAMPLES * 2];
		if (blockType == NAAC_START_WINDOW) {
			for (int32_t i = 0; i < NAAC_FRAME_SAMPLES; i++)
				windowed[i] = chan->timeSignal[i] * chan->longWindowSine[i];
			for (int32_t i = 0; i < 448; i++)
				windowed[NAAC_FRAME_SAMPLES + i] = chan->timeSignal[NAAC_FRAME_SAMPLES + i];
			for (int32_t i = 0; i < NAAC_SHORT_SAMPLES; i++)
				windowed[NAAC_FRAME_SAMPLES + 448 + i] = chan->timeSignal[NAAC_FRAME_SAMPLES + 448 + i] *
				                                         chan->shortWindowSine[NAAC_SHORT_SAMPLES - 1 - i];
			for (int32_t i = 576; i < NAAC_FRAME_SAMPLES; i++)
				windowed[NAAC_FRAME_SAMPLES + i] = 0.0f;
		} else if (blockType == NAAC_STOP_WINDOW) {
			for (int32_t i = 0; i < 448; i++)
				windowed[i] = 0.0f;
			for (int32_t i = 0; i < NAAC_SHORT_SAMPLES; i++)
				windowed[448 + i] = chan->timeSignal[448 + i] * chan->shortWindowSine[i];
			for (int32_t i = 576; i < NAAC_FRAME_SAMPLES; i++)
				windowed[i] = chan->timeSignal[i];
			for (int32_t i = 0; i < NAAC_FRAME_SAMPLES; i++)
				windowed[NAAC_FRAME_SAMPLES + i] = chan->timeSignal[NAAC_FRAME_SAMPLES + i] *
				                                   chan->longWindowSine[NAAC_FRAME_SAMPLES - 1 - i];
		} else {
			for (int32_t i = 0; i < NAAC_FRAME_SAMPLES; i++) {
				windowed[i] = chan->timeSignal[i] * chan->longWindowSine[i];
				windowed[NAAC_FRAME_SAMPLES + i] = chan->timeSignal[NAAC_FRAME_SAMPLES + i] *
				                                   chan->longWindowSine[NAAC_FRAME_SAMPLES - 1 - i];
			}
		}
		if (blockType == NAAC_LONG_WINDOW)
			naacMdct2048Fast(windowed, chan->mdctSpectrum);
		else
			naacComputeMdct(windowed, chan->mdctSpectrum, NAAC_FRAME_SAMPLES * 2);
	}

	naacComputeThresholds(&chan->thrChan, chan->mdctSpectrum, param);
}
