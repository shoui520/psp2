/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * SceNpUtility lookup wrapper (0x810e2d40..0x810e35f0), Base64 codec
 * (0x810e3778..0x810e3968), SHA-1 hex helper, /CONFIG/DATE auto_summer_time
 * helper, and SceVshBridge app-key / RTC configuration wrappers.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <rtc.h>
#include <std/string>
extern "C" {
#include <libsha1.h>
}

#include "calrev_common.h"

extern "C" {
/* SceNpUtility internal calls (0x810e2d40..0x810e35f0) */
SceInt32 SceNpUtility_08893FA1(SceInt32 arg);
SceInt32 SceNpUtility_14437509(SceInt32 arg, void *buf, SceSize size);
SceInt32 SceNpUtility_16954FFF(void);
SceInt32 SceNpUtility_17385829(SceInt32 arg);
SceInt32 SceNpUtility_23B387A5(SceInt32 arg, const void *inBuf, void *outBuf);
SceInt32 SceNpUtility_25D26B6F(SceInt32 arg);
SceInt32 SceNpUtility_26B4AC00(SceInt32 arg);
SceInt32 SceNpUtility_31D3542E(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_4013244C(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_418E1324(SceInt32 arg);
SceInt32 SceNpUtility_44A2F444(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_485F368A(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_4A3FDD3B(SceInt32 arg, SceInt32 mode, SceInt32 flags);
SceInt32 SceNpUtility_4A479D1D(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_548625FC(SceInt32 arg);
SceInt32 SceNpUtility_54C48F92(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_5D6FC99E(SceInt32 flag);
SceInt32 SceNpUtility_5FC4B7D5(SceInt32 arg);
SceInt32 SceNpUtility_6C1161AD(SceInt32 arg);
SceInt32 SceNpUtility_6DF884DA(SceInt32 arg);
SceInt32 SceNpUtility_7A86C37E(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_7BC7E7F7(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_944FE83C(SceInt32 arg);
SceInt32 SceNpUtility_9D8E0730(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_9F142A92(SceInt32 arg);
SceInt32 SceNpUtility_A0991531(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_B2FD5E9D(SceInt32 arg);
SceInt32 SceNpUtility_B5711AF9(SceInt32 arg, SceInt32 optA, SceInt32 optB);
SceInt32 SceNpUtility_B9FFB253(SceInt32 arg);
SceInt32 SceNpUtility_C2598A46(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_C9283605(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_CD3A3712(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_E38548AB(SceInt32 arg);
SceInt32 SceNpUtility_E64B4101(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_ED2B86ED(SceInt32 arg, void *outBuf);
SceInt32 SceNpUtility_F4B21646(SceInt32 arg, void *outBuf);
} /* extern "C" */

/* Pure C FIPS 180-4 SHA-1 block compression core for libSceSha1 (0x810f87c8) */
extern "C" uint32_t *Sha1Transform(uint32_t block[16], uint32_t state[5])
{
	uint32_t a = state[0];
	uint32_t b = state[1];
	uint32_t c = state[2];
	uint32_t d = state[3];
	uint32_t e = state[4];

	for (int round = 0; round < 80; ++round) {
		uint32_t word;
		if (round < 16) {
			word = block[round];
		} else {
			uint32_t mixed = block[(round - 3) & 15] ^
					 block[(round - 8) & 15] ^
					 block[(round - 14) & 15] ^
					 block[(round - 16) & 15];
			word = (mixed << 1) | (mixed >> 31);
			block[round & 15] = word;
		}

		uint32_t mix;
		uint32_t k;
		if (round < 20) {
			mix = (b & c) | ((~b) & d);
			k = 0x5A827999u;
		} else if (round < 40) {
			mix = b ^ c ^ d;
			k = 0x6ED9EBA1u;
		} else if (round < 60) {
			mix = (b & c) | (b & d) | (c & d);
			k = 0x8F1BBCDCu;
		} else {
			mix = b ^ c ^ d;
			k = 0xCA62C1D6u;
		}

		uint32_t next = ((a << 5) | (a >> 27)) + mix + e + k + word;
		e = d;
		d = c;
		c = (b << 30) | (b >> 2);
		b = a;
		a = next;
	}

	state[0] += a;
	state[1] += b;
	state[2] += c;
	state[3] += d;
	state[4] += e;
	return state + 5;
}

namespace calrev {

namespace {

static const char kBase64Table[65] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static SceInt32 MapNpLookupErr(SceInt32 err)
{
	switch (err) {
	case kErrNpLookupAlreadyInit:
	case kErrNpLookupNotInit:
	case kErrNpLookupNoMem:
	case kErrNpLookupInvalidArg:
	case kErrNpLookupNotFound:
	case kErrNpLookupAborted:
	case kErrNpLookupTimeout:
	case kErrNpLookupBusy:
		return err;
	default:
		return err;
	}
}

} /* namespace */

/* 0x810e2d40: SceNpUtility lookup initialization sequence */
SceInt32 NpLookupInitWrapper(SceUInt32 mode, SceInt32 optA, SceInt32 optB,
			     SceInt32 optC, SceInt32 optD)
{
	if (SceNpUtility_16954FFF() != 0)
		return kErrNpLookupAlreadyInit;

	if (mode > 1u) {
		if (mode > 2u)
			return kErrNpLookupInvalidArg;
		SceNpUtility_B5711AF9(0, optC, optD);
	} else if (mode != 0u) {
		SceNpUtility_4A3FDD3B(0, optA, optB);
	} else {
		SceNpUtility_5FC4B7D5(0);
	}

	SceInt32 ret = SceNpUtility_E38548AB(0);
	if (ret < 0)
		return ret;

	ret = SceNpUtility_9F142A92(0);
	if (ret < 0) {
		SceNpUtility_26B4AC00(0);
		return ret;
	}

	ret = SceNpUtility_17385829(0);
	if (ret < 0) {
		SceNpUtility_6DF884DA(0);
		SceNpUtility_26B4AC00(0);
		return ret;
	}

	SceNpUtility_5D6FC99E(1);
	return SCE_OK;
}

/* 0x810e2df2: SceNpUtility lookup shutdown */
SceInt32 NpLookupTermWrapper()
{
	SceInt32 ret = sceNpLookupTerm();
	if (ret < 0)
		return MapNpLookupErr(ret);
	SceNpUtility_5D6FC99E(0);
	SceNpUtility_6DF884DA(0);
	SceNpUtility_26B4AC00(0);
	return SCE_OK;
}

/* 0x810e2e2a..0x810e35f0: Query NP user avatar/profile info via SceNpUtility */
SceInt32 NpLookupQueryUserProfile(const char *onlineId, paf::string &outAvatarUrl)
{
	if (onlineId == NULL || onlineId[0] == '\0')
		return kErrNpLookupInvalidArg;
	if (SceNpUtility_16954FFF() == 0)
		return kErrNpLookupNotInit;

	SceInt32 titleCtx = SceNpUtility_08893FA1(0);
	if (titleCtx < 0)
		return MapNpLookupErr(titleCtx);

	char profileBuf[256];
	sce_paf_memset(profileBuf, 0, sizeof(profileBuf));
	SceInt32 ret = SceNpUtility_23B387A5(titleCtx, onlineId, profileBuf);
	if (ret >= 0) {
		SceNpUtility_14437509(titleCtx, profileBuf, sizeof(profileBuf));
		SceNpUtility_31D3542E(titleCtx, profileBuf);
		SceNpUtility_4013244C(titleCtx, profileBuf);
		SceNpUtility_44A2F444(titleCtx, profileBuf);
		SceNpUtility_485F368A(titleCtx, profileBuf);
		SceNpUtility_4A479D1D(titleCtx, profileBuf);
		SceNpUtility_54C48F92(titleCtx, profileBuf);
		SceNpUtility_7A86C37E(titleCtx, profileBuf);
		SceNpUtility_7BC7E7F7(titleCtx, profileBuf);
		SceNpUtility_9D8E0730(titleCtx, profileBuf);
		SceNpUtility_A0991531(titleCtx, profileBuf);
		SceNpUtility_C2598A46(titleCtx, profileBuf);
		SceNpUtility_C9283605(titleCtx, profileBuf);
		SceNpUtility_CD3A3712(titleCtx, profileBuf);
		SceNpUtility_E64B4101(titleCtx, profileBuf);
		SceNpUtility_ED2B86ED(titleCtx, profileBuf);
		SceNpUtility_F4B21646(titleCtx, profileBuf);
		outAvatarUrl = profileBuf;
	}

	SceNpUtility_25D26B6F(titleCtx);
	SceNpUtility_418E1324(titleCtx);
	SceNpUtility_548625FC(titleCtx);
	SceNpUtility_6C1161AD(titleCtx);
	SceNpUtility_944FE83C(titleCtx);
	SceNpUtility_B2FD5E9D(titleCtx);
	SceNpUtility_B9FFB253(titleCtx);

	return MapNpLookupErr(ret);
}

/* 0x810e3778: RFC 4648 Base64 encoder */
SceInt32 Base64Encode(const SceUInt8 *src, SceSize srcLen, paf::string &outStr)
{
	if (src == NULL && srcLen > 0)
		return kErrPafInvalidArg;
	outStr.clear();
	size_t i = 0;
	while (i < srcLen) {
		SceUInt32 a = src[i++];
		SceUInt32 b = (i < srcLen) ? src[i++] : 0;
		SceUInt32 c = (i < srcLen) ? src[i++] : 0;
		SceUInt32 triple = (a << 16) | (b << 8) | c;

		char quad[4];
		quad[0] = kBase64Table[(triple >> 18) & 0x3Fu];
		quad[1] = kBase64Table[(triple >> 12) & 0x3Fu];
		quad[2] = kBase64Table[(triple >> 6) & 0x3Fu];
		quad[3] = kBase64Table[triple & 0x3Fu];
		outStr.append(quad, 4);
	}
	size_t rem = srcLen % 3;
	if (rem == 1 && outStr.size() >= 2) {
		outStr[outStr.size() - 1] = '=';
		outStr[outStr.size() - 2] = '=';
	} else if (rem == 2 && outStr.size() >= 1) {
		outStr[outStr.size() - 1] = '=';
	}
	return SCE_OK;
}

/* 0x810e385c: RFC 4648 Base64 decoder */
SceInt32 Base64Decode(const char *src, SceSize srcLen, paf::string &outBytes)
{
	if (src == NULL && srcLen > 0)
		return kErrPafInvalidArg;
	outBytes.clear();
	SceUInt32 accum = 0;
	int bits = 0;
	for (SceSize i = 0; i < srcLen; ++i) {
		char ch = src[i];
		if (ch == '=')
			break;
		const char *p = sce_paf_strchr(kBase64Table, ch);
		if (p == NULL)
			continue;
		accum = (accum << 6) | (SceUInt32)(p - kBase64Table);
		bits += 6;
		if (bits >= 8) {
			bits -= 8;
			char byteVal = (char)((accum >> bits) & 0xFFu);
			outBytes.append(&byteVal, 1);
		}
	}
	return SCE_OK;
}

/* SHA-1 digest hex formatter (0x810dcde0..0x810dd0c4 / 0x810f87c8) */
SceInt32 ComputeSha1Hex(const void *data, SceSize len, paf::string &outHex)
{
	if (data == NULL && len > 0)
		return kErrSha1Invalid;

	SceUChar8 digest[SCE_SHA1_DIGEST_SIZE];
	sce_paf_memset(digest, 0, sizeof(digest));
	if (len > 0) {
		if (sceSha1Digest(data, static_cast<SceUInt32>(len), digest) != 0)
			return kErrSha1Invalid;
	} else {
		SceSha1Context ctx;
		if (sceSha1BlockInit(&ctx) != 0)
			return kErrSha1Invalid;
		if (sceSha1BlockResult(&ctx, digest) != 0)
			return kErrSha1Invalid;
	}

	outHex.clear();
	for (int i = 0; i < SCE_SHA1_DIGEST_SIZE; ++i) {
		char hbuf[4];
		sce_paf_snprintf(hbuf, sizeof(hbuf), "%02x", (unsigned int)digest[i]);
		outHex += hbuf;
	}
	return SCE_OK;
}

/* 0x810e35f0: Check /CONFIG/DATE auto_summer_time and sync VSH RTC config */
SceInt32 CheckAutoSummerTimeSetting(bool *outEnabled)
{
	SceInt32 val = 0;
	SceInt32 ret = sceRegMgrGetKeyInt("/CONFIG/DATE", "auto_summer_time", &val);
	if (outEnabled != NULL)
		*outEnabled = (ret >= 0 && val != 0);

	if (ret >= 0) {
		SceRtcTick netTick;
		if (sceRtcGetCurrentAdNetworkTick(&netTick) >= 0) {
			_vshRtcSetCurrentTick(&netTick);
			vshRtcSetConf(0, val);
			_vshAppMgrSystemParamDateTimeSetConf(0, val);
		}
	}
	return ret;
}

/* 0x810fa35c: Generate app-specific key via SceVshBridge */
SceInt32 GenerateCalendarAppKey(SceUInt8 *outKey, SceSize keySize)
{
	if (outKey == NULL || keySize == 0)
		return kErrVshBridgeInvalid;
	SceInt32 ret = _vshSblSsGenerateAppKey(outKey, keySize, 0);
	return (ret < 0) ? kErrVshBridgeFailed : SCE_OK;
}

} /* namespace calrev */
