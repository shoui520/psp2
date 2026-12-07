#include "naac_front.h"

#define PSY_CHAN_FILE "../../aacEnc/core/psych/enc/aac/psy_chan.c"

SceInt32 __f98CreatePsyChannel(void *psych, PsyChannel **result, const PsyConfig *config, NaacWork *memory,
			       SceInt32 channel, SceInt32 frameLength, SceInt32 longOnly)
{
	PsyChannel *chan = &memory->psyChannel[channel];
	SceInt32 blockLength, shortLength, moduloLength, err;
	int w, i;

	if (chan == NULL)
		return __f98ReportError(PSY_CHAN_FILE, 130, "__f98CreatePsyChannel", "out of memory");
	blockLength = 2 * frameLength;
	shortLength = blockLength / 8;
	moduloLength = 3 * frameLength + frameLength / 16;
	chan->blockLength = blockLength;
	chan->shortLength = shortLength;
	chan->lookaheadOffset = -(shortLength / 4) - frameLength;
	for (w = 0; w < PSY_SHORT_WINDOWS; w++)
		chan->windowOffset[w] = (w * frameLength) / 8 - frameLength;
	chan->longOnly = longOnly;
	chan->noDelay = config->noMaxSfb;
	chan->modulo = &memory->modulo[channel];
	chan->active = 1;
	chan->modulo->buffer = memory->moduloStorage[channel];
	CreateFloatModuloBuffer(chan->modulo, moduloLength);
	if (chan->modulo == NULL)
		return __f98ReportError(PSY_CHAN_FILE, 163, "__f98CreatePsyChannel", "CreateFloatModuloBuffer failed");
	if (chan->longOnly == 0) {
		err = __f98CreateSwitchControlChannel(psych, &chan->switchControl, memory, channel, config);
		if (err != 0)
			return err;
	}
	ZeroFloatModuloBuffer(chan->modulo, moduloLength);
	chan->nextBlockType = 0;
	__f98InitBlockShapes(chan->shape, longOnly);

	if (__f98CreateFloatFifoBuffer(&chan->fifo.longFifo, memory, FIFO_PSY_LONG, channel, 1, blockLength) != 0)
		return __f98ReportError(PSY_CHAN_FILE, 210, "__f98CreatePsyChannel", "__f98CreateFloatFifoBuffer failed");
	if (__f98CreateFloatFifoBuffer(&chan->fifo.shortFifo, memory, FIFO_PSY_SHORT, channel, 16, shortLength) != 0)
		return __f98ReportError(PSY_CHAN_FILE, 224, "__f98CreatePsyChannel", "__f98CreateFloatFifoBuffer failed");
	__f98RotateFloatFifoBuffer(chan->fifo.longFifo);
	for (i = 0; i < 16; i++)
		__f98RotateFloatFifoBuffer(chan->fifo.shortFifo);

	err = __f98SetWindow(chan->shape[BLOCK_LONG], &chan->window[BLOCK_LONG], blockLength, BLOCK_LONG, config->windowShape);
	if (err != 0)
		return err;
	if (longOnly == 0) {
		err = __f98SetWindow(chan->shape[BLOCK_SHORT], &chan->window[BLOCK_SHORT], shortLength, BLOCK_SHORT,
				     config->windowShape);
		if (err != 0)
			return err;
		err = __f98SetWindow(chan->shape[BLOCK_LONG_START], &chan->window[BLOCK_LONG_START], blockLength,
				     BLOCK_LONG_START, config->windowShape);
		if (err != 0)
			return err;
		err = __f98SetWindow(chan->shape[BLOCK_LONG_STOP], &chan->window[BLOCK_LONG_STOP], blockLength,
				     BLOCK_LONG_STOP, config->windowShape);
		if (err != 0)
			return err;
	}

	if (config->noMaxSfb != 0) {
		chan->delayedFifo = chan->fifo;
		*result = chan;
		return 0;
	}
	if (__f98CreateFloatFifoBuffer(&chan->delayedFifo.longFifo, memory, FIFO_PSY_LONG_DELAYED, channel, 1,
				       blockLength) != 0)
		return __f98ReportError(PSY_CHAN_FILE, 322, "__f98CreatePsyChannel", "__f98CreateFloatFifoBuffer failed");
	if (__f98CreateFloatFifoBuffer(&chan->delayedFifo.shortFifo, memory, FIFO_PSY_SHORT_DELAYED, channel, 16,
				       shortLength) != 0)
		return __f98ReportError(PSY_CHAN_FILE, 335, "__f98CreatePsyChannel", "__f98CreateFloatFifoBuffer failed");
	err = __f98SetWindow(chan->shape[BLOCK_LONG], &chan->delayedWindow[BLOCK_LONG], blockLength, BLOCK_LONG,
			     config->windowShape);
	if (err != 0)
		return err;
	if (longOnly == 0) {
		err = __f98SetWindow(chan->shape[BLOCK_SHORT], &chan->delayedWindow[BLOCK_SHORT], shortLength,
				     BLOCK_SHORT, config->windowShape);
		if (err != 0)
			return err;
		err = __f98SetWindow(chan->shape[BLOCK_LONG_START], &chan->delayedWindow[BLOCK_LONG_START], blockLength,
				     BLOCK_LONG_START, config->windowShape);
		if (err != 0)
			return err;
		err = __f98SetWindow(chan->shape[BLOCK_LONG_STOP], &chan->delayedWindow[BLOCK_LONG_STOP], blockLength,
				     BLOCK_LONG_STOP, config->windowShape);
		if (err != 0)
			return err;
	}
	__f98RotateFloatFifoBuffer(chan->delayedFifo.longFifo);
	for (i = 0; i < 16; i++)
		__f98RotateFloatFifoBuffer(chan->delayedFifo.shortFifo);
	*result = chan;
	return 0;
}

SceInt32 __f98TransformLongBlock(PsyChannel *chan, SceInt32 blockType, const LongMdctTables *tables)
{
	float block[2 * MDCT_LONG_LENGTH];
	float fftBlock[2 * MDCT_LONG_LENGTH];

	GetFloatModuloBuffer(chan->modulo, block, chan->blockLength, chan->blockLength - chan->lookaheadOffset);
	if (chan->noDelay) {
		if (blockType == BLOCK_SHORT)
			__f98ApplyWindow(&chan->window[BLOCK_LONG], block, BLOCK_LONG);
		else
			__f98ApplyWindow(&chan->window[blockType], block, blockType);
	} else {
		naacCopyFloat(block, fftBlock, chan->blockLength);
		__f98ApplyWindow(&chan->delayedWindow[blockType], fftBlock, blockType);
		__f98RealFft(fftBlock, chan->blockLength);
		__f98PushFloatFifoBuffer(chan->delayedFifo.longFifo, fftBlock);
		__f98ApplyWindow(&chan->window[blockType], block, blockType);
	}
	__f98AdvanceFloatFifoBuffer(chan->fifo.longFifo);
	__f98Mdct(block, __f98GetFloatFifoSlot(chan->fifo.longFifo, 0), chan->blockLength, tables->bitReverse,
		  tables->twiddle, tables->preTwiddle, tables->postTwiddle);
	return 0;
}

#define PSY_SHORT_DELAY	(MDCT_LONG_LENGTH / 2)

SceInt32 __f98TransformShortBlocks(PsyChannel *chan, SceInt32 attack, const ShortMdctTables *tables)
{
	float block[2 * MDCT_SHORT_LENGTH];
	int window;

	if (attack || chan->switchControl->lastAttack) {
		__f98GetAttackBlockType(chan->switchControl->attack, &chan->nextBlockType);
		for (window = 0; window < PSY_SHORT_WINDOWS; window++) {
			GetFloatModuloBuffer(chan->modulo, block, chan->shortLength,
					     PSY_SHORT_DELAY - chan->windowOffset[window] + (chan->shortLength >> 1));
			__f98ApplyWindow(&chan->window[BLOCK_SHORT], block, BLOCK_SHORT);
			__f98AdvanceFloatFifoBuffer(chan->fifo.shortFifo);
			__f98Mdct(block, __f98GetFloatFifoSlot(chan->fifo.shortFifo, 0), chan->shortLength,
				  tables->bitReverse, tables->twiddle, tables->preTwiddle, tables->postTwiddle);
		}
	} else {
		__f98GetReleaseBlockType(chan->switchControl->attack, &chan->nextBlockType);
	}
	chan->switchControl->lastAttack = attack;
	return 0;
}

#define ATTACK_MAX_PREVIOUS_PEAK	3000.0f
#define ATTACK_MIN_PEAK			1500.0f
#define ATTACK_MAX_PEAK_SUM		500.0f
#define ATTACK_MAX_GROUP_LENGTH		3

SceInt32 __f98GroupShortWindows(PsyChannel *chan, float sampleRate)
{
	SwitchControl *control = chan->switchControl;
	float peak[PSY_SHORT_WINDOWS + 1];
	float block[2 * MDCT_SHORT_LENGTH];
	float factor, maximum, peakSum;
	SceInt32 attacks, attack, total;
	int window, i, group, k;

	factor = sampleRate < 32000.0f ? 6.0f : 4.0f;
	control->numGroups = control->nextNumGroups;
	for (group = 0; group < SWITCH_WINDOWS; group++)
		control->groupLength[group] = control->nextGroupLength[group];
	control->nextNumGroups = 0;

	for (window = 0; window < PSY_SHORT_WINDOWS; window++) {
		GetFloatModuloBuffer(chan->modulo, block, chan->shortLength,
				     PSY_SHORT_DELAY - chan->windowOffset[window] + (chan->shortLength >> 1));
		maximum = 0.0f;
		peak[window] = 0.0f;
		for (i = 0; i < MDCT_SHORT_LENGTH; i++) {
			float difference = block[i] - block[i + 1];

			if (difference < 0.0f)
				difference = -difference;
			if (difference > maximum) {
				maximum = difference;
				peak[window] = difference;
			}
		}
	}
	maximum = 0.0f;
	peak[PSY_SHORT_WINDOWS] = 0.0f;
	for (i = MDCT_SHORT_LENGTH; i < 2 * MDCT_SHORT_LENGTH - 1; i++) {
		float difference = block[i] - block[i + 1];

		if (difference < 0.0f)
			difference = -difference;
		if (difference > maximum) {
			maximum = difference;
			peak[PSY_SHORT_WINDOWS] = difference;
		}
	}

	chan->attackRatio = 1.0f;
	control->nextNumGroups = 1;
	control->nextGroupLength[0] = 0;
	attacks = 0;
	peakSum = 0.0f;
	for (window = 1; window <= PSY_SHORT_WINDOWS; window++) {
		float ratio = peak[window] / peak[window - 1];

		if (ratio > chan->attackRatio)
			chan->attackRatio = ratio;
		if (peak[window - 1] < ATTACK_MAX_PREVIOUS_PEAK && peak[window] > ATTACK_MIN_PEAK &&
		    peak[window] > factor * peak[window - 1]) {
			attacks++;
			peakSum += peak[window - 1];
			if (control->nextGroupLength[control->nextNumGroups - 1] != 0 &&
			    control->nextNumGroups < SWITCH_WINDOWS)
				control->nextGroupLength[control->nextNumGroups++] = 1;
			else
				control->nextGroupLength[control->nextNumGroups - 1] = 1;
			if (window < PSY_SHORT_WINDOWS) {
				if (control->nextNumGroups < SWITCH_WINDOWS)
					control->nextGroupLength[control->nextNumGroups++] = 0;
				else
					control->nextGroupLength[control->nextNumGroups - 1] = 0;
			}
		} else {
			control->nextGroupLength[control->nextNumGroups - 1]++;
		}
	}

	attack = attacks != 0;
	if (attacks > 1 && peakSum > ATTACK_MAX_PEAK_SUM) {
		attack = 0;
		control->nextNumGroups = 1;
		control->nextGroupLength[0] = SWITCH_WINDOWS;
	}
	total = 0;
	for (group = 0; group < control->nextNumGroups; group++)
		total += control->nextGroupLength[group];
	if (total < SWITCH_WINDOWS)
		control->nextGroupLength[control->nextNumGroups++] = SWITCH_WINDOWS - total;

	if (control->nextNumGroups != 1) {
		for (group = 0; group < control->nextNumGroups; group++) {
			if (control->nextGroupLength[group] > ATTACK_MAX_GROUP_LENGTH) {
				SceInt32 length;

				for (k = SWITCH_WINDOWS - 2; k > group; k--)
					control->nextGroupLength[k + 1] = control->nextGroupLength[k];
				length = control->nextGroupLength[group];
				control->nextGroupLength[group] = ATTACK_MAX_GROUP_LENGTH;
				control->nextGroupLength[group + 1] = length - ATTACK_MAX_GROUP_LENGTH;
				control->nextNumGroups++;
			}
		}
	}
	return attack;
}
