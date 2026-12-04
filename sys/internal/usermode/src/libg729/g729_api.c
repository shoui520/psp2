#include "g729_internal.h"

static inline int32_t g729MapError(uint32_t code)
{
	switch (code) {
	case 101U:
	case 102U:
	case 103U:
		return SCE_G729_OK;
	case 257U:
	case 258U:
	case 259U:
		return SCE_G729_ERROR_CORRUPT_DATA;
	default:
		return SCE_G729_ERROR_INTERNAL;
	}
}

int32_t sceG729EncodeGetContextSize(void)
{
	return g729EncGetWorkSize();
}

int32_t sceG729EncodeInit(void *context, uint32_t rate, uint32_t vadEnable)
{
	G729EncoderContext *ctx = (G729EncoderContext *)context;
	if (ctx == NULL || (((uintptr_t)ctx & 3U) != 0) || rate > G729_RATE_11800)
		return SCE_G729_ERROR_INVALID_PARAM;
	if (vadEnable > 1U)
		return SCE_G729_ERROR_INVALID_PARAM;

	ctx->param.rate = rate;
	ctx->param.vad = vadEnable;

	if (g729EncOpen(&ctx->param, ctx) != 0) {
		int32_t err = g729MapError(ctx->param.statusError);
		if (err != SCE_G729_OK) {
			ctx->initialized = 0;
			return err;
		}
	} else {
		g729EncGetInfo(&ctx->param, ctx);
	}

	ctx->initialized = 1;
	return SCE_G729_OK;
}

int32_t sceG729EncodeReset(void *context)
{
	G729EncoderContext *ctx = (G729EncoderContext *)context;
	if (ctx == NULL || (((uintptr_t)ctx & 3U) != 0))
		return SCE_G729_ERROR_INVALID_PARAM;
	if (ctx->initialized != 1)
		return SCE_G729_ERROR_NOT_INITIALIZED;

	ctx->param.rate = ctx->activeRate;
	ctx->param.vad = ctx->activeVad;

	if (g729EncOpen(&ctx->param, ctx) != 0)
		return g729MapError(ctx->param.statusError);

	g729EncGetInfo(&ctx->param, ctx);
	return SCE_G729_OK;
}

int32_t sceG729EncodeCore(void *context, const int16_t *pcmIn, uint8_t *bitstreamOut)
{
	G729EncoderContext *ctx = (G729EncoderContext *)context;
	if (ctx == NULL || (((uintptr_t)ctx & 3U) != 0))
		return SCE_G729_ERROR_NOT_INITIALIZED;
	if (pcmIn == NULL || bitstreamOut == NULL || (((uintptr_t)pcmIn & 1U) != 0))
		return SCE_G729_ERROR_INVALID_PARAM;
	if (ctx->initialized != 1)
		return SCE_G729_ERROR_NOT_INITIALIZED;

	int32_t ret = g729EncExec(pcmIn, bitstreamOut, ctx);
	g729EncGetInfo(&ctx->param, ctx);
	g729EncGetError(&ctx->param, ctx);
	if (ret == 0)
		return ctx->param.statusBits;
	return g729MapError(ctx->param.statusError);
}

int32_t sceG729DecodeGetContextSize(void)
{
	return g729DecGetWorkSize();
}

int32_t sceG729DecodeReset(void *context)
{
	G729DecoderContext *ctx = (G729DecoderContext *)context;
	if (ctx == NULL)
		return SCE_G729_ERROR_INVALID_PARAM;
	if (ctx->initialized != 1)
		return SCE_G729_ERROR_NOT_INITIALIZED;

	if (g729DecOpen(&ctx->param, ctx) != 0)
		return g729MapError(ctx->param.statusError);

	g729DecGetInfo(&ctx->param, ctx);
	return SCE_G729_OK;
}

int32_t sceG729DecodeInit(void *context)
{
	G729DecoderContext *ctx = (G729DecoderContext *)context;
	if (ctx == NULL || (((uintptr_t)ctx & 3U) != 0))
		return SCE_G729_ERROR_INVALID_PARAM;

	sceClibMemset(ctx, 0, G729_DECODER_CONTEXT_SIZE);
	ctx->initialized = 1;

	if (g729DecOpen(&ctx->param, ctx) != 0) {
		int32_t err = g729MapError(ctx->param.statusError);
		if (err != SCE_G729_OK) {
			ctx->initialized = 0;
			return err;
		}
		return SCE_G729_OK;
	}

	g729DecGetInfo(&ctx->param, ctx);
	return SCE_G729_OK;
}

int32_t sceG729DecodeCore(void *context, uint32_t bitLength, uint32_t bfi, const uint8_t *bitstreamIn, int16_t *pcmOut)
{
	G729DecoderContext *ctx = (G729DecoderContext *)context;
	if (ctx == NULL || (((uintptr_t)ctx & 3U) != 0))
		return SCE_G729_ERROR_NOT_INITIALIZED;
	if (bitstreamIn == NULL || pcmOut == NULL)
		return SCE_G729_ERROR_INVALID_PARAM;
	if (((uintptr_t)pcmOut & 1U) != 0)
		return SCE_G729_ERROR_INVALID_PARAM;
	if (bitLength != G729_BITS_DTX && bitLength != G729_BITS_SID) {
		if (bitLength != G729_BITS_SID_ALT && bitLength != G729_BITS_6400) {
			if (bitLength != G729_BITS_8000 && bitLength != G729_BITS_11800)
				return SCE_G729_ERROR_INVALID_PARAM;
		}
	}
	if (bfi > 1U)
		return SCE_G729_ERROR_INVALID_PARAM;
	if (ctx->initialized != 1)
		return SCE_G729_ERROR_NOT_INITIALIZED;

	ctx->param.bitLength = bitLength;
	ctx->param.bfi = bfi;
	g729DecSetParam(&ctx->param, ctx);

	int32_t ret = g729DecExec(bitstreamIn, pcmOut, ctx);
	g729DecGetInfo(&ctx->param, ctx);
	if (ret == 0)
		return ctx->param.decodedBitLen;
	return g729MapError(ctx->param.statusError);
}
