/* cod_chan.c: per-channel sfb energies and allowed distortion for the quantizer */
#include "naac_front.h"

SceInt32 __f98CreateCodChannel(CodChannel *cod, PsyConfig *config)
{
	cod->psyParam = __f98GetPsyBlockParam(config);
	if (cod->psyParam == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/cod_chan.c", 42, "__f98CreateCodChannel",
					"GetPsyBlockParam() failed");
	cod->adaptParam = __f98GetAdaptBlockParam(config);
	if (cod->adaptParam == NULL)
		return __f98ReportError("../../aacEnc/core/psych/enc/aac/cod_chan.c", 47, "__f98CreateCodChannel",
					"GetAdaptBlockParam() failed");
	return 0;
}

SceInt32 __f98CalcCodChannel(const CodChannel *cod, ShortSfbValues *values, SceInt32 blockType, float *spectrum,
			     const float *threshold)
{
	int window;

	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		__f98ClearSpectrum(spectrum, cod->psyParam[PSY_LONG].bandwidthLine, cod->psyParam[PSY_LONG].sfbParam->lines);
		__f98CalcSfbEnergy(spectrum, cod->adaptParam[PSY_LONG].sfbCount, cod->psyParam[PSY_LONG].sfbParam->width,
				   values->energy[0]);
		__f98CalcSfbDistortion(cod->adaptParam[PSY_LONG].sfbCount, values->energy[0], threshold,
				       values->distortion[0]);
		break;
	case BLOCK_SHORT:
		for (window = 0; window < THR_SHORT_WINDOWS; window++) {
			float *windowSpectrum = spectrum + window * MDCT_SHORT_LENGTH;

			__f98ClearSpectrum(windowSpectrum, cod->psyParam[PSY_SHORT].bandwidthLine, cod->psyParam[PSY_SHORT].sfbParam->lines);
			__f98CalcSfbEnergy(windowSpectrum, cod->adaptParam[PSY_SHORT].sfbCount,
					   cod->psyParam[PSY_SHORT].sfbParam->width, values->energy[window]);
			__f98CalcSfbDistortion(cod->adaptParam[PSY_SHORT].sfbCount, values->energy[window],
					       threshold + window * THR_SFB_PER_WINDOW, values->distortion[window]);
		}
		break;
	default:
		return 0;
	}
	return 0;
}

SceInt32 __f98RecalcCodChannel(const CodChannel *cod, ShortSfbValues *values, SceInt32 blockType, float *spectrum,
			     const float *threshold)
{
	int window;

	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		__f98CalcSfbEnergy(spectrum, cod->adaptParam[PSY_LONG].sfbCount, cod->psyParam[PSY_LONG].sfbParam->width,
				   values->energy[0]);
		__f98CalcSfbDistortion(cod->adaptParam[PSY_LONG].sfbCount, values->energy[0], threshold,
				       values->distortion[0]);
		break;
	case BLOCK_SHORT:
		for (window = 0; window < THR_SHORT_WINDOWS; window++) {
			float *windowSpectrum = spectrum + window * MDCT_SHORT_LENGTH;

			__f98ClearSpectrum(windowSpectrum, cod->psyParam[PSY_SHORT].bandwidthLine, cod->psyParam[PSY_SHORT].sfbParam->lines);
			__f98CalcSfbEnergy(windowSpectrum, cod->adaptParam[PSY_SHORT].sfbCount,
					   cod->psyParam[PSY_SHORT].sfbParam->width, values->energy[window]);
			__f98CalcSfbDistortion(cod->adaptParam[PSY_SHORT].sfbCount, values->energy[window],
					       threshold + window * THR_SFB_PER_WINDOW, values->distortion[window]);
		}
		break;
	default:
		return 0;
	}
	return 0;
}
