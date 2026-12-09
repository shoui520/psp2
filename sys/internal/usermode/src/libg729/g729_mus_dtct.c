#include "g729_internal.h"

G729_VFP void g729MusDetect(int32_t rate, float rZero, const float *rc, const int32_t *lags,
                            const float *pgains, int32_t prevVad, int32_t frmCount,
                            int32_t prevPrevVad, int32_t *vad, float frmEn,
                            G729CoderState *coder)
{
	float specDiff = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER; i++) {
		float delta = coder->musMeanRc[i] - rc[i];
		specDiff += delta * delta;
	}

	float predGain = (1.0f - rc[0] * rc[0]) * (1.0f - rc[1] * rc[1])
	               * (1.0f - rc[2] * rc[2]) * (1.0f - rc[3] * rc[3]);
	float resEner = 10.0f * g729Log10f(predGain * (rZero * 0.004166667f) + 1.175495e-38f);

	if (*vad == 0) {
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			coder->musMeanRc[i] = coder->musMeanRc[i] * 0.9f + rc[i] * 0.1f;
		coder->musMeanResEner = coder->musMeanResEner * 0.9f + resEner * 0.1f;
	}

	float pgThresh = (rate != 0) ? 0.63f : 0.73f;
	float avgPg = (pgains[0] + pgains[1] + pgains[2] + pgains[3] + pgains[4]) * 0.040000003f;
	coder->musMeanPg = coder->musMeanPg * 0.8f + avgPg;

	float meanLag = (float)(lags[0] + lags[1] + lags[2] + lags[3] + lags[4]) * 0.2f;
	float lagVar = 0.0f;
	for (int32_t i = 0; i < 5; i++) {
		float d = (float)lags[i] - meanLag;
		lagVar += d * d;
	}
	int32_t pitchStable = (__builtin_sqrtf(lagVar * 0.25f) < 1.3f && coder->musMeanPg > 0.45f) ? 1 : 0;
	int32_t pichFlag = ((pitchStable != 0 || coder->musMeanPg > pgThresh) && prevPrevVad != 0)
	                 || (coder->musMeanPg > pgThresh);

	if (rc[1] <= 0.45f && rc[1] >= 0.0f && coder->musMeanPg < 0.5f)
		coder->musCountLowRc++;
	else
		coder->musCountLowRc = 0;

	if (prevVad == 1 && *vad == 1)
		coder->musCountPich++;

	if ((frmCount & 63) == 0) {
		if (frmCount == 64)
			coder->musMeanPich = (float)coder->musCountPich;
		else
			coder->musMeanPich = coder->musMeanPich * 0.9f + (float)coder->musCountPich * 0.1f;
	}

	if (coder->musCountPich != 0) {
		coder->musCountPichZero = 0;
	} else {
		coder->musCountPichZero++;
		if (coder->musCountPichZero > 500)
			coder->musMeanPich = 0.0f;
	}
	if (coder->musCountLowRc > 150)
		coder->musMeanPich = 0.0f;
	if ((frmCount & 63) == 0)
		coder->musCountPich = 0;

	if (pichFlag != 0)
		coder->musCountConsec++;

	if ((frmCount & 63) == 0) {
		if (frmCount == 64) {
			coder->musMeanConsec = (float)coder->musCountConsec;
		} else if (coder->musCountConsec > 25) {
			coder->musMeanConsec = coder->musMeanConsec * 0.98f + (float)coder->musCountConsec * 0.02f;
		} else if (coder->musCountConsec > 20) {
			coder->musMeanConsec = coder->musMeanConsec * 0.95f + (float)coder->musCountConsec * 0.05f;
		} else {
			coder->musMeanConsec = coder->musMeanConsec * 0.9f + (float)coder->musCountConsec * 0.1f;
		}
	}

	if (coder->musCountConsec != 0) {
		coder->musCountConsecZero = 0;
	} else {
		coder->musCountConsecZero++;
		if (coder->musCountConsecZero > 100)
			coder->musMeanConsec = 0.0f;
	}
	if (coder->musCountLowRc > 150)
		coder->musMeanConsec = 0.0f;
	if ((frmCount & 63) == 0)
		coder->musCountConsec = 0;

	if (rate == 2) {
		int32_t lowPitchCond = (frmCount <= 63) ? 1 : ((coder->musMeanPich >= 5.0f) ? 1 : 0);
		if ((specDiff > 0.15f && (resEner - coder->musMeanResEner) > 4.0f && frmEn > 50.0f)
		 || ((specDiff > 0.38f || (resEner - coder->musMeanResEner) > 4.0f) && frmEn > 50.0f)
		 || ((coder->musMeanConsec >= 10.0f || lowPitchCond != 0) && frmEn > 7.0f)) {
			*vad = 1;
		}
	}
}

void g729PwfGamma(float *gammaNum, float *gammaDen, int32_t isBwd)
{
	float val = (isBwd != 0) ? 0.98f : 0.9f;
	gammaNum[0] = val;
	gammaNum[1] = val;
	gammaDen[0] = 0.4f;
	gammaDen[1] = 0.4f;
}
