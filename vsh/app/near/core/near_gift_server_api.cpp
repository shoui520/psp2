/*
 * NearGiftServerApi (real HTTPS/XML /gift/* endpoints), dummy giftdata.db
 * provider, and dummy gift file path helpers.
 * Reimplemented from NPXS10025 W18-W21 (0x81024b8e..0x8102b8f2) and
 * W38 (0x8104fd92..0x81050a00).
 */
#include "near_gift_server_api.h"

#include <file/localfile.h>
#include <libhmac.h>
#include <libhttp.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_debug_flags.h"

extern "C" {
int sceBase64Encoder(char *out, const void *in, SceSize inSize);
int sceBase64Decoder(void *out, const char *in, SceSize inSize);
int sceClibMemcmpConstTime(const void *lhs, const void *rhs, SceSize size);
}

using namespace near_common;

static dbutil::Connection *s_dummyGiftApiDb = NULL;
static SceUInt32 s_dummyGiftProgressBytes = 0;
static SceUInt32 s_dummyGiftProgressTotal = 100;

static const char kGiftMultipartBoundary[] = "\r\n\r\n";
static const SceSize kGiftMultipartBoundaryLen = 4;

/* Obfuscated 64-byte HMAC-SHA1 key XOR 0x7F (0x8107b96c). */
static const SceUInt8 kGiftSignatureKeyXor7F[64] = {
	0x6a, 0xe8, 0x34, 0xc6, 0xcd, 0xa7, 0x30, 0xe1, 0xeb, 0x25, 0xcf, 0x0c, 0xce, 0x9c, 0x62, 0xb3,
	0x14, 0xa1, 0xe9, 0xe2, 0x65, 0x90, 0xdd, 0xeb, 0xf4, 0x4b, 0x81, 0x79, 0x02, 0xbe, 0xc8, 0xbb,
	0xbd, 0x21, 0x0f, 0x39, 0x98, 0x80, 0xd5, 0xd4, 0xc1, 0x4a, 0x5b, 0x1f, 0x93, 0x51, 0x9a, 0xb4,
	0xbd, 0x8a, 0xc9, 0xd6, 0x8f, 0x31, 0xc7, 0x6f, 0xa2, 0x08, 0xf8, 0x8a, 0xc5, 0xb5, 0xa3, 0x4f
};

static int parseHexResultAttr(const paf::string &val, int *outResult)
{
	char *endPtr = NULL;
	unsigned long parsed = sce_paf_strtol(val.c_str(), &endPtr, 16);
	if (endPtr == val.c_str())
		return -1;
	*outResult = (int)(parsed & 0xFFu);
	return 0;
}

static paf::string getAttrName(const bXCe::Attr *attr)
{
	return paf::string(attr->getName(), attr->getNameLength());
}

static paf::string getAttrValue(const bXCe::Attr *attr)
{
	return paf::string(attr->getValue(), attr->getValueLength());
}

paf::string formatGiftTransferLogXml(const NearGiftTransferLog *log)
{
	paf::string inner;
	if (log->type == 1) {
		inner = formatString("%d,%.4f,%.4f,%s,%.0f,%lld",
				     1, (double)log->lat, (double)log->lon,
				     log->date, (double)log->accuracy, log->elapsedSec);
	} else if (log->type == 2) {
		inner = formatString("%d,,,,,", 2);
	} else {
		inner = ",,,,,";
	}
	paf::string xml("<log ver=\"1\">");
	xml += inner.c_str();
	xml += "</log>";
	return xml;
}

/* Base64 gift condition encoder (0x81025e0e). */
int nearEncodeGiftCondition(const NearGiftCondition *cond, SceUInt32 sdkVersion,
			    paf::string *outBase64)
{
	if (outBase64 == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::vector<char> raw;
	raw.resize(32, 0);
	SceUInt16 version = (sdkVersion >= 0x02100000u) ? 2 : 1;
	sce_paf_memcpy(&raw[0], &version, 2);
	sce_paf_memcpy(&raw[2], &cond->playerRelation, 4);
	sce_paf_strncpy(&raw[6], cond->toTime.c_str(), 0x14);
	sce_paf_memcpy(&raw[26], &cond->radius, 2);
	sce_paf_memcpy(&raw[28], &cond->duration, 2);
	sce_paf_memcpy(&raw[30], &cond->probability, 1);
	sce_paf_memcpy(&raw[31], &cond->shareMode, 1);

	paf::vector<char> encoded;
	encoded.resize(4 * ((raw.size() + 2) / 3u) + 1, 0);
	int ret = sceBase64Encoder(&encoded[0], (const unsigned char *)&raw[0], raw.size());
	if (ret < 0)
		return ret;
	*outBase64 = paf::string(&encoded[0]);
	return 0;
}

/* Base64 gift condition decoder (0x81025f72). */
int nearDecodeGiftCondition(NearGiftCondition *outCond, const paf::string &base64)
{
	SceSize maxDecoded = ((base64.size() & ~3u) - (base64.size() >> 2)) + 1;
	paf::vector<SceUInt8> raw;
	raw.resize(maxDecoded, 0);
	int decodedLen = sceBase64Decoder(&raw[0], base64.c_str(), base64.size());
	if (decodedLen < 0)
		return decodedLen;
	raw.resize((SceSize)decodedLen, 0);
	if (raw.size() < 0x20)
		return NEAR_CORE_ERR_FAILED;

	SceUInt16 version = 0;
	sce_paf_memcpy(&version, &raw[0], 2);
	if (version == 1)
		outCond->isV2 = false;
	else if (version == 2)
		outCond->isV2 = true;
	else
		return NEAR_GIFT_ERR_BAD_COND;

	sce_paf_memcpy(&outCond->playerRelation, &raw[2], 4);
	outCond->toTime.assign((const char *)&raw[6], 20);
	sce_paf_memcpy(&outCond->radius, &raw[26], 2);
	sce_paf_memcpy(&outCond->duration, &raw[28], 2);
	sce_paf_memcpy(&outCond->probability, &raw[30], 1);
	sce_paf_memcpy(&outCond->shareMode, &raw[31], 1);
	return 0;
}

/* NearGiftInfo constructor (0x8102609a). */
NearGiftInfo::NearGiftInfo()
	: hasLangs(false)
{
	sce_paf_memset(langIds, -1, sizeof(langIds));
}

/* Base64 gift info v2 (localized) encoder (0x8102610c). */
int encodeGiftInfoV2(const NearGiftInfo *info, paf::string *outBase64)
{
	if (outBase64 == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceSize totalSize = info->extra.size() + 4;
	for (int i = 0; i < 6; ++i)
		totalSize += info->titles[i].size() + info->descs[i].size() + 5;

	paf::vector<SceUInt8> raw;
	raw.resize(totalSize, 0);
	SceUInt16 version = 0x0101;
	SceUInt16 extraLen = (SceUInt16)info->extra.size();
	sce_paf_memcpy(&raw[0], &version, 2);
	sce_paf_memcpy(&raw[2], &extraLen, 2);
	if (info->extra.size() != 0)
		sce_paf_memcpy(&raw[4], &info->extra[0], info->extra.size());
	SceSize off = 4 + info->extra.size();
	for (int i = 0; i < 6; ++i) {
		SceUInt16 titleLen = (SceUInt16)info->titles[i].size();
		SceUInt16 descLen = (SceUInt16)info->descs[i].size();
		sce_paf_memcpy(&raw[off], &info->langIds[i], 1);
		sce_paf_memcpy(&raw[off + 1], &titleLen, 2);
		sce_paf_memcpy(&raw[off + 3], info->titles[i].c_str(), titleLen);
		off += 3 + titleLen;
		sce_paf_memcpy(&raw[off], &descLen, 2);
		sce_paf_memcpy(&raw[off + 2], info->descs[i].c_str(), descLen);
		off += 2 + descLen;
	}

	paf::vector<char> encoded;
	encoded.resize(4 * ((raw.size() + 2) / 3u) + 1, 0);
	int ret = sceBase64Encoder(&encoded[0], &raw[0], raw.size());
	if (ret < 0)
		return ret;
	*outBase64 = paf::string(&encoded[0]);
	return 0;
}

/* Base64 gift info v1 encoder (0x8102631a). */
int encodeGiftInfoV1(const NearGiftInfo *info, paf::string *outBase64)
{
	if (outBase64 == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceSize totalSize = info->title.size() + info->desc.size() + info->extra.size() + 8;
	paf::vector<SceUInt8> raw;
	raw.resize(totalSize, 0);
	SceUInt16 version = 1;
	SceUInt16 titleLen = (SceUInt16)info->title.size();
	SceUInt16 descLen = (SceUInt16)info->desc.size();
	SceUInt16 extraLen = (SceUInt16)info->extra.size();
	sce_paf_memcpy(&raw[0], &version, 2);
	sce_paf_memcpy(&raw[2], &titleLen, 2);
	sce_paf_memcpy(&raw[4], info->title.c_str(), info->title.size());
	SceSize off = 4 + info->title.size();
	sce_paf_memcpy(&raw[off], &descLen, 2);
	sce_paf_memcpy(&raw[off + 2], info->desc.c_str(), info->desc.size());
	off += 2 + info->desc.size();
	sce_paf_memcpy(&raw[off], &extraLen, 2);
	if (info->extra.size() != 0)
		sce_paf_memcpy(&raw[off + 2], &info->extra[0], info->extra.size());

	paf::vector<char> encoded;
	encoded.resize(4 * ((raw.size() + 2) / 3u) + 1, 0);
	int ret = sceBase64Encoder(&encoded[0], &raw[0], raw.size());
	if (ret < 0)
		return ret;
	*outBase64 = paf::string(&encoded[0]);
	return 0;
}

/* Base64 gift info encoder dispatcher (0x810264a8). */
int nearEncodeGiftInfo(const NearGiftInfo *info, paf::string *outBase64)
{
	if (outBase64 == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (info->hasLangs)
		return encodeGiftInfoV2(info, outBase64);
	return encodeGiftInfoV1(info, outBase64);
}

/* 0x810264c8 */
int decodeGiftInfoV2(NearGiftInfo *outInfo, const paf::vector<SceUInt8> &raw)
{
	outInfo->hasLangs = true;
	if (raw.size() < 4)
		return NEAR_CORE_ERR_FAILED;

	SceUInt16 extraLen = 0;
	sce_paf_memcpy(&extraLen, &raw[2], 2);
	SceSize off = 4;
	if (extraLen > 0) {
		if (raw.size() < (SceSize)extraLen + 4)
			return NEAR_CORE_ERR_FAILED;
		outInfo->extra.resize(extraLen, 0);
		sce_paf_memcpy(&outInfo->extra[0], &raw[4], outInfo->extra.size());
		off = 4 + extraLen;
	}

	for (int i = 0; i < 6; ++i) {
		if (raw.size() < off + 1)
			return NEAR_CORE_ERR_FAILED;
		sce_paf_memcpy(&outInfo->langIds[i], &raw[off], 1);
		off += 1;

		if (raw.size() < off + 2)
			return NEAR_CORE_ERR_FAILED;
		SceUInt16 titleLen = 0;
		sce_paf_memcpy(&titleLen, &raw[off], 2);
		off += 2;
		if (raw.size() < off + titleLen)
			return NEAR_CORE_ERR_FAILED;
		outInfo->titles[i].assign((const char *)&raw[off], titleLen);
		off += titleLen;

		if (raw.size() < off + 2)
			return NEAR_CORE_ERR_FAILED;
		SceUInt16 descLen = 0;
		sce_paf_memcpy(&descLen, &raw[off], 2);
		off += 2;
		if (raw.size() < off + descLen)
			return NEAR_CORE_ERR_FAILED;
		outInfo->descs[i].assign((const char *)&raw[off], descLen);
		off += descLen;
	}
	return 0;
}

/* 0x81026640 */
int decodeGiftInfoV1(NearGiftInfo *outInfo, const paf::vector<SceUInt8> &raw)
{
	outInfo->hasLangs = false;
	if (raw.size() < 4)
		return NEAR_CORE_ERR_FAILED;

	SceUInt16 titleLen = 0;
	sce_paf_memcpy(&titleLen, &raw[2], 2);
	if (raw.size() < (SceSize)titleLen + 4)
		return NEAR_CORE_ERR_FAILED;
	outInfo->title.assign((const char *)&raw[4], titleLen);
	SceSize off = 4 + titleLen;

	if (raw.size() < off + 2)
		return NEAR_CORE_ERR_FAILED;
	SceUInt16 descLen = 0;
	sce_paf_memcpy(&descLen, &raw[off], 2);
	off += 2;
	if (raw.size() < off + descLen)
		return NEAR_CORE_ERR_FAILED;
	outInfo->desc.assign((const char *)&raw[off], descLen);
	off += descLen;

	if (raw.size() < off + 2)
		return 0;
	SceUInt16 extraLen = 0;
	sce_paf_memcpy(&extraLen, &raw[off], 2);
	off += 2;
	if (raw.size() < off + extraLen)
		return NEAR_CORE_ERR_FAILED;
	outInfo->extra.resize(extraLen, 0);
	sce_paf_memcpy(&outInfo->extra[0], &raw[off], outInfo->extra.size());
	return 0;
}

/* 0x8102674e */
int nearDecodeGiftInfo(NearGiftInfo *outInfo, const paf::string &base64)
{
	outInfo->title.clear();
	outInfo->desc.clear();
	outInfo->extra.clear();
	outInfo->hasLangs = false;
	sce_paf_memset(outInfo->langIds, -1, sizeof(outInfo->langIds));
	for (int i = 0; i < 6; ++i) {
		outInfo->titles[i].clear();
		outInfo->descs[i].clear();
	}

	SceSize maxDecoded = ((base64.size() & ~3u) - (base64.size() >> 2)) + 1;
	paf::vector<SceUInt8> raw;
	raw.resize(maxDecoded, 0);
	int decodedLen = sceBase64Decoder(&raw[0], base64.c_str(), base64.size());
	if (decodedLen < 0)
		return decodedLen;
	raw.resize((SceSize)decodedLen, 0);
	if (raw.size() < 2)
		return NEAR_CORE_ERR_FAILED;

	SceUInt16 version = 0;
	sce_paf_memcpy(&version, &raw[0], 2);
	if (version == 1)
		return decodeGiftInfoV1(outInfo, raw);
	if (version == 0x0101)
		return decodeGiftInfoV2(outInfo, raw);
	return NEAR_GIFT_ERR_BAD_COND;
}

/* Dummy gift file path helpers (W38 0x8104fd92..0x81050a00). */
static const char *getDummyGiftRoot()
{
	DebugFlags flags;
	debugFlagsCopy(DebugFlags::GetInstance(), &flags);
	return flags.useUx0Dummy ? "ux0:data/near/gift" : "host0:near/gift";
}

int nearGetDummyGiftBasePath(const char *ownerJid, const char *npCommId, int giftId,
			     paf::string *outPath)
{
	if (ownerJid == NULL || npCommId == NULL || outPath == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceNpId npId;
	int ret = jidStringToNpId(paf::string(ownerJid), &npId);
	if (ret != 0)
		return ret;

	char hexId[10];
	sce_paf_snprintf(hexId, sizeof(hexId), "%0.8x", (unsigned int)giftId);
	outPath->assign(getDummyGiftRoot());
	*outPath += "/";
	*outPath += npId.handle.data;
	*outPath += "/";
	*outPath += npCommId;
	*outPath += "/";
	*outPath += hexId;
	return 0;
}

int nearGetDummyGiftIconPath(const char *ownerJid, const char *npCommId, int giftId,
			     paf::string *outPath)
{
	int ret = nearGetDummyGiftBasePath(ownerJid, npCommId, giftId, outPath);
	if (outPath != NULL)
		*outPath += ".png";
	return ret;
}

int nearGetDummyGiftDataPath(const char *ownerJid, const char *npCommId, int giftId,
			     paf::string *outPath)
{
	int ret = nearGetDummyGiftBasePath(ownerJid, npCommId, giftId, outPath);
	if (outPath != NULL)
		*outPath += ".gft";
	return ret;
}

int nearEnsureDummyGiftDir(const char *ownerJid, const char *npCommId)
{
	if (ownerJid == NULL || npCommId == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceNpId npId;
	int ret = jidStringToNpId(paf::string(ownerJid), &npId);
	if (ret != 0)
		return ret;

	paf::string dir(getDummyGiftRoot());
	dir += "/";
	dir += npId.handle.data;
	dir += "/";
	dir += npCommId;
	return createDirRecursiveWithPowerLock(dir.c_str());
}

int nearRemoveDummyGiftDir(const char *ownerJid)
{
	if (ownerJid == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceNpId npId;
	int ret = jidStringToNpId(paf::string(ownerJid), &npId);
	if (ret != 0)
		return ret;

	paf::string dir(getDummyGiftRoot());
	dir += "/";
	dir += npId.handle.data;
	return removeDirRecursiveWithPowerLock(dir.c_str());
}

/* Multi gift list SAX handler (0x81026950..0x81027342). */
class NearMultiGiftListSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearMultiGiftListSaxHandler() : m_result(0), m_state(0) {}
	virtual ~NearMultiGiftListSaxHandler() {}

	virtual int startDocument(void *userData)
	{
		(void)userData;
		if (m_state != 0)
			return -1;
		m_state = 1;
		return 0;
	}

	virtual int endDocument(void *userData)
	{
		(void)userData;
		if (m_state != 1)
			return -1;
		m_state = 0;
		return 0;
	}

	virtual int startElement(void *userData, const char *name, int nameLen,
				 const bXCe::AttributeList *attrs)
	{
		(void)userData;
		paf::string elem(name, nameLen);
		switch (m_state) {
		case 1:
			if (sce_paf_strcmp(elem.c_str(), "near") != 0)
				return -1;
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k = getAttrName(attr);
				paf::string v = getAttrValue(attr);
				if (sce_paf_strcmp(k.c_str(), "result") != 0 ||
				    parseHexResultAttr(v, &m_result) != 0)
					return -1;
			}
			m_state = 2;
			return 0;
		case 2:
			if (sce_paf_strcmp(elem.c_str(), "list") != 0)
				return -1;
			m_state = 3;
			return 0;
		case 3:
			if (sce_paf_strcmp(elem.c_str(), "user") != 0)
				return -1;
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k = getAttrName(attr);
				paf::string v = getAttrValue(attr);
				if (sce_paf_strcmp(k.c_str(), "jid") != 0)
					return -1;
				m_currentUser.jid = v;
			}
			m_state = 4;
			return 0;
		case 4:
			if (sce_paf_strcmp(elem.c_str(), "gift") != 0)
				return -1;
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k = getAttrName(attr);
				paf::string v = getAttrValue(attr);
				if (sce_paf_strcmp(k.c_str(), "slot") == 0) {
					m_currentGift.slot = (SceUInt8)sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "npcommid") == 0) {
					m_currentGift.npCommId = v;
				} else if (sce_paf_strcmp(k.c_str(), "giftid") == 0) {
					m_currentGift.giftId = sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "titleid") == 0) {
					m_currentGift.titleId = v;
				} else if (sce_paf_strcmp(k.c_str(), "limited") == 0) {
					m_currentGift.limited = (sce_paf_strcmp(v.c_str(), "true") == 0);
				} else if (sce_paf_strcmp(k.c_str(), "qty") == 0) {
					m_currentGift.qty = sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "expire") == 0) {
					m_currentGift.expire = v;
				} else {
					return -1;
				}
			}
			m_state = 5;
			return 0;
		case 5:
			if (sce_paf_strcmp(elem.c_str(), "condition") != 0)
				return -1;
			m_state = 6;
			return 0;
		default:
			return -1;
		}
	}

	virtual int characters(void *userData, const char *chars, int len)
	{
		(void)userData;
		if (m_state != 6)
			return -1;
		m_currentGift.condition.append(chars, len);
		m_state = 6;
		return 0;
	}

	virtual int endElement(void *userData, const char *name, int nameLen)
	{
		paf::list<NearUserGiftList> *outList = static_cast<paf::list<NearUserGiftList> *>(userData);
		paf::string elem(name, nameLen);
		switch (m_state) {
		case 2:
			if (sce_paf_strcmp(elem.c_str(), "near") != 0)
				return -1;
			m_state = 1;
			return 0;
		case 3:
			if (sce_paf_strcmp(elem.c_str(), "list") != 0)
				return -1;
			m_state = 2;
			return 0;
		case 4:
			if (sce_paf_strcmp(elem.c_str(), "user") != 0 || outList == NULL)
				return -1;
			outList->push_back(m_currentUser);
			m_currentUser = NearUserGiftList();
			m_state = 3;
			return 0;
		case 5:
			if (sce_paf_strcmp(elem.c_str(), "gift") != 0)
				return -1;
			m_currentUser.gifts.push_back(m_currentGift);
			m_currentGift = NearGiftSummary();
			m_state = 4;
			return 0;
		case 6:
			if (sce_paf_strcmp(elem.c_str(), "condition") != 0)
				return -1;
			m_state = 5;
			return 0;
		default:
			return -1;
		}
	}

	int m_result;
	NearUserGiftList m_currentUser;
	NearGiftSummary m_currentGift;
	int m_state;
};

/* Gift info SAX handler (0x81027358..0x81027aa0). */
class NearGiftInfoSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearGiftInfoSaxHandler() : m_result(0), m_state(0) {}
	virtual ~NearGiftInfoSaxHandler() {}

	virtual int startDocument(void *userData)
	{
		(void)userData;
		if (m_state != 0)
			return -1;
		m_state = 1;
		return 0;
	}

	virtual int endDocument(void *userData)
	{
		(void)userData;
		if (m_state != 1)
			return -1;
		m_state = 0;
		return 0;
	}

	virtual int startElement(void *userData, const char *name, int nameLen,
				 const bXCe::AttributeList *attrs)
	{
		NearGiftDetail *detail = static_cast<NearGiftDetail *>(userData);
		paf::string elem(name, nameLen);
		if (m_state == 1) {
			if (sce_paf_strcmp(elem.c_str(), "near") != 0)
				return -1;
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k = getAttrName(attr);
				paf::string v = getAttrValue(attr);
				if (sce_paf_strcmp(k.c_str(), "result") != 0 ||
				    parseHexResultAttr(v, &m_result) != 0)
					return -1;
			}
			m_state = 2;
			return 0;
		}
		if (m_state == 2) {
			if (sce_paf_strcmp(elem.c_str(), "gift") != 0 || detail == NULL)
				return -1;
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k = getAttrName(attr);
				paf::string v = getAttrValue(attr);
				if (sce_paf_strcmp(k.c_str(), "slot") == 0) {
					detail->slot = (SceUInt8)sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "npcommid") == 0) {
					detail->npCommId = v;
				} else if (sce_paf_strcmp(k.c_str(), "giftid") == 0) {
					detail->giftId = sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "titleid") == 0) {
					detail->titleId = v;
				} else if (sce_paf_strcmp(k.c_str(), "iconsize") == 0) {
					/* Icon binary follows the XML body. */
				} else if (sce_paf_strcmp(k.c_str(), "limited") == 0) {
					detail->limited = (sce_paf_strcmp(v.c_str(), "true") == 0);
				} else if (sce_paf_strcmp(k.c_str(), "qty") == 0) {
					detail->qty = sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "expire") == 0) {
					detail->expire = v;
				} else {
					return -1;
				}
			}
			m_state = 3;
			return 0;
		}
		if (m_state == 3) {
			if (sce_paf_strcmp(elem.c_str(), "condition") == 0) {
				m_state = 4;
				return 0;
			}
			if (sce_paf_strcmp(elem.c_str(), "info") == 0) {
				m_state = 5;
				return 0;
			}
		}
		return -1;
	}

	virtual int characters(void *userData, const char *chars, int len)
	{
		NearGiftDetail *detail = static_cast<NearGiftDetail *>(userData);
		if (detail == NULL)
			return -1;
		if (m_state == 4) {
			detail->condition.append(chars, len);
			return 0;
		}
		if (m_state == 5) {
			detail->info.append(chars, len);
			return 0;
		}
		return -1;
	}

	virtual int endElement(void *userData, const char *name, int nameLen)
	{
		(void)userData;
		paf::string elem(name, nameLen);
		if (m_state == 2 && sce_paf_strcmp(elem.c_str(), "near") == 0) {
			m_state = 1;
			return 0;
		}
		if (m_state == 3 && sce_paf_strcmp(elem.c_str(), "gift") == 0) {
			m_state = 2;
			return 0;
		}
		if (m_state == 4 && sce_paf_strcmp(elem.c_str(), "condition") == 0) {
			m_state = 3;
			return 0;
		}
		if (m_state == 5 && sce_paf_strcmp(elem.c_str(), "info") == 0) {
			m_state = 3;
			return 0;
		}
		return -1;
	}

	int m_result;
	int m_state;
};

/* Take gift SAX handler (0x81027ab6..0x81027fc0). */
class NearTakeGiftSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearTakeGiftSaxHandler() : m_result(0), m_state(0) {}
	virtual ~NearTakeGiftSaxHandler() {}

	virtual int startDocument(void *userData)
	{
		(void)userData;
		if (m_state != 0)
			return -1;
		m_state = 1;
		return 0;
	}

	virtual int endDocument(void *userData)
	{
		(void)userData;
		if (m_state != 1)
			return -1;
		m_state = 0;
		return 0;
	}

	virtual int startElement(void *userData, const char *name, int nameLen,
				 const bXCe::AttributeList *attrs)
	{
		NearTakenGift *gift = static_cast<NearTakenGift *>(userData);
		paf::string elem(name, nameLen);
		if (m_state == 1) {
			if (sce_paf_strcmp(elem.c_str(), "near") != 0)
				return -1;
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k = getAttrName(attr);
				paf::string v = getAttrValue(attr);
				if (sce_paf_strcmp(k.c_str(), "result") != 0 ||
				    parseHexResultAttr(v, &m_result) != 0)
					return -1;
			}
			m_state = 2;
			return 0;
		}
		if (m_state == 2) {
			if (sce_paf_strcmp(elem.c_str(), "gift") != 0 || gift == NULL)
				return -1;
			for (unsigned int i = 0; i < attrs->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrs->getAttribute(i));
				paf::string k = getAttrName(attr);
				paf::string v = getAttrValue(attr);
				if (sce_paf_strcmp(k.c_str(), "slot") == 0) {
					gift->slot = (SceUInt8)sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "npcommid") == 0) {
					gift->npCommId = v;
				} else if (sce_paf_strcmp(k.c_str(), "giftid") == 0) {
					gift->giftId = sce_paf_atoi(v.c_str());
				} else if (sce_paf_strcmp(k.c_str(), "titleid") == 0) {
					gift->titleId = v;
				} else if (sce_paf_strcmp(k.c_str(), "datasize") == 0) {
					/* Gift payload binary follows the XML body. */
				} else {
					return -1;
				}
			}
			m_state = 3;
			return 0;
		}
		return -1;
	}

	virtual int endElement(void *userData, const char *name, int nameLen)
	{
		(void)userData;
		paf::string elem(name, nameLen);
		if (m_state == 2 && sce_paf_strcmp(elem.c_str(), "near") == 0) {
			m_state = 1;
			return 0;
		}
		if (m_state == 3 && sce_paf_strcmp(elem.c_str(), "gift") == 0) {
			m_state = 2;
			return 0;
		}
		return -1;
	}

	int m_result;
	int m_state;
};

/* 0x81024c4e */
int NearGiftServerApi::Initialize()
{
	return 0;
}

/* 0x81024c52 */
int NearGiftServerApi::Connect(NearXmlHttpRequest *http, bool useHttps)
{
	if (http == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	int ret = http->Initialize();
	if (ret < 0)
		return ret;

	NearServerStatusInfo info;
	ret = nearFetchStaticServerStatus(http, &info);
	if (ret != 0)
		return ret;

	paf::string url(useHttps ? "https" : "http");
	url += "://";
	url += info.giftFqdn.c_str();
	ret = http->CreateConnection(url.c_str());
	if (ret != 0)
		http->Finalize();
	return ret;
}

/* 0x81024fe6 */
int NearGiftServerApi::Disconnect(NearXmlHttpRequest *http)
{
	int disconnRet = http->DeleteConnection();
	int finalRet = http->Finalize();
	return (disconnRet != 0) ? disconnRet : finalRet;
}

/* 0x81025008 */
int NearGiftServerApi::PutGift(NearXmlHttpRequest *http, const char *ticket, const char *ticketJid,
			       SceUInt8 slot, const char *npCommId, int giftId, const char *titleId,
			       bool limited, int qty, const char *expire, const char *condition,
			       const char *info, const void *iconData, SceSize iconSize,
			       const void *payloadData, SceSize payloadSize)
{
	if (ticket == NULL || ticketJid == NULL || npCommId == NULL || titleId == NULL ||
	    expire == NULL || condition == NULL || info == NULL || iconData == NULL ||
	    payloadData == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (sce_paf_strlen(npCommId) > 0x20 || sce_paf_strlen(titleId) > 0x21 ||
	    sce_paf_strlen(expire) > 0x81 || iconSize > 0x2000 || payloadSize > 0x19000)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string header = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<ticket>%s</ticket><ticketjid>%s</ticketjid>"
		"<gift slot=\"%d\" npcommid=\"%s\" giftid=\"%d\" titleid=\"%s\" "
		"iconsize=\"%d\" datasize=\"%d\" limited=\"%s\" qty=\"%d\" expire=\"%s\">"
		"<condition>%s</condition><info>%s</info></gift></near>",
		ticket, ticketJid, (int)slot, npCommId, giftId, titleId,
		(int)iconSize, (int)payloadSize, limited ? "true" : "false",
		qty, expire, condition, info);

	SceSize totalSize = header.size() + 2 * kGiftMultipartBoundaryLen + iconSize + payloadSize;
	paf::vector<SceUInt8> body;
	body.resize(totalSize, 0);
	if (body.size() != totalSize)
		return NEAR_CORE_ERR_OUT_OF_MEMORY;

	SceSize pos = 0;
	sce_paf_memcpy(&body[pos], header.c_str(), header.size());
	pos += header.size();
	sce_paf_memcpy(&body[pos], kGiftMultipartBoundary, kGiftMultipartBoundaryLen);
	pos += kGiftMultipartBoundaryLen;
	sce_paf_memcpy(&body[pos], iconData, iconSize);
	pos += iconSize;
	sce_paf_memcpy(&body[pos], kGiftMultipartBoundary, kGiftMultipartBoundaryLen);
	pos += kGiftMultipartBoundaryLen;
	sce_paf_memcpy(&body[pos], payloadData, payloadSize);

	NearResultOnlySaxHandler handler;
	http->SetSaxHandler(&handler, NULL);

	paf::string infoLenStr = formatString("%d", (int)header.size());
	int ret = http->AddHeader("Sce-Np-Info-Length", infoLenStr.c_str(), 0);
	if (ret != 0)
		return ret;

	ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/gift/sec/put_gift",
				&body[0], body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_GIFT_SERVER_ERR_BASE) : 0;
}

/* 0x81025398 */
int NearGiftServerApi::DeleteGift(NearXmlHttpRequest *http, const char *ticket,
				  const char *ticketJid, SceUInt8 slot,
				  const char *npCommId, int giftId)
{
	if (ticket == NULL || ticketJid == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (npCommId != NULL && sce_paf_strlen(npCommId) > 0x20)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string body;
	if (npCommId != NULL) {
		body = formatString(
			"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
			"<ticket>%s</ticket><ticketjid>%s</ticketjid>"
			"<gift slot=\"%d\" npcommid=\"%s\" giftid=\"%d\"/></near>",
			ticket, ticketJid, (int)slot, npCommId, giftId);
	} else {
		body = formatString(
			"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
			"<ticket>%s</ticket><ticketjid>%s</ticketjid>"
			"<gift slot=\"%d\"/></near>",
			ticket, ticketJid, (int)slot);
	}

	NearResultOnlySaxHandler handler;
	http->SetSaxHandler(&handler, NULL);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/gift/sec/delete_gift",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_GIFT_SERVER_ERR_BASE) : 0;
}

/* 0x8102551a */
int NearGiftServerApi::GetMultiGiftList(NearXmlHttpRequest *http,
					const paf::list<paf::string> *jids,
					bool requireCondition,
					paf::list<NearUserGiftList> *outList)
{
	if (jids == NULL || outList == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string usersXml;
	for (paf::list<paf::string>::iterator it = jids->begin(); it != jids->end(); ++it) {
		paf::string elem = formatString("<user jid=\"%s\"/>", it->c_str());
		usersXml += elem.c_str();
	}

	const char *condXml = requireCondition ? "<condition-required/>" : "";
	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<list>%s</list>%s</near>",
		usersXml.c_str(), condXml);

	NearMultiGiftListSaxHandler handler;
	http->SetSaxHandler(&handler, outList);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/gift/func/get_multi_gift_list",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_GIFT_SERVER_ERR_BASE) : 0;
}

/* 0x810256f0 */
int NearGiftServerApi::GetGiftInfo(NearXmlHttpRequest *http, const char *jid, SceUInt8 slot,
				   const char *npCommId, int giftId, NearGiftDetail *outDetail)
{
	if (jid == NULL || npCommId == NULL || outDetail == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (sce_paf_strlen(jid) > 0x41 || sce_paf_strlen(npCommId) > 0x20)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<user jid=\"%s\"><gift slot=\"%d\" npcommid=\"%s\" giftid=\"%d\"/></user></near>",
		jid, (int)slot, npCommId, giftId);

	NearGiftInfoSaxHandler handler;
	http->SetSaxHandler(&handler, outDetail);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/gift/func/get_gift_info",
				    body.c_str(), body.size(), &outDetail->iconData, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_GIFT_SERVER_ERR_BASE) : 0;
}

/* 0x81025a3c */
int NearGiftServerApi::TakeGift(NearXmlHttpRequest *http, const char *ticket, const char *ticketJid,
				const char *jid, SceUInt8 slot, const char *npCommId, int giftId,
				const NearGiftTransferLog *log, NearTakenGift *outGift)
{
	if (ticket == NULL || ticketJid == NULL || jid == NULL || npCommId == NULL ||
	    outGift == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	if (sce_paf_strlen(jid) > 0x41 || sce_paf_strlen(npCommId) > 0x20)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string logXml = formatGiftTransferLogXml(log);
	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<ticket>%s</ticket><ticketjid>%s</ticketjid>"
		"<user jid=\"%s\"><gift slot=\"%d\" npcommid=\"%s\" giftid=\"%d\"/></user>%s</near>",
		ticket, ticketJid, jid, (int)slot, npCommId, giftId, logXml.c_str());

	NearTakeGiftSaxHandler handler;
	http->SetSaxHandler(&handler, outGift);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/gift/sec/take_gift",
				    body.c_str(), body.size(), &outGift->payloadData, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_GIFT_SERVER_ERR_BASE) : 0;
}

/* 0x81025bb8 */
int NearGiftServerApi::GetProgress(NearXmlHttpRequest *http, NearGiftProgress *outProgress)
{
	if (outProgress == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	SceUInt32 bytes = 0;
	SceUInt32 total = 0;
	int ret = http->GetProgress(&bytes, &total);
	if (ret == 0) {
		outProgress->bytes = bytes;
		outProgress->total = total;
	}
	return ret;
}

/* 0x81025c08 */
int NearGiftServerApi::Abort(NearXmlHttpRequest *http)
{
	return http->Abort();
}

/* 0x81025c12 */
int NearGiftServerApi::ComputeSignature(const paf::vector<SceUInt8> &partA,
					const paf::vector<SceUInt8> &partB,
					paf::vector<SceUInt8> *outDigest)
{
	if (outDigest == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceUInt8 key[64];
	sce_paf_memcpy(key, kGiftSignatureKeyXor7F, sizeof(key));
	for (SceSize i = 0; i < sizeof(key); ++i)
		key[i] ^= 0x7Fu;

	SceHmacSha1Context ctx;
	int ret = sceHmacSha1BlockInit(&ctx, key, sizeof(key));
	if (ret != 0)
		return ret;
	ret = sceHmacSha1BlockUpdate(&ctx, &partA[0], partA.size());
	if (ret != 0)
		return ret;
	ret = sceHmacSha1BlockUpdate(&ctx, &partB[0], partB.size());
	if (ret != 0)
		return ret;

	outDigest->clear();
	outDigest->resize(20, 0);
	return sceHmacSha1BlockResult(&ctx, &(*outDigest)[0]);
}

/* 0x81025cd4 */
bool NearGiftServerApi::VerifySignature(const paf::vector<SceUInt8> &expected,
					const paf::vector<SceUInt8> &actual)
{
	if (expected.size() != actual.size())
		return false;
	return sceClibMemcmpConstTime(&expected[0], &actual[0], actual.size()) == 0;
}

NearGiftServerApi::~NearGiftServerApi()
{
}

/* Dummy GiftServerApi backed by giftdata.db (vtable 0x8107A494, 0x81028014..0x8102b8f2). */
class NearDummyGiftServerApi : public NearGiftServerApi {
public:
	NearDummyGiftServerApi()
	{
		paf::string dbPath;
		nearGetGiftDataDbPath(&dbPath);
		if (s_dummyGiftApiDb == NULL) {
			s_dummyGiftApiDb = new dbutil::Connection();
			if (s_dummyGiftApiDb != NULL) {
				if (!paf::LocalFile::Exists(dbPath.c_str()) ||
				    s_dummyGiftApiDb->Open(dbPath, 0x10000006) != 0) {
					delete s_dummyGiftApiDb;
					s_dummyGiftApiDb = NULL;
				}
			}
		}
	}

	virtual ~NearDummyGiftServerApi()
	{
		if (s_dummyGiftApiDb != NULL) {
			s_dummyGiftApiDb->Close();
			delete s_dummyGiftApiDb;
			s_dummyGiftApiDb = NULL;
		}
	}

	virtual int Initialize()
	{
		int ret = 0;
		if (s_dummyGiftApiDb != NULL) {
			ret = s_dummyGiftApiDb->Close();
			if (s_dummyGiftApiDb != NULL)
				delete s_dummyGiftApiDb;
			s_dummyGiftApiDb = NULL;
		}
		return ret;
	}

	virtual int Connect(NearXmlHttpRequest *http, bool useHttps)
	{
		(void)useHttps;
		return (http != NULL) ? 0 : NEAR_CORE_ERR_INVALID_ARG;
	}

	virtual int Disconnect(NearXmlHttpRequest *http)
	{
		(void)http;
		return 0;
	}

	int pruneOldOwners(NearXmlHttpRequest *http, const char *excludeOwner, int needed)
	{
		if (s_dummyGiftApiDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		dbutil::RowidResult res;
		paf::vector<dbutil::Value> params;
		appendStringParam(params, excludeOwner);
		paf::string sql("SELECT rowid FROM tbl_gift WHERE owner <> ? GROUP BY owner ;");
		int ret = s_dummyGiftApiDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;

		int toRemove = (int)res.m_rowids.size() + needed - 100;
		for (int i = 0; i < toRemove; ++i) {
			if (beginDbTransaction(s_dummyGiftApiDb, 1) != 0)
				break;
			dbutil::RowidResult oldestRes;
			paf::string oldestSql("SELECT rowid, owner FROM tbl_gift ORDER BY post_time ASC LIMIT 1;");
			if (s_dummyGiftApiDb->Execute(oldestSql, 0, NULL, &oldestRes, NULL, NULL) != 0 ||
			    oldestRes.m_rowids.size() == 0) {
				s_dummyGiftApiDb->Rollback();
				break;
			}
			dbutil::RefPtr<dbutil::Record> rec;
			paf::string oldestOwner;
			if (oldestRes.OpenRecord(0, paf::string("owner"), &rec) != 0 ||
			    getRecordString(rec, "owner", &oldestOwner) != 0) {
				s_dummyGiftApiDb->Rollback();
				break;
			}
			dbutil::RowidResult ownerGifts;
			paf::vector<dbutil::Value> ownerParams;
			appendStringParam(ownerParams, oldestOwner);
			paf::string ownerSql("SELECT rowid, gift_index FROM tbl_gift WHERE owner=? ;");
			if (s_dummyGiftApiDb->Execute(ownerSql, ownerParams.size(), &ownerParams[0],
						      &ownerGifts, NULL, NULL) != 0) {
				s_dummyGiftApiDb->Rollback();
				break;
			}
			for (SceSize g = 0; g < ownerGifts.m_rowids.size(); ++g) {
				dbutil::RefPtr<dbutil::Record> giftRec;
				int slot = 0;
				if (ownerGifts.OpenRecord((int)g, paf::string("gift_index"), &giftRec) == 0 &&
				    getRecordInt(giftRec, "gift_index", &slot) == 0) {
					DeleteGift(http, "", oldestOwner.c_str(), (SceUInt8)slot, NULL, 0);
				}
			}
			endDbTransaction(s_dummyGiftApiDb, 0);
		}
		return 0;
	}

	virtual int PutGift(NearXmlHttpRequest *http, const char *ticket, const char *ticketJid,
			    SceUInt8 slot, const char *npCommId, int giftId, const char *titleId,
			    bool limited, int qty, const char *expire, const char *condition,
			    const char *info, const void *iconData, SceSize iconSize,
			    const void *payloadData, SceSize payloadSize)
	{
		s_dummyGiftProgressBytes = 0;
		s_dummyGiftProgressTotal = 100;
		if (ticket == NULL || ticketJid == NULL || npCommId == NULL || titleId == NULL ||
		    expire == NULL || condition == NULL || info == NULL || iconData == NULL ||
		    payloadData == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (s_dummyGiftApiDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		paf::vector<dbutil::Value> checkParams;
		appendStringParam(checkParams, ticketJid);
		appendIntParam(checkParams, (int)slot);
		dbutil::RowidResult checkRes;
		paf::string checkSql("SELECT rowid FROM tbl_gift WHERE owner = ? AND gift_index = ? ;");
		int ret = s_dummyGiftApiDb->Execute(checkSql, checkParams.size(), &checkParams[0],
						    &checkRes, NULL, NULL);
		if (ret != 0)
			return ret;

		if (checkRes.m_rowids.size() > 0)
			ret = DeleteGift(http, ticket, ticketJid, slot, NULL, 0);
		else
			ret = pruneOldOwners(http, ticketJid, 1);
		if (ret != 0)
			return ret;

		paf::string postTime;
		getCurrentNetworkTimeString(&postTime, 0, 0);

		paf::vector<dbutil::Value> insParams;
		appendStringParam(insParams, npCommId);
		appendIntParam(insParams, giftId);
		appendStringParam(insParams, titleId);
		appendIntParam(insParams, limited ? 1 : 0);
		appendIntParam(insParams, qty);
		appendStringParam(insParams, expire);
		appendStringParam(insParams, condition);
		appendStringParam(insParams, info);
		appendIntParam(insParams, (int)iconSize);
		appendIntParam(insParams, (int)payloadSize);
		appendStringParam(insParams, postTime);
		appendStringParam(insParams, ticketJid);
		appendIntParam(insParams, (int)slot);

		paf::string insSql(
			"INSERT INTO tbl_gift(npcommid, giftid, titleid, limited, units, expire, cond, "
			"info, iconsize, datasize, post_time, owner, gift_index ) "
			"VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ? );");
		dbutil::RowidResult insRes;
		ret = s_dummyGiftApiDb->Execute(insSql, insParams.size(), &insParams[0], &insRes, NULL, NULL);
		if (ret != 0)
			return ret;

		ret = nearEnsureDummyGiftDir(ticketJid, npCommId);
		if (ret != 0)
			return NEAR_CORE_ERR_FAILED;

		paf::string iconPath;
		if (nearGetDummyGiftIconPath(ticketJid, npCommId, giftId, &iconPath) != 0)
			return NEAR_CORE_ERR_FAILED;
		int openErr = 0;
		paf::common::SharedPtr<paf::File> iconFile =
			paf::LocalFile::Open(iconPath.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666, &openErr);
		if (iconFile.get() == NULL || openErr != 0 || writeFileWithPowerLock(iconFile, iconData, iconSize) != 0)
			return NEAR_CORE_ERR_FAILED;

		paf::string dataPath;
		if (nearGetDummyGiftDataPath(ticketJid, npCommId, giftId, &dataPath) != 0)
			return NEAR_CORE_ERR_FAILED;
		paf::common::SharedPtr<paf::File> dataFile =
			paf::LocalFile::Open(dataPath.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666, &openErr);
		if (dataFile.get() == NULL || openErr != 0 || writeFileWithPowerLock(dataFile, payloadData, payloadSize) != 0)
			return NEAR_CORE_ERR_FAILED;

		s_dummyGiftProgressBytes = 100;
		return 0;
	}

	virtual int DeleteGift(NearXmlHttpRequest *http, const char *ticket,
			       const char *ticketJid, SceUInt8 slot,
			       const char *npCommId, int giftId)
	{
		(void)http;
		(void)ticket;
		if (ticketJid == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (s_dummyGiftApiDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		paf::vector<dbutil::Value> params;
		appendStringParam(params, ticketJid);
		appendIntParam(params, (int)slot);
		dbutil::RowidResult res;
		paf::string sql("SELECT rowid,  npcommid,  giftid  FROM tbl_gift WHERE owner = ? AND gift_index = ? ;");
		int ret = s_dummyGiftApiDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;

		for (SceSize i = 0; i < res.m_rowids.size(); ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			if (res.OpenRecord((int)i, paf::string("rowid, npcommid, giftid "), &rec) != 0)
				return NEAR_GIFT_ERR_BAD_DATA;
			paf::string dbNpCommId;
			int dbGiftId = 0;
			if (getRecordString(rec, "npcommid", &dbNpCommId) != 0 ||
			    getRecordInt(rec, "giftid", &dbGiftId) != 0)
				return NEAR_GIFT_ERR_DB_MISMATCH;

			paf::string iconPath;
			paf::string dataPath;
			if (nearGetDummyGiftIconPath(ticketJid, dbNpCommId.c_str(), dbGiftId, &iconPath) != 0)
				return NEAR_CORE_ERR_FAILED;
			removeFileWithPowerLock(iconPath.c_str());
			if (nearGetDummyGiftDataPath(ticketJid, dbNpCommId.c_str(), dbGiftId, &dataPath) != 0)
				return NEAR_CORE_ERR_FAILED;
			removeFileWithPowerLock(dataPath.c_str());
		}

		paf::vector<dbutil::Value> delParams;
		dbutil::RowidResult delRes;
		paf::string delSql;
		if (npCommId != NULL) {
			appendStringParam(delParams, npCommId);
			appendIntParam(delParams, giftId);
			appendStringParam(delParams, ticketJid);
			appendIntParam(delParams, (int)slot);
			delSql = "DELETE FROM tbl_gift WHERE npcommid = ? AND giftid = ? AND owner = ? AND gift_index = ? ;";
		} else {
			appendStringParam(delParams, ticketJid);
			appendIntParam(delParams, (int)slot);
			delSql = "DELETE FROM tbl_gift WHERE owner = ? AND gift_index = ? ;";
		}
		ret = s_dummyGiftApiDb->Execute(delSql, delParams.size(), &delParams[0], &delRes, NULL, NULL);
		if (ret != 0)
			return ret;

		paf::vector<dbutil::Value> remParams;
		appendStringParam(remParams, ticketJid);
		dbutil::RowidResult remRes;
		paf::string remSql("SELECT rowid FROM tbl_gift WHERE owner=? ;");
		if (s_dummyGiftApiDb->Execute(remSql, remParams.size(), &remParams[0], &remRes, NULL, NULL) == 0 &&
		    remRes.m_rowids.size() == 0) {
			nearRemoveDummyGiftDir(ticketJid);
		}
		return 0;
	}

	virtual int GetMultiGiftList(NearXmlHttpRequest *http,
				     const paf::list<paf::string> *jids,
				     bool requireCondition,
				     paf::list<NearUserGiftList> *outList)
	{
		(void)http;
		(void)requireCondition;
		s_dummyGiftProgressBytes = 0;
		s_dummyGiftProgressTotal = 100;
		if (jids == NULL || outList == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (s_dummyGiftApiDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		for (paf::list<paf::string>::iterator it = jids->begin(); it != jids->end(); ++it) {
			paf::vector<dbutil::Value> params;
			appendStringParam(params, *it);
			dbutil::RowidResult res;
			paf::string sql(
				"SELECT rowid, gift_index, npcommid, giftid, titleid, limited, units, "
				"expire, cond  FROM tbl_gift WHERE owner = ? ;");
			int ret = s_dummyGiftApiDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
			if (ret != 0)
				return ret;

			NearUserGiftList userGifts;
			userGifts.jid = *it;
			for (SceSize i = 0; i < (SceSize)res.m_rowCount; ++i) {
				dbutil::RefPtr<dbutil::Record> rec;
				int r = res.OpenRecord((int)i,
						       paf::string("rowid, gift_index, npcommid, giftid, titleid, limited, units, expire, cond"),
						       &rec);
				if (r != 0)
					return r;
				NearGiftSummary summary;
				dbutil::Value val;
				r = rec->GetValue(paf::string("gift_index"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_INTEGER)
					return NEAR_CORE_ERR_FAILED;
				summary.slot = (SceUInt8)val.data.integer;
				r = rec->GetValue(paf::string("npcommid"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_TEXT)
					return NEAR_CORE_ERR_FAILED;
				summary.npCommId = val.data.text;
				r = rec->GetValue(paf::string("giftid"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_INTEGER)
					return NEAR_CORE_ERR_FAILED;
				summary.giftId = (int)val.data.integer;
				r = rec->GetValue(paf::string("titleid"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_TEXT)
					return NEAR_CORE_ERR_FAILED;
				summary.titleId = val.data.text;
				r = rec->GetValue(paf::string("limited"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_INTEGER)
					return NEAR_CORE_ERR_FAILED;
				summary.limited = (val.data.integer != 0);
				r = rec->GetValue(paf::string("units"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_INTEGER)
					return NEAR_CORE_ERR_FAILED;
				summary.qty = (int)val.data.integer;
				r = rec->GetValue(paf::string("expire"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_TEXT)
					return NEAR_CORE_ERR_FAILED;
				summary.expire = val.data.text;
				r = rec->GetValue(paf::string("cond"), &val);
				if (r != 0)
					return r;
				if (val.type != SQLITE_TEXT)
					return NEAR_CORE_ERR_FAILED;
				summary.condition = val.data.text;
				userGifts.gifts.push_back(summary);
			}
			outList->push_back(userGifts);
		}
		return 0;
	}

	virtual int GetGiftInfo(NearXmlHttpRequest *http, const char *jid, SceUInt8 slot,
				const char *npCommId, int giftId, NearGiftDetail *outDetail)
	{
		(void)http;
		if (jid == NULL || npCommId == NULL || outDetail == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (s_dummyGiftApiDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		paf::vector<dbutil::Value> params;
		appendStringParam(params, jid);
		appendIntParam(params, (int)slot);
		dbutil::RowidResult res;
		paf::string sql(
			"SELECT rowid,  npcommid,  giftid,  titleid, limited, units, expire, cond, info "
			"FROM tbl_gift WHERE owner = ? AND gift_index = ? ;");
		int ret = s_dummyGiftApiDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;
		if (res.m_rowids.size() == 0)
			return NEAR_GIFT_ERR_NOT_FOUND;

		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(0,
				   paf::string("rowid, npcommid, giftid, titleid, limited, units, expire, cond, info "),
				   &rec) != 0)
			return NEAR_GIFT_ERR_BAD_DATA;

		int limited = 0;
		outDetail->slot = slot;
		getRecordString(rec, "npcommid", &outDetail->npCommId);
		getRecordInt(rec, "giftid", &outDetail->giftId);
		getRecordString(rec, "titleid", &outDetail->titleId);
		getRecordInt(rec, "limited", &limited);
		outDetail->limited = (limited != 0);
		getRecordInt(rec, "units", &outDetail->qty);
		getRecordString(rec, "expire", &outDetail->expire);
		getRecordString(rec, "cond", &outDetail->condition);
		getRecordString(rec, "info", &outDetail->info);

		paf::string iconPath;
		if (nearGetDummyGiftIconPath(jid, npCommId, giftId, &iconPath) != 0)
			return NEAR_CORE_ERR_FAILED;
		int openErr = 0;
		paf::common::SharedPtr<paf::File> iconFile =
			paf::LocalFile::Open(iconPath.c_str(), SCE_O_RDONLY, 0, &openErr);
		if (iconFile.get() == NULL || openErr != 0)
			return NEAR_CORE_ERR_FAILED;
		SceOff size = iconFile->GetFileSize();
		if (size > 0) {
			outDetail->iconData.resize((SceSize)size, 0);
			if (iconFile->Read(&outDetail->iconData[0], (SceSize)size) < 0)
				return NEAR_CORE_ERR_FAILED;
		}
		return 0;
	}

	virtual int TakeGift(NearXmlHttpRequest *http, const char *ticket, const char *ticketJid,
			     const char *jid, SceUInt8 slot, const char *npCommId, int giftId,
			     const NearGiftTransferLog *log, NearTakenGift *outGift)
	{
		(void)http;
		(void)ticket;
		(void)ticketJid;
		(void)log;
		if (jid == NULL || npCommId == NULL || outGift == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (s_dummyGiftApiDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		paf::vector<dbutil::Value> params;
		appendStringParam(params, jid);
		appendIntParam(params, (int)slot);
		dbutil::RowidResult res;
		paf::string sql("SELECT rowid, npcommid, giftid, titleid FROM tbl_gift WHERE owner = ? AND gift_index = ? ;");
		int ret = s_dummyGiftApiDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;
		if (res.m_rowids.size() == 0)
			return NEAR_GIFT_ERR_NOT_FOUND;

		dbutil::RefPtr<dbutil::Record> rec;
		if (res.OpenRecord(0,
				   paf::string("rowid, npcommid, giftid, titleid, limited, units "),
				   &rec) != 0)
			return NEAR_GIFT_ERR_BAD_DATA;

		int limited = 0;
		int units = 0;
		int rowid = (int)res.m_rowids[0];
		outGift->slot = slot;
		getRecordString(rec, "npcommid", &outGift->npCommId);
		getRecordInt(rec, "giftid", &outGift->giftId);
		getRecordString(rec, "titleid", &outGift->titleId);
		getRecordInt(rec, "limited", &limited);
		getRecordInt(rec, "units", &units);
		if (limited != 0 && units <= 0)
			return NEAR_GIFT_ERR_NO_UNITS;

		if (limited != 0) {
			paf::vector<dbutil::Value> updParams;
			appendIntParam(updParams, rowid);
			dbutil::RowidResult updRes;
			paf::string updSql("UPDATE tbl_gift SET units=units-1 WHERE rowid=? ;");
			ret = s_dummyGiftApiDb->Execute(updSql, updParams.size(), &updParams[0],
							&updRes, NULL, NULL);
			if (ret != 0)
				return ret;
		}

		paf::string dataPath;
		if (nearGetDummyGiftDataPath(jid, npCommId, giftId, &dataPath) != 0)
			return NEAR_CORE_ERR_FAILED;
		int openErr = 0;
		paf::common::SharedPtr<paf::File> dataFile =
			paf::LocalFile::Open(dataPath.c_str(), SCE_O_RDONLY, 0, &openErr);
		if (dataFile.get() == NULL || openErr != 0)
			return NEAR_CORE_ERR_FAILED;
		SceOff size = dataFile->GetFileSize();
		if (size > 0) {
			outGift->payloadData.resize((SceSize)size, 0);
			if (dataFile->Read(&outGift->payloadData[0], (SceSize)size) < 0)
				return NEAR_CORE_ERR_FAILED;
		}
		return 0;
	}

	virtual int GetProgress(NearXmlHttpRequest *http, NearGiftProgress *outProgress)
	{
		(void)http;
		if (outProgress == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		outProgress->bytes = s_dummyGiftProgressBytes;
		outProgress->total = s_dummyGiftProgressTotal;
		return 0;
	}

	virtual int Abort(NearXmlHttpRequest *http)
	{
		(void)http;
		return 0;
	}

	virtual int ComputeSignature(const paf::vector<SceUInt8> &partA,
				     const paf::vector<SceUInt8> &partB,
				     paf::vector<SceUInt8> *outDigest)
	{
		(void)partA;
		(void)partB;
		if (outDigest == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		outDigest->clear();
		return 0;
	}

	virtual bool VerifySignature(const paf::vector<SceUInt8> &expected,
				     const paf::vector<SceUInt8> &actual)
	{
		(void)expected;
		(void)actual;
		return true;
	}
};

/* 0x81024b8e */
void *nearGetGiftServerApi(bool useDummy)
{
	if (useDummy) {
		static NearDummyGiftServerApi s_dummyGiftApi;
		return &s_dummyGiftApi;
	}
	static NearGiftServerApi s_realGiftApi;
	return &s_realGiftApi;
}
