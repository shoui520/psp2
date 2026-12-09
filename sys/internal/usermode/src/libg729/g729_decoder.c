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
