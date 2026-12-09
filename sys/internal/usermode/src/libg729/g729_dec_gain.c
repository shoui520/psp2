#include "g729_internal.h"

G729_VFP void g729DecGain(uint32_t index, const float *code, int32_t lSubfr, int32_t bfi,
                          float *gainPit, float *gainCod, int32_t rateFlag, float *prevPitchGain,
                          int32_t prevBfiCount, int32_t voicedFlag, G729DecoderCoreState *core,
                          float lastPitchGain, float lastCodeGain)
{
	float gcode0;

	if (bfi != 0) {
		if (rateFlag == 2) {
			if (prevBfiCount <= 1) {
				*gainPit = (voicedFlag != 0) ? 1.0f : 0.95f;
				*gainCod = lastCodeGain;
			} else {
				*gainPit = *prevPitchGain * lastPitchGain;
				*gainCod = *prevPitchGain * lastCodeGain;
				if (voicedFlag != 0) {
					if (prevBfiCount > 10)
						*prevPitchGain *= 0.995f;
				} else {
					*prevPitchGain *= 0.98f;
				}
			}
		} else {
			float gp = *gainPit * 0.9f;
			if (gp > 0.9f)
				gp = 0.9f;
			*gainPit = gp;
			*gainCod *= 0.98f;
		}
		g729GainUpdateErasure(core->pastQuaEnergy);
	} else {
		int32_t mapIndexA = g_g729GainMap1[index >> 4];
		int32_t mapIndexB = g_g729GainMap2[index & 0xFU];
		*gainPit = g_g729GainCodebookB[mapIndexB][0] + g_g729GainCodebookA[mapIndexA][0];
		g729GainPredict(core->pastQuaEnergy, code, lSubfr, &gcode0);
		float gFactor = g_g729GainCodebookB[mapIndexB][1] + g_g729GainCodebookA[mapIndexA][1];
		*gainCod = gFactor * gcode0;
		g729GainUpdate(core->pastQuaEnergy, gFactor);
	}
}

void g729DecGain64k(uint32_t index, const float *code, int32_t lSubfr, int32_t bfi,
                    float *gainPit, float *gainCod, G729DecoderCoreState *core)
{
	float gcode0;

	if (bfi != 0) {
		float gp = *gainPit * 0.9f;
		if (gp > 0.9f)
			gp = 0.9f;
		*gainPit = gp;
		*gainCod *= 0.98f;
		g729GainUpdateErasure(core->pastQuaEnergy);
	} else {
		int32_t mapIndexA = g_g729GainMap1_6k[index >> 3];
		int32_t mapIndexB = g_g729GainMap2_6k[index & 7U];
		*gainPit = g_g729GainCodebookB6k[mapIndexB][0] + g_g729GainCodebookA6k[mapIndexA][0];
		g729GainPredict(core->pastQuaEnergy, code, lSubfr, &gcode0);
		float gFactor = g_g729GainCodebookB6k[mapIndexB][1] + g_g729GainCodebookA6k[mapIndexA][1];
		*gainCod = gFactor * gcode0;
		if (gFactor < 0.2f)
			gFactor = 0.2f;
		g729GainUpdate(core->pastQuaEnergy, gFactor);
	}
}
