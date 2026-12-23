/*
 * wps_tlv.c - WPS TLV encoder/decoder, OUI matchers, crypto wrappers, and
 * event loop / timer engine (0x81197260..0x811985f4).
 */

#include "wps_internal.h"
#include <kernel.h>
#include <libhmac.h>
#include <libsha256.h>
#include <net.h>
#include <sbl/libaes.h>

const WpsTlvDesc g_wpsIe80211Desc[] = {
	{ 1, 1, 0, "" },
	{ 0x00, 4, 0x20, "SSID" },
	{ 0x01, 4, 0x08, "SupportedRates" },
	{ 0x03, 4, 0x01, "DSParameterSet" },
	{ 0x04, 4, 0x06, "CFParameterSet" },
	{ 0x05, 4, 0xFF, "TIM" },
	{ 0x06, 4, 0x02, "IBSSParameterSet" },
	{ 0x07, 4, 0xFF, "Country" },
	{ 0x20, 4, 0x01, "PowerConstraint" },
	{ 0x2A, 4, 0x01, "ERPInformation" },
	{ 0x2D, 4, 0xFF, "HTCapabilities" },
	{ 0x30, 4, 0xFF, "RSNInformation" },
	{ 0x32, 4, 0xFF, "ExtSupportedRates" },
	{ 0x3D, 4, 0xFF, "HTInformation" },
	{ 0x7F, 4, 0xFF, "ExtendedCapabilities" },
	{ 0xDD, 4, 0xFF, "VendorSpecific" },
	{ 0, 0, 0, NULL }
};

const WpsTlvDesc g_wpsWfaExtDesc[] = {
	{ 1, 1, 0, "" },
	{ 0x00, 1, 0x01, "Version2" },
	{ 0x01, 4, 0x1E, "AuthorizedMACs" },
	{ 0x02, 1, 0x01, "NetworkKeyShareable" },
	{ 0x03, 1, 0x01, "RequestToEnroll" },
	{ 0x04, 1, 0x01, "SettingsDelayTime" },
	{ 0, 0, 0, NULL }
};

const WpsTlvDesc g_wpsAttrDesc[] = {
	{ 2, 2, 0, "" },
	{ 0x1001, 2, 0x0002, "APChannel" },
	{ 0x1002, 2, 0x0002, "AssociationState" },
	{ 0x1003, 2, 0x0002, "AuthenticationType" },
	{ 0x1004, 2, 0x0002, "AuthenticationTypeFlags" },
	{ 0x1005, 4, 0x0008, "Authenticator" },
	{ 0x1008, 2, 0x0002, "ConfigMethods" },
	{ 0x1009, 2, 0x0002, "ConfigurationError" },
	{ 0x100A, 4, 0x0040, "ConfirmationURL4" },
	{ 0x100B, 4, 0x004C, "ConfirmationURL6" },
	{ 0x100C, 1, 0x0001, "ConnectionType" },
	{ 0x100D, 1, 0x0001, "ConnectionTypeFlags" },
	{ 0x100E, 4, 0xFFFF, "Credential" },
	{ 0x1011, 4, 0x0020, "DeviceName" },
	{ 0x1012, 2, 0x0002, "DevicePasswordID" },
	{ 0x1014, 4, 0x0020, "EHash1" },
	{ 0x1015, 4, 0x0020, "EHash2" },
	{ 0x1016, 4, 0x0010, "ESNonce1" },
	{ 0x1017, 4, 0x0010, "ESNonce2" },
	{ 0x1018, 4, 0xFFFF, "EncryptedSettings" },
	{ 0x100F, 2, 0x0002, "EncryptionType" },
	{ 0x1010, 2, 0x0002, "EncryptionTypeFlags" },
	{ 0x101A, 4, 0x0010, "EnrolleeNonce" },
	{ 0x101B, 3, 0x0004, "FeatureID" },
	{ 0x101C, 4, 0x0050, "Identity" },
	{ 0x101D, 4, 0xFFFF, "IdentityProof" },
	{ 0x101E, 4, 0x0008, "KeyWrapAuthenticator" },
	{ 0x101F, 4, 0x0010, "KeyIdentifier" },
	{ 0x1020, 4, 0x0006, "MACAddress" },
	{ 0x1021, 4, 0x0040, "Manufacturer" },
	{ 0x1022, 1, 0x0001, "MessageType" },
	{ 0x1023, 4, 0x0020, "ModelName" },
	{ 0x1024, 4, 0x0020, "ModelNumber" },
	{ 0x1026, 1, 0x0001, "NetworkIndex" },
	{ 0x1027, 4, 0x0040, "NetworkKey" },
	{ 0x1028, 1, 0x0001, "NetworkKeyIndex" },
	{ 0x1029, 4, 0x0020, "NewDeviceName" },
	{ 0x102A, 4, 0x0040, "NewPassword" },
	{ 0x102C, 4, 0x003A, "OOBDevicePassword" },
	{ 0x102D, 3, 0x0004, "OSVersion" },
	{ 0x102F, 1, 0x0001, "PowerLevel" },
	{ 0x1030, 1, 0x0001, "PSKCurrent" },
	{ 0x1031, 1, 0x0001, "PSKMax" },
	{ 0x1032, 4, 0x00C0, "PublicKey" },
	{ 0x1033, 1, 0x0001, "RadioEnabled" },
	{ 0x1034, 1, 0x0001, "Reboot" },
	{ 0x1035, 1, 0x0001, "RegistrarCurrent" },
	{ 0x1036, 1, 0x0001, "RegistrarEstablished" },
	{ 0x1037, 4, 0x0200, "RegistrarList" },
	{ 0x1038, 1, 0x0001, "RegistrarMax" },
	{ 0x1039, 4, 0x0010, "RegistrarNonce" },
	{ 0x103A, 1, 0x0001, "RequestType" },
	{ 0x103B, 1, 0x0001, "ResponseType" },
	{ 0x103C, 1, 0x0001, "RFBands" },
	{ 0x103D, 4, 0x0020, "RHash1" },
	{ 0x103E, 4, 0x0020, "RHash2" },
	{ 0x103F, 4, 0x0010, "RSNonce1" },
	{ 0x1040, 4, 0x0010, "RSNonce2" },
	{ 0x1041, 1, 0x0001, "SelectedRegistrar" },
	{ 0x1042, 4, 0x0020, "SerialNumber" },
	{ 0x1044, 1, 0x0001, "WSCState" },
	{ 0x1045, 4, 0x0020, "SSID" },
	{ 0x1046, 1, 0x0001, "TotalNetworks" },
	{ 0x1047, 4, 0x0010, "UUIDE" },
	{ 0x1048, 4, 0x0010, "UUIDR" },
	{ 0x1049, 4, 0xFFFF, "VendorExtension" },
	{ 0x104A, 1, 0x0001, "Version" },
	{ 0x104C, 4, 0xFFFF, "X509CertRequest" },
	{ 0x104B, 4, 0xFFFF, "X509Certificate" },
	{ 0x104D, 4, 0x0040, "EAPIdentity" },
	{ 0x104E, 4, 0x0008, "MessageCounter" },
	{ 0x104F, 4, 0x0014, "PublicKeyHash" },
	{ 0x1050, 4, 0x0020, "RekeyKey" },
	{ 0x1051, 3, 0x0004, "KeyLifetime" },
	{ 0x1052, 2, 0x0002, "PermittedConfigMethods" },
	{ 0x1053, 2, 0x0002, "SelectedRegistrarConfigMethods" },
	{ 0x1054, 4, 0x0008, "PrimaryDeviceType" },
	{ 0x1055, 4, 0x0080, "SecondaryDeviceTypeList" },
	{ 0x1056, 1, 0x0001, "PortableDevice" },
	{ 0x1057, 1, 0x0001, "APSetupLocked" },
	{ 0x1058, 4, 0x0200, "ApplicationExtension" },
	{ 0x1059, 4, 0x0008, "EAPType" },
	{ 0x1060, 4, 0x0020, "InitializationVector" },
	{ 0x1061, 1, 0x0001, "KeyProvidedAutomatically" },
	{ 0x1062, 1, 0x0001, "8021XEnabled" },
	{ 0x1063, 4, 0x0080, "AppSessionKey" },
	{ 0x1064, 1, 0x0001, "WEPTransmitKey" },
	{ 0x106A, 4, 0x0008, "RequestDeviceType" },
	{ 0, 0, 0, NULL }
};

static const SceUInt8 s_ouiWpa[4] = { 0x00, 0x50, 0xF2, 0x01 };
static const SceUInt8 s_ouiWmm[4] = { 0x00, 0x50, 0xF2, 0x02 };
static const SceUInt8 s_ouiWps[4] = { 0x00, 0x50, 0xF2, 0x04 };
static const SceUInt8 s_ouiWfa[3] = { 0x00, 0x37, 0x2A };

static const SceUInt8 s_rsnCipherNone[4] = { 0x00, 0x0F, 0xAC, 0x00 };
static const SceUInt8 s_rsnCipherWep40[4] = { 0x00, 0x0F, 0xAC, 0x01 };
static const SceUInt8 s_rsnCipherTkip[4] = { 0x00, 0x0F, 0xAC, 0x02 };
static const SceUInt8 s_rsnCipherCcmp[4] = { 0x00, 0x0F, 0xAC, 0x04 };
static const SceUInt8 s_rsnCipherWep104[4] = { 0x00, 0x0F, 0xAC, 0x05 };
static const SceUInt8 s_rsnAkm8021x[4] = { 0x00, 0x0F, 0xAC, 0x01 };
static const SceUInt8 s_rsnAkmPsk[4] = { 0x00, 0x0F, 0xAC, 0x02 };

static const SceUInt8 s_wpaCipherNone[4] = { 0x00, 0x50, 0xF2, 0x00 };
static const SceUInt8 s_wpaCipherWep40[4] = { 0x00, 0x50, 0xF2, 0x01 };
static const SceUInt8 s_wpaCipherTkip[4] = { 0x00, 0x50, 0xF2, 0x02 };
static const SceUInt8 s_wpaCipherCcmp[4] = { 0x00, 0x50, 0xF2, 0x04 };
static const SceUInt8 s_wpaCipherWep104[4] = { 0x00, 0x50, 0xF2, 0x05 };
static const SceUInt8 s_wpaAkm8021x[4] = { 0x00, 0x50, 0xF2, 0x01 };
static const SceUInt8 s_wpaAkmPsk[4] = { 0x00, 0x50, 0xF2, 0x02 };

/* RFC 3526 Group 5 (1536-bit MODP) in little-endian 32-bit words */
static const SceUInt32 s_dhPrime[48] = {
	0xFFFFFFFFU, 0xFFFFFFFFU, 0xCA237327U, 0xF1746C08U,
	0x4ABC9804U, 0x670C354EU, 0x7096966DU, 0x9ED52907U,
	0x208552BBU, 0x1C62F356U, 0xDCA3AD96U, 0x83655D23U,
	0xFD24CF5FU, 0x69163FA8U, 0x1C55D39AU, 0x98DA4836U,
	0xA163BF05U, 0xC2007CB8U, 0xECE45B3DU, 0x49286651U,
	0x7C4B1FE6U, 0xAE9F2411U, 0x5A899FA5U, 0xEE386BFBU,
	0xF406B7EDU, 0x0BFF5CB6U, 0xA637ED6BU, 0xF44C42E9U,
	0x625E7EC6U, 0xE485B576U, 0x6D51C245U, 0x4FE1356DU,
	0xF25F1437U, 0x302B0A6DU, 0xCD3A431BU, 0xEF9519B3U,
	0x8E3404DDU, 0x514A0879U, 0x3B139B22U, 0x020BBEA6U,
	0x8A67CC74U, 0x29024E08U, 0x80DC1CD1U, 0xC4C6628BU,
	0x2168C234U, 0xC90FDAA2U, 0xFFFFFFFFU, 0xFFFFFFFFU
};

static const SceUInt32 s_dhQ[48] = {
	0xFFFFFFFFU, 0xFFFFFFFFU, 0x6511B993U, 0x78BA3604U,
	0x255E4C02U, 0xB3861AA7U, 0xB84B4B36U, 0xCF6A9483U,
	0x1042A95DU, 0x0E3179ABU, 0xEE51D6CBU, 0xC1B2AE91U,
	0x7E9267AFU, 0x348B1FD4U, 0x0E2AE9CDU, 0xCC6D241BU,
	0x50B1DF82U, 0xE1003E5CU, 0xF6722D9EU, 0x24943328U,
	0xBE258FF3U, 0xD74F9208U, 0xAD44CFD2U, 0xF71C35FDU,
	0x7A035BF6U, 0x85FFAE5BU, 0xD31BF6B5U, 0x7A262174U,
	0x312F3F63U, 0xF242DABBU, 0xB6A8E122U, 0xA7F09AB6U,
	0xF92F8A1BU, 0x98158536U, 0xE69D218DU, 0xF7CA8CD9U,
	0xC71A026EU, 0x28A5043CU, 0x1D89CD91U, 0x0105DF53U,
	0x4533E63AU, 0x94812704U, 0xC06E0E68U, 0x62633145U,
	0x10B4611AU, 0xE487ED51U, 0xFFFFFFFFU, 0x7FFFFFFFU
};

static const SceUInt32 s_dhGenerator[48] = { 2U };

typedef struct WpsAesCbcCtx {
	SceAesContext aes;
	SceUInt8 iv[32];
} WpsAesCbcCtx;

void wpsFieldSetU8(WpsField *f, SceUInt8 val)
{
	f->val.byteVal = val;
	f->isSet = 1;
	f->len = 1;
}

void wpsFieldSetU16(WpsField *f, SceUInt16 val)
{
	f->val.halfVal = val;
	f->len = 2;
	f->isSet = 1;
}

void wpsFieldSetU32(WpsField *f, SceUInt32 val)
{
	f->val.wordVal = val;
	f->len = 4;
	f->isSet = 1;
}

SceInt32 wpsFieldSetBytes(WpsField *f, const void *src)
{
	void *p;

	if (f->val.ptr != NULL)
		wpsOsFree(f->val.ptr);

	p = wpsOsMalloc(f->len);
	f->val.ptr = p;
	if (p == NULL) {
		f->isSet = 0;
		return 0;
	}
	sceClibMemcpy_safe(p, src, f->len);
	f->isSet = 1;
	return 1;
}

void wpsFieldFree(WpsField *f)
{
	if (f->isSet == 1) {
		wpsOsFree(f->val.ptr);
		f->isSet = 0;
	}
}

void wpsBuildPrimaryDevType(SceUInt8 *dst, SceUInt16 category, SceUInt16 subCategory)
{
	SceUInt8 oui[4];
	SceUInt16 tmp;

	oui[0] = 0x00;
	oui[1] = 0x50;
	oui[2] = 0xF2;
	oui[3] = 0x04;
	sceClibMemset(dst, 0, 8);
	tmp = sceNetHtons(category);
	sceClibMemcpy_safe(dst, &tmp, 2);
	sceClibMemcpy_safe(dst + 2, oui, 4);
	tmp = sceNetHtons(subCategory);
	sceClibMemcpy_safe(dst + 6, &tmp, 2);
}

SceInt32 wpsMatchRsnCipher(const void *oui)
{
	if (sceClibMemcmp(oui, s_rsnCipherCcmp, 4) == 0)
		return 4;
	if (sceClibMemcmp(oui, s_rsnCipherTkip, 4) == 0)
		return 2;
	if (sceClibMemcmp(oui, s_rsnCipherNone, 4) == 0)
		return 0;
	if (sceClibMemcmp(oui, s_rsnCipherWep40, 4) == 0)
		return 1;
	if (sceClibMemcmp(oui, s_rsnCipherWep104, 4) == 0)
		return 8;
	return 16;
}

SceInt32 wpsMatchRsnAkm(const void *oui)
{
	if (sceClibMemcmp(oui, s_rsnAkm8021x, 4) == 0)
		return 1;
	if (sceClibMemcmp(oui, s_rsnAkmPsk, 4) == 0)
		return 2;
	return 16;
}

SceInt32 wpsMatchWpaCipher(const void *oui)
{
	if (sceClibMemcmp(oui, s_wpaCipherCcmp, 4) == 0)
		return 4;
	if (sceClibMemcmp(oui, s_wpaCipherTkip, 4) == 0)
		return 2;
	if (sceClibMemcmp(oui, s_wpaCipherNone, 4) == 0)
		return 0;
	if (sceClibMemcmp(oui, s_wpaCipherWep40, 4) == 0)
		return 1;
	if (sceClibMemcmp(oui, s_wpaCipherWep104, 4) == 0)
		return 8;
	return 16;
}

SceInt32 wpsMatchWpaAkm(const void *oui)
{
	if (sceClibMemcmp(oui, s_wpaAkm8021x, 4) == 0)
		return 1;
	if (sceClibMemcmp(oui, s_wpaAkmPsk, 4) == 0)
		return 2;
	return 16;
}

SceInt32 wpsMatchVendorOui(const void *oui)
{
	if (sceClibMemcmp(oui, s_ouiWps, 4) == 0)
		return 2;
	if (sceClibMemcmp(oui, s_ouiWpa, 4) == 0)
		return 0;
	if (sceClibMemcmp(oui, s_ouiWmm, 4) == 0)
		return 1;
	return 3;
}

SceInt32 wpsMatchWfaOui(const void *oui)
{
	return (sceClibMemcmp(oui, s_ouiWfa, 3) != 0) ? 1 : 0;
}

SceInt32 wpsFindMacInList(const SceUInt8 *list, SceUInt32 len, const void *mac)
{
	SceUInt32 i;

	for (i = 0; i < len; i++) {
		if (sceClibMemcmp(list + i, mac, 6) == 0)
			return (SceInt32)i;
	}
	return -1;
}

WpsTlvNode *wpsTlvNodeAlloc(const WpsTlvDesc *desc, SceUInt32 tag)
{
	WpsTlvNode *node;
	const WpsTlvDesc *d;

	node = (WpsTlvNode *)wpsOsMalloc(sizeof(WpsTlvNode));
	if (node == NULL)
		return NULL;
	sceClibMemset(node, 0, sizeof(WpsTlvNode));

	d = desc + 1;
	while (d->valType != 0) {
		if (d->tag == tag) {
			node->tag = tag;
			node->length = 0;
			node->valType = d->valType;
			node->maxLen = d->maxLen;
			return node;
		}
		d++;
	}

	wpsOsFree(node);
	return NULL;
}

void wpsTlvNodeFree(WpsTlvNode *node)
{
	if (node == NULL)
		return;
	if ((node->valType & 4U) != 0 && node->val.ptr != NULL)
		wpsOsFree(node->val.ptr);
	wpsOsFree(node);
}

WpsTlvNode *wpsTlvNodeSetValue(WpsTlvNode *node, const void *src, SceSize len)
{
	if (len > node->maxLen)
		return NULL;

	switch (node->valType) {
	case 1:
		node->val.byteVal = *(const SceUInt8 *)src;
		node->length = 1;
		return node;
	case 2:
		node->val.halfVal = *(const SceUInt16 *)src;
		node->length = 2;
		return node;
	case 3:
		node->val.wordVal = *(const SceUInt32 *)src;
		node->length = 4;
		return node;
	case 4: {
		SceUInt8 *buf;
		if (node->val.ptr != NULL) {
			buf = (SceUInt8 *)wpsOsRealloc(node->val.ptr, len);
			if (buf == NULL)
				wpsOsFree(node->val.ptr);
			node->val.ptr = buf;
			if (buf == NULL)
				return NULL;
		} else {
			buf = (SceUInt8 *)wpsOsMalloc(len);
			if (buf != NULL)
				sceClibMemset(buf, 0, len);
			node->val.ptr = buf;
		}
		sceClibMemcpy_safe(buf, src, len);
		node->length = len;
		return node;
	}
	default:
		return NULL;
	}
}

WpsTlvNode *wpsTlvNodeSetInt(WpsTlvNode *node, SceUInt32 val)
{
	SceUInt8 valByte;
	SceUInt16 valHalf;
	SceUInt32 valWord;

	switch (node->valType) {
	case 1:
		valByte = (SceUInt8)val;
		return wpsTlvNodeSetValue(node, &valByte, 0);
	case 2:
		valHalf = (SceUInt16)val;
		return wpsTlvNodeSetValue(node, &valHalf, 0);
	case 3:
		valWord = val;
		return wpsTlvNodeSetValue(node, &valWord, 0);
	default:
		return NULL;
	}
}

void *wpsTlvNodeGetData(WpsTlvNode *node)
{
	if (node == NULL)
		return NULL;
	switch (node->valType) {
	case 1:
	case 2:
	case 3:
		return &node->val;
	case 4:
		return node->val.ptr;
	default:
		return NULL;
	}
}

SceUInt8 *wpsTlvBufAppend(WpsTlvBuf *buf, const void *src, SceSize len)
{
	if (buf->capacity != 0) {
		if (len > buf->capacity - buf->length)
			return NULL;
		sceClibMemcpy_safe(buf->data + buf->length, src, len);
		buf->length += len;
	} else if (buf->data == NULL) {
		buf->data = (SceUInt8 *)wpsOsMalloc(len);
		if (buf->data == NULL)
			return NULL;
		sceClibMemcpy_safe(buf->data, src, len);
		buf->length = len;
	} else {
		SceUInt8 *newData = (SceUInt8 *)wpsOsRealloc(buf->data, buf->length + len);
		if (newData == NULL)
			return NULL;
		buf->data = newData;
		sceClibMemcpy_safe(buf->data + buf->length, src, len);
		buf->length += len;
	}
	return buf->data + buf->length;
}

WpsTlvBuf *wpsTlvBufInitWrite(WpsTlvBuf *buf, const WpsTlvDesc *desc, SceUInt8 *data, SceUInt32 cap)
{
	buf->data = (cap != 0) ? data : NULL;
	buf->capacity = (cap != 0) ? cap : 0;
	buf->length = 0;
	buf->desc = desc;
	buf->typeLen = desc->tag;
	buf->lenLen = desc->valType;
	buf->offset = 0;
	return buf;
}

SceUInt8 *wpsTlvBufWriteNode(WpsTlvBuf *buf, WpsTlvNode *node)
{
	SceUInt8 netByte;
	SceUInt16 netHalf;
	SceUInt32 netWord;
	const void *ptr;
	SceSize sz;

	if (buf->typeLen == 1) {
		netByte = (SceUInt8)node->tag;
		ptr = &netByte;
		sz = 1;
	} else if (buf->typeLen == 2) {
		netHalf = sceNetHtons((SceUInt16)node->tag);
		ptr = &netHalf;
		sz = 2;
	} else {
		return NULL;
	}
	if (wpsTlvBufAppend(buf, ptr, sz) == NULL)
		return NULL;

	if (buf->lenLen == 1) {
		netByte = (SceUInt8)node->length;
		ptr = &netByte;
		sz = 1;
	} else if (buf->lenLen == 2) {
		netHalf = sceNetHtons((SceUInt16)node->length);
		ptr = &netHalf;
		sz = 2;
	} else {
		return NULL;
	}
	if (wpsTlvBufAppend(buf, ptr, sz) == NULL)
		return NULL;

	switch (node->valType) {
	case 1:
		netByte = node->val.byteVal;
		ptr = &netByte;
		sz = 1;
		break;
	case 2:
		netHalf = sceNetHtons(node->val.halfVal);
		ptr = &netHalf;
		sz = 2;
		break;
	case 3:
		netWord = sceNetHtonl(node->val.wordVal);
		ptr = &netWord;
		sz = 4;
		break;
	case 4:
		ptr = node->val.ptr;
		sz = node->length;
		break;
	default:
		return NULL;
	}

	if (wpsTlvBufAppend(buf, ptr, sz) == NULL)
		return NULL;
	return buf->data + buf->length;
}

SceUInt8 *wpsTlvBufWriteInt(WpsTlvBuf *buf, SceUInt32 tag, SceUInt32 val)
{
	WpsTlvNode *node;
	SceUInt8 *res;

	node = wpsTlvNodeAlloc(buf->desc, tag);
	if (node == NULL)
		return NULL;
	if (wpsTlvNodeSetInt(node, val) == NULL) {
		wpsTlvNodeFree(node);
		return NULL;
	}
	res = wpsTlvBufWriteNode(buf, node);
	if (res == NULL) {
		wpsTlvNodeFree(node);
		return NULL;
	}
	return res;
}

SceUInt8 *wpsTlvBufWriteBytes(WpsTlvBuf *buf, SceUInt32 tag, const void *src, SceSize len)
{
	WpsTlvNode *node;
	SceUInt8 *res;

	node = wpsTlvNodeAlloc(buf->desc, tag);
	if (node == NULL)
		return NULL;
	if (wpsTlvNodeSetValue(node, src, len) == NULL) {
		wpsTlvNodeFree(node);
		return NULL;
	}
	res = wpsTlvBufWriteNode(buf, node);
	if (res == NULL) {
		wpsTlvNodeFree(node);
		return NULL;
	}
	return res;
}

WpsTlvBuf *wpsTlvBufInitRead(WpsTlvBuf *buf, const WpsTlvDesc *desc, SceUInt8 *data, SceUInt32 len)
{
	buf->data = (len != 0) ? data : NULL;
	buf->capacity = (len != 0) ? len : 0;
	buf->length = (len != 0) ? len : 0;
	buf->desc = desc;
	buf->typeLen = desc->tag;
	buf->lenLen = desc->valType;
	buf->offset = 0;
	return buf;
}

WpsTlvNode *wpsTlvBufReadNext(WpsTlvBuf *buf)
{
	SceUInt16 hostHalf;
	SceUInt32 hostWord;

	while (buf->offset < buf->length) {
		SceUInt32 tag;
		SceUInt32 vlen;
		const WpsTlvDesc *d;
		const void *valPtr;
		WpsTlvNode *node;

		if (buf->typeLen == 1) {
			tag = buf->data[buf->offset];
		} else if (buf->typeLen == 2) {
			if (buf->length < buf->offset + 2)
				return NULL;
			sceClibMemcpy_safe(&hostHalf, buf->data + buf->offset, 2);
			tag = sceNetNtohs(hostHalf);
		} else {
			return NULL;
		}
		buf->offset += buf->typeLen;
		if (buf->offset >= buf->length)
			return NULL;

		if (buf->lenLen == 1) {
			vlen = buf->data[buf->offset];
		} else if (buf->lenLen == 2) {
			if (buf->length < buf->offset + 2)
				return NULL;
			sceClibMemcpy_safe(&hostHalf, buf->data + buf->offset, 2);
			vlen = sceNetNtohs(hostHalf);
		} else {
			return NULL;
		}
		buf->offset += buf->lenLen;
		valPtr = buf->data + buf->offset;

		d = buf->desc + 1;
		while (d->valType != 0) {
			if (d->tag == tag)
				break;
			d++;
		}
		if (d->valType == 0) {
			buf->offset += vlen;
			continue;
		}

		if (buf->offset >= buf->length || buf->length < buf->offset + vlen)
			return NULL;

		switch (d->valType) {
		case 1:
		case 4:
			break;
		case 2:
			sceClibMemcpy_safe(&hostHalf, valPtr, 2);
			hostHalf = sceNetNtohs(hostHalf);
			valPtr = &hostHalf;
			break;
		case 3:
			sceClibMemcpy_safe(&hostWord, valPtr, 4);
			hostWord = sceNetNtohl(hostWord);
			valPtr = &hostWord;
			break;
		default:
			return NULL;
		}
		buf->offset += vlen;

		node = wpsTlvNodeAlloc(buf->desc, tag);
		if (node == NULL)
			return NULL;
		if (wpsTlvNodeSetValue(node, valPtr, vlen) == NULL) {
			wpsTlvNodeFree(node);
			return NULL;
		}
		return node;
	}
	return NULL;
}

SceInt32 wpsDhGenerateKeyPair(SceUInt8 *pubOut, SceUInt32 pubLen, SceUInt8 *privOut, SceUInt32 privLen)
{
	WpsDhParams params;
	SceUInt32 pubBn[48];
	SceUInt32 privBn[48];

	if (pubLen < 192 || privLen < 192)
		return 0;

	sceClibMemset(&params, 0, sizeof(params));
	params.prime = s_dhPrime;
	params.q = s_dhQ;
	params.generator = s_dhGenerator;
	if (wpsDhGenKeysBn(pubBn, privBn, &params) != 0)
		return 0;

	wpsBnToBigEndian(pubOut, pubLen, pubBn, 48);
	wpsBnToBigEndian(privOut, privLen, privBn, 48);
	return 1;
}

SceInt32 wpsDhComputeShared(const SceUInt8 *pubKey, const SceUInt8 *privKey, const SceUInt8 *peerPubKey,
                            SceUInt8 *outSecret, SceUInt32 outLen)
{
	WpsDhParams params;
	SceUInt32 privBn[48];
	SceUInt32 peerPubBn[48];
	SceUInt32 secretBn[48];

	(void)pubKey;
	if (outLen < 192)
		return 0;

	wpsBnFromBigEndian(privBn, 48, privKey, 192);
	wpsBnFromBigEndian(peerPubBn, 48, peerPubKey, 192);
	sceClibMemset(&params, 0, sizeof(params));
	params.prime = s_dhPrime;
	params.q = s_dhQ;
	params.generator = s_dhGenerator;
	if (wpsDhComputeBn(secretBn, peerPubBn, privBn, &params) != 0)
		return 0;

	wpsBnToBigEndian(outSecret, outLen, secretBn, 48);
	return 1;
}

void wpsFillRandomBytes(SceUInt8 *dst, SceUInt32 len)
{
	SceInt32 i;

	if (len < 16)
		return;
	for (i = 0; i < 8; i++) {
		dst[0] = (SceUInt8)((SceInt32)wpsOsRand() % 256);
		dst[1] = (SceUInt8)((SceInt32)wpsOsRand() % 256);
		dst += 2;
	}
}

SceInt32 wpsSha256(const void *in, SceSize inLen, void *out, SceUInt32 outCap)
{
	if (outCap < 32)
		return 0;
	if (sceSha256Digest(in, inLen, out) < 0)
		return 0;
	return 32;
}

SceInt32 wpsHmacSha256(const void *key, const void *data, SceSize dataLen, void *out, SceUInt32 outCap)
{
	if (outCap < 32)
		return 0;
	sceHmacSha256Digest(key, 32, data, dataLen, out);
	return 32;
}

SceSize wpsAesCbcEncrypt(const void *key, const void *plain, SceSize plainLen, SceUInt8 *out, SceUInt32 outCap)
{
	WpsAesCbcCtx ctx;
	SceUInt8 iv[16];
	SceUInt8 block[16];
	SceUInt8 padded[0x810];
	SceSize padLen;
	SceSize totalLen;
	SceSize offset;
	SceUInt32 i;
	SceUInt32 blockBytes;

	sceClibMemset(&ctx, 0, sizeof(ctx));
	if (plainLen > 0x800 || plainLen + 32 > outCap)
		return 0;

	for (i = 0; i < 8; i++) {
		iv[i * 2] = (SceUInt8)((SceInt32)wpsOsRand() % 256);
		iv[i * 2 + 1] = (SceUInt8)((SceInt32)wpsOsRand() % 256);
	}
	sceClibMemcpy_safe(out, iv, 16);

	if (sceAesScheduleKey(&ctx.aes, 128, 128, key) >= 0) {
		blockBytes = ctx.aes.blockWords * 4;
		for (i = 0; i < blockBytes; i++)
			ctx.iv[i] = iv[i];
	}

	padLen = 16 - (plainLen & 0xF);
	sceClibMemcpy_safe(padded, plain, plainLen);
	totalLen = plainLen + padLen;
	for (i = 0; i < padLen; i++)
		padded[plainLen + i] = (SceUInt8)padLen;

	for (offset = 0; offset < totalLen; offset += 16) {
		blockBytes = ctx.aes.blockWords * 4;
		for (i = 0; i < blockBytes; i++)
			block[i] = padded[offset + i] ^ ctx.iv[i];
		sceAesEncrypt(&ctx.aes, block, out + 16 + offset);
		blockBytes = ctx.aes.blockWords * 4;
		for (i = 0; i < blockBytes; i++)
			ctx.iv[i] = out[16 + offset + i];
	}
	return totalLen + 16;
}

SceSize wpsAesCbcDecrypt(const void *key, const SceUInt8 *cipher, SceInt32 cipherLen, void *out, SceUInt32 outCap)
{
	WpsAesCbcCtx ctx;
	SceUInt8 iv[16];
	SceUInt8 block[16];
	SceUInt8 plainBuf[0x810];
	SceInt32 encLen;
	SceInt32 offset;
	SceUInt32 i;
	SceUInt32 blockBytes;
	SceSize outLen;

	sceClibMemset(&ctx, 0, sizeof(ctx));
	if ((cipherLen & 0xF) != 0)
		return 0;
	if ((SceInt32)outCap < cipherLen - 32)
		return 0;

	sceClibMemcpy_safe(iv, cipher, 16);
	encLen = cipherLen - 16;
	if (sceAesScheduleKey(&ctx.aes, 128, 128, key) >= 0) {
		blockBytes = ctx.aes.blockWords * 4;
		for (i = 0; i < blockBytes; i++)
			ctx.iv[i] = iv[i];
	}

	for (offset = 0; offset < encLen; offset += 16) {
		sceAesDecrypt(&ctx.aes, cipher + 16 + offset, block);
		blockBytes = ctx.aes.blockWords * 4;
		for (i = 0; i < blockBytes; i++) {
			plainBuf[offset + i] = ctx.iv[i] ^ block[i];
			ctx.iv[i] = cipher[16 + offset + i];
		}
	}

	outLen = (SceSize)(cipherLen - 16 - plainBuf[encLen - 1]);
	sceClibMemcpy_safe(out, plainBuf, outLen);
	return outLen;
}

SceUInt32 wpsKdf(const void *key, const char *personalization, SceUInt8 *out, SceUInt32 outLen)
{
	SceUInt8 msg[128];
	SceUInt8 digest[32];
	SceUInt32 keyBits;
	SceUInt32 iters;
	SceUInt32 written;
	SceUInt32 i;

	if (sceClibStrnlen(personalization, 128) + 8 > 128)
		return 0;

	keyBits = outLen * 8;
	iters = ((keyBits - 1) >> 8) + 1;
	written = 0;
	for (i = 1; i <= iters; i++) {
		SceUInt32 beIdx = sceNetHtonl(i);
		SceUInt32 beBits;
		SceSize plen;

		sceClibMemcpy_safe(msg, &beIdx, 4);
		plen = sceClibStrnlen(personalization, 128);
		sceClibMemcpy_safe(msg + 4, personalization, plen);
		plen = sceClibStrnlen(personalization, 128);
		beBits = sceNetHtonl(keyBits);
		sceClibMemcpy_safe(msg + 4 + plen, &beBits, 4);
		sceHmacSha256Digest(key, 32, msg, plen + 8, digest);

		if (written < outLen) {
			SceUInt32 copyLen = outLen - written;
			if (copyLen > 32)
				copyLen = 32;
			sceClibMemcpy_safe(out + written, digest, copyLen);
			written += copyLen;
		}
	}
	return written;
}

static SceInt32 wpsVitaLoopInit(WpsEventLoop *loop)
{
	WpsEventLoopPriv *priv = (WpsEventLoopPriv *)wpsOsMalloc(sizeof(WpsEventLoopPriv));
	if (priv == NULL)
		return 2;
	sceClibMemset(priv, 0, sizeof(WpsEventLoopPriv));
	loop->priv = priv;
	priv->loop = loop;
	loop->pollIntervalMs = 1000;
	priv->resumePoll = 0;
	return 1;
}

static SceInt32 wpsVitaLoopTerm(WpsEventLoop *loop)
{
	if (loop->priv != NULL)
		wpsOsFree(loop->priv);
	return 1;
}

static SceUInt32 wpsVitaLoopSetTimer(WpsEventLoop *loop, SceInt32 timerId, SceUInt32 ms)
{
	WpsEventLoopPriv *priv = loop->priv;
	SceUInt32 prevMs;
	SceUInt32 *startPtr;

	if (timerId == 0) {
		prevMs = loop->timer0Ms;
		startPtr = &priv->timer0Start;
		loop->timer0Ms = ms;
	} else if (timerId == 1) {
		prevMs = loop->timer1Ms;
		startPtr = &priv->timer1Start;
		loop->timer1Ms = ms;
	} else {
		return 2;
	}

	if (ms != 0) {
		*startPtr = SceThreadmgr_47F6DE49();
		return ms;
	}
	if (*startPtr != 0) {
		SceUInt32 limit = prevMs * 1000U;
		SceUInt32 elapsed = SceThreadmgr_47F6DE49() - *startPtr;
		*startPtr = 0;
		if (elapsed < limit)
			return (limit - elapsed) / 1000U;
	}
	return 0;
}

static SceUInt32 wpsVitaLoopGetTimerRemain(WpsEventLoop *loop, SceInt32 timerId)
{
	WpsEventLoopPriv *priv = loop->priv;
	SceUInt32 start;
	SceUInt32 ms;
	SceUInt32 limit;
	SceUInt32 elapsed;

	if (timerId == 0) {
		start = priv->timer0Start;
		ms = loop->timer0Ms;
	} else if (timerId == 1) {
		start = priv->timer1Start;
		ms = loop->timer1Ms;
	} else {
		return 2;
	}

	limit = ms * 1000U;
	elapsed = SceThreadmgr_47F6DE49() - start;
	if (elapsed >= limit)
		return 0;
	return (limit - elapsed) / 1000U;
}

static SceInt32 wpsVitaLoopPoll(WpsEventLoop *loop, WpsWlanIf *iface)
{
	WpsEventLoopPriv *priv = loop->priv;

	if (priv->resumePoll == 0)
		priv->remainUsec = (SceInt32)(loop->pollIntervalMs * 1000U);

	do {
		SceUInt32 mask = 0x3C0;
		SceUInt32 now;

		if (wpsWlanWaitEvents(iface, &mask, &priv->remainUsec) != 0)
			return 2;
		loop->pendingBits |= mask;
		if (priv->remainUsec != 0) {
			priv->resumePoll = 1;
		} else {
			priv->resumePoll = 0;
			priv->tickCount++;
			loop->pendingBits |= 0x20U;
		}

		now = SceThreadmgr_47F6DE49();
		if (priv->timer0Start != 0 && (now - priv->timer0Start) > loop->timer0Ms * 1000U) {
			loop->pendingBits |= 0x08U;
			priv->timer0Start = 0;
		}
		if (priv->timer1Start != 0 && (now - priv->timer1Start) > loop->timer1Ms * 1000U) {
			loop->pendingBits |= 0x10U;
			priv->timer1Start = 0;
		}
	} while (loop->pendingBits == 0);

	return 1;
}

static SceInt32 wpsVitaLoopSetup(WpsEventLoop *loop)
{
	loop->init = wpsVitaLoopInit;
	loop->term = wpsVitaLoopTerm;
	loop->setTimer = wpsVitaLoopSetTimer;
	loop->getTimerRemain = wpsVitaLoopGetTimerRemain;
	loop->poll = wpsVitaLoopPoll;
	loop->signalExt = NULL;
	return 1;
}

SceInt32 wpsEventLoopDestroy(WpsEventLoop *loop)
{
	if (loop->term != NULL)
		loop->term(loop);
	wpsOsFree(loop);
	return 1;
}

SceInt32 wpsEventLoopSetProgressCb(WpsEventLoop *loop, SceUInt32 mask, SceInt32 (*cb)(WpsEventNotify *), void *arg)
{
	loop->seenProgressBits = 0;
	loop->progressArg = arg;
	loop->progressMask = mask;
	if (mask != 0) {
		SceUInt32 v = mask - ((mask >> 1) & 0x5B6DB6DBU) - ((mask >> 2) & 0x09249249U);
		SceUInt32 cnt = ((v + (v >> 3)) & 0xC71C71C7U) % 63U;
		loop->progressCb = cb;
		if ((mask & 0x8000U) != 0 && (mask & 0x10000U) != 0)
			cnt--;
		if ((mask & 0x200U) != 0)
			cnt--;
		if ((mask & 0x800U) != 0)
			cnt--;
		if ((mask & 0x1000U) != 0)
			cnt--;
		loop->totalSteps = cnt;
		loop->currentStep = 0;
	} else {
		loop->progressCb = NULL;
	}
	return 1;
}

WpsEventLoop *wpsEventLoopCreate(SceUInt32 eventMask, SceUInt32 progressMask, SceInt32 (*cb)(WpsEventNotify *), void *arg)
{
	WpsEventLoop *loop = (WpsEventLoop *)wpsOsMalloc(sizeof(WpsEventLoop));
	if (loop == NULL)
		return NULL;
	sceClibMemset(loop, 0, sizeof(WpsEventLoop));
	loop->eventMask = eventMask;
	loop->pendingBits = 0;
	wpsEventLoopSetProgressCb(loop, progressMask, cb, arg);
	wpsVitaLoopSetup(loop);
	if (loop->init != NULL && loop->init(loop) != 1) {
		if (loop->term != NULL)
			loop->term(loop);
		wpsOsFree(loop);
		return NULL;
	}
	return loop;
}

void wpsEventLoopSetMask(WpsEventLoop *loop, SceUInt32 mask)
{
	loop->eventMask = mask;
}

SceInt32 wpsEventLoopNotifyProgress(WpsEventLoop *loop, SceUInt32 bit)
{
	WpsEventNotify notify;

	loop->txProgressBit = bit;
	if (loop->progressCb == NULL || (loop->progressMask & bit) == 0)
		return 1;

	if ((loop->seenProgressBits & bit) != 0) {
		notify.isDuplicate = 1;
		notify.currentStep = loop->currentStep;
	} else {
		loop->seenProgressBits |= bit;
		if (bit == 0x10000000U) {
			loop->currentStep = loop->totalSteps;
		} else if (bit != 0x200U && bit != 0x800U && bit != 0x1000U) {
			loop->currentStep++;
		}
		notify.isDuplicate = 0;
		notify.currentStep = loop->currentStep;
	}

	notify.loop = loop;
	notify.eventBit = bit;
	notify.totalSteps = loop->totalSteps;
	notify.userArg = loop->progressArg;
	loop->progressCb(&notify);
	return 1;
}

SceUInt32 wpsEventLoopSetTimer(WpsEventLoop *loop, SceInt32 timerId, SceUInt32 ms)
{
	if (loop->setTimer == NULL)
		return 0;
	if (ms == 0 && timerId == 1)
		loop->pendingBits &= ~1U;
	return loop->setTimer(loop, timerId, ms);
}

SceUInt32 wpsEventLoopGetTimerRemain(WpsEventLoop *loop, SceInt32 timerId)
{
	if (loop->getTimerRemain == NULL)
		return 0;
	return loop->getTimerRemain(loop, timerId);
}

SceUInt32 wpsEventLoopDequeue(WpsEventLoop *loop, WpsEvent *outEvt)
{
	SceUInt32 active = loop->eventMask & loop->pendingBits;
	SceUInt32 picked = 0;

	if (active == 0)
		return 0;

	if ((active & 0x002U) != 0)
		picked = 0x002U;
	else if ((active & 0x004U) != 0)
		picked = 0x004U;
	else if ((active & 0x008U) != 0)
		picked = 0x008U;
	else if ((active & 0x010U) != 0)
		picked = 0x010U;
	else if ((active & 0x040U) != 0)
		picked = 0x040U;
	else if ((active & 0x080U) != 0)
		picked = 0x080U;
	else if ((active & 0x100U) != 0)
		picked = 0x100U;
	else if ((active & 0x200U) != 0)
		picked = 0x200U;
	else if ((active & 0x020U) != 0)
		picked = 0x020U;

	outEvt->type = picked;
	outEvt->param = loop->lastParam;
	loop->pendingBits &= ~picked;
	loop->lastParam = 1;
	return picked;
}

SceInt32 wpsEventLoopWait(WpsEventLoop *loop, WpsWlanIf *iface, WpsEvent *outEvt)
{
	while (loop->poll != NULL) {
		if (wpsEventLoopDequeue(loop, outEvt) == 0) {
			SceInt32 res = loop->poll(loop, iface);
			if (res != 1)
				return res;
			if (wpsEventLoopDequeue(loop, outEvt) == 0)
				continue;
		}
		if ((outEvt->type & loop->eventMask) != 0)
			return 1;
	}
	return 1;
}

SceInt32 wpsEventLoopSignal(WpsEventLoop *loop, SceUInt32 sig)
{
	if (sig == 1) {
		loop->pendingBits |= 1U;
		return 1;
	}
	if (sig == 2) {
		loop->pendingBits |= 2U;
		return 1;
	}
	if (sig == 4) {
		loop->pendingBits |= 4U;
		return 1;
	}
	if (loop->signalExt != NULL)
		return loop->signalExt(loop, sig);
	return 1;
}
