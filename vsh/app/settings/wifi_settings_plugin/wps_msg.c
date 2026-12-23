/*
 * wps_msg.c - WPS EAPOL/WSC message builders, parsers, HMAC/KDF verification,
 * and fragmented EAPOL send/receive (0x811985f4..0x8119ab8c).
 */

#include "wps_internal.h"
#include <kernel.h>
#include <net.h>

static const SceUInt8 s_wfaVendorId[3] = { 0x00, 0x37, 0x2A };
static const SceUInt8 s_wfaVendorType[4] = { 0x00, 0x00, 0x00, 0x01 };
static const SceUInt8 s_wpsPrimaryDevOui[4] = { 0x00, 0x50, 0xF2, 0x04 };
static const SceUInt8 s_eapolFragAckTemplate[18] = {
	0x01, 0x00, 0x00, 0x0E, 0x02, 0x00, 0x00, 0x0E,
	0xFE, 0x00, 0x37, 0x2A, 0x00, 0x00, 0x00, 0x01,
	0x06, 0x00
};

SceInt32 wpsBuildEapolStart(void *outBuf, SceUInt32 cap, SceUInt32 *outLen)
{
	SceUInt8 hdr[4];

	*outLen = 4;
	if (cap < 4)
		return 1;
	hdr[0] = 1;
	hdr[1] = 1;
	hdr[2] = 0;
	hdr[3] = 0;
	sceClibMemcpy_safe(outBuf, hdr, 4);
	return 0;
}

static SceInt32 wpsSerializeRawFields(const WpsAttrSpec *specs, SceUInt32 count,
                                      SceUInt8 *dst, SceUInt32 expectedLen)
{
	SceUInt8 *cur = dst;
	SceUInt32 i;

	if (specs == NULL || dst == NULL)
		return 1;

	for (i = 0; i < count; i++) {
		SceUInt16 len = specs[i].len;
		if (specs[i].ptr != NULL) {
			sceClibMemcpy_safe(cur, specs[i].ptr, len);
		} else if (len == 1) {
			SceUInt8 v = (SceUInt8)specs[i].scalar;
			sceClibMemcpy_safe(cur, &v, 1);
		} else if (len == 2) {
			SceUInt16 v = sceNetHtons((SceUInt16)specs[i].scalar);
			sceClibMemcpy_safe(cur, &v, 2);
		} else {
			return 1;
		}
		cur += len;
	}

	if ((SceUInt32)(cur - dst) == expectedLen && cur >= dst)
		return 0;
	return 1;
}

SceInt32 wpsBuildEapIdentityResp(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, SceUInt8 eapId)
{
	WpsAttrSpec specs[64];

	*outLen = 38;
	if (cap < 38)
		return 1;

	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].len = 1; specs[0].scalar = 1;
	specs[1].len = 1; specs[1].scalar = 0;
	specs[2].len = 2; specs[2].scalar = 34;
	specs[3].len = 1; specs[3].scalar = 2;
	specs[4].len = 1; specs[4].scalar = eapId;
	specs[5].len = 2; specs[5].scalar = 34;
	specs[6].len = 1; specs[6].scalar = 1;
	specs[7].len = 29; specs[7].ptr = "WFA-SimpleConfig-Enrollee-1-0";

	return wpsSerializeRawFields(specs, 8, (SceUInt8 *)outBuf, 38);
}

static SceInt32 wpsBuildWfaVendorExt(SceUInt8 *dst, SceUInt32 msgType,
                                     const WpsDeviceInfo *info, SceUInt32 *outLen)
{
	WpsTlvBuf tlv;

	wpsTlvBufInitWrite(&tlv, g_wpsWfaExtDesc, dst + 3, 61);
	sceClibMemcpy_safe(dst, s_wfaVendorId, 3);
	*outLen += 3;

	if (info->fields[1].isSet != 0)
		wpsTlvBufWriteInt(&tlv, 0, info->fields[1].val.byteVal);
	else
		wpsTlvBufWriteInt(&tlv, 0, 0x20);
	*outLen += 3;

	if (msgType == 4) {
		wpsTlvBufWriteInt(&tlv, 3, 1);
		*outLen += 3;
	} else if (msgType == 11) {
		if (info->fields[22].isSet != 0) {
			wpsTlvBufWriteInt(&tlv, 4, info->fields[22].val.byteVal);
			*outLen += 3;
		}
	}
	return 0;
}

static SceInt32 wpsSerializeWscAttrs(const WpsAttrSpec *specs, SceInt32 count,
                                     SceUInt8 *outBuf, SceUInt32 cap,
                                     SceUInt32 *outLen, SceUInt32 expectedBodyLen)
{
	SceUInt8 *cur;
	SceInt32 i;

	if (specs == NULL || outBuf == NULL || outLen == NULL)
		return 1;

	cur = outBuf + 18;
	for (i = 0; i < count; i++) {
		SceUInt16 len = specs[i].len;
		if (specs[i].ptr != NULL) {
			if (cap < (SceUInt32)(cur - outBuf) + len + 4 || cur < outBuf)
				return 1;
			if (wpsWriteWscAttr(&cur, specs[i].type, len, specs[i].ptr) != 0)
				return 1;
		} else if (len == 1) {
			SceUInt8 v = (SceUInt8)specs[i].scalar;
			if (cap < (SceUInt32)(cur - outBuf) + len + 4 || cur < outBuf)
				return 1;
			if (wpsWriteWscAttr(&cur, specs[i].type, 1, &v) != 0)
				return 1;
		} else if (len == 2) {
			SceUInt16 v = sceNetHtons((SceUInt16)specs[i].scalar);
			if (cap < (SceUInt32)(cur - outBuf) + len + 4 || cur < outBuf)
				return 1;
			if (wpsWriteWscAttr(&cur, specs[i].type, 2, &v) != 0)
				return 1;
		} else if (len == 4) {
			SceUInt32 v = sceNetHtonl(specs[i].scalar);
			if (cap < (SceUInt32)(cur - outBuf) + len + 4 || cur < outBuf)
				return 1;
			if (wpsWriteWscAttr(&cur, specs[i].type, 4, &v) != 0)
				return 1;
		}
	}

	*outLen = (SceUInt32)(cur - outBuf);
	return ((SceUInt32)(cur - outBuf - 18) == expectedBodyLen) ? 0 : 1;
}

static SceInt32 wpsBuildEapWscHeader(void *outBuf, SceUInt32 totalLen,
                                     SceUInt8 eapCode, SceUInt8 eapId,
                                     SceUInt8 eapType, SceUInt32 opCode)
{
	WpsAttrSpec specs[64];

	if (totalLen < 18)
		return 1;

	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].len = 1; specs[0].scalar = 1;
	specs[1].len = 1; specs[1].scalar = 0;
	specs[2].len = 2; specs[2].scalar = totalLen - 4;
	specs[3].len = 1; specs[3].scalar = eapCode;
	specs[4].len = 1; specs[4].scalar = eapId;
	specs[5].len = 2; specs[5].scalar = totalLen - 4;
	specs[6].len = 1; specs[6].scalar = eapType;
	specs[7].len = 3; specs[7].ptr = s_wfaVendorId;
	specs[8].len = 4; specs[8].ptr = s_wfaVendorType;
	specs[9].len = 1; specs[9].scalar = opCode;
	specs[10].len = 1; specs[10].scalar = 0;

	return wpsSerializeRawFields(specs, 11, (SceUInt8 *)outBuf, 18);
}

static SceInt32 wpsComputeAuthHash(const void *authKey, const void *secretNonce,
                                   const void *pskHalf, SceSize pskHalfLen,
                                   const void *enrolleePub, const void *registrarPub,
                                   void *outHash, SceUInt32 outCap)
{
	SceUInt8 pskDigest[32];
	SceUInt8 psk16[16];
	SceUInt8 buf[416];
	SceUInt8 hash[32];

	if (outCap < 32)
		return 0;
	if (wpsHmacSha256(authKey, pskHalf, pskHalfLen, pskDigest, 32) == 0)
		return 0;

	sceClibMemcpy_safe(psk16, pskDigest, 16);
	sceClibMemcpy_safe(buf, secretNonce, 16);
	sceClibMemcpy_safe(buf + 16, psk16, 16);
	sceClibMemcpy_safe(buf + 32, enrolleePub, 192);
	sceClibMemcpy_safe(buf + 224, registrarPub, 192);

	if (wpsHmacSha256(authKey, buf, 416, hash, 32) == 0)
		return 0;

	sceClibMemcpy_safe(outHash, hash, 32);
	return 32;
}

static SceInt32 wpsVerifyAuthHash(const void *authKey, const void *secretNonce,
                                  const void *pskHalf, SceSize pskHalfLen,
                                  const void *enrolleePub, const void *registrarPub,
                                  const void *expectedHash)
{
	SceUInt8 computed[32];

	if (wpsComputeAuthHash(authKey, secretNonce, pskHalf, pskHalfLen,
	                       enrolleePub, registrarPub, computed, 32) == 0)
		return 0;
	return (sceClibMemcmp(computed, expectedHash, 32) == 0) ? 1 : 0;
}

static SceInt32 wpsVerifyKeyWrapAuth(const void *authKey, const void *data,
                                     SceSize dataLen, const void *expectedKwa)
{
	SceUInt8 digest[32];

	if (wpsHmacSha256(authKey, data, dataLen, digest, 32) == 0)
		return 0;
	return (sceClibMemcmp(digest, expectedKwa, 8) == 0) ? 1 : 0;
}

static SceInt32 wpsComputeMsgAuthenticator(const void *authKey,
                                           const void *msgA, SceSize lenA,
                                           const void *msgB, SceSize lenB,
                                           void *outDigest, SceUInt32 outCap)
{
	SceUInt8 buf[0x2000];
	SceSize total = lenA + lenB;

	if (outCap < 32 || total > sizeof(buf))
		return 0;
	sceClibMemcpy_safe(buf, msgA, lenA);
	sceClibMemcpy_safe(buf + lenA, msgB, lenB);
	if (wpsHmacSha256(authKey, buf, total, outDigest, 32) == 0)
		return 0;
	return 32;
}

static SceInt32 wpsAppendAuthenticatorAndHeader(const SceUInt8 *lastRx, SceUInt32 lastRxLen,
                                                SceUInt8 *outBuf, SceUInt32 cap,
                                                SceUInt32 *ioOutLen, const void *authKey,
                                                SceUInt8 eapCode, SceUInt8 eapId,
                                                SceUInt8 eapType, SceUInt32 opCode)
{
	SceUInt8 digest[32];
	const SceUInt8 *rxBody;
	SceUInt8 *cur;

	sceClibMemset(digest, 0, sizeof(digest));
	if (wpsFindWscPayload(lastRx, lastRxLen, &rxBody) != 0)
		return 1;

	if (wpsComputeMsgAuthenticator(authKey, rxBody, lastRxLen - (SceUInt32)(rxBody - lastRx),
	                               outBuf + 18, *ioOutLen - 18, digest, 32) == 0)
		return 1;

	cur = outBuf + *ioOutLen;
	if (cap < *ioOutLen + 12 || cur < outBuf)
		return 1;
	if (wpsWriteWscAttr(&cur, 0x1005, 8, digest) != 0)
		return 1;

	*ioOutLen = (SceUInt32)(cur - outBuf);
	return wpsBuildEapWscHeader(outBuf, *ioOutLen, eapCode, eapId, eapType, opCode);
}

static SceInt32 wpsEncryptNonceSettings(const void *keyWrapKey, const void *authKey,
                                        const void *nonce, SceUInt32 nonceTag,
                                        SceUInt8 *outBuf, SceUInt32 outCap)
{
	SceUInt8 plain[48];
	SceUInt8 kwa[32];
	SceUInt8 *cur = plain;
	SceInt32 res;

	sceClibMemset(plain, 0, sizeof(plain));
	res = wpsWriteWscAttr(&cur, (SceUInt16)nonceTag, 16, nonce);
	if (res != 0)
		return res;
	if (wpsHmacSha256(authKey, plain, 20, kwa, 32) == 0)
		return 1;
	res = wpsWriteWscAttr(&cur, 0x101E, 8, kwa);
	if (res != 0)
		return res;
	wpsFillRandomBytes(outBuf, outCap);
	wpsAesCbcEncrypt(keyWrapKey, plain, 32, outBuf, outCap);
	return 0;
}

SceInt32 wpsBuildM1(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *paramsPtr)
{
	WpsM1Params *p = (WpsM1Params *)paramsPtr;
	WpsDeviceInfo *info = p->localInfo;
	SceUInt8 wfaExt[64];
	SceUInt8 priDev[16];
	SceUInt16 netShort;
	SceUInt32 wfaLen = 0;
	WpsAttrSpec specs[64];
	SceUInt32 bodyLen;
	SceInt32 res;

	sceClibMemset(wfaExt, 0, sizeof(wfaExt));
	sceClibMemset(priDev, 0, sizeof(priDev));
	netShort = sceNetHtons(info->fields[12].val.halfVal);
	sceClibMemcpy_safe(priDev, &netShort, 2);
	sceClibMemcpy_safe(priDev + 2, s_wpsPrimaryDevOui, 4);
	netShort = sceNetHtons(info->fields[13].val.halfVal);
	sceClibMemcpy_safe(priDev + 6, &netShort, 2);

	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].type = 0x104A; specs[0].len = 1; specs[0].scalar = 0x10;
	specs[1].type = 0x1022; specs[1].len = 1; specs[1].scalar = 4;
	specs[2].type = 0x1047; specs[2].len = 16; specs[2].ptr = info->fields[2].val.ptr;
	specs[3].type = 0x1020; specs[3].len = 6; specs[3].ptr = p->macAddr;
	specs[4].type = 0x101A; specs[4].len = 16; specs[4].ptr = p->enrolleeNonce;
	specs[5].type = 0x1032; specs[5].len = 192; specs[5].ptr = p->enrolleePubKey;
	specs[6].type = 0x1004; specs[6].len = 2; specs[6].scalar = info->fields[3].val.halfVal;
	specs[7].type = 0x1010; specs[7].len = 2; specs[7].scalar = info->fields[4].val.halfVal;
	specs[8].type = 0x100D; specs[8].len = 1; specs[8].scalar = info->fields[5].val.byteVal;
	specs[9].type = 0x1008; specs[9].len = 2; specs[9].scalar = info->fields[6].val.halfVal;
	specs[10].type = 0x1044; specs[10].len = 1; specs[10].scalar = info->fields[7].val.byteVal;
	specs[11].type = 0x1021; specs[11].len = (SceUInt16)info->fields[8].len; specs[11].ptr = info->fields[8].val.ptr;
	specs[12].type = 0x1023; specs[12].len = (SceUInt16)info->fields[9].len; specs[12].ptr = info->fields[9].val.ptr;
	specs[13].type = 0x1024; specs[13].len = (SceUInt16)info->fields[10].len; specs[13].ptr = info->fields[10].val.ptr;
	specs[14].type = 0x1042; specs[14].len = (SceUInt16)info->fields[11].len; specs[14].ptr = info->fields[11].val.ptr;
	specs[15].type = 0x1054; specs[15].len = 8; specs[15].ptr = priDev;
	specs[16].type = 0x1011; specs[16].len = (SceUInt16)info->fields[14].len; specs[16].ptr = info->fields[14].val.ptr;
	specs[17].type = 0x103C; specs[17].len = 1; specs[17].scalar = (p->ctx->currentAp->channel > 14) ? 2 : 1;
	specs[18].type = 0x1002; specs[18].len = 2; specs[18].scalar = info->fields[16].val.halfVal;
	specs[19].type = 0x1012; specs[19].len = 2; specs[19].scalar = p->devPasswordId;
	specs[20].type = 0x1009; specs[20].len = 2; specs[20].scalar = 0;
	specs[21].type = 0x102D; specs[21].len = 4; specs[21].scalar = info->fields[17].val.wordVal;

	wpsBuildWfaVendorExt(wfaExt, 4, info, &wfaLen);
	specs[22].type = 0x1049; specs[22].len = (SceUInt16)wfaLen; specs[22].ptr = wfaExt;

	bodyLen = info->fields[8].len + info->fields[9].len + info->fields[10].len +
	          info->fields[11].len + info->fields[14].len + wfaLen + 351;

	res = wpsSerializeWscAttrs(specs, 23, (SceUInt8 *)outBuf, cap, outLen, bodyLen);
	if (res == 0)
		res = wpsBuildEapWscHeader(outBuf, *outLen, 2, (SceUInt8)p->eapId, 0xFE, 4);
	return res;
}

SceInt32 wpsBuildM3(const void *lastRx, SceUInt32 lastRxLen, SceUInt8 *outBuf,
                    SceUInt32 cap, SceUInt32 *outLen, void *paramsPtr)
{
	WpsM3Params *p = (WpsM3Params *)paramsPtr;
	SceUInt8 wfaExt[64];
	SceUInt8 eHash1[32];
	SceUInt8 eHash2[32];
	WpsAttrSpec specs[64];
	SceUInt32 wfaLen = 0;
	SceInt32 res;

	sceClibMemset(wfaExt, 0, sizeof(wfaExt));
	sceClibMemset(eHash1, 0, sizeof(eHash1));
	sceClibMemset(eHash2, 0, sizeof(eHash2));

	if (wpsComputeAuthHash(p->authKey, p->eS1, p->pin, p->pinLen >> 1,
	                       p->enrolleePubKey, p->registrarPubKey, eHash1, 32) == 0)
		return 1;
	if (wpsComputeAuthHash(p->authKey, p->eS2, p->pin + (p->pinLen >> 1), p->pinLen >> 1,
	                       p->enrolleePubKey, p->registrarPubKey, eHash2, 32) == 0)
		return 1;

	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].type = 0x104A; specs[0].len = 1; specs[0].scalar = 0x10;
	specs[1].type = 0x1022; specs[1].len = 1; specs[1].scalar = 7;
	specs[2].type = 0x1039; specs[2].len = 16; specs[2].ptr = p->registrarNonce;
	specs[3].type = 0x1014; specs[3].len = 32; specs[3].ptr = eHash1;
	specs[4].type = 0x1015; specs[4].len = 32; specs[4].ptr = eHash2;

	wpsBuildWfaVendorExt(wfaExt, 7, p->localInfo, &wfaLen);
	specs[5].type = 0x1049; specs[5].len = (SceUInt16)wfaLen; specs[5].ptr = wfaExt;

	res = wpsSerializeWscAttrs(specs, 6, outBuf, cap, outLen, wfaLen + 106);
	if (res == 0)
		res = wpsAppendAuthenticatorAndHeader((const SceUInt8 *)lastRx, lastRxLen,
		                                      outBuf, cap, outLen, p->authKey,
		                                      2, (SceUInt8)p->eapId, 0xFE, 4);
	return res;
}

SceInt32 wpsBuildM5(const void *lastRx, SceUInt32 lastRxLen, SceUInt8 *outBuf,
                    SceUInt32 cap, SceUInt32 *outLen, void *paramsPtr)
{
	WpsM5M7Params *p = (WpsM5M7Params *)paramsPtr;
	SceUInt8 wfaExt[64];
	SceUInt8 encSettings[64];
	WpsAttrSpec specs[64];
	SceUInt32 wfaLen = 0;
	SceInt32 res;

	sceClibMemset(wfaExt, 0, sizeof(wfaExt));
	sceClibMemset(encSettings, 0, sizeof(encSettings));
	res = wpsEncryptNonceSettings(p->keyWrapKey, p->authKey, p->secretNonce, 0x1016, encSettings, 64);
	if (res != 0)
		return res;

	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].type = 0x104A; specs[0].len = 1; specs[0].scalar = 0x10;
	specs[1].type = 0x1022; specs[1].len = 1; specs[1].scalar = 9;
	specs[2].type = 0x1039; specs[2].len = 16; specs[2].ptr = p->registrarNonce;
	specs[3].type = 0x1018; specs[3].len = 64; specs[3].ptr = encSettings;

	wpsBuildWfaVendorExt(wfaExt, 9, p->localInfo, &wfaLen);
	specs[4].type = 0x1049; specs[4].len = (SceUInt16)wfaLen; specs[4].ptr = wfaExt;

	res = wpsSerializeWscAttrs(specs, 5, outBuf, cap, outLen, wfaLen + 102);
	if (res == 0)
		res = wpsAppendAuthenticatorAndHeader((const SceUInt8 *)lastRx, lastRxLen,
		                                      outBuf, cap, outLen, p->authKey,
		                                      2, (SceUInt8)p->eapId, 0xFE, 4);
	return res;
}

SceInt32 wpsBuildM7(const void *lastRx, SceUInt32 lastRxLen, SceUInt8 *outBuf,
                    SceUInt32 cap, SceUInt32 *outLen, void *paramsPtr)
{
	WpsM5M7Params *p = (WpsM5M7Params *)paramsPtr;
	SceUInt8 wfaExt[64];
	SceUInt8 encSettings[64];
	WpsAttrSpec specs[64];
	SceUInt32 wfaLen = 0;
	SceInt32 res;

	sceClibMemset(wfaExt, 0, sizeof(wfaExt));
	sceClibMemset(encSettings, 0, sizeof(encSettings));
	res = wpsEncryptNonceSettings(p->keyWrapKey, p->authKey, p->secretNonce, 0x1017, encSettings, 64);
	if (res != 0)
		return res;

	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].type = 0x104A; specs[0].len = 1; specs[0].scalar = 0x10;
	specs[1].type = 0x1022; specs[1].len = 1; specs[1].scalar = 11;
	specs[2].type = 0x1039; specs[2].len = 16; specs[2].ptr = p->registrarNonce;
	specs[3].type = 0x1018; specs[3].len = 64; specs[3].ptr = encSettings;

	wpsBuildWfaVendorExt(wfaExt, 11, p->localInfo, &wfaLen);
	specs[4].type = 0x1049; specs[4].len = (SceUInt16)wfaLen; specs[4].ptr = wfaExt;

	res = wpsSerializeWscAttrs(specs, 5, outBuf, cap, outLen, wfaLen + 102);
	if (res == 0)
		res = wpsAppendAuthenticatorAndHeader((const SceUInt8 *)lastRx, lastRxLen,
		                                      outBuf, cap, outLen, p->authKey,
		                                      2, (SceUInt8)p->eapId, 0xFE, 4);
	return res;
}

SceInt32 wpsBuildWscAck(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *paramsPtr)
{
	WpsSimpleMsgParams *p = (WpsSimpleMsgParams *)paramsPtr;
	SceUInt8 wfaExt[64];
	WpsAttrSpec specs[64];
	SceUInt32 wfaLen = 0;
	SceInt32 res;

	sceClibMemset(wfaExt, 0, sizeof(wfaExt));
	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].type = 0x104A; specs[0].len = 1; specs[0].scalar = 0x10;
	specs[1].type = 0x1022; specs[1].len = 1; specs[1].scalar = 13;
	specs[2].type = 0x101A; specs[2].len = 16; specs[2].ptr = p->enrolleeNonce;
	specs[3].type = 0x1039; specs[3].len = 16; specs[3].ptr = p->registrarNonce;

	wpsBuildWfaVendorExt(wfaExt, 13, p->localInfo, &wfaLen);
	specs[4].type = 0x1049; specs[4].len = (SceUInt16)wfaLen; specs[4].ptr = wfaExt;

	res = wpsSerializeWscAttrs(specs, 5, (SceUInt8 *)outBuf, cap, outLen, wfaLen + 54);
	if (res == 0)
		res = wpsBuildEapWscHeader(outBuf, *outLen, 2, (SceUInt8)p->eapId, 0xFE, 2);
	return res;
}

SceInt32 wpsBuildWscNack(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *paramsPtr)
{
	WpsSimpleMsgParams *p = (WpsSimpleMsgParams *)paramsPtr;
	SceUInt8 wfaExt[64];
	WpsAttrSpec specs[64];
	SceUInt32 wfaLen = 0;
	SceInt32 res;

	sceClibMemset(wfaExt, 0, sizeof(wfaExt));
	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].type = 0x104A; specs[0].len = 1; specs[0].scalar = 0x10;
	specs[1].type = 0x1022; specs[1].len = 1; specs[1].scalar = 14;
	specs[2].type = 0x101A; specs[2].len = 16; specs[2].ptr = p->enrolleeNonce;
	specs[3].type = 0x1039; specs[3].len = 16; specs[3].ptr = p->registrarNonce;
	specs[4].type = 0x1009; specs[4].len = 2; specs[4].scalar = 0;

	wpsBuildWfaVendorExt(wfaExt, 14, p->localInfo, &wfaLen);
	specs[5].type = 0x1049; specs[5].len = (SceUInt16)wfaLen; specs[5].ptr = wfaExt;

	res = wpsSerializeWscAttrs(specs, 6, (SceUInt8 *)outBuf, cap, outLen, wfaLen + 60);
	if (res == 0)
		res = wpsBuildEapWscHeader(outBuf, *outLen, 2, (SceUInt8)p->eapId, 0xFE, 3);
	return res;
}

SceInt32 wpsBuildWscDone(void *outBuf, SceUInt32 cap, SceUInt32 *outLen, void *paramsPtr)
{
	WpsSimpleMsgParams *p = (WpsSimpleMsgParams *)paramsPtr;
	SceUInt8 wfaExt[64];
	WpsAttrSpec specs[64];
	SceUInt32 wfaLen = 0;
	SceInt32 res;

	sceClibMemset(wfaExt, 0, sizeof(wfaExt));
	sceClibMemset(specs, 0, sizeof(specs));
	specs[0].type = 0x104A; specs[0].len = 1; specs[0].scalar = 0x10;
	specs[1].type = 0x1022; specs[1].len = 1; specs[1].scalar = 15;
	specs[2].type = 0x101A; specs[2].len = 16; specs[2].ptr = p->enrolleeNonce;
	specs[3].type = 0x1039; specs[3].len = 16; specs[3].ptr = p->registrarNonce;

	wpsBuildWfaVendorExt(wfaExt, 15, p->localInfo, &wfaLen);
	specs[4].type = 0x1049; specs[4].len = (SceUInt16)wfaLen; specs[4].ptr = wfaExt;

	res = wpsSerializeWscAttrs(specs, 5, (SceUInt8 *)outBuf, cap, outLen, wfaLen + 54);
	if (res == 0)
		res = wpsBuildEapWscHeader(outBuf, *outLen, 2, (SceUInt8)p->eapId, 0xFE, 5);
	return res;
}

SceInt32 wpsSendEapolWithRetry(WpsWlanIf *iface, const SceUInt8 *bssid,
                               SceUInt8 *frame, SceUInt32 len, SceInt32 waitResp)
{
	WpsContext *ctx = iface->ctx;
	WpsEventLoop *loop = ctx->eventLoop;
	WpsEvent evt;

	ctx->eapolRetriesLeft = ctx->localInfo->fields[26].val.wordVal;
	for (;;) {
		wpsEventLoopNotifyProgress(loop, loop->txProgressBit);
		if (wpsWlanSendEapol(iface, bssid, frame, len) == 0) {
			ctx->errorFlags |= 0x10000U;
			return 1;
		}
		if (waitResp == 0) {
			wpsEventLoopSetTimer(loop, 0, 0);
			return 0;
		}
		wpsEventLoopSetTimer(loop, 0, ctx->localInfo->fields[25].val.wordVal);
		wpsEventLoopSetMask(loop, 0x4C);
		wpsEventLoopWait(loop, iface, &evt);
		if (evt.type == 0x40) {
			wpsEventLoopSetTimer(loop, 0, 0);
			return 0;
		}
		if (evt.type == 0x04) {
			wpsEventLoopSetTimer(loop, 0, 0);
			ctx->errorFlags |= 1U;
			return 3;
		}
		if (evt.type == 0x08) {
			if (ctx->eapolRetriesLeft-- == 0) {
				ctx->errorFlags |= 0x20000U;
				return 1;
			}
			wpsEventLoopSetTimer(loop, 0, ctx->localInfo->fields[25].val.wordVal);
		}
	}
}

SceInt32 wpsRecvEapolReassembled(WpsWlanIf *iface, const SceUInt8 *bssid,
                                 SceUInt8 *outBuf, SceInt32 *ioLen)
{
	WpsContext *ctx = iface->ctx;
	SceInt32 maxLen = *ioLen;
	SceUInt8 fragAck[18];
	SceUInt8 txFrame[32];
	SceUInt8 rxRaw[4110];
	SceInt32 bodyLen;

	sceClibMemcpy_safe(fragAck, s_eapolFragAckTemplate, sizeof(fragAck));
	bodyLen = wpsWlanRecvEapol(iface, rxRaw, sizeof(rxRaw)) - 14;
	if (bodyLen <= 0) {
		ctx->errorFlags |= 0x1000000U;
		return 1;
	}

	*ioLen = bodyLen;
	sceClibMemcpy_safe(outBuf, rxRaw + 14, (SceSize)bodyLen);

	if ((SceUInt32)*ioLen > 17 && outBuf[4] == 1 && (outBuf[17] & 1) != 0) {
		SceUInt8 eapId;
		SceUInt32 finalLen;

		if ((outBuf[17] & 2) != 0) {
			*ioLen -= 2;
			sceClibMemmove(outBuf + 18, outBuf + 20, (SceSize)(*ioLen - 18));
		}
		outBuf[17] = 0;
		eapId = rxRaw[19];

		do {
			SceUInt8 prevId = eapId;
			SceUInt32 savedBit = ctx->eventLoop->txProgressBit;
			SceInt32 n;

			fragAck[5] = eapId;
			ctx->eventLoop->txProgressBit = 0x800000U;
			sceClibMemcpy_safe(txFrame + 14, fragAck, 18);
			if (wpsSendEapolWithRetry(iface, bssid, txFrame, 32, 1) != 0) {
				ctx->errorFlags |= 0x10000U;
				return 1;
			}
			ctx->eventLoop->txProgressBit = savedBit;

			n = wpsWlanRecvEapol(iface, rxRaw, sizeof(rxRaw));
			if (n - 14 <= 0) {
				ctx->errorFlags |= 0x1000000U;
				return 1;
			}
			eapId = rxRaw[19];
			if (eapId != prevId) {
				SceInt32 chunkLen;
				if (n - 14 <= 18) {
					ctx->errorFlags |= 0x4000000U;
					return 1;
				}
				chunkLen = n - 32;
				if (*ioLen + chunkLen > maxLen) {
					ctx->errorFlags |= 0x4000000U;
					return 1;
				}
				sceClibMemcpy_safe(outBuf + *ioLen, rxRaw + 32, (SceSize)chunkLen);
				*ioLen += chunkLen;
				eapId = rxRaw[19];
			}
		} while ((rxRaw[31] & 1) != 0);

		finalLen = (SceUInt32)(*ioLen - 4);
		outBuf[5] = eapId;
		outBuf[2] = (SceUInt8)(finalLen >> 8);
		outBuf[3] = (SceUInt8)finalLen;
		outBuf[6] = (SceUInt8)(finalLen >> 8);
		outBuf[7] = (SceUInt8)finalLen;
	}
	return 0;
}

static SceInt32 wpsDeriveSessionKeys(WpsM2Params *p)
{
	SceUInt8 dhSecret[192];
	SceUInt8 dhKey[32];
	SceUInt8 kdkInput[38];
	SceUInt8 kdk[32];
	SceUInt8 keyBlock[80];

	if (wpsDhComputeShared(p->enrolleePubKey, p->enrolleePrivKey, p->registrarPubKey, dhSecret, 192) == 0)
		return 1;
	if (wpsSha256(dhSecret, 192, dhKey, 32) == 0)
		return 1;

	sceClibMemcpy_safe(kdkInput, p->enrolleeNonce, 16);
	sceClibMemcpy_safe(kdkInput + 16, p->macAddr, 6);
	sceClibMemcpy_safe(kdkInput + 22, p->registrarNonce, 16);
	if (wpsHmacSha256(dhKey, kdkInput, 38, kdk, 32) == 0)
		return 1;
	if (wpsKdf(kdk, "Wi-Fi Easy and Secure Key Derivation", keyBlock, 80) == 0)
		return 1;

	sceClibMemcpy_safe(p->authKey, keyBlock, 32);
	sceClibMemcpy_safe(p->keyWrapKey, keyBlock + 32, 16);
	sceClibMemcpy_safe(p->emsk, keyBlock + 48, 32);
	return 0;
}

typedef struct WpsAuthCheckCtx {
	SceUInt8 enrolleeNonce[16];
	SceUInt8 authenticator[8];
} WpsAuthCheckCtx;

static SceInt32 wpsAuthCheckAttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsAuthCheckCtx *chk = (WpsAuthCheckCtx *)arg;

	switch (type) {
	case 0x101A:
		if (len != 16)
			return 1;
		sceClibMemcpy_safe(chk->enrolleeNonce, val, 16);
		break;
	case 0x1005:
		if (len != 8)
			return 1;
		sceClibMemcpy_safe(chk->authenticator, val, 8);
		break;
	default:
		break;
	}
	return 0;
}

static SceInt32 wpsVerifyMessageAuth(const SceUInt8 *rxBuf, SceUInt32 rxLen,
                                     const SceUInt8 *txBuf, SceUInt32 txLen,
                                     const void *authKey, const void *expectedNonce)
{
	const SceUInt8 *rxBody;
	const SceUInt8 *txBody;
	SceUInt8 computed[32];
	WpsAuthCheckCtx chk;
	SceInt32 res;

	res = wpsFindWscPayload(rxBuf, rxLen, &rxBody);
	if (res != 0)
		return res;
	res = wpsFindWscPayload(txBuf, txLen, &txBody);
	if (res != 0)
		return res;

	if (wpsComputeMsgAuthenticator(authKey, txBody, txLen - (SceUInt32)(txBody - txBuf),
	                               rxBody, rxLen - (SceUInt32)(rxBody - rxBuf) - 12,
	                               computed, 32) == 0)
		return 1;

	res = wpsIterWscAttrs(rxBody, rxLen - (SceUInt32)(rxBody - rxBuf), wpsAuthCheckAttrCb, &chk);
	if (res != 0)
		return res;
	if (sceClibMemcmp(computed, chk.authenticator, 8) != 0)
		return 16;
	if (sceClibMemcmp(expectedNonce, chk.enrolleeNonce, 16) != 0)
		return 16;
	return 0;
}

static SceInt32 wpsM2WfaSubElemCb(SceUInt32 id, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsDeviceInfo *peer = (WpsDeviceInfo *)arg;
	(void)len;
	if (id == 0)
		wpsFieldSetU8(&peer->fields[1], *val);
	return 0;
}

static SceInt32 wpsM2AttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsM2Params *p = (WpsM2Params *)arg;
	WpsDeviceInfo *peer = p->peerInfo;
	SceUInt16 hostShort;
	SceUInt32 hostWord;

	switch (type) {
	case 0x1022:
		return (*val == 5) ? 0 : 1;
	case 0x1039:
		if (len != 16)
			return 1;
		sceClibMemcpy_safe(p->registrarNonce, val, 16);
		return 0;
	case 0x1032:
		if (len != 192)
			return 1;
		sceClibMemcpy_safe(p->registrarPubKey, val, 192);
		return 0;
	case 0x104A:
		wpsFieldSetU8(&peer->fields[0], *val);
		return 0;
	case 0x1048:
		peer->fields[2].len = 16;
		wpsFieldSetBytes(&peer->fields[2], val);
		return 0;
	case 0x1021:
		peer->fields[8].len = len;
		wpsFieldSetBytes(&peer->fields[8], val);
		return 0;
	case 0x1023:
		peer->fields[9].len = len;
		wpsFieldSetBytes(&peer->fields[9], val);
		return 0;
	case 0x1024:
		peer->fields[10].len = len;
		wpsFieldSetBytes(&peer->fields[10], val);
		return 0;
	case 0x1042:
		peer->fields[11].len = len;
		wpsFieldSetBytes(&peer->fields[11], val);
		return 0;
	case 0x1011:
		peer->fields[14].len = len;
		wpsFieldSetBytes(&peer->fields[14], val);
		return 0;
	case 0x102D:
		sceClibMemcpy_safe(&hostWord, val, 4);
		wpsFieldSetU32(&peer->fields[17], sceNetNtohl(hostWord));
		return 0;
	case 0x103C:
		wpsFieldSetU8(&peer->fields[15], *val);
		return 0;
	case 0x1054:
		sceClibMemcpy_safe(&hostShort, val, 2);
		wpsFieldSetU16(&peer->fields[12], sceNetNtohs(hostShort));
		sceClibMemcpy_safe(&hostShort, val + 6, 2);
		wpsFieldSetU16(&peer->fields[13], sceNetNtohs(hostShort));
		return 0;
	case 0x1004:
		sceClibMemcpy_safe(&hostShort, val, 2);
		wpsFieldSetU16(&peer->fields[3], sceNetNtohs(hostShort));
		return 0;
	case 0x100D:
		wpsFieldSetU8(&peer->fields[5], *val);
		return 0;
	case 0x1010:
		sceClibMemcpy_safe(&hostShort, val, 2);
		wpsFieldSetU16(&peer->fields[4], sceNetNtohs(hostShort));
		return 0;
	case 0x1008:
		sceClibMemcpy_safe(&hostShort, val, 2);
		wpsFieldSetU16(&peer->fields[6], sceNetNtohs(hostShort));
		return 0;
	case 0x1044:
		wpsFieldSetU8(&peer->fields[7], *val);
		return 0;
	case 0x1002:
		sceClibMemcpy_safe(&hostShort, val, 2);
		wpsFieldSetU16(&peer->fields[16], sceNetNtohs(hostShort));
		return 0;
	case 0x1012:
		sceClibMemcpy_safe(&hostShort, val, 2);
		wpsFieldSetU16(&peer->fields[18], sceNetNtohs(hostShort));
		return 0;
	case 0x1009:
		sceClibMemcpy_safe(&hostShort, val, 2);
		(void)sceNetNtohs(hostShort);
		return 0;
	case 0x1049:
		wpsIterWfaSubElems(val + 3, len - 3, wpsM2WfaSubElemCb, peer);
		return 0;
	default:
		return 0;
	}
}

SceInt32 wpsParseM2(const SceUInt8 *rxBuf, SceUInt32 rxLen,
                    const SceUInt8 *txBuf, SceUInt32 txLen, void *paramsPtr)
{
	WpsM2Params *p = (WpsM2Params *)paramsPtr;
	const SceUInt8 *body;
	SceInt32 res;

	res = wpsFindWscPayload(rxBuf, rxLen, &body);
	if (res != 0)
		return res;
	if (rxLen == (SceUInt32)(body - rxBuf))
		return 1;

	res = wpsIterWscAttrs(body, rxLen - (SceUInt32)(body - rxBuf), wpsM2AttrCb, p);
	if (res != 0)
		return res;
	res = wpsDeriveSessionKeys(p);
	if (res != 0)
		return res;

	res = wpsVerifyMessageAuth(rxBuf, rxLen, txBuf, txLen, p->authKey, p->enrolleeNonce);
	if (res != 0) {
		SceUInt8 savedPub[192];
		sceClibMemcpy_safe(savedPub, p->registrarPubKey, 192);
		sceClibMemmove(p->registrarPubKey + 1, p->registrarPubKey, 191);
		sceClibMemset(p->registrarPubKey, 0, 1);
		res = wpsDeriveSessionKeys(p);
		if (res == 0) {
			res = wpsVerifyMessageAuth(rxBuf, rxLen, txBuf, txLen, p->authKey, p->enrolleeNonce);
			if (res == 0) {
				sceClibMemcpy_safe(p->registrarPubKey, savedPub, 192);
				return 0;
			}
		}
		return res;
	}

	if (p->peerInfo->fields[4].isSet != 0 && p->peerInfo->fields[4].val.halfVal == 2) {
		p->ctx->status = 7;
		p->ctx->errorFlags |= 0x100000U;
	}
	return 0;
}

static SceInt32 wpsM2DAttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsM2DParams *p = (WpsM2DParams *)arg;

	if (type == 0x1039) {
		if (len != 16)
			return 1;
		sceClibMemcpy_safe(p->registrarNonce, val, 16);
		return 0;
	}
	if (type == 0x1022)
		return (*val != 6) ? 1 : 0;
	if (type == 0x101A)
		return (len != 16 || sceClibMemcmp(val, p->enrolleeNonce, 16) != 0) ? 1 : 0;
	return 0;
}

SceInt32 wpsParseM2D(const SceUInt8 *rxBuf, SceUInt32 rxLen, void *paramsPtr)
{
	const SceUInt8 *body;
	SceInt32 res;

	res = wpsFindWscPayload(rxBuf, rxLen, &body);
	if (res != 0)
		return res;
	if (rxLen == (SceUInt32)(body - rxBuf))
		return 1;
	return wpsIterWscAttrs(body, rxLen - (SceUInt32)(body - rxBuf), wpsM2DAttrCb, paramsPtr);
}

typedef struct WpsDecryptedNonceCtx {
	SceUInt8 rSecret[16];
	SceUInt8 kwa[8];
} WpsDecryptedNonceCtx;

static SceInt32 wpsDecryptedNonceAttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsDecryptedNonceCtx *d = (WpsDecryptedNonceCtx *)arg;

	if (type == 0x103F || type == 0x1040) {
		if (len != 16)
			return 1;
		sceClibMemcpy_safe(d->rSecret, val, 16);
	} else if (type == 0x101E) {
		if (len != 8)
			return 1;
		sceClibMemcpy_safe(d->kwa, val, 8);
	}
	return 0;
}

static SceInt32 wpsM4AttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsM4Params *p = (WpsM4Params *)arg;
	WpsDecryptedNonceCtx dec;
	SceSize decLen;
	SceInt32 res = 0;

	switch (type) {
	case 0x1049:
		break;
	case 0x1022:
		if (*val != 8)
			res = 1;
		break;
	case 0x103D:
		if (len != 32)
			res = 1;
		else
			sceClibMemcpy_safe(p->rHash1Tmp, val, 32);
		break;
	case 0x103E:
		if (len != 32)
			res = 1;
		else
			sceClibMemcpy_safe(p->rHash2, val, 32);
		break;
	case 0x1018:
		decLen = wpsAesCbcDecrypt(p->keyWrapKey, val, (SceInt32)len, p->decBuf, 4096);
		if (decLen == 0)
			res = 1;
		if (res == 0) {
			res = wpsIterWscAttrs(p->decBuf, decLen, wpsDecryptedNonceAttrCb, &dec);
			if (res == 0) {
				if (wpsVerifyKeyWrapAuth(p->authKey, p->decBuf, decLen - 12, dec.kwa) != 0)
					sceClibMemcpy_safe(p->rS1Tmp, dec.rSecret, 16);
				else
					res = 1;
			}
		}
		break;
	default:
		break;
	}
	return res;
}

SceInt32 wpsParseM4(const SceUInt8 *rxBuf, SceUInt32 rxLen,
                    const SceUInt8 *txBuf, SceUInt32 txLen, void *paramsPtr)
{
	WpsM4Params *p = (WpsM4Params *)paramsPtr;
	SceUInt8 rHash1[32];
	SceUInt8 rS1[16];
	SceUInt8 decBuf[4096];
	const SceUInt8 *body;
	SceInt32 res;

	p->rHash1Tmp = rHash1;
	p->decBuf = decBuf;
	p->rS1Tmp = rS1;
	sceClibMemset(decBuf, 0, sizeof(decBuf));

	res = wpsVerifyMessageAuth(rxBuf, rxLen, txBuf, txLen, p->authKey, p->enrolleeNonce);
	if (res == 0) {
		res = wpsFindWscPayload(rxBuf, rxLen, &body);
		if (res == 0) {
			if (rxLen == (SceUInt32)(body - rxBuf)) {
				res = 1;
			} else {
				res = wpsIterWscAttrs(body, rxLen - (SceUInt32)(body - rxBuf), wpsM4AttrCb, p);
				if (res == 0) {
					if (wpsVerifyAuthHash(p->authKey, p->rS1Tmp, p->pin, p->pinLen >> 1,
					                      p->enrolleePubKey, p->registrarPubKey, p->rHash1Tmp) == 0) {
						res = 1;
						p->ctx->errorFlags |= 0x40U;
					}
				}
			}
		}
	}

	p->rHash1Tmp = NULL;
	p->decBuf = NULL;
	p->rS1Tmp = NULL;
	return res;
}

static SceInt32 wpsM6AttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsM6Params *p = (WpsM6Params *)arg;
	WpsDecryptedNonceCtx dec;
	SceSize decLen;
	SceInt32 res = 0;

	if (type == 0x1049) {
	} else if (type == 0x1022) {
		if (*val != 10)
			res = 1;
	} else if (type == 0x1018) {
		decLen = wpsAesCbcDecrypt(p->keyWrapKey, val, (SceInt32)len, p->decBuf, 4096);
		if (decLen == 0)
			res = 1;
		if (res == 0) {
			res = wpsIterWscAttrs(p->decBuf, decLen, wpsDecryptedNonceAttrCb, &dec);
			if (res == 0) {
				if (wpsVerifyKeyWrapAuth(p->authKey, p->decBuf, decLen - 12, dec.kwa) != 0)
					sceClibMemcpy_safe(p->rS2Tmp, dec.rSecret, 16);
				else
					res = 1;
			}
		}
	}
	return res;
}

SceInt32 wpsParseM6(const SceUInt8 *rxBuf, SceUInt32 rxLen,
                    const SceUInt8 *txBuf, SceUInt32 txLen, void *paramsPtr)
{
	WpsM6Params *p = (WpsM6Params *)paramsPtr;
	SceUInt8 rS2[16];
	SceUInt8 decBuf[4096];
	const SceUInt8 *body;
	SceInt32 res;

	p->decBuf = decBuf;
	p->rS2Tmp = rS2;
	sceClibMemset(decBuf, 0, sizeof(decBuf));

	res = wpsVerifyMessageAuth(rxBuf, rxLen, txBuf, txLen, p->authKey, p->enrolleeNonce);
	if (res == 0) {
		res = wpsFindWscPayload(rxBuf, rxLen, &body);
		if (res == 0) {
			if (rxLen == (SceUInt32)(body - rxBuf)) {
				res = 1;
			} else {
				res = wpsIterWscAttrs(body, rxLen - (SceUInt32)(body - rxBuf), wpsM6AttrCb, p);
				if (res == 0) {
					if (wpsVerifyAuthHash(p->authKey, p->rS2Tmp, p->pin + 4, p->pinLen >> 1,
					                      p->enrolleePubKey, p->registrarPubKey, p->rHash2) == 0) {
						res = 1;
						p->ctx->errorFlags |= 0x40U;
					}
				}
			}
		}
	}

	p->decBuf = NULL;
	p->rS2Tmp = NULL;
	return res;
}

static SceInt32 wpsCredWfaSubElemCb(SceUInt32 id, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsCredential *cred = (WpsCredential *)arg;
	(void)len;
	switch (id) {
	case 0:
	case 1:
		break;
	case 2:
		cred->keyShareable = *val;
		break;
	default:
		break;
	}
	return 0;
}

static SceInt32 wpsCredAttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsCredential *cred = (WpsCredential *)arg;
	SceUInt8 beBytes[2];

	switch (type) {
	case 0x1003:
		sceClibMemcpy_safe(beBytes, val, 2);
		if (len != 2)
			return 1;
		cred->authType = ((SceUInt32)val[0] << 8) | val[1];
		return 0;
	case 0x100F:
		sceClibMemcpy_safe(beBytes, val, 2);
		if (len != 2)
			return 1;
		cred->encrType = ((SceUInt32)val[0] << 8) | val[1];
		return 0;
	case 0x1027:
		if (cred->keyCount < 16) {
			if (len > 64) {
				cred->keys[cred->keyCount].keyLen = 0;
			} else {
				sceClibMemcpy_safe(cred->keys[cred->keyCount].key, val, 64);
				cred->keys[cred->keyCount].keyLen = len;
				cred->keyCount++;
			}
		}
		return 0;
	case 0x1028:
		if (len != 1)
			return 1;
		cred->keys[cred->keyCount].keyIdx = *val;
		return 0;
	case 0x103C:
		cred->rfBand = *val;
		return 0;
	case 0x1045: {
		SceUInt32 copyLen = (len < 32) ? len : 32;
		sceClibMemcpy_safe(cred->ssid, val, copyLen);
		cred->ssidLen = copyLen;
		return 0;
	}
	case 0x1049:
		return wpsIterWfaSubElems(val + 3, len - 3, wpsCredWfaSubElemCb, cred);
	case 0x1064:
		cred->networkIndex = *val;
		return 0;
	default:
		return 0;
	}
}

typedef struct WpsM8DecCtx {
	SceInt32 count;
	WpsCredential *creds;
	SceUInt8 kwa[8];
} WpsM8DecCtx;

static SceInt32 wpsM8DecAttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsM8DecCtx *d = (WpsM8DecCtx *)arg;

	if (type == 0x100E) {
		if (d->count < 16) {
			WpsCredential *c = &d->creds[d->count];
			SceInt32 res;

			c->networkIndex = -1;
			c->keyCount = 0;
			c->rfBand = 0;
			res = wpsIterWscAttrs(val, len, wpsCredAttrCb, c);
			if (res != 0)
				return res;
			if (c->encrType == 2) {
				sceClibMemset(c, 0, sizeof(WpsCredential));
				return 0;
			}
		}
		d->count++;
	} else if (type == 0x101E) {
		if (len != 8)
			return 1;
		sceClibMemcpy_safe(d->kwa, val, 8);
	}
	return 0;
}

static SceInt32 wpsM8AttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsM8Params *p = (WpsM8Params *)arg;
	WpsM8DecCtx dec;
	SceSize decLen;
	SceInt32 res = 0;

	if (type == 0x1049) {
	} else if (type == 0x1022) {
		if (*val != 12)
			res = 1;
	} else if (type == 0x1018) {
		dec.count = 0;
		dec.creds = p->credentials;
		decLen = wpsAesCbcDecrypt(p->keyWrapKey, val, (SceInt32)len, p->decBuf, 4096);
		if (decLen == 0)
			res = 1;
		if (res == 0) {
			res = wpsIterWscAttrs(p->decBuf, decLen, wpsM8DecAttrCb, &dec);
			if (res == 0) {
				if (wpsVerifyKeyWrapAuth(p->authKey, p->decBuf, decLen - 12, dec.kwa) != 0)
					p->credentialCount = (SceUInt32)dec.count;
				else
					res = 1;
			}
		}
	}
	return res;
}

SceInt32 wpsParseM8(const SceUInt8 *rxBuf, SceUInt32 rxLen,
                    const SceUInt8 *txBuf, SceUInt32 txLen, void *paramsPtr)
{
	WpsM8Params *p = (WpsM8Params *)paramsPtr;
	SceUInt8 decBuf[4096];
	const SceUInt8 *body;
	SceInt32 res;

	p->decBuf = decBuf;
	sceClibMemset(decBuf, 0, sizeof(decBuf));

	res = wpsVerifyMessageAuth(rxBuf, rxLen, txBuf, txLen, p->authKey, p->enrolleeNonce);
	if (res == 0) {
		res = wpsFindWscPayload(rxBuf, rxLen, &body);
		if (res == 0) {
			if (rxLen == (SceUInt32)(body - rxBuf))
				res = 1;
			else
				res = wpsIterWscAttrs(body, rxLen - (SceUInt32)(body - rxBuf), wpsM8AttrCb, p);
		}
	}

	p->decBuf = NULL;
	return res;
}

static SceInt32 wpsNackAttrCb(SceUInt32 type, SceUInt32 len, const SceUInt8 *val, void *arg)
{
	WpsNackParams *p = (WpsNackParams *)arg;
	SceUInt16 hostShort;

	switch (type) {
	case 0x101A:
		if (len != 16)
			return 1;
		if (sceClibMemcmp(val, p->enrolleeNonce, 16) != 0)
			return 16;
		break;
	case 0x1009:
		sceClibMemcpy_safe(&hostShort, val, 2);
		p->configError = sceNetNtohs(hostShort);
		break;
	default:
		break;
	}
	return 0;
}

SceInt32 wpsParseWscNack(const SceUInt8 *rxBuf, SceUInt32 rxLen, void *outInfo)
{
	const SceUInt8 *body;
	SceInt32 res;

	res = wpsFindWscPayload(rxBuf, rxLen, &body);
	if (res != 0)
		return res;
	if (rxLen == (SceUInt32)(body - rxBuf))
		return 1;
	return wpsIterWscAttrs(body, rxLen - (SceUInt32)(body - rxBuf), wpsNackAttrCb, outInfo);
}
