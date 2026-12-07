#include "naac_front.h"
#include <libkernel/libkernel.h>

/* the public SceAacenc library: each call forwards to SceAacencInternal and turns its negative error into
 * 0x806B0000 | -error */
static inline SceUInt32 naacPublicError(SceInt32 ret)
{
	return (ret & NAAC_PUBLIC_ERROR_BASE) - ret;
}

SceInt32 SceAacenc_03C4FED0(void)
{
	return SceAacencInternal_118F588C();
}

SceUInt32 SceAacenc_FCF8B786(NaacHandle **out, NaacWork *work)
{
	return naacPublicError(SceAacencInternal_71BDD121(out, work));
}

SceUInt32 SceAacenc_5CB16FD6(NaacHandle *handle)
{
	return naacPublicError(SceAacencInternal_B3004C1B(handle));
}

SceUInt32 SceAacenc_F5F58A6B(NaacHandle *handle, const NaacEncoderParam *param)
{
	NaacEncoderParam local;

	local.numChannels = param->numChannels;
	local.sampleRate = param->sampleRate;
	local.bitRate = param->bitRate;
	local.bandwidth = param->bandwidth;
	local.headerType = param->headerType;
	local.useTns = param->useTns;
	local.useMs = param->useMs;
	local.useLowpass = param->useLowpass;
	local.channelMap = param->channelMap;
	local.channelLimit = param->channelLimit;
	local.comment = param->comment;
	local.copyrightIdPresent = param->copyrightIdPresent;
	local.originalCopy = param->originalCopy;
	local.home = param->home;
	local.dualMono = param->dualMono;
	local.quality = param->quality;
	sceClibMemcpy_safe(local.copyright.id, param->copyright.id, sizeof(local.copyright.id));
	sceClibMemcpy_safe(&local.mixdown, &param->mixdown, sizeof(local.mixdown));
	sceClibMemcpy_safe(local.copyright.pad, param->copyright.pad, sizeof(local.copyright.pad));
	return naacPublicError(SceAacencInternal_C867CE87(handle, &local));
}

SceUInt32 SceAacenc_98A9AF7C(NaacHandle *handle)
{
	return naacPublicError(SceAacencInternal_C1876820(handle));
}

SceUInt32 SceAacenc_93EFB09C(NaacHandle *handle, SceInt32 format, NaacFrameSize *size)
{
	return naacPublicError(SceAacencInternal_9EB15569(handle, format, size));
}

SceUInt32 SceAacenc_0EDE0FBD(NaacHandle *handle, SceInt32 *delay)
{
	return naacPublicError(SceAacencInternal_C58CA5A8(handle, delay));
}

SceUInt32 SceAacenc_FCB3AEF4(NaacHandle *handle, const void *in, SceInt32 inputBytes, SceUInt8 *out,
			     SceInt32 *outBytes, SceInt32 maxOut)
{
	return naacPublicError(SceAacencInternal_B8BEEDE6(handle, in, inputBytes, out, outBytes, maxOut));
}

SceUInt32 SceAacenc_EF8BD582(NaacHandle *handle, SceUInt32 mode)
{
	return naacPublicError(SceAacencInternal_88BF7DA5(handle, mode));
}

SceUInt32 SceAacenc_E539FF41(NaacHandle *handle, SceUInt8 *out, SceInt32 *outBytes, SceInt32 maxOut)
{
	return naacPublicError(SceAacencInternal_30D75275(handle, out, outBytes, maxOut));
}

SceUInt32 SceAacenc_61BA27BC(NaacHandle *handle, void *buffer, SceInt32 *size)
{
	return naacPublicError(SceAacencInternal_7EC218B7(handle, buffer, size));
}

SceUInt32 SceAacenc_49ADDF5C(NaacHandle *handle, void *buffer, SceInt32 *size)
{
	return naacPublicError(SceAacencInternal_50891A4F(handle, buffer, size));
}

