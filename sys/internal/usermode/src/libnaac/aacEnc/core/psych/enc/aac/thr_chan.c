#include "naac_front.h"

_Static_assert(offsetof(NaacWork, thr) == 168740, "thr");
_Static_assert(offsetof(NaacWork, psyChannel) == 214016, "psyChannel");
_Static_assert(offsetof(PsyConfig, cb.headerFlags) == 12724, "headerFlags");

#define THR_CB_SETTING 14

SceInt32 __f98CreateThrChannel(NaacHeaderState *psych, ThrChannel *thr, NaacWork *memory, PsyConfig *config)
{
	ThrChannelMemory *work = &memory->thr;
	int window;

	thr->cb = __f98GetCbParamSet(config);
	thr->param = __f98GetPsyBlockParam(config);
	thr->spread = __f98GetAdaptBlockParam(config);
	thr->cb->thrSetting = THR_CB_SETTING;
	thr->cb->headerFlags = psych->flags;

	thr->longBlock.lineWeight = work->lineWeight;
	thr->longBlock.energy = work->bands.energy;
	thr->longBlock.tonalEnergy = work->bands.tonalEnergy;
	thr->longBlock.spreadEnergy = work->bands.spreadEnergy;
	thr->longBlock.spreadTonalEnergy = work->bands.spreadTonalEnergy;
	thr->longBlock.tonality = work->bands.tonality;
	if (thr->longBlock.lineWeight == NULL || thr->longBlock.energy == NULL || thr->longBlock.tonalEnergy == NULL ||
	    thr->longBlock.spreadEnergy == NULL || thr->longBlock.spreadTonalEnergy == NULL ||
	    thr->longBlock.tonality == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/thr_chan.c", 216, "__f98CreateThrChannel",
					"out of memory");

	for (window = 0; window < THR_SHORT_WINDOWS; window++) {
		ThrBlock *block = &thr->shortBlock[window];
		ThrShortMemory *shortWork = &work->shortWindow[window];

		block->lineWeight = shortWork->lineWeight;
		block->energy = shortWork->bands.energy;
		block->tonalEnergy = shortWork->bands.tonalEnergy;
		block->spreadEnergy = shortWork->bands.spreadEnergy;
		block->spreadTonalEnergy = shortWork->bands.spreadTonalEnergy;
		block->tonality = shortWork->bands.tonality;
		if (block->lineWeight == NULL || block->energy == NULL || block->tonalEnergy == NULL ||
		    block->spreadEnergy == NULL || block->spreadTonalEnergy == NULL || block->tonality == NULL)
			return __f98ReportError("../../aacEnc/core/psych/enc/aac/thr_chan.c", 227,
						"__f98CreateThrChannel", "out of memory");
	}

	if (config->noMaxSfb == 0)
		__f98SetSfbLineOffset(0.5f);
	else
		__f98SetSfbLineOffset(0.0f);
	return 0;
}

SceInt32 __f98CreateThrData(ThrData **result, NaacWork *memory, SceInt32 channel, PsyConfig *config)
{
	ThrData *data = *result;
	CbParam *cb;
	SceInt32 err;
	int window;

	if (data == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/thr_chan.c", 299, "__f98CreateThrData",
					"out of memory");

	cb = &__f98GetCbParamSet(config)->longCb;
	err = __f98CreateFloatFifoBuffer(&data->history, memory, FIFO_THR, channel, THR_HISTORY, cb->numCb);
	if (err != 0)
		return err;
	__f98PushFloatFifoBuffer(data->history, cb->thresholdQuiet);
	__f98PushFloatFifoBuffer(data->history, cb->thresholdQuiet);
	__f98PushFloatFifoBuffer(data->history, cb->thresholdQuiet);

	data->threshold = memory->threshold[channel];
	if (data->threshold == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/thr_chan.c", 359, "__f98CreateThrData",
					"out of memory");
	for (window = 0; window < THR_SHORT_WINDOWS; window++) {
		switch (channel) {
		case 0:
			data->shortThreshold[window] = memory->shortThreshold[0][window];
			break;
		case 1:
			data->shortThreshold[window] = memory->shortThreshold[1][window];
			break;
		}
		if (data->shortThreshold[window] == NULL)
			return __f98ReportError("../../aacEnc/core/psych/enc/aac/thr_chan.c", 381, "__f98CreateThrData",
						"out of memory");
	}
	*result = data;
	return err;
}

SceInt32 __f98CalcLineWeights(ThrChannel *thr, PsyChannel *chan, SceInt32 blockType)
{
	int window;

	__f98CalcLineWeight(blockType, __f98GetFloatFifoSlot(chan->delayedFifo.longFifo, 0),
			    thr->cb->longCb.line1500Hz, thr->cb->longCb.lowCbLine, thr->cb->longCb.highCbLine,
			    thr->param[PSY_LONG].tuning.weightMode, thr->longBlock.lineWeight,
			    thr->param[PSY_LONG].tuning.tonalFactor);
	if (blockType == BLOCK_SHORT) {
		for (window = 0; window < THR_SHORT_WINDOWS; window++)
			__f98CalcLineWeight(blockType,
					    __f98GetFloatFifoSlot(chan->delayedFifo.shortFifo,
								  FIFO_SHORT_DEPTH - 1 - window),
					    thr->cb->shortCb.line1500Hz, thr->cb->shortCb.lowCbLine,
					    thr->cb->shortCb.highCbLine, thr->param[PSY_LONG].tuning.weightMode,
					    thr->shortBlock[window].lineWeight, thr->param[PSY_LONG].tuning.tonalFactor);
	}
	return 1;
}

SceInt32 __f98CalcThrChannel(ThrChannel *thr, ThrData *data, PsyChannel *chan, TnsData *tns, SceInt32 blockType)
{
	int window;

	__f98CalcBandEnergy(__f98GetFloatFifoSlot(chan->delayedFifo.longFifo, 0), thr->longBlock.lineWeight,
			    thr->cb->longCb.numCb, thr->cb->longCb.lowCb, thr->cb->longCb.width, thr->longBlock.energy,
			    thr->longBlock.tonalEnergy, thr->param[PSY_LONG].tuning.tonalFactor);
	__f98SpreadEnergy(thr->longBlock.energy, thr->longBlock.tonalEnergy, thr->cb->longCb.numCb,
			  thr->cb->longCb.spreading, thr->longBlock.spreadEnergy, thr->longBlock.spreadTonalEnergy);
	__f98CalcTonality(thr->longBlock.spreadEnergy, thr->longBlock.spreadTonalEnergy, thr->cb->longCb.numCb,
			  thr->longBlock.tonality);
	__f98CalcThreshold(&thr->cb->longCb, thr->longBlock.tonality, thr->longBlock.spreadEnergy, data->threshold,
			   thr->param[PSY_LONG].tuning.noiseSnr);
	__f98PushFloatFifoBuffer(data->history, data->threshold);
	__f98PreEchoControl(__f98GetFloatFifoSlot(data->history, 0), __f98GetFloatFifoSlot(data->history, 1),
			    __f98GetFloatFifoSlot(data->history, 2), thr->cb->longCb.preEchoRatio, thr->cb->longCb.numCb,
			    data->threshold, thr->param[PSY_LONG].tuning.preEchoMinRatio,
			    thr->param[PSY_LONG].tuning.preEchoRatio2);

	if (blockType == BLOCK_SHORT) {
		for (window = 0; window < THR_SHORT_WINDOWS; window++) {
			ThrBlock *block = &thr->shortBlock[window];

			__f98CalcBandEnergy(__f98GetFloatFifoSlot(chan->delayedFifo.shortFifo,
								  FIFO_SHORT_DEPTH - 1 - window),
					    block->lineWeight, thr->cb->shortCb.numCb, thr->cb->shortCb.lowCb,
					    thr->cb->shortCb.width, block->energy, block->tonalEnergy,
					    thr->param[PSY_SHORT].tuning.tonalFactor);
			__f98SpreadEnergy(block->energy, block->tonalEnergy, thr->cb->shortCb.numCb,
					  thr->cb->shortCb.spreading, block->spreadEnergy, block->spreadTonalEnergy);
			__f98CalcTonality(block->spreadEnergy, block->spreadTonalEnergy, thr->cb->shortCb.numCb,
					  block->tonality);
			__f98CalcThreshold(&thr->cb->shortCb, block->tonality, block->spreadEnergy,
					   data->shortThreshold[window], thr->param[PSY_SHORT].tuning.noiseSnr);
		}
	}

	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		__f98CalcSfbThreshold(&thr->spread[PSY_LONG], data->threshold, thr->longBlock.energy,
				      data->sfbThreshold.longSfb);
		break;
	case BLOCK_SHORT:
		for (window = 0; window < THR_SHORT_WINDOWS; window++)
			__f98CalcSfbThreshold(&thr->spread[PSY_SHORT], data->shortThreshold[window],
					      thr->shortBlock[window].energy, data->sfbThreshold.shortSfb[window]);
		break;
	}
	return 1;
}
