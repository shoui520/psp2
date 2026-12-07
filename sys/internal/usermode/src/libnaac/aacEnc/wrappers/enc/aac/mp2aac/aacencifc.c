/*
 * aacEnc/wrappers/enc/aac/mp2aac/aacencifc.c: the mp2aac core interface, the psychoacoustic model, the
 * quantiser loop and the bitstream encoder behind one instance.
 */
#include "naac_front.h"

#define AACENCIFC_FILE	"../../aacEnc/wrappers/enc/aac/mp2aac/aacencifc.c"

#define AAC_FRAME_LENGTH	1024

/* the sampling_frequency_index table */
static const SceInt32 naacSamplingFrequency[] = {
	96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 0,
};

SceInt32 __f98aacSetHeaderMode(NaacCoreInstance *core, SceInt32 mode, SceInt32 size, const SceUInt8 *data)
{
	core->header.mode = mode;
	core->header.data = data;
	core->header.size = size;
	return 0;
}

void __f98aacClose(NaacSetup *setup)
{
	if (setup != NULL)
		__f98aacReleaseChannelMapping(&setup->mapping);
}

static SceInt32 aacOpen2(NaacHeaderState *state, NaacCoreInstance *core, NaacSetup *setup, void *work,
			 const SceInt32 *channelIndex, const SceInt32 *channelStride, const NaacCopyright *copyright,
			 SceUInt32 originalCopy, SceUInt32 home, SceInt32 quality, float bandwidth)
{
	SceInt32 sampleRate;
	SceInt32 bitRate;
	SceInt32 profile;
	SceInt32 headerType;
	SceInt32 sfi;
	SceInt32 ret;
	SceInt32 i;

	bitRate = setup->bitRate;
	profile = setup->mode;
	headerType = setup->limit->headerType;
	state->flags = (setup->tools & 0x20) != 0;
	if (core == NULL)
		return __f98ReportError(AACENCIFC_FILE, 596, "aacOpen2", "out of memory");

	core->numChannels = setup->mapping.channelConfig;
	for (i = 0; i < core->numChannels; i++) {
		core->channelIndex[i] = channelIndex[i];
		core->channelStride[i] = channelStride[i];
	}

	sampleRate = (SceInt32)setup->sampleRate;
	for (sfi = 0; naacSamplingFrequency[sfi] != 0; sfi++) {
		if (sampleRate == naacSamplingFrequency[sfi])
			break;
	}
	if (naacSamplingFrequency[sfi] == 0)
		return __f98ReportError(AACENCIFC_FILE, 616, "aacOpen2", "wrong samplerate");
	core->info.samplingFrequencyIndex = sfi;
	core->frameLength = AAC_FRAME_LENGTH;

	ret = __f98CreatePsychoacoustic(state, work, &core->psy, core->numChannels, AAC_FRAME_LENGTH, bitRate,
					&setup->mapping, (float)sampleRate, bandwidth);
	if (ret != 0)
		return ret;
	ret = __f98CreateLoopKernel(state, &core->loop, &core->psy.config, &setup->mapping,
				    work, AAC_FRAME_LENGTH);
	if (ret != 0)
		return ret;
	ret = __f98CreateBitstreamEncoder(state, &core->bitstream, &core->psy.config, work, sampleRate, bitRate,
					  AAC_FRAME_LENGTH, 0, profile, &setup->mapping, 3, headerType == 1, quality,
					  originalCopy, home);
	if (ret != 0)
		return ret;
	core->info.bitRate = bitRate;
	core->info.profile = profile;

	if (copyright == NULL) {
		core->copyright = NULL;
		return 0;
	}
	naacGetBitBuffer(work, 3, 73);
	if (core->copyright == NULL)
		return __f98ReportError(AACENCIFC_FILE, 727, "aacOpen2", "out of memory");
	for (i = 0; i < 9; i++)
		naacBitBufWrite(core->copyright, copyright->id[i], 8);
	return 0;
}

SceInt32 __f98aacOpen(NaacHeaderState *headerState, NaacCoreInstance **core, NaacSetup *setup, void *work,
		      const SceInt32 *channelIndex, const SceInt32 *channelStride, const NaacCopyright *copyright,
		      SceUInt32 originalCopy, SceUInt32 home, SceInt32 quality, float bandwidth)
{
	NaacCoreInstance *instance;
	SceInt32 ret;

	if (setup == NULL) {
		*core = NULL;
		return __f98ReportError(AACENCIFC_FILE, 448, "__f98aacOpen", "invalid procedure parameters");
	}
	if (setup->limit->useLowpass != 0 && headerState == NULL)
		headerState = naacGetHeaderState(work, 1);
	instance = *core;
	ret = aacOpen2(headerState, instance, setup, work, channelIndex, channelStride, copyright, originalCopy, home,
		       quality, bandwidth);
	if (ret != 0)
		instance = NULL;
	*core = instance;
	if (setup->limit->useLowpass != 0)
		naacClearHeaderState(headerState);
	return ret;
}

SceInt32 naacEncodeFrame(NaacCoreInstance *core, float *in, SceInt32 flags, SceUInt8 *out, SceInt32 *outBytes,
			 SceInt32 maxOut, void *work)
{
	SceInt32 targetBits[9];
	SceInt32 written;
	SceInt32 ret;
	SceInt32 i;

	for (i = 0; i < core->numChannels; i++)
		naacCopyFloatStride(in + core->channelIndex[i], core->channelStride[i],
				    core->input + core->frameLength * i, 1, core->frameLength);
	ret = naacAdvancePsychoacoustic(&core->psy, core->input);
	if (ret != 0)
		return ret;
	ret = __f98AdvanceBitstreamEncoder(core->bitstream, core->psy.psyOut, &core->psy.map,
					   core->psy.blockType, flags, targetBits, &core->header, core->info.maxFrameBits);
	if (ret != 0)
		return ret;
	ret = __f98AdvanceLoopKernel(core->loop, core->psy.psyOut, &core->psy.map,
				     targetBits);
	if (ret != 0)
		return ret;
	ret = __f98WriteBitstream(core->bitstream, core->loop, core->copyright, &written, out, &core->header, maxOut,
				  work);
	*outBytes = written;
	return ret;
}

SceInt32 __f98aacGetInfo(NaacCoreInstance *core, NaacCoreInfo **info)
{
	if (core == NULL)
		return __f98ReportError(AACENCIFC_FILE, 976, "__f98aacGetInfo", "invalid procedure parameters");
	*info = &core->info;
	core->info.sampleRate = core->psy.config.param[0].sampleRate;
	core->info.bandwidth = core->psy.config.param[0].thrParam.bandwidth;
	core->info.maxOutputBytes = 768 * core->numChannels;
	core->info.delay = core->frameLength + core->frameLength / 16;
	return 0;
}

SceInt32 __f98aacSetOption(NaacRateLimit *limit, SceInt32 option, const void *value)
{
	switch (option) {
	case 0:
		limit->headerType = *(const SceUInt32 *)value;
		return 0;
	case 2:
		limit->sampleRate = *(const float *)value;
		return 0;
	case 8:
		limit->useLowpass = 0;
		return 0;
	default:
		return __f98ReportError(AACENCIFC_FILE, 1019, "__f98aacSetOption", "invalid function parameter");
	}
}

SceInt32 __f98aacInitOptions(NaacRateLimit **limit)
{
	(*limit)->headerType = 0;
	(*limit)->sampleRate = 0.0f;
	(*limit)->useLowpass = 1;
	return 0;
}

NaacBitBuf *__f98aacGetBitBuffer(NaacCoreInstance *core)
{
	return __f98GetBitstreamBitBuffer(core->bitstream);
}
