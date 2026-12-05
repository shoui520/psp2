#include "g729_internal.h"

int32_t g729EncExec(const int16_t *pcmIn, uint8_t *bitstreamOut, G729EncoderContext *ctx)
{
	int32_t numBits = 0;
	int32_t prm[19];

	for (int32_t i = 0; i < 18; i++)
		prm[i] = 0;

	ctx->coder.cngCommon.internalError = 0;
	ctx->encodedBits = 0;
	if (ctx->coder.frameNumber == 0x7FFF)
		ctx->coder.frameNumber = 256;
	else
		ctx->coder.frameNumber++;

	float *speech = ctx->coder.newSpeech;
	for (int32_t i = 0; i < G729_FRAME_LEN; i++)
		speech[i] = (float)pcmIn[i];

	g729PreProcess(speech, G729_FRAME_LEN, &ctx->coder);
	if (g729CoderLd8c(prm, ctx->coder.frameNumber, (int32_t)ctx->activeVad, ctx->activeRate, &ctx->coder) != 0)
		return -1;
	if (g729Prm2BitsLd8c(prm, bitstreamOut, &numBits, &ctx->coder.cngCommon) != 0)
		return -1;

	ctx->encodedBits = numBits;
	return (ctx->coder.cngCommon.internalError != 0) ? -1 : 0;
}

__attribute__((noinline))
void g729PreProcessInit(G729CoderState *coder)
{
	coder->hpf.xHistPrev = 0.0f;
	coder->hpf.xHistPrevPrev = 0.0f;
	coder->hpf.yHistPrevPrev = 0.0f;
	coder->hpf.yHistPrev = 0.0f;
}

__attribute__((noinline))
void g729PreProcess(float *signal, int32_t length, G729CoderState *coder)
{
	for (int32_t i = 0; i < length; i++) {
		float xPrev = coder->hpf.xHistPrev;
		float xPrevPrev = coder->hpf.xHistPrevPrev;
		float yPrev = coder->hpf.yHistPrev;
		float yPrevPrev = coder->hpf.yHistPrevPrev;
		coder->hpf.xHistPrevPrev = xPrev;
		float xCur = signal[i];
		coder->hpf.xHistPrev = xCur;

		float yCur = g_g729PreProcB[2] * xPrevPrev + g_g729PreProcB[1] * xPrev
		           + yPrev * g_g729PreProcA[1] + yPrevPrev * g_g729PreProcA[2]
		           + xCur * g_g729PreProcB[0];
		signal[i] = yCur;

		coder->hpf.yHistPrevPrev = coder->hpf.yHistPrev;
		coder->hpf.yHistPrev = yCur;
	}
}

int32_t g729EncOpen(const G729EncParam *param, G729EncoderContext *ctx)
{
	uint32_t rate = param->rate;
	if (rate > G729_RATE_11800)
		return -1;
	uint32_t vad = param->vad;
	if (vad > 1U)
		return -1;

	ctx->activeRate = rate;
	ctx->activeVad = vad;
	ctx->coder.frameNumber = 0;
	g729PreProcessInit(&ctx->coder);
	g729InitCoderLd8c((int32_t)ctx->activeVad, &ctx->coder);
	if (ctx->activeVad == 1U)
		g729InitCodCng(&ctx->coder);
	return 0;
}

int32_t g729EncGetWorkSize(void)
{
	return (int32_t)sizeof(G729EncoderContext);
}

int32_t g729EncGetError(G729EncParam *param, const G729EncoderContext *ctx)
{
	if (param == NULL || ctx == NULL)
		return -1;
	param->statusError = (uint32_t)ctx->coder.cngCommon.internalError;
	return 0;
}

int32_t g729EncGetInfo(G729EncParam *param, const G729EncoderContext *ctx)
{
	if (param == NULL || ctx == NULL)
		return -1;
	sceClibMemset(&param->statusRate, 0, 16U);
	param->statusRate = ctx->activeRate;
	param->statusVad = ctx->activeVad;
	param->statusBits = ctx->encodedBits;
	param->statusError = (uint32_t)ctx->coder.cngCommon.internalError;
	return 0;
}

__attribute__((noinline))
void g729InitCodCng(G729CoderState *coder)
{
	for (int32_t i = 0; i < 33; i++)
		coder->cngCurAuto[i] = 0.0f;
	for (int32_t i = 0; i < 22; i++)
		coder->cngSumAuto[i] = 0.0f;
	coder->cngNbSumacf = 0;
	coder->cngPastSidGain = 0.0f;
	coder->cngSidGain = 0.0f;
	coder->cngCurGain = 0.0f;
	coder->cngSeed = 0;
}

__attribute__((noinline))
void g729InitCoderLd8c(int32_t vadEnable, G729CoderState *coder)
{
	(void)vadEnable;
	sceClibMemset(coder->oldSpeech, 0, sizeof(coder->oldSpeech));
	coder->newSpeech = &coder->oldSpeech[G729_PAST_SPEECH_LEN - G729_FRAME_LEN];
	coder->cngCommon.internalError = 0;
}

__attribute__((noinline))
int32_t g729CoderLd8c(int32_t *prm, int32_t frameNum, int32_t vadEnable, uint32_t rate, G729CoderState *coder)
{
	(void)frameNum;
	(void)vadEnable;
	(void)coder;
	prm[0] = (rate == G729_RATE_6400) ? 2 : ((rate == G729_RATE_11800) ? 4 : 3);
	return 0;
}
