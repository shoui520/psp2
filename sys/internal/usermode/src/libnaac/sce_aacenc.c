#include "naac_front.h"
#include <libkernel/libkernel.h>

/* the bit-rate/sample-rate modes: mono, and two or more channels */
static const NaacRateMode naacRateModeMono[] = {
	{  4000,  16000,  8000.0f,  8000.0f, 11025.0f, 0 },
	{ 16000,  20000, 11025.0f, 16000.0f, 22050.0f, 4 },
	{ 20000,  24000, 22050.0f, 22050.0f, 24000.0f, 4 },
	{ 24000,  32000, 22050.0f, 22050.0f, 24000.0f, 4 },
	{ 32000,  40000, 24000.0f, 32000.0f, 32000.0f, 4 },
	{ 40000,  64000, 24000.0f, 32000.0f, 44100.0f, 4 },
	{ 64000, 320000, 44100.0f, 44100.0f, 48000.0f, 4 },
	{    -1,     -1,     0.0f,     0.0f,     0.0f, 0 },
};

static const NaacRateMode naacRateModeMulti[] = {
	{  4000,  12000,  8000.0f,  8000.0f, 11025.0f, 2 },
	{ 12000,  16000,  8000.0f,  8000.0f,  8000.0f, 2 },
	{ 16000,  20000, 11025.0f, 16000.0f, 22050.0f, 6 },
	{ 20000,  24000, 22050.0f, 22050.0f, 24000.0f, 6 },
	{ 24000,  28000, 22050.0f, 22050.0f, 32000.0f, 6 },
	{ 28000,  32000, 22050.0f, 24000.0f, 32000.0f, 38 },
	{ 32000,  48000, 22050.0f, 32000.0f, 32000.0f, 38 },
	{ 48000,  56000, 32000.0f, 32000.0f, 44100.0f, 38 },
	{ 56000,  64000, 44100.0f, 44100.0f, 48000.0f, 38 },
	{ 64000,  75000, 44100.0f, 44100.0f, 48000.0f, 38 },
	{ 75000, 320000, 44100.0f, 48000.0f, 48000.0f, 6 },
	{    -1,     -1,     0.0f,     0.0f,     0.0f, 0 },
};

static const SceInt32 naacChannelCount[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 0 };

static const NaacRateMode *const naacRateModeTables[8] = {
	naacRateModeMono, naacRateModeMulti, naacRateModeMulti, naacRateModeMulti,
	naacRateModeMulti, naacRateModeMulti, naacRateModeMulti, naacRateModeMulti,
};

/* the PCM converters: 16-, 24-, 32-bit integer and float samples to 16-bit scaled floats */
static void naacConvertPcmInt16(float *dst, const void *src, SceInt32 count)
{
	const SceInt16 *in = src;
	SceInt32 i;

	for (i = 0; i < count; i++)
		*dst++ = (float)*in++;
}

static void naacConvertPcmInt24(float *dst, const void *src, SceInt32 count)
{
	const SceUInt8 *in = src;
	SceInt32 i;
	SceInt32 sample;

	for (i = 0; i < count; i++) {
		sample = in[0] | (in[1] << 8) | (in[2] << 16);
		if (in[2] & 0x80)
			sample |= 0xFF000000;
		*dst++ = (float)sample * (1.0f / 256.0f);
		in += 3;
	}
}

static void naacConvertPcmInt32(float *dst, const void *src, SceInt32 count)
{
	const SceInt32 *in = src;
	SceInt32 i;

	for (i = 0; i < count; i++)
		*dst++ = (float)*in++ * (1.0f / 65536.0f);
}

static void naacConvertPcmFloat32(float *dst, const void *src, SceInt32 count)
{
	const float *in = src;
	SceInt32 i;

	for (i = 0; i < count; i++)
		*dst++ = *in++ * 32767.0f;
}

void *naacConvertKeep[] = { naacConvertPcmInt16, naacConvertPcmInt24, naacConvertPcmInt32,
	naacConvertPcmFloat32 };

/* ---- internal API ---- */


static SceInt32 naacFillProgramConfig(NaacHandle *handle, NaacProgramConfig *pce)
{
	NaacCoreInfo *info;
	NaacSetup *setup;
	SceInt32 order[10];
	SceInt32 numElements;
	SceInt32 i;
	SceInt32 ret;

	if (handle != NULL && pce != NULL) {
		info = handle->coreInfo;
		setup = handle->setup;
		numElements = setup->mapping.numElements;
		if (numElements <= 10) {
			for (i = 0; i < numElements; i++)
				order[i] = i;
			ret = __f98aacMakeDefinedProgramConfig(pce, &setup->mapping,
				setup->mapping.numChannels, numElements, order);
			handle->coreStatus = ret;
			if (ret != 0) {
				ret = -4;
			} else {
				pce->elementInstanceTag = 0;
				pce->comment = handle->comment;
				pce->profile = info->profile;
				pce->samplingFrequencyIndex = info->samplingFrequencyIndex;
			}
			return ret;
		}
	}
	return -1;
}

static SceInt32 naacMakeAdifHeader(NaacHandle *handle, void *bits, const NaacCopyright *copyright,
	SceUInt32 originalCopy, SceUInt32 home, SceInt32 *size, SceUInt32 matrixMixdownIdxPresent,
	SceUInt32 matrixMixdownIdx, SceUInt32 pseudoSurroundEnable)
{
	NaacProgramConfig pce;
	NaacCoreInfo *info;
	SceInt32 written;
	SceInt32 ret;

	if (handle != NULL && bits != NULL) {
		info = handle->coreInfo;
		naacFillProgramConfig(handle, &pce);
		written = 0;
		ret = __f98encodeADIFHeader(bits, info->bitRate, 1, &pce, copyright, originalCopy, home,
			&written, matrixMixdownIdxPresent, matrixMixdownIdx, pseudoSurroundEnable);
		handle->coreStatus = ret;
		if (ret != 0)
			ret = -4;
		else if (size != NULL)
			*size = written;
		return ret;
	}
	return -1;
}

static SceInt32 naacMakeProgramConfig(NaacHandle *handle, void *bits, SceInt32 *size,
	SceInt32 align, SceUInt32 matrixMixdownIdxPresent, SceUInt32 matrixMixdownIdx,
	SceUInt32 pseudoSurroundEnable)
{
	NaacProgramConfig pce;
	SceInt32 written;
	SceInt32 ret;

	if (handle != NULL && bits != NULL) {
		naacFillProgramConfig(handle, &pce);
		written = 0;
		ret = __f98encodeProgramConfigElement(&pce, pce.elementInstanceTag, bits, &written, align,
			matrixMixdownIdxPresent, matrixMixdownIdx, pseudoSurroundEnable);
		handle->coreStatus = ret;
		if (ret != 0)
			ret = -4;
		else if (size != NULL)
			*size = written;
		return ret;
	}
	return -1;
}

SceInt32 SceAacencInternal_B3004C1B(NaacHandle *handle)
{
	if (handle == NULL)
		return -1;
	if (handle->magic != NAAC_MAGIC)
		return -2;
	if (handle->headerState != NULL) {
		naacClearHeaderState(handle->headerState);
		handle->headerState = NULL;
	}
	if (handle->pcm != NULL)
		handle->pcm = NULL;
	if (handle->limit != NULL)
		handle->limit = NULL;
	if (handle->resampler != NULL) {
		naacResamplerReset(handle->resampler);
		handle->resampler = NULL;
	}
	if (handle->core != NULL)
		handle->core = NULL;
	if (handle->setup != NULL) {
		__f98aacClose(handle->setup);
		handle->setup = NULL;
	}
	if (handle->adifHeader != NULL)
		handle->adifHeader = NULL;
	if (handle->programConfig != NULL)
		handle->programConfig = NULL;
	if (handle->plainProgramConfig != NULL)
		handle->plainProgramConfig = NULL;
	if (handle->comment != NULL)
		handle->comment = NULL;
	return 0;
}

SceInt32 SceAacencInternal_71BDD121(NaacHandle **out, NaacWork *work)
{
	NaacHandle *handle;
	SceInt32 ret;

	ret = -1;
	if (out != NULL) {
		handle = &work->handle;
		ret = -3;
		if (work != NULL) {
			memset(work, 0, sizeof(work->handleArea));
			handle->magic = NAAC_MAGIC;
			handle->headerState = naacGetHeaderState(work, 0);
			if (handle->headerState == NULL)
				goto error;
			handle->limit = &work->rateLimit;
			handle->coreStatus = __f98aacInitOptions(&handle->limit);
			if (handle->coreStatus != 0)
				goto error;
			ret = __f98aacSetOption(handle->limit, 8, NULL);
			handle->coreStatus = ret;
			if (ret != 0) {
				ret = -4;
				goto close;
			}
			handle->resampler = &work->resampler;
			memset(&work->resampler, 0, sizeof(work->resampler));
			handle->work = work;
		}
		*out = handle;
	}
	return ret;

error:
	ret = -3;
close:
	SceAacencInternal_B3004C1B(handle);
	*out = handle;
	return ret;
}

SceInt32 naacCreateSetup(NaacSetup **out, SceInt32 mode, SceInt32 bitRate,
	SceInt32 numChannels, float sampleRate, NaacRateLimit *limit, NaacWork *work,
	SceUInt32 useTns, SceUInt32 useMs, SceInt32 dualMono);

SceInt32 SceAacencInternal_C867CE87(NaacHandle *handle, const NaacEncoderParam *param)
{
	NaacWork *work;
	const NaacCopyright *copyright;
	const SceInt32 *channelMap;
	const SceInt32 *channelLimit;
	const SceChar8 *comment;
	SceChar8 *dst;
	void *bits;
	NaacCoreInfo *info;
	SceInt32 adts;
	float sampleRate;
	SceInt32 numChannels;
	SceInt32 channel;
	SceInt32 limit;
	SceInt32 count;
	SceInt32 i;
	SceInt32 ret;
	SceInt32 adifBits;
	SceInt32 pceBits;
	SceInt32 plainBits;
	float ratio;
	float beta;
	float transition;
	double angle;
	double perChannel;

	if (handle == NULL || handle->magic != NAAC_MAGIC)
		return -2;
	work = handle->work;
	if (param == NULL)
		goto invalid;
	numChannels = param->numChannels;
	if (numChannels != 8 && (numChannels < 1 || numChannels > 6))
		goto invalid;
	perChannel = (double)param->bitRate / numChannels;
	if (!(perChannel >= (SceInt32)(param->sampleRate * 0.5) && perChannel <= param->sampleRate * 6.0))
		goto invalid;
	if (param->headerType != NAAC_HEADER_RAW && param->headerType != NAAC_HEADER_ADTS &&
	    param->headerType != NAAC_HEADER_ADIF)
		goto invalid;
	if (param->useTns > 1 || param->useMs > 1 || param->useLowpass > 1)
		goto invalid;
	channelMap = param->channelMap;
	if (channelMap != NULL) {
		channelLimit = param->channelLimit;
		for (i = 0; i < numChannels; i++) {
			channel = channelMap[i];
			if (channelLimit != NULL) {
				limit = channelLimit[i];
				if (limit >= 0) {
					if (channel >= limit || channel < 0)
						goto invalid;
				} else {
					if (channel <= limit || channel > 0)
						goto invalid;
				}
			} else {
				if (channel >= numChannels || channel < 0)
					goto invalid;
			}
		}
	}
	if (param->copyrightIdPresent > 1 || param->originalCopy > 1 || param->home > 1)
		goto invalid;
	if (param->dualMono > 1 || (param->dualMono == 1 && numChannels != 2))
		goto invalid;
	if (param->mixdown.present > 1 || param->mixdown.index > 3 ||
	    param->mixdown.pseudoSurroundEnable > 1)
		goto invalid;
	copyright = param->copyrightIdPresent != 0 ? &param->copyright : NULL;

	handle->numChannels = numChannels;
	adts = param->headerType == NAAC_HEADER_ADTS;
	ret = __f98aacSetOption(handle->limit, 0, &adts);
	handle->coreStatus = ret;
	if (ret != 0)
		goto coreError;

	comment = param->comment;
	if (comment == NULL)
		comment = (const SceChar8 *)"naacEnc Ver. 2.16.1";
	handle->comment = work->comment;
	if (handle->comment == NULL)
		goto noMemory;
	dst = handle->comment;
	count = NAAC_COMMENT_MAX;
	for (;;) {
		*dst++ = *comment;
		if (*comment++ == '\0')
			break;
		if (--count <= 0) {
			*dst = '\0';
			break;
		}
	}

	sampleRate = (float)param->sampleRate;
	ret = __f98aacSetOption(handle->limit, 2, &sampleRate);
	handle->coreStatus = ret;
	if (ret != 0)
		goto coreError;

	handle->pcm = work->pcm;
	handle->pcmSize = param->numChannels << 12;
	if (handle->pcm == NULL)
		goto noMemory;
	memset(handle->pcm, 0, handle->pcmSize);

	if (handle->setup != NULL)
		__f98aacClose(handle->setup);
	handle->setup = &work->setup;
	if (naacCreateSetup(&handle->setup, 1, param->bitRate, param->numChannels,
	    (float)param->sampleRate, handle->limit, work, param->useTns, param->useMs,
	    param->dualMono) != 0)
		goto invalid;

	handle->highBitRate = 0;
	if (param->numChannels == 1) {
		if (param->bitRate >= 64000)
			handle->highBitRate = 1;
	} else if (param->numChannels == 2) {
		if (param->bitRate >= 96000)
			handle->highBitRate = 1;
	} else if (param->numChannels == 6) {
		if (param->bitRate >= 256000)
			handle->highBitRate = 1;
	}

	for (i = 0; i < param->numChannels; i++) {
		handle->channelMap[i] = param->channelMap != NULL ? param->channelMap[i] : i;
		handle->channelLimit[i] = param->channelLimit != NULL ? param->channelLimit[i] :
			param->numChannels;
	}

	handle->headerState->lowpassDisabled = param->useLowpass == 0;
	handle->core = &handle->work->core;
	handle->work->core.input = work->coreInput;
	ret = __f98aacOpen(handle->headerState, &handle->core, handle->setup, work,
		handle->channelMap, handle->channelLimit, copyright, param->originalCopy, param->home,
		param->quality, param->bandwidth);
	handle->coreStatus = ret;
	if (ret != 0)
		goto coreError;
	ret = __f98aacGetInfo(handle->core, &handle->coreInfo);
	handle->coreStatus = ret;
	if (ret != 0)
		goto coreError;

	/* the LFE channel does not count towards the bit reservoir */
	numChannels = param->numChannels;
	if (numChannels == 8 || numChannels == 6)
		numChannels--;
	if ((float)(param->bitRate / numChannels) <= 128000.0f)
		handle->coreInfo->maxFrameBits = 128000.0 / (param->sampleRate * (1.0 / 1024.0)) * 1.5 *
			numChannels;
	else
		handle->coreInfo->maxFrameBits = param->bitRate /
			(param->sampleRate * (1.0 / 1024.0)) * 1.5;

	beta = naacKaiserBeta(80.0f);
	if (handle->highBitRate != 0) {
		ratio = 1.0f;
	} else {
		info = handle->coreInfo;
		ratio = (info->bandwidth + info->bandwidth) / (float)param->sampleRate;
		if (ratio > 1.0f)
			ratio = 1.0f;
	}
	angle = (ratio * 0.5 * param->sampleRate - 9000.0) * 0.004;
	transition = 0.1 - (atanf((float)angle) / 3.1415926 + 0.5) * 0.03;
	handle->ratio = 1.0f;
	handle->phase = 0.0f;
	handle->cutoff = ratio * (1.0 - transition);
	handle->filterOrder = naacKaiserOrder(1.0f - transition, beta);
	handle->beta = beta;
	naacResamplerReset(handle->resampler);
	memset(handle->resampler, 0, sizeof(NaacResampler));
	ret = naacResamplerInit(handle->resampler, handle->numChannels, handle->ratio, handle->cutoff,
		handle->phase, handle->beta, handle->filterOrder, handle->filterMode);
	if (ret != 0)
		goto coreError;
	handle->delay = handle->coreInfo->delay + handle->resampler->delay;

	if (param->headerType == NAAC_HEADER_ADIF) {
		ret = naacMakeAdifHeader(handle, __f98aacGetBitBuffer(handle->core), copyright,
			param->originalCopy, param->home, NULL, param->mixdown.present,
			param->mixdown.index, param->mixdown.pseudoSurroundEnable);
		if (ret != 0)
			goto error;
	}

	bits = naacGetBitBuffer(work, 1, 1024);
	if (bits == NULL)
		goto noMemory;
	adifBits = 0;
	ret = naacMakeAdifHeader(handle, bits, copyright, param->originalCopy, param->home, &adifBits,
		param->mixdown.present, param->mixdown.index, param->mixdown.pseudoSurroundEnable);
	if (ret != 0)
		goto error;
	handle->adifHeader = work->adifHeader;
	handle->adifHeaderSize = (adifBits + 7) / 8;
	for (i = 0; i < handle->adifHeaderSize; i++)
		handle->adifHeader[i] = naacBitBufRead(bits, 8);

	bits = naacGetBitBuffer(work, 2, 1024);
	if (bits == NULL)
		goto noMemory;
	pceBits = 0;
	ret = naacMakeProgramConfig(handle, bits, &pceBits,
		param->headerType == NAAC_HEADER_RAW || param->headerType == NAAC_HEADER_ADTS,
		param->mixdown.present, param->mixdown.index, param->mixdown.pseudoSurroundEnable);
	if (ret != 0)
		goto error;
	handle->programConfig = work->programConfig;
	handle->programConfigSize = (pceBits + 7) / 8;
	for (i = 0; i < handle->programConfigSize; i++)
		handle->programConfig[i] = naacBitBufRead(bits, 8);

	__f98aacSetHeaderMode(handle->core, 0, handle->programConfigSize, handle->programConfig);
	plainBits = 0;
	ret = naacMakeProgramConfig(handle, bits, &plainBits, 0, param->mixdown.present,
		param->mixdown.index, param->mixdown.pseudoSurroundEnable);
	if (ret != 0)
		goto error;
	handle->plainProgramConfig = work->plainProgramConfig;
	handle->plainProgramConfigSize = (plainBits + 7) / 8;
	for (i = 0; i < handle->plainProgramConfigSize; i++)
		handle->plainProgramConfig[i] = naacBitBufRead(bits, 8);

	handle->pcmFormat = 0;
	handle->bytesPerSample = 2;
	handle->convert = naacConvertPcmInt16;
	handle->initialized = 1;
	goto out;

invalid:
	ret = -1;
	goto error;
coreError:
	ret = -4;
	goto error;
noMemory:
	ret = -3;
error:
	if (handle->pcm != NULL)
		handle->pcm = NULL;
	if (handle->adifHeader != NULL)
		handle->adifHeader = NULL;
	if (handle->programConfig != NULL)
		handle->programConfig = NULL;
	if (handle->plainProgramConfig != NULL)
		handle->plainProgramConfig = NULL;
	if (handle->comment != NULL)
		handle->comment = NULL;
out:
	if (handle->setup != NULL) {
		__f98aacClose(handle->setup);
		handle->setup = NULL;
	}
	return ret;
}

SceInt32 SceAacencInternal_C1876820(NaacHandle *handle)
{
	SceInt32 ret;

	if (handle == NULL || handle->magic != NAAC_MAGIC)
		return -2;
	if (handle->initialized == 0)
		return -2;
	handle->pcmCount = 0;
	memset(handle->pcm, 0, 0x2000);
	naacResamplerReset(handle->resampler);
	memset(handle->resampler, 0, sizeof(NaacResampler));
	ret = naacResamplerInit(handle->resampler, handle->numChannels, handle->ratio, handle->cutoff,
		handle->phase, handle->beta, handle->filterOrder, handle->filterMode);
	if (ret != 0)
		return -4;
	handle->flushFrames = 0;
	return ret;
}

SceInt32 SceAacencInternal_C1876820(NaacHandle *handle);

static SceInt32 naacFlush(NaacHandle *handle, SceUInt8 *out, SceInt32 *outBytes, SceInt32 maxOut)
{
	float resampled[NAAC_RESAMPLE_MAX];
	SceInt32 written;
	SceInt32 frame;
	float *pcm;
	SceInt32 i;
	SceInt32 ret;

	written = 0;
	if (handle == NULL || handle->magic != NAAC_MAGIC)
		return -2;
	if (handle->initialized == 0) {
		if (outBytes != NULL)
			*outBytes = 0;
		return -2;
	}
	if (outBytes == NULL)
		return -1;
	if (handle->flushFrames == 0) {
		*outBytes = 0;
		return 0;
	}
	if (out == NULL) {
		*outBytes = 0;
		return -1;
	}
	frame = handle->numChannels << 10;
	pcm = handle->pcm;
	if (frame < 0) {
		*outBytes = 0;
		return -1;
	}
	if (naacResamplerProcess(handle->resampler, pcm, handle->pcmCount, resampled, frame) == 2) {
		handle->convert(pcm, NULL, 0);
		for (i = 0; i < frame; i++)
			pcm[i] = 0.0f;
		handle->pcmCount = frame;
		if (naacResamplerProcess(handle->resampler, pcm, frame, resampled, frame) == 1) {
			ret = naacEncodeFrame(handle->core, resampled, 0, out, &written, maxOut,
				handle->work);
			handle->coreStatus = ret;
			if (ret == 0) {
				if (--handle->flushFrames == 0)
					SceAacencInternal_C1876820(handle);
				*outBytes = written;
				return ret;
			}
		}
	}
	*outBytes = written;
	return -4;
}

SceInt32 SceAacencInternal_9EB15569(NaacHandle *handle, SceInt32 format, NaacFrameSize *size)
{
	if (handle == NULL || handle->magic != NAAC_MAGIC || handle->initialized == 0)
		return -2;
	if (size == NULL)
		return -1;
	handle->pcmFormat = format;
	switch (format) {
	case 0:
		handle->bytesPerSample = 2;
		handle->convert = naacConvertPcmInt16;
		break;
	case 1:
		handle->bytesPerSample = 3;
		handle->convert = naacConvertPcmInt24;
		break;
	case 2:
		handle->bytesPerSample = 4;
		handle->convert = naacConvertPcmInt32;
		break;
	case 3:
		handle->bytesPerSample = 4;
		handle->convert = naacConvertPcmFloat32;
		break;
	default:
		return -1;
	}
	size->inputBytes = handle->bytesPerSample * (handle->numChannels << 10);
	size->maxOutputBytes = 777 * handle->numChannels + 125;
	return 0;
}

SceInt32 SceAacencInternal_C58CA5A8(NaacHandle *handle, SceInt32 *delay)
{
	if (handle == NULL || handle->magic != NAAC_MAGIC)
		return -2;
	if (handle->initialized == 0) {
		if (delay != NULL)
			*delay = 0;
		return -2;
	}
	if (delay == NULL)
		return -1;
	*delay = handle->delay;
	return 0;
}

SceInt32 SceAacencInternal_88BF7DA5(NaacHandle *handle, SceUInt32 mode)
{
	if (handle == NULL || handle->magic != NAAC_MAGIC)
		return -2;
	if (mode > 1)
		return -1;
	if (handle->initialized == 0)
		return -2;
	__f98aacSetHeaderMode(handle->core, mode, handle->programConfigSize, handle->programConfig);
	return 0;
}

SceInt32 SceAacencInternal_B8BEEDE6(NaacHandle *handle, const void *in, SceInt32 inputBytes,
	SceUInt8 *out, SceInt32 *outBytes, SceInt32 maxOut)
{
	float resampled[NAAC_RESAMPLE_MAX];
	SceInt32 written;
	SceInt32 flushing;
	SceInt32 frame;
	SceInt32 samples;
	float *pcm;
	SceInt32 i;
	SceInt32 ret;

	written = 0;
	if (handle == NULL || handle->magic != NAAC_MAGIC)
		return -2;
	if (handle->initialized == 0) {
		if (outBytes != NULL)
			*outBytes = 0;
		return -2;
	}
	if (outBytes == NULL)
		return -1;
	if (in == NULL && inputBytes == 0) {
		if (handle->flushFrames == 0) {
			*outBytes = 0;
			return 0;
		}
		flushing = 1;
	} else {
		if (in == NULL || inputBytes < 0) {
			*outBytes = 0;
			return -1;
		}
		flushing = 0;
	}
	if (out == NULL) {
		*outBytes = 0;
		return -1;
	}
	frame = handle->numChannels << 10;
	pcm = handle->pcm;
	samples = inputBytes / handle->bytesPerSample;
	if (frame < samples) {
		*outBytes = 0;
		return -1;
	}
	if (naacResamplerProcess(handle->resampler, pcm, handle->pcmCount, resampled, frame) == 2) {
		handle->convert(pcm, in, samples);
		for (i = samples; i < frame; i++)
			pcm[i] = 0.0f;
		handle->pcmCount = frame;
		if (naacResamplerProcess(handle->resampler, pcm, frame, resampled, frame) == 1) {
			ret = naacEncodeFrame(handle->core, resampled, 0, out, &written, maxOut,
				handle->work);
			handle->coreStatus = ret;
			if (ret == 0) {
				if (flushing != 0) {
					if (--handle->flushFrames == 0)
						SceAacencInternal_C1876820(handle);
				} else {
					handle->flushFrames = (handle->delay + NAAC_FRAME_LENGTH - 1) /
						NAAC_FRAME_LENGTH + 1;
				}
				*outBytes = written;
				return ret;
			}
		}
	}
	*outBytes = written;
	return -4;
}

SceInt32 SceAacencInternal_30D75275(NaacHandle *handle, SceUInt8 *out, SceInt32 *outBytes,
	SceInt32 maxOut)
{
	SceInt32 written;
	SceInt32 ret;

	written = 0;
	if (handle == NULL || handle->magic != NAAC_MAGIC)
		return -2;
	if (handle->initialized == 0) {
		ret = -2;
	} else if (out == NULL) {
		ret = -1;
	} else {
		if (outBytes == NULL)
			return -1;
		ret = 0;
		if (handle->flushFrames != 0)
			ret = naacFlush(handle, out, &written, maxOut);
		*outBytes = written;
		return ret;
	}
	if (outBytes != NULL)
		*outBytes = 0;
	return ret;
}

SceInt32 SceAacencInternal_7EC218B7(NaacHandle *handle, void *buffer, SceInt32 *size)
{
	SceInt32 value;
	SceInt32 ret;

	if (handle == NULL)
		return -2;
	if (handle->magic != NAAC_MAGIC)
		return -2;
	value = 0;
	ret = -2;
	if (handle->initialized != 0) {
		ret = -1;
		if (size != NULL || buffer != NULL) {
			value = handle->adifHeaderSize;
			ret = 0;
			if (buffer != NULL)
				memcpy(buffer, handle->adifHeader, handle->adifHeaderSize);
		}
	}
	if (size != NULL)
		*size = value;
	return ret;
}

SceInt32 SceAacencInternal_50891A4F(NaacHandle *handle, void *buffer, SceInt32 *size)
{
	SceInt32 value;
	SceInt32 ret;

	if (handle == NULL)
		return -2;
	if (handle->magic != NAAC_MAGIC)
		return -2;
	value = 0;
	ret = -2;
	if (handle->initialized != 0) {
		ret = -1;
		if (size != NULL || buffer != NULL) {
			value = handle->plainProgramConfigSize;
			ret = 0;
			if (buffer != NULL)
				memcpy(buffer, handle->plainProgramConfig, handle->plainProgramConfigSize);
		}
	}
	if (size != NULL)
		*size = value;
	return ret;
}

SceInt32 SceAacencInternal_118F588C(void)
{
	return sizeof(NaacWork);
}

SceInt32 naacCreateSetup(NaacSetup **out, SceInt32 mode, SceInt32 bitRate,
	SceInt32 numChannels, float sampleRate, NaacRateLimit *limit, NaacWork *work,
	SceUInt32 useTns, SceUInt32 useMs, SceInt32 dualMono)
{
	NaacRateMode fallback;
	const NaacRateMode *entry;
	const NaacRateMode *row;
	NaacSetup *setup;
	SceUInt32 tools;
	SceInt32 channels;
	SceInt32 perChannel;
	float rate;
	SceInt32 ret;

	ret = -1;
	setup = NULL;
	rate = sampleRate;
	channels = naacChannelCount[numChannels];
	if (rate < 0.0f)
		goto out;
	if (rate == 0.0f)
		rate = limit->sampleRate;
	if (channels <= 0)
		goto out;
	perChannel = bitRate / channels;
	if (perChannel < 4000 || (float)perChannel > rate * 6.0f)
		goto out;
	if (numChannels <= 0)
		goto out;
	if (numChannels > 8)
		goto out;

	setup = &work->setup;
	setup->limit = limit;
	setup->bitRate = bitRate;
	setup->mode = mode;
	setup->sampleRate = rate;
	row = NULL;
	for (entry = naacRateModeTables[numChannels - 1]; entry->minBitRate > 0; entry++) {
		if (perChannel >= entry->minBitRate && perChannel < entry->maxBitRate &&
		    (rate == 0.0f || (entry->minSampleRate <= rate && entry->maxSampleRate >= rate))) {
			row = entry;
			break;
		}
	}
	if (row == NULL) {
		if (perChannel > (SceInt32)(rate * 6.0f)) {
			setup = NULL;
			goto out;
		}
		fallback.minBitRate = 0;
		fallback.maxBitRate = 0;
		fallback.minSampleRate = 0.0f;
		fallback.sampleRate = rate;
		fallback.maxSampleRate = 0.0f;
		fallback.tools = channels == 1 ? NAAC_TOOL_TNS : NAAC_TOOL_IS | NAAC_TOOL_TNS;
		row = &fallback;
	}
	if (row->sampleRate == 0.0f) {
		setup = NULL;
		goto out;
	}
	tools = row->tools;
	setup->tools = tools;
	if (rate == 0.0f)
		setup->sampleRate = row->sampleRate;
	if (useTns == 0) {
		tools &= ~NAAC_TOOL_TNS;
		setup->tools = tools;
	}
	if (useMs == 0) {
		tools &= ~NAAC_TOOL_MS;
		setup->tools = tools;
	}
	ret = __f98aacInitChannelMappingFromConfiguration(&setup->mapping, work, numChannels,
		mode == 0, tools & NAAC_TOOL_TNS, tools & NAAC_TOOL_MS, tools & NAAC_TOOL_IS, dualMono);
	if (ret != 0) {
		ret = -4;
		setup = NULL;
	}
out:
	*out = setup;
	return ret;
}

void *naacInternalKeep[] = { naacFillProgramConfig, naacMakeAdifHeader, naacMakeProgramConfig };
