/* ms_chan.c: mid/side channel of a channel pair */
#include "naac_front.h"

#define MS_SFB_VALUES	(THR_SHORT_WINDOWS * THR_SFB_PER_WINDOW)

SceInt32 __f98CreateMSChannel(PsyConfig *config, MSChannel **result)
{
	MSChannel *ms = *result;

	if (ms == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/ms_chan.c", 119, "__f98CreateMSChannel",
					"out of memory");
	ms->cb = __f98GetCbParamSet(config);
	ms->psyParam = __f98GetPsyBlockParam(config);
	ms->adaptParam = __f98GetAdaptBlockParam(config);
	*result = ms;
	return 0;
}

SceInt32 __f98AdvanceMSChannel(MSChannel *ms, PsyChannel *chan[2], const ThrChannel *thrChannel, ThrData *thr[2],
			       PsySpectrum *spectrum[2], float *mid, float *side, ShortSfbValues values[2],
			       CodChannel *cod)
{
	float sfbThreshold[2][MS_SFB_VALUES];
	float threshold[MDCT_LONG_LENGTH];
	int window, i;

	if (spectrum[0]->blockType != spectrum[1]->blockType)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/ms_chan.c", 408, "__f98AdvanceMSChannel",
					"left and right channel have different blocktype");
	ms->blockType = spectrum[0]->blockType;
	switch (ms->blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		naacMinFloat(thr[0]->threshold, thr[1]->threshold, threshold, ms->cb->longCb.numCb);
		__f98MapCbToSfb(&ms->adaptParam[PSY_LONG], threshold, sfbThreshold[0]);
		__f98MapCbToSfb(&ms->adaptParam[PSY_LONG], threshold, sfbThreshold[1]);
		for (i = 0; i < ms->psyParam[PSY_LONG].sfbParam->lines; i++) {
			mid[i] = (spectrum[0]->spectrum[i] + spectrum[1]->spectrum[i]) * 0.5f;
			side[i] = (spectrum[0]->spectrum[i] - spectrum[1]->spectrum[i]) * 0.5f;
		}
		break;
	case BLOCK_SHORT:
		for (window = 0; window < THR_SHORT_WINDOWS; window++) {
			naacMinFloat(thr[0]->shortThreshold[window], thr[1]->shortThreshold[window], threshold,
				     ms->cb->shortCb.numCb);
			__f98MapCbToSfb(&ms->adaptParam[PSY_SHORT], threshold,
					&sfbThreshold[0][window * THR_SFB_PER_WINDOW]);
			__f98MapCbToSfb(&ms->adaptParam[PSY_SHORT], threshold,
					&sfbThreshold[1][window * THR_SFB_PER_WINDOW]);
			for (i = 0; i < ms->psyParam[PSY_SHORT].sfbParam->lines; i++) {
				const SceInt32 line = window * MDCT_SHORT_LENGTH + i;

				mid[line] = (spectrum[0]->spectrum[line] + spectrum[1]->spectrum[line]) * 0.5f;
				side[line] = (spectrum[0]->spectrum[line] - spectrum[1]->spectrum[line]) * 0.5f;
			}
		}
		break;
	}
	ms->midBlockType = ms->blockType;
	ms->sideBlockType = ms->blockType;
	__f98RecalcCodChannel(cod, &values[0], ms->midBlockType, mid, sfbThreshold[0]);
	__f98RecalcCodChannel(cod, &values[1], ms->sideBlockType, side, sfbThreshold[1]);
	return 0;
}
