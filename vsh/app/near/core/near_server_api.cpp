/*
 * NearServerApi (real HTTPS/XML /near/sec/* endpoints) and dummy giftdata.db
 * provider for debug/test mode.
 * Reimplemented from NPXS10025 0x8101ed86..0x810248f4.
 */
#include "near_server_api.h"

#include <file/localfile.h>
#include <libhttp.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_manager.h"

extern "C" {
int sceBase64Encoder(char *out, const void *in, SceSize inSize);
int sceBase64Decoder(void *out, const char *in, SceSize inSize);
}

using namespace near_common;

static dbutil::Connection *s_dummyGiftDb = NULL;

static const char *const kDummyGiftDbInitSql[8] = {
	"PRAGMA user_version = 1;",
	"CREATE TABLE tbl_gift (npcommid TEXT NOT NULL\t,giftid INTEGER DEFAULT 0\t,owner TEXT DEFAULT NULL\t,gift_index INTEGER DEFAULT 1\t,titleid TEXT NOT NULL\t,limited INTEGER DEFAULT 0\t,units INTEGER DEFAULT 0\t,expire TEXT DEFAULT NULL\t,cond TEXT DEFAULT NULL\t,info TEXT DEFAULT NULL\t,iconsize INTEGER DEFAULT 0\t,datasize INTEGER DEFAULT 0\t,post_time TEXT DEFAULT NULL\t,reserved_int_01 INTEGER DEFAULT 0\t,reserved_int_02 INTEGER DEFAULT 0\t,reserved_int_03 INTEGER DEFAULT 0\t,reserved_int_04 INTEGER DEFAULT 0\t,reserved_text_01 TEXT DEFAULT NULL\t,reserved_text_02 TEXT DEFAULT NULL\t,reserved_text_03 TEXT DEFAULT NULL\t,reserved_text_04 TEXT DEFAULT NULL\t);",
	"CREATE INDEX tbl_gift_npcommid_idx ON tbl_gift(npcommid);",
	"CREATE INDEX tbl_gift_giftid_idx ON tbl_gift(giftid);",
	"CREATE INDEX tbl_gift_owner_idx ON tbl_gift(owner);",
	"CREATE INDEX tbl_gift_gift_index_idx ON tbl_gift(gift_index);",
	"CREATE INDEX tbl_gift_titleid_idx ON tbl_gift(titleid);",
	"CREATE INDEX tbl_gift_expire_idx ON tbl_gift(expire);"
};

/* 0x8101ed86 */
int nearBuildDbInitParams(void *outParams)
{
	if (outParams == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;
	static_cast<NearDbInitParam *>(outParams)->timeoutMs = 30000;
	return 0;
}

/* 0x8101edb8 / 0x8101ef9a */
int nearInitDummyGiftDataDb()
{
	paf::string dbPath;
	int ret = nearGetGiftDataDbPath(&dbPath);
	if (paf::LocalFile::Exists(dbPath.c_str()))
		return ret;

	dbutil::Connection conn;
	ret = conn.Open(dbPath, 0x10000006);
	if (ret != 0)
		return ret;

	for (int i = 0; i < 8; ++i) {
		ret = conn.Execute(paf::string(kDummyGiftDbInitSql[i]), 0, NULL, NULL, NULL, NULL);
		if (ret != 0) {
			conn.Close();
			return ret;
		}
	}
	return conn.Close();
}

/* SAX handler for simple <near result="XX"/> responses (0x81022c4c..0x81022f10). */
NearResultOnlySaxHandler::NearResultOnlySaxHandler()
	: m_result(0)
	, m_state(0)
{
}

NearResultOnlySaxHandler::~NearResultOnlySaxHandler()
{
}

int NearResultOnlySaxHandler::startDocument(void *userData)
{
	(void)userData;
	if (m_state != 0)
		return -1;
	m_state = 1;
	return 0;
}

int NearResultOnlySaxHandler::startElement(void *userData, const char *name, int length,
					   const bXCe::AttributeList *attrList)
{
	(void)userData;
	paf::string tag;
	tag.assign(name, (SceSize)length);
	if (m_state != 1 || sce_paf_strcmp(tag.c_str(), "near") != 0)
		return -1;
	int count = attrList->getLength();
	for (int i = 0; i < count; ++i) {
		const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
		if (attr == NULL)
			continue;
		paf::string attrName;
		attrName.assign(attr->getName(), (SceSize)attr->getNameLength());
		paf::string attrVal;
		attrVal.assign(attr->getValue(), (SceSize)attr->getValueLength());
		if (sce_paf_strcmp(attrName.c_str(), "result") != 0)
			return -1;
		char *endPtr = NULL;
		m_result = (int)(SceUInt8)sce_paf_strtol(attrVal.c_str(), &endPtr, 16);
		if (endPtr == attrVal.c_str())
			return -1;
	}
	m_state = 2;
	return 0;
}

int NearResultOnlySaxHandler::endElement(void *userData, const char *name, int length)
{
	(void)userData;
	paf::string tag;
	tag.assign(name, (SceSize)length);
	if (m_state == 2 && sce_paf_strcmp(tag.c_str(), "near") == 0) {
		m_state = 1;
		return 0;
	}
	return -1;
}

int NearResultOnlySaxHandler::endDocument(void *userData)
{
	(void)userData;
	if (m_state != 1)
		return -1;
	m_state = 0;
	return 0;
}

/* SAX handler for get_local_contents_statistics (0x81020ba8..0x81021772). */
class NearContentsStatsSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearContentsStatsSaxHandler() : m_result(0), m_state(0) {}
	virtual ~NearContentsStatsSaxHandler() {}

	virtual int startDocument(void *userData)
	{
		(void)userData;
		if (m_state != 0)
			return -1;
		m_state = 1;
		return 0;
	}

	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList)
	{
		NearContentsStatsResult *out = static_cast<NearContentsStatsResult *>(userData);
		if (out == NULL)
			return -1;
		paf::string tag;
		tag.assign(name, (SceSize)length);

		switch (m_state) {
		case 1:
			if (sce_paf_strcmp(tag.c_str(), "near") != 0)
				return -1;
			for (int i = 0; i < attrList->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
				paf::string k, v;
				k.assign(attr->getName(), (SceSize)attr->getNameLength());
				v.assign(attr->getValue(), (SceSize)attr->getValueLength());
				if (sce_paf_strcmp(k.c_str(), "result") == 0) {
					char *endPtr = NULL;
					m_result = (int)(SceUInt8)sce_paf_strtol(v.c_str(), &endPtr, 16);
				}
			}
			m_state = 2;
			return 0;
		case 2:
			if (sce_paf_strcmp(tag.c_str(), "area") == 0) {
				for (int i = 0; i < attrList->getLength(); ++i) {
					const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
					paf::string k, v;
					k.assign(attr->getName(), (SceSize)attr->getNameLength());
					v.assign(attr->getValue(), (SceSize)attr->getValueLength());
					if (sce_paf_strcmp(k.c_str(), "minlat") == 0)
						out->minLat = sce_paf_atof(v.c_str());
					else if (sce_paf_strcmp(k.c_str(), "minlon") == 0)
						out->minLon = sce_paf_atof(v.c_str());
					else if (sce_paf_strcmp(k.c_str(), "maxlat") == 0)
						out->maxLat = sce_paf_atof(v.c_str());
					else if (sce_paf_strcmp(k.c_str(), "maxlon") == 0)
						out->maxLon = sce_paf_atof(v.c_str());
				}
				m_state = 3;
				return 0;
			}
			if (sce_paf_strcmp(tag.c_str(), "list") == 0) {
				for (int i = 0; i < attrList->getLength(); ++i) {
					const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
					paf::string k, v;
					k.assign(attr->getName(), (SceSize)attr->getNameLength());
					v.assign(attr->getValue(), (SceSize)attr->getValueLength());
					if (sce_paf_strcmp(k.c_str(), "start") == 0)
						out->start = sce_paf_atoi(v.c_str());
					else if (sce_paf_strcmp(k.c_str(), "results") == 0)
						out->results = sce_paf_atoi(v.c_str());
					else if (sce_paf_strcmp(k.c_str(), "total") == 0)
						out->total = sce_paf_atoi(v.c_str());
					else if (sce_paf_strcmp(k.c_str(), "type") == 0)
						out->type = v;
					else if (sce_paf_strcmp(k.c_str(), "sort") == 0)
						out->sort = v;
				}
				m_state = 4;
				return 0;
			}
			return -1;
		case 4:
			if (sce_paf_strcmp(tag.c_str(), "content") != 0)
				return -1;
			m_entry = NearContentsStatEntry();
			for (int i = 0; i < attrList->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
				paf::string k, v;
				k.assign(attr->getName(), (SceSize)attr->getNameLength());
				v.assign(attr->getValue(), (SceSize)attr->getValueLength());
				if (sce_paf_strcmp(k.c_str(), "type") == 0)
					m_entry.type = v;
				else if (sce_paf_strcmp(k.c_str(), "id") == 0)
					m_entry.id = v;
				else
					return -1;
			}
			m_state = 5;
			return 0;
		case 5:
			if (sce_paf_strcmp(tag.c_str(), "stats") != 0)
				return -1;
			for (int i = 0; i < attrList->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
				paf::string k, v;
				k.assign(attr->getName(), (SceSize)attr->getNameLength());
				v.assign(attr->getValue(), (SceSize)attr->getValueLength());
				if (sce_paf_strcmp(k.c_str(), "level") == 0)
					m_entry.level = sce_paf_atof(v.c_str());
				else if (sce_paf_strcmp(k.c_str(), "users") == 0)
					m_entry.users = sce_paf_atoi(v.c_str());
				else if (sce_paf_strcmp(k.c_str(), "span") == 0)
					m_entry.span = sce_paf_atoi(v.c_str());
				else
					return -1;
			}
			m_state = 6;
			return 0;
		default:
			return -1;
		}
	}

	virtual int endElement(void *userData, const char *name, int length)
	{
		NearContentsStatsResult *out = static_cast<NearContentsStatsResult *>(userData);
		paf::string tag;
		tag.assign(name, (SceSize)length);

		if (m_state == 6 && sce_paf_strcmp(tag.c_str(), "stats") == 0) {
			m_state = 5;
			return 0;
		}
		if (m_state == 5 && sce_paf_strcmp(tag.c_str(), "content") == 0) {
			if (out != NULL)
				out->items.push_back(m_entry);
			m_state = 4;
			return 0;
		}
		if (m_state == 4 && sce_paf_strcmp(tag.c_str(), "list") == 0) {
			m_state = 2;
			return 0;
		}
		if (m_state == 3 && sce_paf_strcmp(tag.c_str(), "area") == 0) {
			m_state = 2;
			return 0;
		}
		if (m_state == 2 && sce_paf_strcmp(tag.c_str(), "near") == 0) {
			m_state = 1;
			return 0;
		}
		return -1;
	}

	virtual int endDocument(void *userData)
	{
		(void)userData;
		if (m_state != 1)
			return -1;
		m_state = 0;
		return 0;
	}

	int m_result;
	NearContentsStatEntry m_entry;
	int m_state;
};

/* SAX handler for get_user_location and search_neighbor (0x81022354..0x81022c4a). */
class NearNeighborListSaxHandler : public bXCe::Sax::DocumentHandler {
public:
	NearNeighborListSaxHandler() : m_result(0), m_state(0) {}
	virtual ~NearNeighborListSaxHandler() {}

	virtual int startDocument(void *userData)
	{
		(void)userData;
		if (m_state != 0)
			return -1;
		m_state = 1;
		return 0;
	}

	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList)
	{
		(void)userData;
		paf::string tag;
		tag.assign(name, (SceSize)length);

		if (m_state == 1 && sce_paf_strcmp(tag.c_str(), "near") == 0) {
			for (int i = 0; i < attrList->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
				paf::string k, v;
				k.assign(attr->getName(), (SceSize)attr->getNameLength());
				v.assign(attr->getValue(), (SceSize)attr->getValueLength());
				if (sce_paf_strcmp(k.c_str(), "result") == 0) {
					char *endPtr = NULL;
					m_result = (int)(SceUInt8)sce_paf_strtol(v.c_str(), &endPtr, 16);
				}
			}
			m_state = 2;
			return 0;
		}
		if (m_state == 2 && sce_paf_strcmp(tag.c_str(), "list") == 0) {
			m_state = 3;
			return 0;
		}
		if (m_state == 3 && sce_paf_strcmp(tag.c_str(), "user") == 0) {
			m_user = NearNeighborInfo();
			for (int i = 0; i < attrList->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
				paf::string k, v;
				k.assign(attr->getName(), (SceSize)attr->getNameLength());
				v.assign(attr->getValue(), (SceSize)attr->getValueLength());
				if (sce_paf_strcmp(k.c_str(), "jid") != 0)
					return -1;
				m_user.jid = v;
			}
			m_state = 4;
			return 0;
		}
		if (m_state == 4 && sce_paf_strcmp(tag.c_str(), "position") == 0) {
			for (int i = 0; i < attrList->getLength(); ++i) {
				const bXCe::Attr *attr = reinterpret_cast<const bXCe::Attr *>(attrList->getAttribute((unsigned int)i));
				paf::string k, v;
				k.assign(attr->getName(), (SceSize)attr->getNameLength());
				v.assign(attr->getValue(), (SceSize)attr->getValueLength());
				if (sce_paf_strcmp(k.c_str(), "lat") == 0)
					m_user.lat = sce_paf_atof(v.c_str());
				else if (sce_paf_strcmp(k.c_str(), "long") == 0)
					m_user.lon = sce_paf_atof(v.c_str());
				else if (sce_paf_strcmp(k.c_str(), "date") == 0)
					m_user.date = v;
				else
					return -1;
			}
			m_state = 5;
			return 0;
		}
		if (m_state == 4 && sce_paf_strcmp(tag.c_str(), "info") == 0) {
			m_infoBase64.clear();
			m_state = 6;
			return 0;
		}
		return -1;
	}

	virtual int characters(void *userData, const char *ch, int length)
	{
		(void)userData;
		if (m_state == 6) {
			m_infoBase64.append(ch, (SceSize)length);
			m_state = 6;
			return 0;
		}
		return -1;
	}

	virtual int endElement(void *userData, const char *name, int length)
	{
		paf::list<NearNeighborInfo> *out = static_cast<paf::list<NearNeighborInfo> *>(userData);
		paf::string tag;
		tag.assign(name, (SceSize)length);

		if (m_state == 6 && sce_paf_strcmp(tag.c_str(), "info") == 0) {
			NearEmotInfo decoded;
			if (nearDecodeEmotInfo(&decoded, m_infoBase64) == 0) {
				m_user.hasInfo = decoded.active;
				m_user.contents = decoded.entries;
			}
			m_state = 4;
			return 0;
		}
		if (m_state == 5 && sce_paf_strcmp(tag.c_str(), "position") == 0) {
			m_state = 4;
			return 0;
		}
		if (m_state == 4 && sce_paf_strcmp(tag.c_str(), "user") == 0) {
			if (out != NULL)
				out->push_back(m_user);
			m_state = 3;
			return 0;
		}
		if (m_state == 3 && sce_paf_strcmp(tag.c_str(), "list") == 0) {
			m_state = 2;
			return 0;
		}
		if (m_state == 2 && sce_paf_strcmp(tag.c_str(), "near") == 0) {
			m_state = 1;
			return 0;
		}
		return -1;
	}

	virtual int endDocument(void *userData)
	{
		(void)userData;
		if (m_state != 1)
			return -1;
		m_state = 0;
		return 0;
	}

	int m_result;
	NearNeighborInfo m_user;
	paf::string m_infoBase64;
	int m_state;
};

/* 0x8101fe94 */
int nearEncodeEmotInfo(const NearEmotInfo *info, paf::string *outBase64)
{
	if (info == NULL || outBase64 == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceSize count = info->entries.size();
	paf::vector<SceUInt8> buf;
	buf.resize(40 * count + 12, 0);
	if (buf.size() < 12)
		return NEAR_CORE_ERR_FAILED;

	SceUInt16 version = 3;
	SceUInt16 reserved = 0;
	SceUInt32 tableSize = (SceUInt32)(32 * count + 12);
	SceUInt16 activeFlag = info->active ? 1 : 0;
	sce_paf_memcpy(&buf[0], &version, 2);
	sce_paf_memcpy(&buf[2], &reserved, 2);
	sce_paf_memcpy(&buf[4], &tableSize, 4);
	sce_paf_memcpy(&buf[8], &version, 2);
	sce_paf_memcpy(&buf[10], &activeFlag, 2);

	SceSize offset = 12;
	for (paf::list<NearEmotEntry>::iterator it = info->entries.begin();
	     it != info->entries.end(); ++it) {
		if (buf.size() < offset + 32)
			return NEAR_CORE_ERR_FAILED;
		sce_paf_strncpy((char *)&buf[offset], it->type.c_str(), 4);
		sce_paf_strncpy((char *)&buf[offset + 4], it->id.c_str(), 16);
		buf[offset + 20] = 0;
		buf[offset + 21] = 0;
		buf[offset + 22] = 0;
		buf[offset + 23] = it->level;
		offset += 32;
	}

	paf::vector<int> extOffsets;
	paf::vector<int> extSizes;
	for (paf::list<NearEmotEntry>::iterator it = info->entries.begin();
	     it != info->entries.end(); ++it) {
		SceUInt16 emotBits = (SceUInt16)(((it->emot[0] & 0xFu) << 12) |
						 ((it->emot[1] & 0xFu) << 8) |
						 ((it->emot[2] & 0xFu) << 4));
		if (emotBits != 0) {
			if (buf.size() < offset + 8)
				return NEAR_CORE_ERR_FAILED;
			extOffsets.push_back((int)offset);
			extSizes.push_back(8);
			SceUInt16 tagVer = 3;
			sce_paf_memcpy(&buf[offset], "emot", 4);
			sce_paf_memcpy(&buf[offset + 4], &tagVer, 2);
			sce_paf_memcpy(&buf[offset + 6], &emotBits, 2);
			offset += 8;
		} else {
			extOffsets.push_back((int)offset);
			extSizes.push_back(0);
		}
	}

	SceSize entryOffset = 12;
	for (SceSize i = 0; i < extOffsets.size(); ++i) {
		if (buf.size() < entryOffset + 32)
			return NEAR_CORE_ERR_FAILED;
		sce_paf_memcpy(&buf[entryOffset + 24], &extOffsets[i], 4);
		sce_paf_memcpy(&buf[entryOffset + 28], &extSizes[i], 4);
		entryOffset += 32;
	}

	paf::vector<char> encoded;
	encoded.resize(4 * ((buf.size() + 2) / 3) + 1, 0);
	int encRet = sceBase64Encoder(&encoded[0], &buf[0], buf.size());
	if (encRet < 0)
		return encRet;

	*outBase64 = &encoded[0];
	return 0;
}

/* 0x810207b2 */
int nearDecodeEmotInfo(NearEmotInfo *outInfo, const paf::string &base64)
{
	if (outInfo == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	SceSize maxDecoded = ((base64.size() & ~3u) - (base64.size() >> 2)) + 1;
	paf::vector<SceUInt8> raw;
	raw.resize(maxDecoded, 0);
	int decodedLen = sceBase64Decoder(&raw[0], base64.c_str(), base64.size());
	if (decodedLen < 0)
		return decodedLen;
	raw.resize((SceSize)decodedLen, 0);

	if (raw.size() < 12)
		return NEAR_CORE_ERR_FAILED;
	SceUInt16 version = 0;
	SceUInt32 tableSize = 0;
	SceUInt16 activeFlag = 0;
	sce_paf_memcpy(&version, &raw[0], 2);
	if (version != 3)
		return NEAR_CORE_ERR_FAILED;
	sce_paf_memcpy(&tableSize, &raw[4], 4);
	int count = (int)((tableSize - 12u) >> 5);
	if (count < 0 || count > 5)
		return NEAR_CORE_ERR_FAILED;

	sce_paf_memcpy(&activeFlag, &raw[10], 2);
	outInfo->active = (activeFlag != 0);

	SceSize offset = 12;
	for (int i = 0; i < count; ++i) {
		if (raw.size() < offset + 32)
			return NEAR_CORE_ERR_FAILED;
		NearEmotEntry entry;
		entry.type.assign((const char *)&raw[offset], 4);
		entry.id.assign((const char *)&raw[offset + 4], 16);
		entry.level = raw[offset + 23];

		SceUInt32 extOff = 0;
		SceUInt32 extSize = 0;
		sce_paf_memcpy(&extOff, &raw[offset + 24], 4);
		sce_paf_memcpy(&extSize, &raw[offset + 28], 4);
		if (extSize != 0) {
			if (raw.size() < extOff + 8)
				return NEAR_CORE_ERR_FAILED;
			if (sce_paf_strncmp((const char *)&raw[extOff], "emot", 4) == 0) {
				SceUInt16 tagVer = 0;
				SceUInt16 emotBits = 0;
				sce_paf_memcpy(&tagVer, &raw[extOff + 4], 2);
				if (tagVer == 3) {
					sce_paf_memcpy(&emotBits, &raw[extOff + 6], 2);
					entry.emot[0] = (SceUInt8)(emotBits >> 12);
					entry.emot[1] = (SceUInt8)((emotBits >> 8) & 0xFu);
					entry.emot[2] = (SceUInt8)((emotBits >> 4) & 0xFu);
				}
			}
		}
		outInfo->entries.push_back(entry);
		offset += 32;
	}
	return 0;
}

/* 0x8101f0ba */
int NearServerApi::Initialize()
{
	return 0;
}

/* 0x8101f0be */
int NearServerApi::Connect(NearXmlHttpRequest *http)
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

	if (info.nearFqdn.find("192.168.") != paf::string::npos)
		http->DisableSslVerify();

	paf::string url("https://");
	url.append(info.nearFqdn.c_str());
	ret = http->CreateConnection(url.c_str());
	if (ret != 0)
		http->Finalize();
	return ret;
}

/* 0x8101f494 */
int NearServerApi::Disconnect(NearXmlHttpRequest *http)
{
	int disconnRet = http->DeleteConnection();
	int finalRet = http->Finalize();
	return (disconnRet != 0) ? disconnRet : finalRet;
}

/* 0x8101f4b6 */
int NearServerApi::GetLocalContentsStatistics(NearXmlHttpRequest *http, double lat, double lon,
					      int start, int max, const char *type,
					      const char *sort, NearContentsStatsResult *outResult)
{
	if (type == NULL || sort == NULL || outResult == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<position lat=\"%.4f\" long=\"%.4f\"/><list start=\"%d\" max=\"%d\" type=\"%s\" sort=\"%s\"/></near>",
		lat, lon, start, max, type, sort);

	NearContentsStatsSaxHandler handler;
	http->SetSaxHandler(&handler, outResult);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/near/sec/get_local_contents_statistics",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_SERVER_ERR_BASE) : 0;
}

/* 0x8101f5b8 */
int NearServerApi::GetLocalContentsStatisticsUsers(NearXmlHttpRequest *http, double lat, double lon,
						   int start, int max, const char *type,
						   NearContentsStatsResult *outResult)
{
	if (type == NULL || outResult == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<position lat=\"%.4f\" long=\"%.4f\"/><list start=\"%d\" max=\"%d\" type=\"%s\" sort=\"%s\"/></near>",
		lat, lon, start, max, type, "users");

	NearContentsStatsSaxHandler handler;
	http->SetSaxHandler(&handler, outResult);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/near/sec/get_local_contents_statistics",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_SERVER_ERR_BASE) : 0;
}

/* 0x8101f6e8 */
int NearServerApi::GetUserLocation(NearXmlHttpRequest *http,
				   const paf::list<paf::string> *jids,
				   paf::list<NearNeighborInfo> *outList)
{
	if (outList == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string items;
	for (paf::list<paf::string>::iterator it = jids->begin(); it != jids->end(); ++it) {
		paf::string elem = formatString("<user jid=\"%s\"/>", it->c_str());
		items.append(elem.c_str());
	}

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\"><list>%s</list></near>",
		items.c_str());

	NearNeighborListSaxHandler handler;
	http->SetSaxHandler(&handler, outList);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/near/sec/get_user_location",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_SERVER_ERR_BASE) : 0;
}

/* 0x8101f934 */
int NearServerApi::SearchNeighbor(NearXmlHttpRequest *http, double lat, double lon,
				  const char *userId, const char **range, int max,
				  const paf::list<paf::string> *tags,
				  paf::list<NearNeighborInfo> *outList)
{
	if (userId == NULL || outList == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string tagXml;
	for (paf::list<paf::string>::iterator it = tags->begin(); it != tags->end(); ++it) {
		paf::string elem = formatString("<tag>%s</tag>", it->c_str());
		tagXml.append(elem.c_str());
	}

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<position lat=\"%.4f\" long=\"%.4f\"/><search range=\"%s\" max=\"%d\">%s</search></near>",
		lat, lon, *range, max, tagXml.c_str());

	NearNeighborListSaxHandler handler;
	http->SetSaxHandler(&handler, outList);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/near/sec/search_neighbor",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;

	NearNeighborInfo selfInfo;
	selfInfo.jid = userId;
	outList->push_back(selfInfo);
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_SERVER_ERR_BASE) : 0;
}

/* 0x8101fb92 */
int NearServerApi::PostGeoPlayLog(NearXmlHttpRequest *http, const char *ticket,
				  const char *ticketJid,
				  const paf::list<NearPositionEntry> *positions,
				  const paf::list<NearContentPostEntry> *contents)
{
	if (ticket == NULL || ticketJid == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string posXml;
	for (paf::list<NearPositionEntry>::iterator it = positions->begin();
	     it != positions->end(); ++it) {
		paf::string elem = formatString("<position lat=\"%.4f\" long=\"%.4f\" date=\"%s\"/>",
						it->lat, it->lon, it->date.c_str());
		posXml.append(elem.c_str());
	}

	paf::string contentXml;
	for (paf::list<NearContentPostEntry>::iterator it = contents->begin();
	     it != contents->end(); ++it) {
		paf::string elem = formatString("<content type=\"%s\" id=\"%s\" level=\"%d\"/>",
						it->type.c_str(), it->id.c_str(), it->level);
		contentXml.append(elem.c_str());
	}

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<ticket>%s</ticket><ticketjid>%s</ticketjid><positions>%s</positions><contents>%s</contents></near>",
		ticket, ticketJid, posXml.c_str(), contentXml.c_str());

	NearResultOnlySaxHandler handler;
	http->SetSaxHandler(&handler, NULL);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/near/sec/post_geo_play_log",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_SERVER_ERR_BASE) : 0;
}

/* 0x81020340 */
int NearServerApi::PostLocation(NearXmlHttpRequest *http, const char *ticket,
				const char *ticketJid,
				const paf::list<NearPositionEntry> *positions,
				const paf::list<paf::string> *tags,
				const NearEmotInfo *info)
{
	if (ticket == NULL || ticketJid == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string posXml;
	for (paf::list<NearPositionEntry>::iterator it = positions->begin();
	     it != positions->end(); ++it) {
		paf::string elem = formatString("<position lat=\"%.4f\" long=\"%.4f\" date=\"%s\"/>",
						it->lat, it->lon, it->date.c_str());
		posXml.append(elem.c_str());
	}

	paf::string tagXml;
	for (paf::list<paf::string>::iterator it = tags->begin(); it != tags->end(); ++it) {
		paf::string elem = formatString("<tag>%s</tag>", it->c_str());
		tagXml.append(elem.c_str());
	}

	paf::string infoBase64;
	int ret = nearEncodeEmotInfo(info, &infoBase64);
	if (ret != 0)
		return ret;

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<ticket>%s</ticket><ticketjid>%s</ticketjid><positions>%s</positions><tags>%s</tags><info>%s</info></near>",
		ticket, ticketJid, posXml.c_str(), tagXml.c_str(), infoBase64.c_str());

	NearResultOnlySaxHandler handler;
	http->SetSaxHandler(&handler, NULL);
	ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/near/sec/post_location",
				body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_SERVER_ERR_BASE) : 0;
}

/* 0x8102066a */
int NearServerApi::PostEmptyLocation(NearXmlHttpRequest *http, const char *ticket,
				     const char *ticketJid)
{
	if (ticket == NULL || ticketJid == NULL)
		return NEAR_CORE_ERR_INVALID_ARG;

	paf::string body = formatString(
		"<?xml version=\"1.0\" encoding=\"utf-8\"?><near platform=\"psp2\" sv=\"1.00\">"
		"<ticket>%s</ticket><ticketjid>%s</ticketjid></near>",
		ticket, ticketJid);

	NearResultOnlySaxHandler handler;
	http->SetSaxHandler(&handler, NULL);
	int ret = http->SendRequest(SCE_HTTP_METHOD_POST, "/near/sec/post_location",
				    body.c_str(), body.size(), NULL, NULL, true);
	if (ret != 0)
		return ret;
	return (handler.m_result != 0) ? (int)(handler.m_result | NEAR_SERVER_ERR_BASE) : 0;
}

/* 0x81020742 */
int NearServerApi::Abort(NearXmlHttpRequest *http)
{
	return http->Abort();
}

NearServerApi::~NearServerApi()
{
}

/* Dummy server API backed by giftdata.db (vtable 0x8107A348, 0x8102367c..0x810248f4). */
class NearDummyServerApi : public NearServerApi {
public:
	NearDummyServerApi()
	{
		paf::string dbPath;
		nearGetGiftDataDbPath(&dbPath);
		if (s_dummyGiftDb == NULL) {
			s_dummyGiftDb = new dbutil::Connection();
			if (s_dummyGiftDb != NULL) {
				if (!paf::LocalFile::Exists(dbPath.c_str()) ||
				    s_dummyGiftDb->Open(dbPath, 0x10000006) != 0) {
					delete s_dummyGiftDb;
					s_dummyGiftDb = NULL;
				}
			}
		}
	}

	virtual ~NearDummyServerApi()
	{
		if (s_dummyGiftDb != NULL) {
			s_dummyGiftDb->Close();
			delete s_dummyGiftDb;
			s_dummyGiftDb = NULL;
		}
	}

	virtual int Initialize()
	{
		int ret = 0;
		if (s_dummyGiftDb != NULL) {
			ret = s_dummyGiftDb->Close();
			if (s_dummyGiftDb != NULL)
				delete s_dummyGiftDb;
			s_dummyGiftDb = NULL;
		}
		return ret;
	}

	virtual int Connect(NearXmlHttpRequest *http)
	{
		return (http != NULL) ? 0 : NEAR_CORE_ERR_INVALID_ARG;
	}

	virtual int Disconnect(NearXmlHttpRequest *http)
	{
		(void)http;
		return 0;
	}

	virtual int GetLocalContentsStatistics(NearXmlHttpRequest *http, double lat, double lon,
					       int start, int max, const char *type,
					       const char *sort, NearContentsStatsResult *outResult)
	{
		(void)http;
		(void)max;
		if (type == NULL || sort == NULL || outResult == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		outResult->start = start;
		outResult->total = 0;
		outResult->minLat = lat - 0.0005;
		outResult->minLon = lon - 0.0005;
		outResult->maxLat = lat + 0.0005;
		outResult->maxLon = lon + 0.0005;
		outResult->type = type;
		outResult->sort = sort;
		outResult->items.clear();
		outResult->results = (int)outResult->items.size();
		outResult->userJids.clear();
		outResult->extra.clear();
		return 0;
	}

	virtual int GetLocalContentsStatisticsUsers(NearXmlHttpRequest *http, double lat, double lon,
						    int start, int max, const char *type,
						    NearContentsStatsResult *outResult)
	{
		(void)http;
		(void)max;
		if (type == NULL || outResult == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		outResult->start = start;
		outResult->total = 0;
		outResult->minLat = lat - 0.0005;
		outResult->minLon = lon - 0.0005;
		outResult->maxLat = lat + 0.0005;
		outResult->maxLon = lon + 0.0005;
		outResult->type = type;
		outResult->sort = "users";
		outResult->items.clear();
		outResult->results = (int)outResult->items.size();
		outResult->userJids.clear();
		outResult->extra.clear();
		return 0;
	}

	virtual int GetUserLocation(NearXmlHttpRequest *http,
				    const paf::list<paf::string> *jids,
				    paf::list<NearNeighborInfo> *outList)
	{
		(void)http;
		if (outList == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (s_dummyGiftDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		for (paf::list<paf::string>::iterator it = jids->begin(); it != jids->end(); ++it) {
			paf::vector<dbutil::Value> params;
			appendStringParam(params, *it);
			dbutil::RowidResult res;
			paf::string sql("SELECT rowid,  titleid  FROM tbl_gift WHERE owner = ? ;");
			int ret = s_dummyGiftDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
			if (ret != 0)
				return ret;
			if (res.m_rowids.size() == 0)
				continue;

			NearNeighborInfo info;
			info.jid = *it;
			info.date = "2011-01-01T00:00:00.00Z";
			info.hasInfo = true;
			for (SceSize i = 0; i < res.m_rowids.size(); ++i) {
				dbutil::RefPtr<dbutil::Record> rec;
				if (res.OpenRecord((int)i, paf::string("rowid, titleid, post_time "), &rec) != 0)
					break;
				NearEmotEntry entry;
				getRecordString(rec, "titleid", &entry.id);
				paf::string postTime;
				getRecordString(rec, "post_time", &postTime);
				if (sce_paf_strcmp(info.date.c_str(), postTime.c_str()) < 0)
					info.date = postTime;
				entry.type = "0";
				entry.level = 0;
				entry.emot[0] = 1;
				entry.emot[1] = 2;
				entry.emot[2] = 3;
				info.contents.push_back(entry);
			}
			outList->push_back(info);
		}
		return 0;
	}

	virtual int SearchNeighbor(NearXmlHttpRequest *http, double lat, double lon,
				   const char *userId, const char **range, int max,
				   const paf::list<paf::string> *tags,
				   paf::list<NearNeighborInfo> *outList)
	{
		(void)http;
		(void)lat;
		(void)lon;
		(void)range;
		(void)tags;
		if (userId == NULL || outList == NULL)
			return NEAR_CORE_ERR_INVALID_ARG;
		if (s_dummyGiftDb == NULL)
			return NEAR_CORE_ERR_FAILED;

		paf::vector<dbutil::Value> params;
		appendStringParam(params, paf::string(userId));
		appendIntParam(params, 100);
		dbutil::RowidResult res;
		paf::string sql("SELECT rowid,  owner  FROM tbl_gift WHERE owner <> ? GROUP BY owner ORDER BY post_time DESC LIMIT ? ;");
		int ret = s_dummyGiftDb->Execute(sql, params.size(), &params[0], &res, NULL, NULL);
		if (ret != 0)
			return ret;

		int limit = (int)res.m_rowids.size();
		if (max < limit)
			limit = max;
		for (int i = 0; i < limit; ++i) {
			dbutil::RefPtr<dbutil::Record> rec;
			if (res.OpenRecord(i, paf::string("rowid, owner "), &rec) != 0)
				break;
			NearNeighborInfo info;
			getRecordString(rec, "owner", &info.jid);
			info.date = "2011-01-01T00:00:00.00Z";
			info.hasInfo = true;

			paf::vector<dbutil::Value> titleParams;
			appendStringParam(titleParams, info.jid);
			dbutil::RowidResult titleRes;
			paf::string titleSql("SELECT rowid,  titleid  FROM tbl_gift WHERE owner = ? ;");
			if (s_dummyGiftDb->Execute(titleSql, titleParams.size(), &titleParams[0],
						   &titleRes, NULL, NULL) == 0) {
				for (SceSize j = 0; j < titleRes.m_rowids.size(); ++j) {
					dbutil::RefPtr<dbutil::Record> titleRec;
					if (titleRes.OpenRecord((int)j, paf::string("rowid, titleid "), &titleRec) != 0)
						continue;
					NearEmotEntry entry;
					entry.type = "title";
					getRecordString(titleRec, "titleid", &entry.id);
					entry.level = 1;
					info.contents.push_back(entry);
				}
			}
			outList->push_back(info);
		}
		return 0;
	}

	virtual int PostGeoPlayLog(NearXmlHttpRequest *http, const char *ticket,
				   const char *ticketJid,
				   const paf::list<NearPositionEntry> *positions,
				   const paf::list<NearContentPostEntry> *contents)
	{
		(void)http;
		(void)ticket;
		(void)ticketJid;
		(void)positions;
		(void)contents;
		return 0;
	}

	virtual int PostLocation(NearXmlHttpRequest *http, const char *ticket,
				 const char *ticketJid,
				 const paf::list<NearPositionEntry> *positions,
				 const paf::list<paf::string> *tags,
				 const NearEmotInfo *info)
	{
		(void)http;
		(void)ticket;
		(void)ticketJid;
		(void)positions;
		(void)tags;
		(void)info;
		return 0;
	}

	virtual int PostEmptyLocation(NearXmlHttpRequest *http, const char *ticket,
				      const char *ticketJid)
	{
		(void)http;
		(void)ticket;
		(void)ticketJid;
		return 0;
	}

	virtual int Abort(NearXmlHttpRequest *http)
	{
		(void)http;
		return 0;
	}
};

/* 0x8101effa */
void *nearGetServerApi(bool useDummy)
{
	if (useDummy) {
		static NearDummyServerApi s_dummyApi;
		return &s_dummyApi;
	}
	static NearServerApi s_realApi;
	return &s_realApi;
}
