#include "g729_internal.h"

__attribute__((noinline))
void g729InitPostFilterShort(G729DecoderCoreState *core)
{
	core->shortRes2Ptr = &core->shortRes2Buf[G729_PITCH_MAX];
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		core->shortMemSynPst[i] = 0.0f;
	for (int32_t i = 0; i < 183; i++)
		core->shortRes2Buf[i] = 0.0f;
	core->shortPastGain = 1.0f;
}

__attribute__((noinline))
void g729PostFilterShort(float *synthIn, const float *lpc, const int32_t *pitchDelays, G729DecoderCoreState *core)
{
	float synthOut[G729_FRAME_LEN];
	float resPst[G729_SUBFRAME_LEN];
	float impResp[22];
	float apNum[G729_LPC_ORDER + 1];
	float apDen[G729_LPC_ORDER + 1];
	float *res2 = core->shortRes2Ptr;
	const float *lpcCur = lpc;

	for (int32_t sf = 0; sf < 2; sf++) {
		float *synthSubfr = &synthIn[sf * G729_SUBFRAME_LEN];
		float *outSubfr = &synthOut[sf * G729_SUBFRAME_LEN];
		int32_t lagCenter = pitchDelays[sf];
		int32_t lagMax = lagCenter + 3;
		int32_t lagMin;

		if (lagMax > G729_PITCH_MAX) {
			lagMax = G729_PITCH_MAX;
			lagMin = lagMax - 6;
		} else {
			lagMin = lagCenter - 3;
		}

		g729WeightAz(lpcCur, 0.55f, G729_LPC_ORDER, apNum);
		g729WeightAz(lpcCur, 0.7f, G729_LPC_ORDER, apDen);
		g729Residu40(G729_LPC_ORDER, apNum, synthSubfr, res2);

		float maxCorr = -1.0e38f;
		int32_t bestLag = lagMax;
		if (lagMin <= lagMax) {
			for (int32_t lag = lagMin; lag <= lagMax; lag++) {
				float corr = 0.0f;
				const float *cand = &res2[-lag];
				for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
					corr += res2[i] * cand[i];
				if (corr > maxCorr) {
					maxCorr = corr;
					bestLag = lag;
				}
			}
			if (maxCorr < 0.0f)
				maxCorr = 0.0f;
		} else {
			maxCorr = 0.0f;
		}

		float curEner = 0.5f;
		float delEner = 0.5f;
		const float *bestCand = &res2[-bestLag];
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
			curEner += res2[i] * res2[i];
			delEner += bestCand[i] * bestCand[i];
		}

		if ((curEner * delEner) * 0.5f <= maxCorr * maxCorr) {
			float gainDel;
			float gainCur;
			if (maxCorr > delEner) {
				gainDel = 0.33333334f;
				gainCur = 0.6666667f;
			} else {
				float halfCorr = maxCorr * 0.5f;
				gainDel = halfCorr / (delEner + halfCorr);
				gainCur = 1.0f - gainDel;
			}
			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
				resPst[i] = gainCur * res2[i] + gainDel * bestCand[i];
		} else {
			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
				resPst[i] = res2[i];
		}

		float zeroMem[G729_LPC_ORDER];
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			zeroMem[i] = 0.0f;
		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			impResp[i] = apNum[i];
		for (int32_t i = G729_LPC_ORDER + 1; i < 22; i++)
			impResp[i] = 0.0f;
		g729SynFilt(G729_LPC_ORDER, apDen, impResp, impResp, 22, zeroMem, 0);

		float rh0 = 0.0f;
		for (int32_t i = 0; i < 22; i++)
			rh0 += impResp[i] * impResp[i];
		float rh1 = 0.0f;
		for (int32_t i = 0; i < 21; i++)
			rh1 += impResp[i] * impResp[i + 1];

		float tiltMu = (rh1 > 0.0f) ? ((rh1 * 0.8f) / rh0) : 0.0f;
		float lastRes = resPst[G729_SUBFRAME_LEN - 1];
		for (int32_t i = G729_SUBFRAME_LEN - 1; i > 0; i--)
			resPst[i] -= tiltMu * resPst[i - 1];
		resPst[0] -= tiltMu * core->shortMemPre;
		core->shortMemPre = lastRes;

		g729SynFilt(G729_LPC_ORDER, apDen, resPst, outSubfr, G729_SUBFRAME_LEN, core->shortMemSynPst, 0);
		for (int32_t i = 0; i < G729_LPC_ORDER; i++)
			core->shortMemSynPst[i] = outSubfr[30 + i];

		float inEner = 0.0f;
		float outEner = 0.0f;
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
			inEner += synthSubfr[i] * synthSubfr[i];
			outEner += outSubfr[i] * outSubfr[i];
		}

		if (outEner == 0.0f) {
			core->shortPastGain = 0.0f;
		} else {
			float targetGain = (inEner == 0.0f) ? 0.0f : (__builtin_sqrtf(inEner / outEner) * 0.100000024f);
			float gain = core->shortPastGain;
			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
				gain = gain * 0.9f + targetGain;
				outSubfr[i] *= gain;
			}
			core->shortPastGain = gain;
		}

		for (int32_t i = 0; i < G729_PITCH_MAX; i++)
			core->shortRes2Buf[i] = core->shortRes2Buf[i + G729_SUBFRAME_LEN];
		lpcCur += G729_LPC_ORDER + 1;
	}

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		synthIn[-G729_LPC_ORDER + i] = synthIn[70 + i];
	for (int32_t i = 0; i < G729_FRAME_LEN; i++)
		synthIn[i] = synthOut[i];
}
