/* psyparam.c: the psychoacoustic parameters for a block type, bit rate and sample rate */
#include "naac_front.h"

int __f98CreatePsyParam(void *psych, PsyParam *param, SceInt32 blockLength, SceInt32 frameLength,
			SceUInt32 bitRate, SceInt32 mode, SceInt32 blockType, SceInt32 noMaxSfb, float sampleRate,
			float reserved)
{
	float lines, sfbLines;

	param->sampleRate = sampleRate;
	param->bitRate = bitRate;
	param->lines = blockLength >> 1;
	param->sfbParam = getSfbParam(blockType, frameLength, sampleRate);
	selectPsyTuning(&param->tuning, blockType, bitRate, noMaxSfb);
	selectThrParam(&param->thrParam, blockType, bitRate, mode, sampleRate, reserved);
	if (param->sfbParam == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/common/psyparam.c", 81, "__f98CreatePsyParam",
					"error initializing sfbParam");

	lines = (float)param->lines;
	sfbLines = (float)param->sfbParam->lines;
	param->lastLine = (SceInt32)((float)param->sfbParam->lastLine * (lines / sfbLines) + 0.5f);
	param->bandwidthLine = (SceInt32)(sfbLines * (param->thrParam.bandwidth + param->thrParam.bandwidth) /
					  param->sampleRate);
	param->line1500Hz = (SceInt32)(1500.0 / (sampleRate * 0.5) * lines + 0.5);
	param->lowLine = (SceInt32)(lines * (param->tuning.lowFrequency / (sampleRate * 0.5)) + 0.5);
	if (param->lowLine > param->lastLine)
		param->lowLine = param->lastLine;
	param->highLine = (SceInt32)(lines * (param->tuning.highFrequency / (sampleRate * 0.5)) + 0.5);
	if (param->highLine > param->lastLine)
		param->highLine = param->lastLine;
	return 0;
}
