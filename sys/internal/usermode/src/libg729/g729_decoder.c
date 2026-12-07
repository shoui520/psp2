#include "g729_internal.h"

int32_t g729DecExec(const uint8_t *bitstreamIn, int16_t *pcmOut, G729DecoderContext *ctx)
{
	uint32_t rate = ctx->activeBitLen;
	int32_t bfi = (int32_t)ctx->activeBfi;
	int32_t sfVoic;
	int32_t mStat;
	int32_t mRate;
	int32_t t0First[2];
	float azDec[62];
	float pstOut[G729_FRAME_LEN];
	int32_t maxOrder;

	ctx->core.cngCommon.internalError = 0;
	if (g729Bits2PrmLd8c((uint8_t *)bitstreamIn, ctx->core.parm, rate, &bfi, &ctx->core.cngCommon) != 0)
		return -1;

	ctx->activeBfi = (uint32_t)bfi;
	if (rate == G729_BITS_8000) {
		ctx->core.parm[5] = g729CheckParityPitch(ctx->core.parm[4], ctx->core.parm[5]);
	} else if (rate == G729_BITS_11800) {
		if (ctx->core.parm[2] != 0) {
			int32_t pitch = ctx->core.parm[3];
			int32_t parity = ctx->core.parm[4] + ((pitch >> 1) & 1);
			ctx->core.parm[4] = parity;
			ctx->core.parm[4] = g729CheckParityPitch(pitch, parity);
		} else {
			int32_t pitch = ctx->core.parm[5];
			int32_t parity = ctx->core.parm[6] + ((pitch >> 1) & 1);
			ctx->core.parm[6] = parity;
			ctx->core.parm[6] = g729CheckParityPitch(pitch, parity);
		}
	}

	ctx->core.parm[0] = bfi;
	if (bfi == 1)
		rate = ((uint32_t)ctx->core.lastRate <= 0x3FU) ? 0U : (uint32_t)ctx->core.lastRate;

	g729DecodLd8c(ctx->core.parm, ctx->core.voicing, ctx->core.synthHist, azDec, t0First,
	              &ctx->core.bwdDominant, &mStat, &mRate, &ctx->core);
	if (ctx->core.lastOrder != mStat) {
		g729PostFilterInit(&ctx->core);
		g729InitPostFilterShort(&ctx->core);
	}

	if (rate == G729_BITS_11800) {
		if (ctx->core.parm[2] == 1 && ctx->core.bwdDominant == 1) {
			ctx->core.gammaHarm -= 0.0125f;
			if (ctx->core.gammaHarm < 0.0f)
				ctx->core.gammaHarm = 0.0f;
			ctx->core.gammaDen -= 0.035f;
			if (ctx->core.gammaDen < 0.0f)
				ctx->core.gammaDen = 0.0f;
			ctx->core.gammaNum -= 0.0325f;
			if (ctx->core.gammaNum < 0.0f)
				ctx->core.gammaNum = 0.0f;
		} else {
			ctx->core.gammaHarm += 0.0125f;
			if (ctx->core.gammaHarm > 0.25f)
				ctx->core.gammaHarm = 0.25f;
			ctx->core.gammaDen += 0.035f;
			if (ctx->core.gammaDen > 0.7f)
				ctx->core.gammaDen = 0.7f;
			ctx->core.gammaNum += 0.0325f;
			if (ctx->core.gammaNum > 0.65f)
				ctx->core.gammaNum = 0.65f;
		}
		maxOrder = 32;
	} else {
		ctx->core.gammaDen = 0.7f;
		ctx->core.gammaNum = 0.55f;
		ctx->core.gammaHarm = 0.5f;
		maxOrder = 20;
	}

	for (int32_t i = 0; i < G729_FRAME_LEN; i++)
		pstOut[i] = ctx->core.synthFrame[i];

	if (mStat == G729_LPC_ORDER) {
		g729PostFilterShort(ctx->core.synthFrame, azDec, t0First, &ctx->core);
	} else {
		ctx->core.voicing = 0;
		g729PostFilter(t0First[0], &ctx->core.synthFrame[0], &azDec[0], &pstOut[0],
		               &sfVoic, maxOrder, mStat, mRate, &ctx->core,
		               ctx->core.gammaDen, ctx->core.gammaNum, ctx->core.gammaHarm);
		if (sfVoic != 0)
			ctx->core.voicing = sfVoic;
		g729PostFilter(t0First[0], &ctx->core.synthFrame[G729_SUBFRAME_LEN], &azDec[mStat + 1],
		               &pstOut[G729_SUBFRAME_LEN], &sfVoic, maxOrder, mStat, mRate, &ctx->core,
		               ctx->core.gammaDen, ctx->core.gammaNum, ctx->core.gammaHarm);
		if (sfVoic != 0)
			ctx->core.voicing = sfVoic;
	}

	g729PostProcess(pstOut, G729_FRAME_LEN, &ctx->core);
	ctx->core.lastOrder = mStat;
	ctx->core.lastRate = (int32_t)rate;

	for (int32_t i = 0; i < G729_FRAME_LEN; i++) {
		float sample = pstOut[i];
		sample = (sample < 0.0f) ? (sample - 0.5f) : (sample + 0.5f);
		if (sample > 32767.0f)
			sample = 32767.0f;
		if (sample < -32768.0f)
			sample = -32768.0f;
		pcmOut[i] = (int16_t)(int32_t)sample;
	}

	return (ctx->core.cngCommon.internalError != 0) ? -1 : 0;
}

__attribute__((noinline))
void g729PostFilterInit(G729DecoderCoreState *core)
{
	for (int32_t i = 0; i < 152; i++)
		core->pfRes2Buf[i] = 0.0f;
	core->pfRes2Ptr = core->pfRes2Cur;
	for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
		core->pfMemSynPst[i] = 0.0f;
	core->pfMemSynPstLast = &core->pfMemSynPst[G729_LPC_ORDER_BWD - 1];
	core->pfMemZero = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
		core->pfMemSigIn[i] = 0.0f;
	core->pfPastGain = 1.0f;
	core->voicing = 60;
	core->gammaDen = 0.7f;
	core->gammaNum = 0.65f;
	core->gammaHarm = 0.25f;
}

__attribute__((noinline))
G729_VFP void g729PostFilter(int32_t pitchDelay, const float *synthIn, const float *lpc, float *synthOut, int32_t *voicing, int32_t maxOrder, int32_t order, int32_t rate, G729DecoderCoreState *core, float gammaDen, float gammaNum, float gammaHarm)
{
	float ap4[G729_LPC_ORDER_BWD + 1];
	float sigLtp[G729_SUBFRAME_LEN];
	float impResp[32];
	float delayedSig[7][G729_SUBFRAME_LEN + 1];
	float enerLow[7];
	float enerHigh[7];
	float *res2 = core->pfRes2Ptr;

	g729WeightAz(lpc, gammaDen, (uint32_t)order, ap4);
	g729WeightAz(lpc, gammaNum, (uint32_t)order, core->pfAp3);
	for (int32_t i = order + 1; i <= G729_LPC_ORDER_BWD; i++)
		core->pfAp3[i] = 0.0f;

	g729Residu40((uint32_t)order, core->pfAp3, synthIn, res2);

	int32_t useHarmonic = 0;
	const float *bestDelayed = NULL;
	float bestCorr = 0.0f;
	float bestEner = 0.0f;

	if (rate > 1) {
		float resEner = 0.0f;
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			resEner += res2[i] * res2[i];

		if (resEner >= 0.1f) {
			int32_t minLag = pitchDelay - 1;
			float maxCorr = -1.0e30f;
			int32_t bestOff = 0;
			for (int32_t off = 0; off < 3; off++) {
				const float *cand = &res2[-(minLag + off)];
				float corr = 0.0f;
				for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
					corr += res2[i] * cand[i];
				if (corr > maxCorr) {
					maxCorr = corr;
					bestOff = off;
				}
			}

			if (maxCorr > 0.0f) {
				int32_t intLag = minLag + bestOff;
				const float *intCand = &res2[-intLag];
				float intEner = 0.0f;
				for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
					intEner += intCand[i] * intCand[i];

				if (intEner >= 0.1f) {
					float maxCandEner = intEner;
					for (int32_t frac = 0; frac < 7; frac++) {
						const float *tap = g_g729TabHupS[frac];
						const float *srcBase = &res2[1 - intLag];
						for (int32_t n = 0; n <= G729_SUBFRAME_LEN; n++) {
							const float *src = &srcBase[n];
							delayedSig[frac][n] = src[0] * tap[0] + src[-1] * tap[1]
							                    + src[-2] * tap[2] + src[-3] * tap[3];
						}
						float midEner = 0.0f;
						for (int32_t n = 1; n < G729_SUBFRAME_LEN; n++)
							midEner += delayedSig[frac][n] * delayedSig[frac][n];
						float firstSample = delayedSig[frac][0];
						float lastSample = delayedSig[frac][G729_SUBFRAME_LEN];
						float eLow = midEner + firstSample * firstSample;
						float eHigh = midEner + lastSample * lastSample;
						enerLow[frac] = eLow;
						enerHigh[frac] = eHigh;
						if (g729Fabsf(firstSample) <= g729Fabsf(lastSample)) {
							if (maxCandEner < eHigh)
								maxCandEner = eHigh;
						} else {
							if (maxCandEner < eLow)
								maxCandEner = eLow;
						}
					}

					if (maxCandEner >= 0.1f) {
						bestCorr = maxCorr;
						bestEner = intEner;
						float bestCorrSq = bestCorr * bestCorr;
						int32_t bestFrac = 0;
						int32_t bestShift = 1;

						for (int32_t frac = 0; frac < 7; frac++) {
							float corrLow = 0.0f;
							for (int32_t n = 0; n < G729_SUBFRAME_LEN; n++)
								corrLow += res2[n] * delayedSig[frac][n];
							if (corrLow < 0.0f)
								corrLow = 0.0f;
							float corrLowSq = corrLow * corrLow;
							if (corrLowSq * bestEner > enerLow[frac] * bestCorrSq) {
								bestFrac = frac + 1;
								bestCorr = corrLow;
								bestCorrSq = corrLowSq;
								bestEner = enerLow[frac];
								bestShift = 0;
							}

							float corrHigh = 0.0f;
							for (int32_t n = 0; n < G729_SUBFRAME_LEN; n++)
								corrHigh += res2[n] * delayedSig[frac][n + 1];
							if (corrHigh < 0.0f)
								corrHigh = 0.0f;
							float corrHighSq = corrHigh * corrHigh;
							if (corrHighSq * bestEner > enerHigh[frac] * bestCorrSq) {
								bestFrac = frac + 1;
								bestCorr = corrHigh;
								bestCorrSq = corrHighSq;
								bestEner = enerHigh[frac];
								bestShift = 1;
							}
						}

						if (bestCorr != 0.0f && bestEner > 0.1f && (resEner * 0.5f) * bestEner <= bestCorrSq) {
							int32_t finalLag = intLag + 1 - bestShift;
							*voicing = finalLag;
							bestDelayed = &res2[-finalLag];

							if (bestFrac != 0) {
								const float *tapL = g_g729TabHupL[bestFrac - 1];
								const float *srcL = &res2[8 - finalLag];
								for (int32_t n = 0; n < G729_SUBFRAME_LEN; n++) {
									const float *p = &srcL[13 * n];
									sigLtp[n] = p[0] * tapL[0] + p[-1] * tapL[1]
									          + p[-2] * tapL[2] + p[-3] * tapL[3];
								}
								float longCorr = 0.0f;
								float longEner = 0.0f;
								for (int32_t n = 0; n < G729_SUBFRAME_LEN; n++) {
									longCorr += res2[n] * sigLtp[n];
									longEner += sigLtp[n] * sigLtp[n];
								}
								if (longEner != 0.0f) {
									if (longCorr < 0.0f)
										longCorr = 0.0f;
									if ((longCorr * longCorr) * bestEner > (bestCorr * bestCorr) * longEner) {
										bestEner = longEner;
										bestCorr = longCorr;
										bestDelayed = sigLtp;
									} else {
										bestDelayed = &delayedSig[bestFrac - 1][bestShift];
									}
								} else {
									bestDelayed = &delayedSig[bestFrac - 1][bestShift];
								}
							}
							useHarmonic = 1;
						}
					}
				}
			}
		}
	}

	if (useHarmonic != 0) {
		float gainMain;
		float gainDelayed;
		if (bestEner > bestCorr) {
			gainMain = bestEner / (bestEner + bestCorr * gammaHarm);
			gainDelayed = 1.0f - gainMain;
		} else if (gammaHarm == 0.5f) {
			gainMain = 0.6666667f;
			gainDelayed = 0.3333333f;
		} else {
			gainMain = 1.0f / (gammaHarm + 1.0f);
			gainDelayed = 1.0f - gainMain;
		}
		for (int32_t n = 0; n < G729_SUBFRAME_LEN; n++)
			sigLtp[n] = res2[n] * gainMain + bestDelayed[n] * gainDelayed;
	} else {
		*voicing = 0;
		for (int32_t n = 0; n < G729_SUBFRAME_LEN; n++)
			sigLtp[n] = res2[n];
	}

	float savedMemLast = *core->pfMemSynPstLast;
	g729SynFilt((uint32_t)order, ap4, core->pfAp3, impResp, (uint32_t)maxOrder, core->pfMemSigIn, 0);

	float impEner = 0.0f;
	for (int32_t i = 0; i < maxOrder; i += 2)
		impEner += impResp[i] * impResp[i];
	float impCorr = 0.0f;
	for (int32_t i = 0; i < maxOrder - 1; i++)
		impCorr += impResp[i] * impResp[i + 1];

	float kTilt = 0.0f;
	if (impEner != 0.0f && impEner >= g729Fabsf(impCorr))
		kTilt = -impCorr / impEner;

	float impAbsSum = 0.0f;
	for (int32_t i = 0; i < maxOrder; i++)
		impAbsSum += g729Fabsf(impResp[i]);
	if (impAbsSum > 1.0f) {
		float invGain = 1.0f / impAbsSum;
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			sigLtp[i] *= invGain;
	}

	g729SynFilt((uint32_t)order, ap4, sigLtp, sigLtp, G729_SUBFRAME_LEN,
	            &core->pfMemSynPst[G729_LPC_ORDER_BWD - order], 0);
	for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
		core->pfMemSynPst[i] = sigLtp[10 + i];

	float tiltCoeff = kTilt * ((kTilt <= 0.0f) ? 0.9f : 0.2f);
	float tiltNorm = 1.0f / (1.0f - g729Fabsf(tiltCoeff));
	float prevSample = savedMemLast;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
		float cur = sigLtp[i];
		synthOut[i] = (cur + prevSample * tiltCoeff) * tiltNorm;
		prevSample = cur;
	}

	float inAbs = 0.0f;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		inAbs += g729Fabsf(synthIn[i]);

	if (inAbs == 0.0f) {
		float curGain = core->pfPastGain;
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
			curGain *= 0.9875f;
			synthOut[i] *= curGain;
		}
		core->pfPastGain = curGain;
	} else {
		float outAbs = 0.0f;
		for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
			outAbs += g729Fabsf(synthOut[i]);
		if (outAbs == 0.0f) {
			core->pfPastGain = 0.0f;
		} else {
			float gainTarget = (inAbs / outAbs) * 0.012499988f;
			float curGain = core->pfPastGain;
			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++) {
				curGain = curGain * 0.9875f + gainTarget;
				synthOut[i] *= curGain;
			}
			core->pfPastGain = curGain;
		}
	}

	for (int32_t i = 0; i < 152; i++)
		core->pfRes2Buf[i] = core->pfRes2Buf[i + G729_SUBFRAME_LEN];
}

int32_t g729DecGetWorkSize(void)
{
	return (int32_t)sizeof(G729DecoderContext);
}

int32_t g729DecOpen(const G729DecParam *param, G729DecoderContext *ctx)
{
	(void)param;
	ctx->core.lspOld[0] = 0.9595f;
	ctx->core.lspOld[1] = 0.8413f;
	ctx->core.lspOld[2] = 0.6549f;
	ctx->core.lspOld[3] = 0.4154f;
	ctx->core.lspOld[4] = 0.1423f;
	ctx->core.lspOld[5] = -0.1423f;
	ctx->core.lspOld[6] = -0.4154f;
	ctx->core.lspOld[7] = -0.6549f;
	ctx->core.lspOld[8] = -0.8413f;
	ctx->core.lspOld[9] = -0.9595f;

	ctx->core.pastQuaEnergy[0] = -14.0f;
	ctx->core.pastQuaEnergy[1] = -14.0f;
	ctx->core.pastQuaEnergy[2] = -14.0f;
	ctx->core.pastQuaEnergy[3] = -14.0f;

	ctx->core.lastOrder = G729_LPC_ORDER;
	ctx->core.lastRate = (int32_t)G729_BITS_8000;

	g729InitDecodLd8c(&ctx->core);
	g729PostFilterInit(&ctx->core);
	g729InitPostFilterShort(&ctx->core);
	g729InitPostProcess(&ctx->core);
	g729InitDecBitState(&ctx->core.cngCommon);
	return 0;
}

int32_t g729DecSetParam(const G729DecParam *param, G729DecoderContext *ctx)
{
	uint32_t bitLength = param->bitLength;
	if (bitLength != G729_BITS_DTX && bitLength != G729_BITS_SID &&
	    bitLength != G729_BITS_8000 && bitLength != G729_BITS_11800 &&
	    bitLength != G729_BITS_6400) {
		return -1;
	}
	uint32_t bfi = param->bfi;
	if (bfi > 1U)
		return -1;
	ctx->activeBitLen = bitLength;
	ctx->activeBfi = bfi;
	return 0;
}

int32_t g729DecGetInfo(G729DecParam *param, const G729DecoderContext *ctx)
{
	if (param == NULL || ctx == NULL)
		return -1;
	param->statusError = (uint32_t)ctx->core.cngCommon.internalError;
	param->decodedBitLen = (int32_t)ctx->activeBitLen;
	param->statusBfi = ctx->activeBfi;
	return 0;
}

int32_t g729DecGetError(G729DecParam *param, const G729DecoderContext *ctx)
{
	if (param == NULL || ctx == NULL)
		return -1;
	param->statusError = (uint32_t)ctx->core.cngCommon.internalError;
	return 0;
}

__attribute__((noinline))
void g729InitPostProcess(G729DecoderCoreState *core)
{
	core->postHpf.xHistPrev = 0.0f;
	core->postHpf.xHistPrevPrev = 0.0f;
	core->postHpf.yHistPrevPrev = 0.0f;
	core->postHpf.yHistPrev = 0.0f;
}

__attribute__((noinline))
void g729PostProcess(float *signal, int32_t length, G729DecoderCoreState *core)
{
	float xPrev = core->postHpf.xHistPrev;
	float xPrevPrev = core->postHpf.xHistPrevPrev;
	float yPrev = core->postHpf.yHistPrev;
	float yPrevPrev = core->postHpf.yHistPrevPrev;

	for (uint32_t i = 0; i < length; i++) {
		float xCur = signal[i];
		float yCur = yPrevPrev * g_g729PostProcA[2] + yPrev * g_g729PostProcA[1]
		           + xPrev * g_g729PostProcB[1] + xPrevPrev * g_g729PostProcB[2]
		           + xCur * g_g729PostProcB[0];
		signal[i] = yCur;
		yPrevPrev = yPrev;
		yPrev = yCur;
		xPrevPrev = xPrev;
		xPrev = xCur;
	}

	core->postHpf.xHistPrev = xPrev;
	core->postHpf.xHistPrevPrev = xPrevPrev;
	core->postHpf.yHistPrev = yPrev;
	core->postHpf.yHistPrevPrev = yPrevPrev;
}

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

__attribute__((noinline))
void g729InitDecodLd8c(G729DecoderCoreState *core)
{
	core->exc = &core->oldExc[154];
	for (int32_t i = 0; i < 154; i++)
		core->oldExc[i] = 0.0f;
	for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
		core->memSyn[i] = 0.0f;
	core->sharp = 0.2f;
	core->oldPitchLag = 60;
	core->oldPitchFrac = 0;
	core->gainCode = 0.0f;
	core->gainPitch = 0.0f;

	g729LspDecwReset(core->freqPrev, core->prevLsp, &core->prevMa);

	core->aBwdMem[0] = 1.0f;
	core->aBwdPrev[0] = 1.0f;
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++) {
		core->aBwdMem[i] = 0.0f;
		core->aBwdPrev[i] = 0.0f;
	}
	core->cStatBwd = 1.1f;
	core->bwdInterpAlpha = 0.0f;
	core->prevVoicing = 0;
	core->prevBfi = 0;
	core->prevLpcMode = 0;

	core->oldABwd[0] = 1.0f;
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++)
		core->oldABwd[i] = 0.0f;
	core->prevLagSmooth = 30;
	core->smoothCount = 0;

	for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
		core->rexp[i] = 0.0f;
	core->oldALev[0] = 1.0f;
	for (int32_t i = 1; i <= G729_LPC_ORDER_BWD; i++)
		core->oldALev[i] = 0.0f;
	core->oldRcLev[0] = 0.0f;
	core->oldRcLev[1] = 0.0f;

	core->lastPitchGain = 0.0f;
	core->lastCodeGain = 0.0f;
	core->prevPitchGain = 1.0f;
	core->prevBfiCount = 0;
	core->bwdBfiCount = 0;
	core->seed2 = 21845U;
	core->seed = 11111U;
	core->pastFtyp = 3;
	core->sidSav = 0.0f;
}

static inline uint16_t g729DecRandom16(uint16_t *seed)
{
	uint16_t next = (uint16_t)((uint32_t)(*seed) * 31821U + 13849U);
	*seed = next;
	return next;
}

__attribute__((noinline))
void g729DecodLd8c(int32_t *prm, int32_t voicing, float *synthBuf, float *azDec, int32_t *t0First, int32_t *bwdDominant, int32_t *mStat, int32_t *mRate, G729DecoderCoreState *core)
{
	float aBwd[G729_LPC_ORDER_BWD + 1];
	float azBwd[2 * (G729_LPC_ORDER_BWD + 1)];
	float azFwd[2 * (G729_LPC_ORDER + 1)];
	float lspNew[G729_LPC_ORDER];
	float rBwd[G729_LPC_ORDER_BWD + 1];
	float rcBwd[G729_LPC_ORDER_BWD];
	float code[G729_SUBFRAME_LEN];
	float excPhDisp[G729_SUBFRAME_LEN];
	int32_t bfi = prm[0];
	int32_t ftyp;
	int32_t rate;
	int32_t lpcMode;
	int32_t *prmPtr;

	if (bfi == 1) {
		ftyp = core->pastFtyp;
		if (ftyp == 1)
			ftyp = 0;
		prm[1] = ftyp;
	} else {
		ftyp = prm[1];
	}
	*mRate = ftyp;
	rate = ftyp - 2;

	if (rate == 2) {
		if (bfi != 0) {
			lpcMode = core->prevLpcMode;
			prm[2] = lpcMode;
		} else {
			lpcMode = prm[2];
		}
		prmPtr = &prm[3];
		if (core->prevBfi != 0)
			voicing = core->prevVoicing;
	} else {
		lpcMode = 0;
		prmPtr = &prm[2];
	}

	if (bfi == 0) {
		core->prevBfiCount = 0;
		core->prevPitchGain = 1.0f;
	}

	if (rate == 2) {
		g729AutocorrHybWindow(synthBuf, rBwd, core->rexp);
		g729LagWindowBwd(rBwd);
		g729Levinson(G729_LPC_ORDER_BWD, rBwd, aBwd, rcBwd, core->oldALev, core->oldRcLev);

		int32_t unstable = 0;
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++) {
			if (aBwd[i] >= 8.0f)
				unstable = 1;
		}
		if (unstable != 0) {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				aBwd[i] = core->aBwdPrev[i];
		} else {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				core->aBwdPrev[i] = aBwd[i];
		}
		g729WeightAz(aBwd, 0.98f, G729_LPC_ORDER_BWD, aBwd);
	}

	for (int32_t i = 0; i < 65; i++)
		synthBuf[i] = synthBuf[i + G729_FRAME_LEN];

	if (lpcMode == 1 && core->bwdInterpAlpha != 0.0f) {
		float alpha = core->bwdInterpAlpha;
		float oneMinusAlpha = 1.0f - alpha;
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
			aBwd[i] = aBwd[i] * oneMinusAlpha + core->aBwdMem[i] * alpha;
	}

	if (bfi != 0 && core->prevBfi == 0 && core->pastFtyp > 3) {
		for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
			core->aBwdMem[i] = aBwd[i];
	}

	if (ftyp > 1) {
		const float *lpcCur;
		uint32_t lpcOrder;
		int32_t lpcStep;
		float *memSynPtr;

		core->seed = 11111U;
		if (lpcMode != 0) {
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				azBwd[G729_LPC_ORDER_BWD + 1 + i] = aBwd[i];
			g729IntBwd(azBwd, core->oldABwd, &core->cStatBwd);
			for (int32_t i = 0; i <= G729_LPC_ORDER_BWD; i++)
				core->oldABwd[i] = aBwd[i];
			lpcCur = azBwd;
			lpcOrder = G729_LPC_ORDER_BWD;
			lpcStep = G729_LPC_ORDER_BWD + 1;
			memSynPtr = &core->memSyn[0];
		} else {
			g729DLsp(prmPtr, lspNew, bfi, core->freqPrev, core->prevLsp, &core->prevMa, &core->cngCommon);
			prmPtr += 2;
			if (core->prevLpcMode != 0) {
				g729LspAz(lspNew, azFwd);
				for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
					azFwd[G729_LPC_ORDER + 1 + i] = azFwd[i];
			} else {
				g729IntQlpc(core->lspOld, lspNew, azFwd);
			}
			for (int32_t i = 0; i < G729_LPC_ORDER; i++)
				core->lspOld[i] = lspNew[i];
			core->cStatBwd = 1.1f;
			for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
				core->oldABwd[i] = azFwd[G729_LPC_ORDER + 1 + i];
			for (int32_t i = G729_LPC_ORDER + 1; i <= G729_LPC_ORDER_BWD; i++)
				core->oldABwd[i] = 0.0f;
			lpcCur = azFwd;
			lpcOrder = G729_LPC_ORDER;
			lpcStep = G729_LPC_ORDER + 1;
			memSynPtr = &core->memSyn[20];
		}

		for (int32_t iSubfr = 0; iSubfr < G729_FRAME_LEN; iSubfr += G729_SUBFRAME_LEN) {
			float *excSubfr = &core->exc[iSubfr];
			float *synthSubfr = &synthBuf[65 + iSubfr];
			int32_t pitchLag;
			int32_t pitchFrac;
			int32_t pitchIndex = *prmPtr++;

			if (iSubfr == 0) {
				int32_t badPitch = 0;
				if (rate != 0)
					badPitch = *prmPtr++;
				if (bfi + badPitch != 0) {
					if (bfi == 0)
						core->cngCommon.internalError = 103;
					pitchLag = core->oldPitchLag;
					if (rate == 2) {
						pitchFrac = core->oldPitchFrac;
					} else {
						pitchFrac = 0;
						core->oldPitchLag++;
						if (core->oldPitchLag > G729_PITCH_MAX)
							core->oldPitchLag = G729_PITCH_MAX;
					}
				} else {
					g729DecLag3(pitchIndex, G729_PITCH_MIN, G729_PITCH_MAX, 0,
					            &pitchLag, &pitchFrac, rate);
					core->oldPitchLag = pitchLag;
					core->oldPitchFrac = pitchFrac;
				}
				t0First[0] = pitchLag;
			} else {
				if (bfi != 0) {
					pitchLag = core->oldPitchLag;
					if (rate == 2) {
						pitchFrac = core->oldPitchFrac;
					} else {
						pitchFrac = 0;
						core->oldPitchLag++;
						if (core->oldPitchLag > G729_PITCH_MAX)
							core->oldPitchLag = G729_PITCH_MAX;
					}
				} else {
					g729DecLag3(pitchIndex, G729_PITCH_MIN, G729_PITCH_MAX, iSubfr,
					            &pitchLag, &pitchFrac, rate);
					core->oldPitchLag = pitchLag;
					core->oldPitchFrac = pitchFrac;
				}
				t0First[1] = pitchLag;
			}

			g729PredLt3(excSubfr, pitchLag, pitchFrac, G729_SUBFRAME_LEN);
			if (rate == 2) {
				g729LagControl(&core->oldPitchLag, &core->oldPitchFrac, &core->prevLagSmooth,
				               &core->smoothCount, &core->savedLag, &core->savedFrac);
			} else {
				int32_t tmpLag = core->oldPitchLag;
				int32_t tmpFrac = core->oldPitchFrac;
				g729LagControl(&tmpLag, &tmpFrac, &core->prevLagSmooth,
				               &core->smoothCount, &core->savedLag, &core->savedFrac);
			}

			if (bfi != 0) {
				prmPtr[0] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
				prmPtr[1] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
				if (rate == 2) {
					prmPtr[2] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
					prmPtr[3] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
					prmPtr[4] = (int32_t)(int16_t)g729DecRandom16(&core->seed2);
				}
			}

			int32_t voicedFlag = 0;
			if (rate == 2) {
				if (lpcMode != 0) {
					g729DecAcelp12p((const uint32_t *)prmPtr, code);
					core->bwdBfiCount++;
					if (core->bwdBfiCount > 29) {
						voicedFlag = 1;
						core->bwdBfiCount = 30;
					}
				} else {
					g729DecAcelp10p((const uint32_t *)prmPtr, code);
					core->bwdBfiCount = 0;
				}
				prmPtr += 5;
			} else if (rate == 1) {
				uint32_t posBits = (uint32_t)prmPtr[0];
				uint32_t signBits = (uint32_t)prmPtr[1];
				prmPtr += 2;
				g729DecAcelp4p(signBits, posBits, code);
				core->bwdBfiCount = 0;
			} else if (rate == 0) {
				uint32_t posBits = (uint32_t)prmPtr[0];
				uint32_t signBits = (uint32_t)prmPtr[1];
				prmPtr += 2;
				g729DecAcelp2p(signBits, posBits, code);
				core->bwdBfiCount = 0;
			}

			if (pitchLag < G729_SUBFRAME_LEN) {
				for (int32_t i = pitchLag; i < G729_SUBFRAME_LEN; i++)
					code[i] += code[i - pitchLag] * core->sharp;
			}

			uint32_t gainIndex = (uint32_t)(*prmPtr++);
			if (rate != 0) {
				g729DecGain(gainIndex, code, G729_SUBFRAME_LEN, bfi,
				            &core->gainPitch, &core->gainCode, rate, &core->prevPitchGain,
				            core->prevBfiCount, voicedFlag, core,
				            core->lastPitchGain, core->lastCodeGain);
			} else {
				g729DecGain64k(gainIndex, code, G729_SUBFRAME_LEN, bfi,
				               &core->gainPitch, &core->gainCode, core);
			}

			float gp = core->gainPitch;
			float gc = core->gainCode;
			core->lastPitchGain = gp;
			core->lastCodeGain = gc;
			core->sharp = gp;
			if (core->sharp > 0.7945f)
				core->sharp = 0.7945f;
			else if (core->sharp < 0.2f)
				core->sharp = 0.2f;

			if (bfi != 0) {
				core->prevBfiCount++;
				if (voicing != 0)
					gc = 0.0f;
				else
					gp = 0.0f;
			}

			for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
				excSubfr[i] = excSubfr[i] * gp + code[i] * gc;

			if (rate != 0) {
				g729SynFilt(lpcOrder, lpcCur, excSubfr, synthSubfr, G729_SUBFRAME_LEN, memSynPtr, 0);
				g729UpdateBfiGain(&core->cngCommon, core->gainPitch, core->gainCode);
			} else {
				g729PhDisp(excSubfr, excPhDisp, code, &core->cngCommon, core->gainCode, core->gainPitch);
				g729SynFilt(lpcOrder, lpcCur, excPhDisp, synthSubfr, G729_SUBFRAME_LEN, memSynPtr, 0);
			}

			for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
				core->memSyn[i] = synthSubfr[10 + i];
			lpcCur += lpcStep;
		}
	} else {
		float freqPrevTmp[G729_MA_NP][G729_LPC_ORDER];
		for (int32_t i = 0; i < G729_MA_NP; i++) {
			for (int32_t j = 0; j < G729_LPC_ORDER; j++)
				freqPrevTmp[i][j] = core->freqPrev[i][j];
		}

		g729DecCng(core->pastFtyp, core->sidSav, prmPtr - 1, core->exc, core->lspOld,
		           azFwd, &core->seed, freqPrevTmp, &core->cngCommon);

		for (int32_t i = 0; i < G729_MA_NP; i++) {
			for (int32_t j = 0; j < G729_LPC_ORDER; j++)
				core->freqPrev[i][j] = freqPrevTmp[i][j];
		}

		g729SynFilt(G729_LPC_ORDER, &azFwd[0], &core->exc[0], &synthBuf[65],
		            G729_SUBFRAME_LEN, &core->memSyn[20], 0);
		for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
			core->memSyn[i] = synthBuf[75 + i];
		t0First[0] = core->oldPitchLag;

		g729SynFilt(G729_LPC_ORDER, &azFwd[G729_LPC_ORDER + 1], &core->exc[G729_SUBFRAME_LEN],
		            &synthBuf[105], G729_SUBFRAME_LEN, &core->memSyn[20], 0);
		for (int32_t i = 0; i < G729_LPC_ORDER_BWD; i++)
			core->memSyn[i] = synthBuf[115 + i];
		t0First[1] = core->oldPitchLag;

		core->bwdBfiCount = 0;
		core->smoothCount = 0;
		core->sharp = 0.2f;
		core->cStatBwd = 1.1f;
		for (int32_t i = 0; i <= G729_LPC_ORDER; i++)
			core->oldABwd[i] = azFwd[G729_LPC_ORDER + 1 + i];
		for (int32_t i = G729_LPC_ORDER + 1; i <= G729_LPC_ORDER_BWD; i++)
			core->oldABwd[i] = 0.0f;
	}

	if (bfi == 0) {
		float excEnergy = 0.0f;
		for (int32_t i = 0; i < G729_FRAME_LEN; i++)
			excEnergy += core->exc[i] * core->exc[i];
		core->sidSav = excEnergy;
	}

	core->pastFtyp = ftyp;
	if (g729EnerDb(&synthBuf[65], G729_FRAME_LEN) >= 40.0f)
		g729BwdStatMode(bwdDominant, lpcMode, &core->cngCommon);

	for (int32_t i = 0; i < 154; i++)
		core->oldExc[i] = core->oldExc[i + G729_FRAME_LEN];

	if (lpcMode != 0) {
		for (int32_t i = 0; i < 2 * (G729_LPC_ORDER_BWD + 1); i++)
			azDec[i] = azBwd[i];
		*mStat = G729_LPC_ORDER_BWD;
	} else {
		for (int32_t i = 0; i < 2 * (G729_LPC_ORDER + 1); i++)
			azDec[i] = azFwd[i];
		*mStat = G729_LPC_ORDER;
	}

	core->prevBfi = bfi;
	core->prevLpcMode = lpcMode;
	core->prevVoicing = voicing;

	if (bfi != 0) {
		core->bwdInterpAlpha = 1.0f;
	} else if (lpcMode != 0) {
		core->bwdInterpAlpha -= (*bwdDominant == 1) ? 0.1f : 0.5f;
		if (core->bwdInterpAlpha < 0.0f)
			core->bwdInterpAlpha = 0.0f;
	} else {
		core->bwdInterpAlpha = 0.0f;
	}
}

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

G729_VFP void g729DecCng(int32_t pastFtyp, float sidSav, const int32_t *parm, float *exc, float *lspOld,
                         float *aT, uint16_t *seed, float freqPrev[G729_MA_NP][G729_LPC_ORDER],
                         G729CngCommonState *cng)
{
	float ener[2];
	float enerq;
	int32_t gainIdx;
	float curGain;

	ener[0] = sidSav;
	if (parm[0] == 0) {
		if (pastFtyp > 1) {
			g729QuaSidGain(ener, 0, &enerq, &gainIdx);
			cng->sidGain = g_g729TabSidGain[gainIdx];
			curGain = cng->sidGain;
		} else {
			curGain = cng->curGain * 0.875f + cng->sidGain * 0.125f;
		}
	} else {
		cng->sidGain = g_g729TabSidGain[parm[4]];
		g729SidLspDecode(&parm[1], cng->sidLsp, freqPrev, cng);
		if (pastFtyp > 1)
			curGain = cng->sidGain;
		else
			curGain = cng->curGain * 0.875f + cng->sidGain * 0.125f;
	}
	cng->curGain = curGain;

	g729CalcExcRand(curGain, exc, seed, 0, cng);
	g729IntQlpc(lspOld, cng->sidLsp, aT);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspOld[i] = cng->sidLsp[i];
}
