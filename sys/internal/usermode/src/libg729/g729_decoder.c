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

	ctx->core.internalError = 0;
	if (g729Bits2PrmLd8c(bitstreamIn, ctx->core.parm, rate, &bfi, &ctx->core.bitDec) != 0)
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

	return (ctx->core.internalError != 0) ? -1 : 0;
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
	(void)pitchDelay;
	(void)lpc;
	(void)maxOrder;
	(void)order;
	(void)rate;
	(void)core;
	(void)gammaDen;
	(void)gammaNum;
	(void)gammaHarm;
	for (int32_t i = 0; i < G729_SUBFRAME_LEN; i++)
		synthOut[i] = synthIn[i];
	*voicing = 0;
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
	g729InitDecBitState(&ctx->core.bitDec);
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
	param->statusError = (uint32_t)ctx->core.internalError;
	param->decodedBitLen = (int32_t)ctx->activeBitLen;
	param->statusBfi = ctx->activeBfi;
	return 0;
}

int32_t g729DecGetError(G729DecParam *param, const G729DecoderContext *ctx)
{
	if (param == NULL || ctx == NULL)
		return -1;
	param->statusError = (uint32_t)ctx->core.internalError;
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

	for (int32_t i = 0; i < length; i++) {
		float xCur = signal[i];
		float yCur = yPrev * g_g729PostProcA[1] + yPrevPrev * g_g729PostProcA[2]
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
void g729PostFilterShort(const float *synthIn, const float *lpc, const int32_t *pitchDelays, G729DecoderCoreState *core)
{
	(void)synthIn;
	(void)lpc;
	(void)pitchDelays;
	(void)core;
}

__attribute__((noinline))
void g729InitDecodLd8c(G729DecoderCoreState *core)
{
	core->internalError = 0;
}

__attribute__((noinline))
void g729DecodLd8c(const int32_t *prm, int32_t voicing, float *synthBuf, float *azDec, int32_t *t0First, int32_t *bwdDominant, int32_t *mStat, int32_t *mRate, G729DecoderCoreState *core)
{
	(void)prm;
	(void)voicing;
	(void)synthBuf;
	(void)azDec;
	(void)core;
	t0First[0] = 40;
	t0First[1] = 40;
	*bwdDominant = 0;
	*mStat = G729_LPC_ORDER;
	*mRate = 0;
}
