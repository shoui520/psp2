#include "naac_front.h"

/* only written here; .data initial value -1 */
SceInt32 __f98SwitchControlFrame = -1;

SceInt32 __f98CreateSwitchControlChannel(void *psych, SwitchControl **result, NaacWork *memory, SceInt32 channel,
					 const PsyConfig *config)
{
	SwitchControl *control = &memory->switchControl[channel];
	SceInt32 err;
	int window, band;

	if (control == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/sw_cont.c", 114,
					"__f98CreateSwitchControlChannel", "out of memory");
	control->cbParam = __f98GetCbParam(config, BLOCK_SHORT);
	control->thresholdQuiet = memory->switchThreshold[channel];
	if (control->thresholdQuiet == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/sw_cont.c", 130,
					"__f98CreateSwitchControlChannel", "out of memory");
	err = __f98CreateFloatFifoBuffer(&control->fifo, memory, FIFO_SWITCH, channel, SWITCH_WINDOWS,
					 control->cbParam->numCb);
	if (err != 0)
		return err;
	for (window = 0; window < SWITCH_WINDOWS; window++)
		__f98RotateFloatFifoBuffer(control->fifo);
	for (window = 0; window < SWITCH_WINDOWS; window++)
		control->energy[window] = 0.0f;
	for (band = 0; band < control->cbParam->numCb; band++) {
		float threshold = -135.0f;

		if (control->cbParam->thresholdQuiet[band] > 0.0f)
			threshold = 10.0f * naacLogf(NAAC_LOG_10, control->cbParam->thresholdQuiet[band]) - 5.0f;
		control->thresholdQuiet[band] = threshold;
	}
	for (window = 0; window < SWITCH_WINDOWS; window++) {
		float *slot = __f98GetFloatFifoSlot(control->fifo, window);

		for (band = 0; band < control->cbParam->numCb; band++)
			slot[band] = control->thresholdQuiet[band];
	}
	control->attack = 0;
	control->lastAttack = 0;
	control->attackIndex = 7;
	control->lastAttackIndex = 5;
	control->history[0] = 0;
	control->history[1] = 0;
	control->nextNumGroups = 1;
	control->nextGroupLength[0] = window;
	__f98SwitchControlFrame = 0;
	*result = control;
	return err;
}

void __f98GetAttackBlockType(SceInt32 blockType, SceInt32 *next)
{
	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_STOP:
		*next = BLOCK_LONG_START;
		break;
	case BLOCK_LONG_START:
	case BLOCK_SHORT:
		*next = BLOCK_SHORT;
		break;
	}
}

void __f98GetReleaseBlockType(SceInt32 blockType, SceInt32 *next)
{
	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_STOP:
		*next = BLOCK_LONG;
		break;
	case BLOCK_LONG_START:
	case BLOCK_SHORT:
		*next = BLOCK_LONG_STOP;
		break;
	}
}

void __f98SyncBlockSwitching(PsyChannel **channels, long *commonWindow, const SceInt32 pair[2], BlockType *blockType)
{
	SceInt32 mask, bits, position, total, last;
	int k, group, window;

	if (blockType[pair[0]] != blockType[pair[1]]) {
		if (blockType[pair[0]] == BLOCK_LONG_START)
			blockType[pair[1]] = blockType[pair[0]];
		else if (blockType[pair[1]] == BLOCK_LONG_START)
			blockType[pair[0]] = blockType[pair[1]];
		else if (blockType[pair[0]] == BLOCK_SHORT)
			blockType[pair[1]] = blockType[pair[0]];
		else if (blockType[pair[1]] == BLOCK_SHORT)
			blockType[pair[0]] = blockType[pair[1]];
		else if (blockType[pair[0]] == BLOCK_LONG_STOP)
			blockType[pair[1]] = blockType[pair[0]];
		else if (blockType[pair[1]] == BLOCK_LONG_STOP)
			blockType[pair[0]] = blockType[pair[1]];
		if (blockType[pair[0]] != blockType[pair[1]]) {
			*commonWindow = 0;
			return;
		}
	}
	*commonWindow = 1;
	if (blockType[pair[0]] != BLOCK_SHORT)
		return;

	mask = 0;
	for (k = 0; k < 2; k++) {
		const SwitchControl *control = channels[pair[k]]->switchControl;

		bits = 0;
		position = 0;
		for (group = 0; group < control->numGroups; group++) {
			position += control->groupLength[group];
			bits |= 1 << (position - 1);
		}
		mask |= bits;
	}
	channels[pair[0]]->switchControl->numGroups = 0;
	channels[pair[1]]->switchControl->numGroups = 0;
	window = 1;
	total = 0;
	last = 0;
	group = 0;
	do {
		SceInt32 length = window - last;

		if (mask & (1 << (window - 1))) {
			last = window;
			total += length;
			channels[pair[0]]->switchControl->groupLength[group] = length;
			channels[pair[0]]->switchControl->numGroups++;
			channels[pair[1]]->switchControl->groupLength[group] = length;
			channels[pair[1]]->switchControl->numGroups++;
			group++;
		}
		window++;
	} while (total <= 7);
}
