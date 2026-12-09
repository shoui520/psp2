#include "g729_internal.h"

void g729VadInit(G729CoderState *coder)
{
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		coder->vad.meanLsf[i] = 0.0f;
	coder->vad.minE = 1e38f;
	coder->vad.meanEInit = 0.0f;
	coder->vad.meanE = 0.0f;
	coder->vad.meanEl = 0.0f;
	coder->vad.meanZc = 0.0f;
	coder->vad.countSil = 0;
	coder->vad.countUpdate = 0;
	coder->vad.countExt = 0;
	coder->vad.flag = 1;
	coder->vad.lessCount = 0;
}

G729_VFP void g729Vad(float *lsf, const float *rAuto, const float *sigpp, int32_t frmCount,
                      int32_t prevMarker, int32_t pprevMarker, int32_t *marker,
                      float *energyDb, G729CoderState *coder, float rcFirst)
{
	float fullEner = 10.0f * g729Log10f(rAuto[0] * 0.004166667f + 1.175495e-38f);
	*energyDb = fullEner;

	float lowAcc = 0.0f;
	for (int32_t i = 1; i < 13; i++)
		lowAcc += rAuto[i] * g_g729LbfCorr[i];
	float lowLin = 2.0f * lowAcc + rAuto[0] * g_g729LbfCorr[0];
	if (lowLin < 0.0f)
		lowLin = 0.0f;
	float lowEner = 10.0f * g729Log10f(lowLin * 0.004166667f + 1.175495e-38f);

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsf[i] *= 0.15915494f;

	float specDist = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER; i++) {
		float delta = lsf[i] - coder->vad.meanLsf[i];
		specDist += delta * delta;
	}

	float zcCount = 0.0f;
	for (int32_t i = 121; i <= 200; i++) {
		if (sigpp[i] * sigpp[i - 1] < 0.0f)
			zcCount += 1.0f;
	}
	float zcRate = zcCount * 0.0125f;

	if (frmCount <= 128) {
		if (fullEner < coder->vad.minE) {
			coder->vad.minE = fullEner;
			coder->vad.prevMin = fullEner;
		}
		if ((frmCount & 7) == 0) {
			coder->vad.minBuf[(frmCount >> 3) - 1] = coder->vad.minE;
			coder->vad.minE = 1.0e38f;
			float minVal = coder->vad.minBuf[0];
			for (int32_t i = 1; i < 15; i++) {
				if (coder->vad.minBuf[i] < minVal)
					minVal = coder->vad.minBuf[i];
			}
			coder->vad.prevMin = minVal;
		}
	} else {
		int32_t mod8 = frmCount & 7;
		if (mod8 == 0) {
			float minVal = coder->vad.minBuf[0];
			for (int32_t i = 1; i < 15; i++) {
				if (coder->vad.minBuf[i] < minVal)
					minVal = coder->vad.minBuf[i];
			}
			coder->vad.prevMin = minVal;
		} else if (mod8 == 1) {
			coder->vad.minE = coder->vad.prevMin;
			coder->vad.nextMin = 1.0e38f;
		}
		if (fullEner < coder->vad.minE)
			coder->vad.minE = fullEner;
		if (fullEner < coder->vad.nextMin)
			coder->vad.nextMin = fullEner;
		if (mod8 == 0) {
			for (int32_t i = 0; i < 15; i++)
				coder->vad.minBuf[i] = coder->vad.minBuf[i + 1];
			coder->vad.minBuf[15] = coder->vad.nextMin;
			float minVal = coder->vad.minBuf[0];
			for (int32_t i = 1; i < 16; i++) {
				if (coder->vad.minBuf[i] < minVal)
					minVal = coder->vad.minBuf[i];
			}
			coder->vad.prevMin = minVal;
		}
	}

	if (frmCount <= 32) {
		if (fullEner < 21.0f) {
			coder->vad.lessCount++;
			*marker = 0;
		} else {
			*marker = 1;
			float weightPrev = (float)(frmCount - coder->vad.lessCount - 1);
			float invCount = 1.0f / (float)(frmCount - coder->vad.lessCount);
			coder->vad.meanEInit = (fullEner + weightPrev * coder->vad.meanEInit) * invCount;
			coder->vad.meanZc = (zcRate + weightPrev * coder->vad.meanZc) * invCount;
			for (int32_t i = 0; i < G729_LPC_ORDER; i++)
				coder->vad.meanLsf[i] = (lsf[i] + weightPrev * coder->vad.meanLsf[i]) * invCount;
		}
		if (frmCount != 32) {
			coder->vad.prevEnergy = fullEner;
			return;
		}
		coder->vad.meanE = coder->vad.meanEInit - 10.0f;
		coder->vad.meanEl = coder->vad.meanEInit - 12.0f;
	}

	float dZc = coder->vad.meanZc - zcRate;
	float dEf = coder->vad.meanE - fullEner;
	float dEl = coder->vad.meanEl - lowEner;

	if (fullEner >= 21.0f) {
		int32_t active = (specDist > dZc * 0.00175f + 0.00085f)
		              || (specDist > dZc * -0.004545455f + 0.001159091f)
		              || (dEf < dZc * -25.0f - 5.0f)
		              || (dEf < dZc * 20.0f - 6.0f)
		              || (dEf < -4.7f)
		              || (dEf < specDist * 8800.0f - 12.2f)
		              || (specDist > 0.0009f)
		              || (dEf < dZc * 25.0f - 7.0f)
		              || (dEf < dZc * -29.09091f - 4.8182f)
		              || (dEf < -5.3f)
		              || (dEl < specDist * 14000.0f - 15.5f)
		              || (dEl > dEf * 0.928571f + 1.14285f)
		              || (dEl < dEf * -1.5f - 9.0f)
		              || (dEl < dEf * 0.714285f - 2.142857f);
		*marker = active ? 1 : 0;
	} else {
		*marker = 0;
	}

	coder->vad.prevMarker = 0;
	if (prevMarker != 0 && *marker == 0 && fullEner > coder->vad.meanE + 2.0f && fullEner > 21.0f) {
		*marker = 1;
		coder->vad.prevMarker = 1;
	}

	if (coder->vad.flag == 1) {
		if (pprevMarker == 1 && prevMarker == 1 && *marker == 0 && g729Fabsf(coder->vad.prevEnergy - fullEner) <= 3.0f) {
			coder->vad.countExt++;
			*marker = 1;
			coder->vad.prevMarker = 1;
			if (coder->vad.countExt <= 4) {
				coder->vad.flag = 1;
			} else {
				coder->vad.countExt = 0;
				coder->vad.flag = 0;
			}
		}
	} else {
		coder->vad.flag = 1;
	}

	if (*marker == 0)
		coder->vad.countSil++;

	if (*marker == 1 && coder->vad.countSil > 10 && (fullEner - coder->vad.prevEnergy) <= 3.0f) {
		*marker = 0;
		coder->vad.countSil = 0;
	}
	if (*marker == 1)
		coder->vad.countSil = 0;

	if (fullEner < coder->vad.meanE + 3.0f && frmCount > 128 && coder->vad.prevMarker == 0 && rcFirst < 0.6f)
		*marker = 0;

	if (fullEner < coder->vad.meanE + 3.0f && rcFirst < 0.75f && specDist < 0.002532959f) {
		coder->vad.countUpdate++;
		float cLsf;
		float cE;
		float cZc;
		if (coder->vad.countUpdate < 20) {
			cE = 0.75f;
			cLsf = 0.6f;
			cZc = 0.8f;
		} else if (coder->vad.countUpdate < 30) {
			cE = 0.95f;
			cLsf = 0.65f;
			cZc = 0.92f;
		} else if (coder->vad.countUpdate < 40) {
			cE = 0.97f;
			cLsf = 0.7f;
			cZc = 0.94f;
		} else if (coder->vad.countUpdate < 50) {
			cE = 0.99f;
			cLsf = 0.75f;
			cZc = 0.96f;
		} else if (coder->vad.countUpdate < 60) {
			cE = 0.995f;
			cLsf = 0.75f;
			cZc = 0.99f;
		} else {
			cE = 0.995f;
			cLsf = 0.75f;
			cZc = 0.998f;
		}

		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			coder->vad.meanLsf[i] = cLsf * coder->vad.meanLsf[i] + (1.0f - cLsf) * lsf[i];
		coder->vad.meanE = cE * coder->vad.meanE + (1.0f - cE) * fullEner;
		coder->vad.meanEl = cE * coder->vad.meanEl + (1.0f - cE) * lowEner;
		coder->vad.meanZc = cZc * coder->vad.meanZc + (1.0f - cZc) * zcRate;
	}

	if ((frmCount > 128 && coder->vad.minE > coder->vad.meanE && specDist < 0.002532959f)
	 || (coder->vad.minE + 10.0f < coder->vad.meanE)) {
		coder->vad.meanE = coder->vad.minE;
		coder->vad.countUpdate = 0;
	}

	coder->vad.prevEnergy = fullEner;
}
