/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Embedded SceNpTrophy client IPC + SceNpTrophyNet handle/context pool layer
 * and MultiUserTrophyRpc XML client/parser (0x810363c8..0x81038188, 0x81043b2c..0x81045d08).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmem.h>
#include <libkernel/libkernel.h>
#include <np/np_common.h>
#include <blocking_ipc/blocking_ipc_client.h>
#include <nptrophy_runtime.h>
#include <nptrophy_io.h>
#include <nptrophy_net.h>
#include "fl_common.h"

int npTrophyHeapInit(void *baseAddr, SceSize size);
int npTrophyHeapTerm(void);

extern "C" {
int SceNpCommon_D2B9BCA8(TrophyNpJidParts *jid, const char *str, void *buf, SceSize bufSize,
			 SceSize *outRequired);
int SceNpCommon_9B7CAA67(SceNpId *npId, const TrophyNpJidParts *jid);
}

namespace fl_dlg {

namespace {

static const SceInt32 kTrophyErrUnknown       = static_cast<SceInt32>(0x80551600u);
static const SceInt32 kTrophyErrNotInit       = static_cast<SceInt32>(0x80551601u);
static const SceInt32 kTrophyErrAlreadyInit   = static_cast<SceInt32>(0x80551602u);
static const SceInt32 kTrophyErrOutOfMemory   = static_cast<SceInt32>(0x80551603u);
static const SceInt32 kTrophyErrInvalidArg    = static_cast<SceInt32>(0x80551604u);
static const SceInt32 kTrophyErrExceedsMax    = static_cast<SceInt32>(0x80551606u);
static const SceInt32 kTrophyErrAborted       = static_cast<SceInt32>(0x80551607u);
static const SceInt32 kTrophyErrNotStarted    = static_cast<SceInt32>(0x8055169Cu);
static const SceInt32 kTrophyErrBusy          = static_cast<SceInt32>(0x8055169Fu);
static const SceInt32 kTrophyNetErrNotInit    = static_cast<SceInt32>(0x80551701u);
static const SceInt32 kTrophyNetErrAlready    = static_cast<SceInt32>(0x80551702u);
static const SceInt32 kTrophyNetErrNotStarted = static_cast<SceInt32>(0x80551706u);
static const SceInt32 kTrophyNetErrXmlParse   = static_cast<SceInt32>(0x8055170Bu);
static const SceInt32 kTrophyNetErrBadHandle  = static_cast<SceInt32>(0x80551710u);
static const SceInt32 kTrophyNetErrBadCtx     = static_cast<SceInt32>(0x80551711u);
static const SceInt32 kTrophyNetErrMaxReached = static_cast<SceInt32>(0x80551712u);
static const SceInt32 kIpmiErrSessionBusy     = static_cast<SceInt32>(0x8002050Au);

/* --- XML & JID helpers for MultiUserTrophyRpc (0x810454ca..0x81045d08) --- */

/* 0x810454ca */
static uint64_t ParseUnsignedBase64(const char *str, char base)
{
	if (str == NULL)
		return 0;

	uint64_t acc = 0;
	if (base == 16) {
		while ((sceClibLookCtypeTable(*str) & 0x44) != 0) {
			int ch = *str;
			acc *= 16u;
			if (ch >= '0' && ch <= '9')
				acc += static_cast<uint64_t>(ch - '0');
			else if (ch >= 'A' && ch <= 'F')
				acc += static_cast<uint64_t>(ch - 'A' + 10);
			else if (ch >= 'a' && ch <= 'f')
				acc += static_cast<uint64_t>(ch - 'a' + 10);
			++str;
		}
		return acc;
	} else if (base == 10) {
		while ((sceClibLookCtypeTable(*str) & 4) != 0) {
			acc = acc * 10u + static_cast<uint64_t>(*str - '0');
			++str;
		}
		return acc;
	}
	return 0;
}

/* 0x8104559e */
static int ParseTrophyTypeAttrs(const BxceAttributeList *attrs, SceUInt32 outCounts[4])
{
	BxceAttr *attr = ScebXCe_2AD8DA26(attrs, "platinum", 8);
	if (attr == NULL)
		return kTrophyNetErrXmlParse;
	outCounts[0] = static_cast<SceUInt32>(ParseUnsignedBase64(attr->value, 10));

	attr = ScebXCe_2AD8DA26(attrs, "gold", 4);
	if (attr == NULL)
		return kTrophyNetErrXmlParse;
	outCounts[1] = static_cast<SceUInt32>(ParseUnsignedBase64(attr->value, 10));

	attr = ScebXCe_2AD8DA26(attrs, "silver", 6);
	if (attr == NULL)
		return kTrophyNetErrXmlParse;
	outCounts[2] = static_cast<SceUInt32>(ParseUnsignedBase64(attr->value, 10));

	attr = ScebXCe_2AD8DA26(attrs, "bronze", 6);
	if (attr == NULL)
		return kTrophyNetErrXmlParse;
	outCounts[3] = static_cast<SceUInt32>(ParseUnsignedBase64(attr->value, 10));

	return SCE_OK;
}

/* 0x81045648 */
static int ParseJidStringToNpId(const char *jidStr, SceNpId *outNpId)
{
	SceSize reqSize = 0;
	int ret = SceNpCommon_D2B9BCA8(NULL, jidStr, NULL, 0, &reqSize);
	if (ret < 0)
		return ret;

	void *buf = npTrophyHeapAlloc(reqSize);
	if (buf == NULL)
		return kTrophyErrOutOfMemory;

	TrophyNpJidParts parts;
	ret = SceNpCommon_D2B9BCA8(&parts, jidStr, buf, reqSize, NULL);
	if (ret >= 0) {
		ret = SceNpCommon_9B7CAA67(outNpId, &parts);
		if (ret >= 0)
			ret = SCE_OK;
	}

	npTrophyHeapFree(buf);
	return ret;
}

/* 0x810456d4 */
static int AccumulateDecimalUint32(SceUInt32 *ioVal, const char *str)
{
	SceUInt32 val = *ioVal;
	while ((sceClibLookCtypeTable(*str) & 4) != 0) {
		val = val * 10u + static_cast<SceUInt32>(*str - '0');
		++str;
	}
	*ioVal = val;
	return SCE_OK;
}

/* 0x81045704 */
static int AccumulateDecimalUint64(SceUInt64 *ioVal, const char *str)
{
	SceUInt64 val = *ioVal;
	while ((sceClibLookCtypeTable(*str) & 4) != 0) {
		val = val * 10u + static_cast<SceUInt64>(*str - '0');
		++str;
	}
	*ioVal = val;
	return SCE_OK;
}

/* 0x81045bba */
static int AppendQueryJidElement(TrophyXmlDocBuilder *builder, BxceNodeId parent,
				 const SceNpId *npId)
{
	int ret = builder->AppendNpIdJidElement(parent, "jid", npId);
	return (ret >= 0) ? SCE_OK : ret;
}

/* 0x81045c04 */
static void InitMultiUserSummaryEntry(MeTrophySummary *entry, const SceNpId *npId)
{
	sceClibMemset(entry, 0, sizeof(MeTrophySummary));
	sceClibMemcpy_safe(&entry->npId, npId, sizeof(SceNpId));
	sceClibMemset(entry->npId.opt, 0, 4);
}

/* 0x81045c2c */
static int OnMultiUserPointStart()
{
	return SCE_OK;
}

/* 0x81045c30 */
static int OnMultiUserPointChars(MeTrophySummary *entry, const char *chars)
{
	int ret = AccumulateDecimalUint64(&entry->point, chars);
	return (ret >= 0) ? SCE_OK : ret;
}

/* 0x81045c42 */
static int OnMultiUserLevelStart(MeTrophySummary *entry, const BxceAttributeList *attrs)
{
	BxceAttr *attr = ScebXCe_2AD8DA26(attrs, "base", 4);
	if (attr == NULL)
		return kTrophyNetErrXmlParse;
	entry->levelBase = ParseUnsignedBase64(attr->value, 10);

	attr = ScebXCe_2AD8DA26(attrs, "next", 4);
	if (attr == NULL)
		return kTrophyNetErrXmlParse;
	entry->levelNext = ParseUnsignedBase64(attr->value, 10);

	attr = ScebXCe_2AD8DA26(attrs, "progress", 8);
	if (attr == NULL)
		return kTrophyNetErrXmlParse;
	entry->levelProgress = static_cast<SceUInt32>(ParseUnsignedBase64(attr->value, 10));
	return SCE_OK;
}

/* 0x81045cc8 */
static int OnMultiUserLevelChars(MeTrophySummary *entry, const char *chars)
{
	int ret = AccumulateDecimalUint32(&entry->level, chars);
	return (ret >= 0) ? SCE_OK : ret;
}

/* 0x81045cda */
static int OnMultiUserTypesStart(MeTrophySummary *entry, const BxceAttributeList *attrs)
{
	int ret = ParseTrophyTypeAttrs(attrs, &entry->platinum);
	return (ret >= 0) ? SCE_OK : ret;
}

/* 0x81045cf4 */
static int CopyMultiUserSummaryEntry(const MeTrophySummary *src, MeTrophySummary *dst)
{
	sceClibMemcpy_safe(dst, src, sizeof(MeTrophySummary));
	return SCE_OK;
}

#ifdef TROPHY_NET_WITH_PRIVACY
static int ParsePlatformMaskStr(const char *str, uint32_t *outMask)
{
	*outMask = 0;
	if (str == NULL)
		return SCE_OK;
	SceSize len = sceClibStrnlen(str, 0x7FFFFFFFu);
	return npTrophyParsePlatformMask(str, len, outMask);
}

static int ParseBoolTrueStr(const char *str, int *outValue)
{
	if (str != NULL) {
		SceSize len = sceClibStrnlen(str, 0x7FFFFFFFu);
		*outValue = (sceClibStrncmp(str, "true", len) == 0) ? 1 : 0;
	}
	return SCE_OK;
}

static int AppendPrivacyLevelElement(TrophyXmlDocBuilder *builder, BxceNodeId parent,
				     uint32_t level)
{
	int ret = builder->AppendUintElement(parent, "level", NULL, level, NULL);
	return (ret >= 0) ? SCE_OK : ret;
}

struct TrophyPrivacyTitleNode {
	TrophyPrivacyTitleNode()
		: next(NULL), prev(NULL), lastUpdated(true)
	{
		sceClibMemset(&commId, 0, 0x30u);
	}

	TrophyPrivacyTitleNode *next;
	TrophyPrivacyTitleNode *prev;
	uint8_t commId[16];
	SceUInt32 reserved[2];
	SceUInt32 counts[4];
	uint32_t platformMask;
	int hidden;
	TrophyXmlDateAccumulator lastUpdated;
};

class TrophyPrivacyTitleListParser {
public:
	TrophyPrivacyTitleListParser();
	~TrophyPrivacyTitleListParser();

	int AllocNode(TrophyPrivacyTitleNode **outNode);
	int OnStartElement(const char *name, int length, const BxceAttributeList *attrs,
			   bool *outActive);
	int OnEndElement(const char *name, int length, bool *outDone);
	int OnCharacters(const char *chars, int length);

	TrophyPrivacyTitleNode *m_head;
	TrophyPrivacyTitleNode *m_tail;
	SceInt32 m_state;
	TrophyPrivacyTitleNode *m_cur;
	bool m_parseHidden;
};

TrophyPrivacyTitleListParser::TrophyPrivacyTitleListParser()
	: m_head(NULL), m_tail(NULL), m_state(-1), m_cur(NULL), m_parseHidden(false)
{
}

TrophyPrivacyTitleListParser::~TrophyPrivacyTitleListParser()
{
	while (m_head != NULL) {
		TrophyPrivacyTitleNode *node = m_head;
		if (node->next != NULL)
			node->next->prev = node->prev;
		else
			m_tail = node->prev;
		if (node->prev != NULL)
			node->prev->next = node->next;
		else
			m_head = node->next;
		node->next = NULL;
		node->prev = NULL;
		node->lastUpdated.~TrophyXmlDateAccumulator();
		npTrophyHeapFree(node);
	}
}

int TrophyPrivacyTitleListParser::AllocNode(TrophyPrivacyTitleNode **outNode)
{
	void *mem = npTrophyHeapAlloc(sizeof(TrophyPrivacyTitleNode));
	if (mem == NULL)
		return kTrophyErrOutOfMemory;
	TrophyPrivacyTitleNode *node = new (mem) TrophyPrivacyTitleNode();
	*outNode = node;
	node->next = NULL;
	node->prev = m_tail;
	if (m_tail != NULL)
		m_tail->next = node;
	if (m_head == NULL)
		m_head = node;
	m_tail = node;
	return SCE_OK;
}

int TrophyPrivacyTitleListParser::OnStartElement(const char *name, int length,
						 const BxceAttributeList *attrs,
						 bool *outActive)
{
	(void)length;
	if (outActive != NULL)
		*outActive = false;
	switch (m_state) {
	case -1:
		if (sceClibStrncmp(name, "list", 5) == 0)
			m_state = 0;
		break;
	case 0:
		if (sceClibStrncmp(name, "info", 5) == 0) {
			int ret = AllocNode(&m_cur);
			if (ret < 0)
				return ret;
			BxceAttr *attr = ScebXCe_2AD8DA26(attrs, "npcommid", 8);
			if (attr == NULL)
				return kTrophyNetErrXmlParse;
			ret = SceNpCommon_5BC54899(reinterpret_cast<TrophyCommId *>(m_cur->commId),
						   attr->value);
			if (ret < 0)
				return ret;
			attr = ScebXCe_2AD8DA26(attrs, "pf", 2);
			if (attr == NULL)
				return kTrophyNetErrXmlParse;
			ret = ParsePlatformMaskStr(attr->value, &m_cur->platformMask);
			if (ret < 0)
				return ret;
			if (m_parseHidden) {
				attr = ScebXCe_2AD8DA26(attrs, "hidden", 6);
				if (attr == NULL)
					return kTrophyNetErrXmlParse;
				ret = ParseBoolTrueStr(attr->value, &m_cur->hidden);
				if (ret < 0)
					return ret;
			}
			m_state = 1;
		}
		break;
	case 1:
		if (sceClibStrncmp(name, "types", 6) == 0) {
			int ret = ParseTrophyTypeAttrs(attrs, m_cur->counts);
			if (ret < 0)
				return ret;
			m_state = 2;
		} else if (sceClibStrncmp(name, "last-updated", 13) == 0) {
			m_cur->lastUpdated.Reset();
			m_state = 3;
		}
		break;
	case 3:
		break;
	default:
		return kTrophyErrUnknown;
	}
	if (m_state != -1 && outActive != NULL)
		*outActive = true;
	return SCE_OK;
}

int TrophyPrivacyTitleListParser::OnEndElement(const char *name, int length, bool *outDone)
{
	(void)length;
	if (outDone != NULL)
		*outDone = false;
	switch (m_state) {
	case -1:
		break;
	case 0:
		if (sceClibStrncmp(name, "list", 5) == 0)
			m_state = -1;
		break;
	case 1:
		if (sceClibStrncmp(name, "info", 5) == 0)
			m_state = 0;
		break;
	case 2:
		if (sceClibStrncmp(name, "types", 6) == 0)
			m_state = 1;
		break;
	case 3:
		m_cur->lastUpdated.MarkComplete();
		m_state = 1;
		break;
	default:
		return kTrophyErrUnknown;
	}
	if (m_state == -1 && outDone != NULL)
		*outDone = true;
	return SCE_OK;
}

int TrophyPrivacyTitleListParser::OnCharacters(const char *chars, int length)
{
	switch (m_state) {
	case -1:
	case 0:
	case 2:
		return SCE_OK;
	case 1:
		m_cur = NULL;
		return SCE_OK;
	case 3: {
		int ret = m_cur->lastUpdated.Append(chars, static_cast<SceSize>(length));
		return (ret >= 0) ? SCE_OK : ret;
	}
	default:
		return kTrophyErrUnknown;
	}
}

class GetPrivacyLevelRpcParser : public TrophyXmlResponseParserBase {
public:
	GetPrivacyLevelRpcParser() : m_state(-1), m_level(0) {}
	virtual ~GetPrivacyLevelRpcParser();

	virtual int OnStartElement(const char *name, int length, const BxceAttributeList *attrs);
	virtual int OnEndElement(const char *name, int length);
	virtual int OnCharacters(const char *chars, int length);

	SceInt32 m_state;
	SceUInt32 m_level;
};

GetPrivacyLevelRpcParser::~GetPrivacyLevelRpcParser()
{
}

int GetPrivacyLevelRpcParser::OnStartElement(const char *name, int length,
					     const BxceAttributeList *attrs)
{
	(void)length;
	switch (m_state) {
	case -1:
		if (sceClibStrncmp(name, "nptrophy", 9) == 0) {
			int ret = CheckResultAttribute(attrs);
			if (ret < 0)
				return ret;
			m_state = 0;
		}
		return SCE_OK;
	case 0:
		if (sceClibStrncmp(name, "level", 6) == 0)
			m_state = 1;
		return SCE_OK;
	case 1:
		return SCE_OK;
	default:
		return kTrophyErrUnknown;
	}
}

int GetPrivacyLevelRpcParser::OnEndElement(const char *name, int length)
{
	(void)length;
	switch (m_state) {
	case -1:
		return SCE_OK;
	case 0:
		if (sceClibStrncmp(name, "nptrophy", 9) == 0)
			m_state = -1;
		return SCE_OK;
	case 1:
		if (sceClibStrncmp(name, "level", 6) == 0)
			m_state = 0;
		return SCE_OK;
	default:
		return kTrophyErrUnknown;
	}
}

int GetPrivacyLevelRpcParser::OnCharacters(const char *chars, int length)
{
	(void)length;
	switch (m_state) {
	case -1:
	case 0:
		return SCE_OK;
	case 1: {
		int ret = AccumulateDecimalUint32(&m_level, chars);
		return (ret >= 0) ? SCE_OK : ret;
	}
	default:
		return kTrophyErrUnknown;
	}
}

class GetPrivacyLevelRpc : public TrophyXmlRpcBase {
public:
	GetPrivacyLevelRpc();
	virtual ~GetPrivacyLevelRpc();

	int SendRequest(TrophyHandle *handle, TrophyNetClient *client, const SceNpId *npId);
	int RecvResponse(TrophyHandle *handle, SceUInt32 *outLevel);
};

GetPrivacyLevelRpc::GetPrivacyLevelRpc()
{
}

GetPrivacyLevelRpc::~GetPrivacyLevelRpc()
{
}

int GetPrivacyLevelRpc::SendRequest(TrophyHandle *handle, TrophyNetClient *client,
				    const SceNpId *npId)
{
	int ret = BeginRequestDoc(handle, npId);
	if (ret < 0)
		return ret;
	ret = SendRequestDoc(handle, client, "/trophy/sec/get_privacy_level", true);
	return (ret >= 0) ? SCE_OK : ret;
}

int GetPrivacyLevelRpc::RecvResponse(TrophyHandle *handle, SceUInt32 *outLevel)
{
	GetPrivacyLevelRpcParser parser;
	int ret = parser.InitParser();
	if (ret < 0)
		return ret;
	ret = ReceiveAndParseResponse(handle, &parser);
	if (ret < 0)
		return ret;
	*outLevel = parser.m_level;
	return SCE_OK;
}

class SetPrivacyLevelRpcParser : public TrophyXmlResponseParserBase {
public:
	SetPrivacyLevelRpcParser() : m_state(-1), m_titleCount(0) {}
	virtual ~SetPrivacyLevelRpcParser();

	virtual int OnStartElement(const char *name, int length, const BxceAttributeList *attrs);
	virtual int OnEndElement(const char *name, int length);
	virtual int OnCharacters(const char *chars, int length);

	TrophyPrivacyTitleListParser m_titleList;
	SceInt32 m_state;
	SceUInt32 m_titleCount;
};

SetPrivacyLevelRpcParser::~SetPrivacyLevelRpcParser()
{
}

int SetPrivacyLevelRpcParser::OnStartElement(const char *name, int length,
					     const BxceAttributeList *attrs)
{
	switch (m_state) {
	case -1:
		if (sceClibStrncmp(name, "nptrophy", 9) == 0) {
			int ret = CheckResultAttribute(attrs);
			if (ret < 0)
				return ret;
			m_state = 0;
		}
		return SCE_OK;
	case 0:
		if (sceClibStrncmp(name, "title", 6) == 0) {
			m_state = 1;
		} else {
			bool active = false;
			int ret = m_titleList.OnStartElement(name, length, attrs, &active);
			if (ret < 0)
				return ret;
			if (active)
				m_state = 2;
		}
		return SCE_OK;
	case 1:
		return SCE_OK;
	case 2: {
		int ret = m_titleList.OnStartElement(name, length, attrs, NULL);
		return (ret >= 0) ? SCE_OK : ret;
	}
	default:
		return kTrophyErrUnknown;
	}
}

int SetPrivacyLevelRpcParser::OnEndElement(const char *name, int length)
{
	switch (m_state) {
	case -1:
		return SCE_OK;
	case 0:
		if (sceClibStrncmp(name, "nptrophy", 9) == 0)
			m_state = -1;
		return SCE_OK;
	case 1:
		if (sceClibStrncmp(name, "title", 6) == 0)
			m_state = 0;
		return SCE_OK;
	case 2: {
		bool done = false;
		int ret = m_titleList.OnEndElement(name, length, &done);
		if (ret < 0)
			return ret;
		if (done)
			m_state = 0;
		return SCE_OK;
	}
	default:
		return kTrophyErrUnknown;
	}
}

int SetPrivacyLevelRpcParser::OnCharacters(const char *chars, int length)
{
	switch (m_state) {
	case -1:
	case 0:
		return SCE_OK;
	case 1: {
		int ret = AccumulateDecimalUint32(&m_titleCount, chars);
		return (ret >= 0) ? SCE_OK : ret;
	}
	case 2: {
		int ret = m_titleList.OnCharacters(chars, length);
		return (ret >= 0) ? SCE_OK : ret;
	}
	default:
		return kTrophyErrUnknown;
	}
}

class SetPrivacyLevelRpc : public TrophyXmlRpcBase {
public:
	SetPrivacyLevelRpc();
	virtual ~SetPrivacyLevelRpc();

	int SendRequest(TrophyHandle *handle, TrophyNetClient *client, const SceNpId *npId,
			SceUInt32 level);
	int RecvResponse(TrophyHandle *handle);
};

SetPrivacyLevelRpc::SetPrivacyLevelRpc()
{
}

SetPrivacyLevelRpc::~SetPrivacyLevelRpc()
{
}

int SetPrivacyLevelRpc::SendRequest(TrophyHandle *handle, TrophyNetClient *client,
				    const SceNpId *npId, SceUInt32 level)
{
	int ret = BeginRequestDoc(handle, npId);
	if (ret < 0)
		return ret;
	ret = AppendPrivacyLevelElement(&m_docBuilder, 0, level);
	if (ret < 0)
		return ret;
	ret = SendRequestDoc(handle, client, "/trophy/sec/set_privacy_level", true);
	return (ret >= 0) ? SCE_OK : ret;
}

int SetPrivacyLevelRpc::RecvResponse(TrophyHandle *handle)
{
	SetPrivacyLevelRpcParser parser;
	int ret = parser.InitParser();
	if (ret < 0)
		return ret;
	ret = ReceiveAndParseResponse(handle, &parser);
	return (ret >= 0) ? SCE_OK : ret;
}
#endif /* TROPHY_NET_WITH_PRIVACY */

/* --- MultiUserTrophyRpcParser & MultiUserTrophyRpc (0x81044144..0x8104462c) --- */

class MultiUserTrophyRpcParser : public TrophyXmlResponseParserBase {
public:
	MultiUserTrophyRpcParser()
		: m_entries(NULL), m_capacity(0), m_count(0), m_curTag(-1) {}
	virtual ~MultiUserTrophyRpcParser();

	inline int InitEntries(SceUInt32 maxEntries)
	{
		SceSize bytes = maxEntries * sizeof(MeTrophySummary *);
		m_entries = static_cast<MeTrophySummary **>(npTrophyHeapAlloc(bytes));
		if (m_entries == NULL)
			return kTrophyErrOutOfMemory;
		sceClibMemset(m_entries, 0, bytes);
		m_capacity = maxEntries;
		m_count = 0;
		m_curTag = 0;
		return SCE_OK;
	}

	inline void FreeEntries()
	{
		if (m_entries != NULL) {
			for (SceUInt32 i = 0; i < m_count; ++i)
				npTrophyHeapFree(m_entries[i]);
			npTrophyHeapFree(m_entries);
			m_entries = NULL;
		}
	}

	virtual int OnStartElement(const char *name, int length, const BxceAttributeList *attrs);
	virtual int OnEndElement(const char *name, int length);
	virtual int OnCharacters(const char *chars, int length);

	MeTrophySummary **m_entries;
	SceUInt32 m_capacity;
	SceUInt32 m_count;
	SceInt32 m_curTag;
};

MultiUserTrophyRpcParser::~MultiUserTrophyRpcParser()
{
	FreeEntries();
}

int MultiUserTrophyRpcParser::OnStartElement(const char *name, int length,
					     const BxceAttributeList *attrs)
{
	int ret = CheckResultAttribute(attrs);
	if (ret < 0)
		return ret;
	if (name == NULL || length <= 0)
		return SCE_OK;

	if (sceClibStrncmp(name, "info", length) == 0) {
		BxceAttr *jidAttr = ScebXCe_2AD8DA26(attrs, "jid", 3);
		if (jidAttr == NULL)
			return kTrophyNetErrXmlParse;
		SceNpId npId;
		ret = ParseJidStringToNpId(jidAttr->value, &npId);
		if (ret < 0)
			return ret;
		if (m_count >= m_capacity)
			return kTrophyErrExceedsMax;
		MeTrophySummary *item =
			static_cast<MeTrophySummary *>(npTrophyHeapAlloc(sizeof(MeTrophySummary)));
		if (item == NULL)
			return kTrophyErrOutOfMemory;
		InitMultiUserSummaryEntry(item, &npId);
		m_entries[m_count++] = item;
		m_curTag = 0;
	} else if (m_count > 0) {
		MeTrophySummary *cur = m_entries[m_count - 1];
		if (sceClibStrncmp(name, "point", length) == 0) {
			m_curTag = 1;
			return OnMultiUserPointStart();
		} else if (sceClibStrncmp(name, "level", length) == 0) {
			m_curTag = 2;
			return OnMultiUserLevelStart(cur, attrs);
		} else if (sceClibStrncmp(name, "types", length) == 0) {
			m_curTag = 3;
			return OnMultiUserTypesStart(cur, attrs);
		}
	}
	return SCE_OK;
}

int MultiUserTrophyRpcParser::OnEndElement(const char *name, int length)
{
	(void)length;
	switch (m_curTag) {
	case -1:
		return SCE_OK;
	case 0:
		if (sceClibStrncmp(name, "nptrophy", 9) == 0)
			m_curTag = -1;
		return SCE_OK;
	case 1:
		if (sceClibStrncmp(name, "info", 5) == 0)
			m_curTag = 0;
		return SCE_OK;
	case 2:
		if (sceClibStrncmp(name, "point", 6) == 0)
			m_curTag = 1;
		return SCE_OK;
	case 3:
		if (sceClibStrncmp(name, "level", 6) == 0)
			m_curTag = 1;
		return SCE_OK;
	default:
		return kTrophyErrUnknown;
	}
}

int MultiUserTrophyRpcParser::OnCharacters(const char *chars, int length)
{
	if (chars == NULL || length <= 0 || m_count == 0)
		return SCE_OK;
	MeTrophySummary *cur = m_entries[m_count - 1];
	if (m_curTag == 1)
		return OnMultiUserPointChars(cur, chars);
	if (m_curTag == 2)
		return OnMultiUserLevelChars(cur, chars);
	return SCE_OK;
}

class MultiUserTrophyRpc : public TrophyXmlRpcBase {
public:
	MultiUserTrophyRpc();
	virtual ~MultiUserTrophyRpc();

	int SendRequest(TrophyHandle *handle, TrophyNetClient *client, const SceNpId *selfNpId,
			const SceNpId *targetNpIds, SceUInt32 reqCount);
	int RecvResponse(TrophyHandle *handle, MeTrophySummary *outInfos, SceUInt32 *ioCount);
};

MultiUserTrophyRpc::MultiUserTrophyRpc()
{
}

MultiUserTrophyRpc::~MultiUserTrophyRpc()
{
}

/* 0x810443dc */
int MultiUserTrophyRpc::SendRequest(TrophyHandle *handle, TrophyNetClient *client,
				    const SceNpId *selfNpId, const SceNpId *targetNpIds,
				    SceUInt32 reqCount)
{
	int ret = BeginRequestDoc(handle, selfNpId);
	if (ret < 0)
		return ret;

	for (SceUInt32 i = 0; i < reqCount; ++i) {
		ret = AppendQueryJidElement(&m_docBuilder, 0, &targetNpIds[i]);
		if (ret < 0)
			return ret;
	}

	ret = SendRequestDoc(handle, client, "/trophy/sec/get_multi_user_info_privacy", true);
	return (ret >= 0) ? SCE_OK : ret;
}

/* 0x8104443a */
int MultiUserTrophyRpc::RecvResponse(TrophyHandle *handle, MeTrophySummary *outInfos,
				     SceUInt32 *ioCount)
{
	MultiUserTrophyRpcParser parser;
	int ret = parser.InitParser();
	if (ret < 0)
		return ret;

	ret = parser.InitEntries(*ioCount);
	if (ret < 0)
		return ret;

	ret = ReceiveAndParseResponse(handle, &parser);
	if (ret < 0)
		return ret;

	if (*ioCount < parser.m_count)
		return kTrophyErrExceedsMax;

	for (SceUInt32 i = 0; i < parser.m_count; ++i) {
		ret = CopyMultiUserSummaryEntry(parser.m_entries[i], &outInfos[i]);
		if (ret < 0)
			return ret;
	}

	*ioCount = parser.m_count;
	return SCE_OK;
}

/* --- TrophyNetSession (0x81043b2c..0x81043d64) --- */

class TrophyNetSession : public TrophyHeapObject {
public:
	TrophyNetSession();
	virtual ~TrophyNetSession();

	int Start();
	bool IsStarted() const;
	int Stop();
	int GetMultiUserInfo(TrophyHandle *handle, const SceNpId *npIds, SceUInt32 reqCount,
			     MeTrophySummary *outInfos, SceUInt32 *outCount);
#ifdef TROPHY_NET_WITH_PRIVACY
	int GetPrivacyLevel(TrophyHandle *handle, SceInt32 *outLevel);
	int SetPrivacyLevel(TrophyHandle *handle, SceInt32 level);
#endif

private:
	TrophyNetClient *m_netClient;
	TrophyHttpConnPool *m_connPool;
};

/* 0x81043b2c */
TrophyNetSession::TrophyNetSession()
	: m_netClient(NULL), m_connPool(NULL)
{
}

/* 0x81043b40 / 0x81043b78 */
TrophyNetSession::~TrophyNetSession()
{
	Stop();
}

/* 0x81043bb4 */
int TrophyNetSession::Start()
{
	m_netClient = new TrophyNetClient();
	if (m_netClient == NULL)
		return kTrophyErrOutOfMemory;

	int ret = m_netClient->Init();
	if (ret >= 0) {
		m_connPool = new TrophyHttpConnPool();
		if (m_connPool != NULL) {
			ret = m_connPool->Init(10);
			if (ret >= 0)
				return SCE_OK;
		} else {
			ret = kTrophyErrOutOfMemory;
		}
	}

	if (m_connPool != NULL) {
		delete m_connPool;
		m_connPool = NULL;
	}
	if (m_netClient != NULL) {
		delete m_netClient;
		m_netClient = NULL;
	}
	return ret;
}

/* 0x81043c44 */
bool TrophyNetSession::IsStarted() const
{
	return m_netClient != NULL;
}

/* 0x81043c4e */
int TrophyNetSession::Stop()
{
	if (m_netClient == NULL)
		return kTrophyNetErrNotStarted;

	m_netClient->Term();
	if (m_netClient != NULL) {
		delete m_netClient;
		m_netClient = NULL;
	}
	if (m_connPool != NULL) {
		m_connPool->Term();
		delete m_connPool;
		m_connPool = NULL;
	}
	return SCE_OK;
}

/* 0x81043c88 */
int TrophyNetSession::GetMultiUserInfo(TrophyHandle *handle, const SceNpId *npIds,
				       SceUInt32 reqCount, MeTrophySummary *outInfos,
				       SceUInt32 *outCount)
{
	MultiUserTrophyRpc rpc;
	SceNpId selfNpId;
	npTrophyClearNpId(&selfNpId);

	int ret = TrophyTicketClient::FetchNpId(handle, &selfNpId);
	if (ret < 0)
		return ret;

	SceNpId validatedNpId;
	ret = npTrophyCopyNonEmptyNpId(&selfNpId, &validatedNpId);
	if (ret < 0)
		return ret;

	ret = rpc.SendRequest(handle, m_netClient, &validatedNpId, npIds, reqCount);
	if (ret < 0)
		return ret;

	SceUInt32 count = reqCount;
	ret = rpc.RecvResponse(handle, outInfos, &count);
	if (ret < 0)
		return ret;

	*outCount = count;
	return SCE_OK;
}

#ifdef TROPHY_NET_WITH_PRIVACY
int TrophyNetSession::GetPrivacyLevel(TrophyHandle *handle, SceInt32 *outLevel)
{
	GetPrivacyLevelRpc rpc;
	SceNpId selfNpId;
	npTrophyClearNpId(&selfNpId);

	int ret = TrophyTicketClient::FetchNpId(handle, &selfNpId);
	if (ret < 0)
		return ret;

	SceNpId validatedNpId;
	ret = npTrophyCopyNonEmptyNpId(&selfNpId, &validatedNpId);
	if (ret < 0)
		return ret;

	ret = rpc.SendRequest(handle, m_netClient, &validatedNpId);
	if (ret < 0)
		return ret;

	SceUInt32 wireLevel = 0;
	ret = rpc.RecvResponse(handle, &wireLevel);
	if (ret < 0)
		return ret;

	switch (wireLevel) {
	case 1:
		*outLevel = 1;
		break;
	case 10:
		*outLevel = 2;
		break;
	case 20:
		*outLevel = 3;
		break;
	case 99:
		*outLevel = 4;
		break;
	default:
		*outLevel = 0;
		break;
	}
	return SCE_OK;
}

int TrophyNetSession::SetPrivacyLevel(TrophyHandle *handle, SceInt32 level)
{
	SetPrivacyLevelRpc rpc;
	SceNpId selfNpId;
	npTrophyClearNpId(&selfNpId);

	int ret = TrophyTicketClient::FetchNpId(handle, &selfNpId);
	if (ret < 0)
		return ret;

	SceNpId validatedNpId;
	ret = npTrophyCopyNonEmptyNpId(&selfNpId, &validatedNpId);
	if (ret < 0)
		return ret;

	SceUInt32 wireLevel = 0;
	switch (level) {
	case 1:
		wireLevel = 1;
		break;
	case 2:
		wireLevel = 10;
		break;
	case 3:
		wireLevel = 20;
		break;
	case 4:
		wireLevel = 99;
		break;
	default:
		wireLevel = 0;
		break;
	}

	ret = rpc.SendRequest(handle, m_netClient, &validatedNpId, wireLevel);
	if (ret < 0)
		return ret;

	ret = rpc.RecvResponse(handle);
	return (ret >= 0) ? SCE_OK : ret;
}
#endif /* TROPHY_NET_WITH_PRIVACY */

/* --- Pooled Handle & Context objects (0x81037768..0x810379e0) --- */

static SceInt32 s_nextHandleSeq = 0;
static SceInt32 s_nextCtxSeq = 0;

/* 0x81037768 */
static SceInt32 AllocNextHandleId()
{
	SceInt32 id = (++s_nextHandleSeq & 0x0013FFFF) | 1;
	return id;
}

/* 0x8103778a */
static SceInt32 AllocNextContextId()
{
	SceInt32 id = (++s_nextCtxSeq & 0x0017FFFF) | 1;
	return id;
}

template <typename T>
class TrophyPooledItem : public TrophyHeapObject {
public:
	TrophyPooledItem()
		: m_id(0), m_destroying(false), m_busy(true), m_idleNotified(false),
		  m_reserved(0), m_inPool(false), m_refCount(0), m_pool(NULL), m_slot(NULL) {}
	virtual ~TrophyPooledItem()
	{
		if (m_slot != NULL) {
			*m_slot = NULL;
			m_slot = NULL;
		}
	}

	virtual bool Equals(const TrophyPooledItem &other) const { return m_id == other.m_id; }
	virtual void OnAdded() {}
	virtual void OnRemoved() {}
	virtual void OnIdle() {}

	SceInt32 m_id;
	bool m_destroying;
	bool m_busy;
	bool m_idleNotified;
	SceInt32 m_reserved;
	bool m_inPool;
	SceInt32 m_refCount;
	void *m_pool;
	T **m_slot;
};

class TrophyNetHandleObj : public TrophyPooledItem<TrophyNetHandleObj> {
public:
	TrophyNetHandleObj();
	virtual ~TrophyNetHandleObj();

	int Init();
	TrophyHandle *GetHandle() const { return m_handle; }

private:
	TrophyHandle *m_handle;
};

/* 0x810377b0 */
TrophyNetHandleObj::TrophyNetHandleObj()
	: m_handle(NULL)
{
}

/* 0x810377d8 / 0x8103781e */
TrophyNetHandleObj::~TrophyNetHandleObj()
{
	if (m_handle != NULL)
		delete m_handle;
}

/* 0x8103786a */
int TrophyNetHandleObj::Init()
{
	m_handle = new TrophyHandle();
	if (m_handle == NULL)
		return kTrophyErrOutOfMemory;
	int ret = m_handle->Init();
	if (ret < 0) {
		delete m_handle;
		m_handle = NULL;
	}
	return ret;
}

class TrophyNetContextObj : public TrophyPooledItem<TrophyNetContextObj> {
public:
	TrophyNetContextObj();
	virtual ~TrophyNetContextObj();

	int Init();
	int Start();
	int Stop();
	TrophyNetSession *GetSession() const { return m_session; }

private:
	TrophyNetSession *m_session;
};

/* 0x810378bc */
TrophyNetContextObj::TrophyNetContextObj()
	: m_session(NULL)
{
}

/* 0x810378e4 / 0x8103792e */
TrophyNetContextObj::~TrophyNetContextObj()
{
	if (m_session != NULL) {
		m_session->Stop();
		delete m_session;
	}
}

/* 0x8103797e */
int TrophyNetContextObj::Init()
{
	m_session = new TrophyNetSession();
	if (m_session == NULL)
		return kTrophyErrOutOfMemory;
	return SCE_OK;
}

/* 0x810379ae */
int TrophyNetContextObj::Start()
{
	return m_session->Start();
}

/* 0x810379be */
int TrophyNetContextObj::Stop()
{
	if (!m_session->IsStarted())
		return kTrophyErrNotStarted;
	m_session->Stop();
	return SCE_OK;
}

/* --- NpTrophyNetManager (0x81037068..0x81037768) --- */

class NpTrophyNetManager : public TrophyHeapObject {
public:
	static const SceUInt32 kMaxHandles  = 16u;
	static const SceUInt32 kMaxContexts = 4u;

	NpTrophyNetManager();
	virtual ~NpTrophyNetManager();

	int Init();
	int Term();
	int CreateHandle(TrophyNetHandleObj **outObj);
	int AcquireHandle(SceInt32 handleId, TrophyNetHandleObj **outObj);
	int CreateContext(SceInt32 *outCtxId);
	int AcquireContext(SceInt32 ctxId, TrophyNetContextObj **outObj);
	inline void ReleaseHandle(TrophyNetHandleObj *obj)
	{
		if (obj == NULL)
			return;
		m_handlePoolLock->Lock();
		--obj->m_refCount;
		if (obj->m_refCount <= 0) {
			if (obj->m_inPool && !obj->m_destroying) {
				if (!obj->m_busy) {
					if (!obj->m_idleNotified)
						obj->OnIdle();
					obj->m_idleNotified = true;
				}
			} else {
				--m_handleCount;
				obj->OnRemoved();
				delete obj;
			}
		}
		m_handlePoolLock->Unlock();
	}

	inline void ReleaseContext(TrophyNetContextObj *obj)
	{
		if (obj == NULL)
			return;
		m_ctxPoolLock->Lock();
		--obj->m_refCount;
		if (obj->m_refCount <= 0) {
			if (obj->m_inPool && !obj->m_destroying) {
				if (!obj->m_busy) {
					if (!obj->m_idleNotified)
						obj->OnIdle();
					obj->m_idleNotified = true;
				}
			} else {
				--m_ctxCount;
				obj->OnRemoved();
				delete obj;
			}
		}
		m_ctxPoolLock->Unlock();
	}

	SceInt32 m_inited;
	TrophyLwMutex m_mutex;
	TrophyLwMutex *m_handlePoolLock;
	TrophyNetHandleObj *m_handles[kMaxHandles];
	SceUInt32 m_handleCap;
	SceUInt32 m_handleCount;
	TrophyLwMutex *m_ctxPoolLock;
	TrophyNetContextObj *m_contexts[kMaxContexts];
	SceUInt32 m_ctxCap;
	SceUInt32 m_ctxCount;
};

/* 0x81037068 */
NpTrophyNetManager::NpTrophyNetManager()
	: m_inited(0),
	  m_handlePoolLock(NULL),
	  m_handleCap(kMaxHandles),
	  m_handleCount(0),
	  m_ctxPoolLock(NULL),
	  m_ctxCap(kMaxContexts),
	  m_ctxCount(0)
{
	sceClibMemset(m_handles, 0, sizeof(m_handles));
	sceClibMemset(m_contexts, 0, sizeof(m_contexts));
}

/* 0x810370ac / 0x8103712a */
NpTrophyNetManager::~NpTrophyNetManager()
{
	for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
		if (m_contexts[i] != NULL) {
			delete m_contexts[i];
			m_contexts[i] = NULL;
		}
	}
	for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
		if (m_handles[i] != NULL) {
			delete m_handles[i];
			m_handles[i] = NULL;
		}
	}
}

/* 0x8103713c */
int NpTrophyNetManager::Init()
{
	if (m_inited != 0)
		return kTrophyErrAlreadyInit;
	int ret = m_mutex.Init("SceNpTrophyNet", true);
	if (ret < 0)
		return ret;
	m_handlePoolLock = &m_mutex;
	m_ctxPoolLock = &m_mutex;
	m_inited = 1;
	return SCE_OK;
}

/* 0x810371a8 */
int NpTrophyNetManager::Term()
{
	if (m_inited == 0)
		return kTrophyErrNotInit;
	m_mutex.Term();
	m_inited = 0;
	return SCE_OK;
}

/* 0x810371c8 */
int NpTrophyNetManager::CreateHandle(TrophyNetHandleObj **outObj)
{
	TrophyNetHandleObj *obj = new TrophyNetHandleObj();
	if (obj == NULL)
		return kTrophyErrOutOfMemory;

	int ret = obj->Init();
	if (ret < 0) {
		delete obj;
		return ret;
	}

	if (m_handlePoolLock == NULL) {
		delete obj;
		return kTrophyNetErrMaxReached;
	}

	m_handlePoolLock->Lock();
	SceUInt32 slot = kMaxHandles;
	for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
		if (m_handles[i] == NULL) {
			slot = i;
			break;
		}
	}
	if (slot >= kMaxHandles) {
		m_handlePoolLock->Unlock();
		delete obj;
		return kTrophyNetErrMaxReached;
	}

	SceInt32 id;
	for (;;) {
		id = AllocNextHandleId();
		bool dup = false;
		for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
			if (m_handles[i] != NULL && m_handles[i]->m_id == id &&
			    m_handles[i]->m_inPool) {
				dup = true;
				break;
			}
		}
		if (!dup)
			break;
	}

	obj->m_id = id;
	obj->m_inPool = true;
	obj->m_refCount = 1;
	obj->m_pool = &m_handlePoolLock;
	obj->m_slot = &m_handles[slot];
	m_handles[slot] = obj;
	++m_handleCount;
	*outObj = obj;
	m_handlePoolLock->Unlock();
	return SCE_OK;
}

/* 0x810373b6 */
int NpTrophyNetManager::AcquireHandle(SceInt32 handleId, TrophyNetHandleObj **outObj)
{
	m_handlePoolLock->Lock();
	for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
		TrophyNetHandleObj *obj = m_handles[i];
		if (obj != NULL && obj->m_id == handleId && obj->m_inPool && !obj->m_destroying) {
			++obj->m_refCount;
			*outObj = obj;
			m_handlePoolLock->Unlock();
			return SCE_OK;
		}
	}
	m_handlePoolLock->Unlock();
	return kTrophyNetErrBadHandle;
}

/* 0x81037498 */
int NpTrophyNetManager::CreateContext(SceInt32 *outCtxId)
{
	TrophyNetContextObj *obj = new TrophyNetContextObj();
	if (obj == NULL)
		return kTrophyErrOutOfMemory;

	int ret = obj->Init();
	if (ret < 0) {
		delete obj;
		return ret;
	}

	if (m_ctxPoolLock == NULL) {
		delete obj;
		return kTrophyNetErrMaxReached;
	}

	m_ctxPoolLock->Lock();
	SceUInt32 slot = kMaxContexts;
	for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
		if (m_contexts[i] == NULL) {
			slot = i;
			break;
		}
	}
	if (slot >= kMaxContexts) {
		m_ctxPoolLock->Unlock();
		delete obj;
		return kTrophyNetErrMaxReached;
	}

	SceInt32 id;
	for (;;) {
		id = AllocNextContextId();
		bool dup = false;
		for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
			if (m_contexts[i] != NULL && m_contexts[i]->m_id == id &&
			    m_contexts[i]->m_inPool) {
				dup = true;
				break;
			}
		}
		if (!dup)
			break;
	}

	obj->m_id = id;
	obj->m_inPool = true;
	obj->m_pool = &m_ctxPoolLock;
	obj->m_slot = &m_contexts[slot];
	m_contexts[slot] = obj;
	++m_ctxCount;
	*outCtxId = id;
	m_ctxPoolLock->Unlock();
	return SCE_OK;
}

/* 0x81037686 */
int NpTrophyNetManager::AcquireContext(SceInt32 ctxId, TrophyNetContextObj **outObj)
{
	m_ctxPoolLock->Lock();
	for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
		TrophyNetContextObj *obj = m_contexts[i];
		if (obj != NULL && obj->m_id == ctxId && obj->m_inPool && !obj->m_destroying) {
			++obj->m_refCount;
			*outObj = obj;
			m_ctxPoolLock->Unlock();
			return SCE_OK;
		}
	}
	m_ctxPoolLock->Unlock();
	return kTrophyNetErrBadCtx;
}

/* --- NpTrophyClientManager & IPC client (0x810379e2..0x81037fe0) --- */

struct TrophyClientHandlePool {
	TrophyClientHandlePool();
	TrophyLwMutex *lock;
	TrophyPooledItem<TrophyNetHandleObj> *slots[16];
	SceUInt32 capacity;
	SceUInt32 count;
	SceUInt32 reserved[2];
};

/* 0x81037e04 */
TrophyClientHandlePool::TrophyClientHandlePool()
	: lock(NULL), capacity(16), count(0)
{
	sceClibMemset(reserved, 0, sizeof(reserved));
}

struct TrophyClientContextPool {
	TrophyClientContextPool();
	TrophyLwMutex *lock;
	TrophyPooledItem<TrophyNetContextObj> *slots[4];
	SceUInt32 capacity;
	SceUInt32 count;
	SceUInt32 reserved[2];
};

/* 0x81037de4 */
TrophyClientContextPool::TrophyClientContextPool()
	: lock(NULL), capacity(4), count(0)
{
	sceClibMemset(reserved, 0, sizeof(reserved));
}

class NpTrophyClientManager : public TrophyHeapObject {
public:
	NpTrophyClientManager();
	virtual ~NpTrophyClientManager();

	int Init();
	int Term();

private:
	SceInt32 m_inited;
	TrophyLwMutex m_mutex;
	TrophyClientHandlePool m_handlePool;
	TrophyClientContextPool m_ctxPool;
};

/* 0x81037ba4 */
NpTrophyClientManager::NpTrophyClientManager()
	: m_inited(0)
{
}

/* 0x81037bd8 / 0x81037c3c */
NpTrophyClientManager::~NpTrophyClientManager()
{
	for (SceUInt32 i = 0; i < 4u; ++i) {
		if (m_ctxPool.slots[i] != NULL) {
			delete m_ctxPool.slots[i];
			m_ctxPool.slots[i] = NULL;
		}
	}
	for (SceUInt32 i = 0; i < 16u; ++i) {
		if (m_handlePool.slots[i] != NULL) {
			delete m_handlePool.slots[i];
			m_handlePool.slots[i] = NULL;
		}
	}
}

/* 0x81037c4e */
int NpTrophyClientManager::Init()
{
	if (m_inited != 0)
		return kTrophyErrAlreadyInit;
	int ret = m_mutex.Init("SceNpTrophyClient", true);
	if (ret < 0)
		return ret;
	m_handlePool.lock = &m_mutex;
	sceClibMemset(m_handlePool.slots, 0, sizeof(m_handlePool.slots));
	m_ctxPool.lock = &m_mutex;
	sceClibMemset(m_ctxPool.slots, 0, sizeof(m_ctxPool.slots));
	m_inited = 1;
	return SCE_OK;
}

/* 0x81037ca8 */
int NpTrophyClientManager::Term()
{
	if (m_inited == 0)
		return kTrophyErrNotInit;
	m_mutex.Lock();

	SceInt32 activeHandles = 0;
	m_handlePool.lock->Lock();
	for (SceUInt32 i = 0; i < 16u; ++i) {
		if (m_handlePool.slots[i] != NULL)
			activeHandles += m_handlePool.slots[i]->m_refCount;
	}
	m_handlePool.lock->Unlock();
	if (activeHandles > 0) {
		m_mutex.Unlock();
		return kTrophyErrBusy;
	}

	SceInt32 activeCtxs = 0;
	m_ctxPool.lock->Lock();
	for (SceUInt32 i = 0; i < 4u; ++i) {
		if (m_ctxPool.slots[i] != NULL)
			activeCtxs += m_ctxPool.slots[i]->m_refCount;
	}
	m_ctxPool.lock->Unlock();
	if (activeCtxs > 0) {
		m_mutex.Unlock();
		return kTrophyErrBusy;
	}

	m_ctxPool.lock->Lock();
	for (SceUInt32 i = 0; i < 4u; ++i) {
		TrophyPooledItem<TrophyNetContextObj> *item = m_ctxPool.slots[i];
		if (item != NULL) {
			item->m_inPool = false;
			if (item->m_refCount <= 0) {
				--m_ctxPool.count;
				item->OnRemoved();
				delete item;
			}
		}
	}
	m_ctxPool.lock->Unlock();

	m_handlePool.lock->Lock();
	for (SceUInt32 i = 0; i < 16u; ++i) {
		TrophyPooledItem<TrophyNetHandleObj> *item = m_handlePool.slots[i];
		if (item != NULL) {
			item->m_inPool = false;
			if (item->m_refCount <= 0) {
				--m_handlePool.count;
				item->OnRemoved();
				delete item;
			}
		}
	}
	m_handlePool.lock->Unlock();

	m_mutex.Unlock();
	m_mutex.Term();
	m_inited = 0;
	return SCE_OK;
}

static SceUID s_trophyMemId = -1;
static SceUInt32 s_trophyInitState = 0;
static NpTrophyClientManager *s_trophyClientMgr = NULL;
static BlockingIpc::Client *s_trophyIpcClient = NULL;

static SceUID s_trophyNetMemId = -1;
static SceUInt32 s_trophyNetInitState = 0;
static NpTrophyNetManager *s_trophyNetMgr = NULL;

/* 0x81037e24 */
static int NpTrophyIpcConnectImpl()
{
	if (s_trophyIpcClient != NULL)
		return kTrophyErrAlreadyInit;

	BlockingIpc::Client *client = NULL;
	BlockingIpc::Client::Config cfg;
	sceClibMemset(&cfg, 0, sizeof(cfg));
	cfg.budget = 2;
	sceClibStrncpy(cfg.name, "SceNpTrophy", 16);
	cfg.slotCount = 32;
	cfg.blockingIpcCount = 4;
	cfg.maxBlockingInSize = 4096;
	cfg.maxBlockingOutSize = 4096;
	cfg.asyncCallCount = 4;
	cfg.maxAsyncCallInSize = 4096;
	cfg.maxAsyncCallOutSize = 4096;
	cfg.syncCallCount = 4;
	cfg.maxSyncCallInSize = 4096;
	cfg.maxSyncCallOutSize = 4096;
	cfg.msgQueueCount = 1;
	cfg.msgQueue[0].msgSize = 256;
	cfg.msgQueue[0].msgCount = 32;

	SceSize bufSize = BlockingIpc::Client::getBufferSize(&cfg);
	void *mem = npTrophyHeapAlloc(bufSize);
	if (mem == NULL)
		return kTrophyErrOutOfMemory;

	int ret = BlockingIpc::Client::create(&client, &cfg, mem);
	if (ret < 0) {
		npTrophyHeapFree(mem);
		return ret;
	}

	int connRet = client->connect();
	if (connRet >= 0) {
		s_trophyIpcClient = client;
		return connRet;
	}

	if (client != NULL)
		client->destroy();
	npTrophyHeapFree(mem);
	return kTrophyErrUnknown;
}

/* 0x81037f70 */
static int NpTrophyIpcConnect()
{
	int ret = NpTrophyIpcConnectImpl();
	return (ret >= 0) ? SCE_OK : ret;
}

/* 0x81037f82 */
static int NpTrophyIpcTerm()
{
	if (s_trophyIpcClient == NULL)
		return kTrophyErrNotInit;

	int ret = s_trophyIpcClient->disconnect();
	if (ret == kIpmiErrSessionBusy)
		return kTrophyErrBusy;
	if (ret < 0)
		return ret;

	s_trophyIpcClient->destroy();
	npTrophyHeapFree(s_trophyIpcClient);
	s_trophyIpcClient = NULL;
	return SCE_OK;
}

/* 0x81036794 */
static int NpTrophyNetCheckInit()
{
	return (s_trophyNetInitState != 0) ? SCE_OK : kTrophyNetErrNotInit;
}

/* 0x81036948 */
static SceInt32 TrophyNetCreateContextImpl(SceInt32 *outCtxId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	ret = s_trophyNetMgr->CreateContext(outCtxId);
	if (ret < 0)
		return ret;

	TrophyNetContextObj *ctxObj = NULL;
	ret = s_trophyNetMgr->AcquireContext(*outCtxId, &ctxObj);
	if (ret < 0)
		return ret;

	ret = ctxObj->Start();
	s_trophyNetMgr->ReleaseContext(ctxObj);
	if (ret < 0) {
		TrophyNetDestroyContext(*outCtxId);
		return ret;
	}
	return SCE_OK;
}

/* 0x81036c86 */
static SceInt32 TrophyNetGetMultiUserInfoImpl(SceInt32 handleId, SceInt32 ctxId,
					      const SceNpId *npIds, SceUInt32 reqCount,
					      MeTrophySummary *outInfos, SceUInt32 *outCount)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	TrophyNetHandleObj *hObj = NULL;
	TrophyNetContextObj *cObj = NULL;
	s_trophyNetMgr->m_mutex.Lock();
	ret = s_trophyNetMgr->AcquireHandle(handleId, &hObj);
	if (ret >= 0) {
		ret = s_trophyNetMgr->AcquireContext(ctxId, &cObj);
		s_trophyNetMgr->m_mutex.Unlock();
		if (ret >= 0) {
			ret = cObj->GetSession()->GetMultiUserInfo(
				hObj->GetHandle(), npIds, reqCount, outInfos, outCount);
		}
	} else {
		s_trophyNetMgr->m_mutex.Unlock();
	}

	s_trophyNetMgr->ReleaseContext(cObj);
	s_trophyNetMgr->ReleaseHandle(hObj);
	return (ret >= 0) ? SCE_OK : ret;
}

#ifdef TROPHY_NET_WITH_PRIVACY
static SceInt32 TrophyNetGetPrivacyLevelImpl(SceInt32 handleId, SceInt32 ctxId, SceInt32 *outLevel)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	TrophyNetHandleObj *hObj = NULL;
	TrophyNetContextObj *cObj = NULL;
	s_trophyNetMgr->m_mutex.Lock();
	ret = s_trophyNetMgr->AcquireHandle(handleId, &hObj);
	if (ret < 0) {
		s_trophyNetMgr->m_mutex.Unlock();
		s_trophyNetMgr->ReleaseContext(cObj);
		s_trophyNetMgr->ReleaseHandle(hObj);
		return ret;
	}
	ret = s_trophyNetMgr->AcquireContext(ctxId, &cObj);
	if (ret < 0) {
		s_trophyNetMgr->m_mutex.Unlock();
		s_trophyNetMgr->ReleaseContext(cObj);
		s_trophyNetMgr->ReleaseHandle(hObj);
		return ret;
	}
	s_trophyNetMgr->m_mutex.Unlock();

	ret = cObj->GetSession()->GetPrivacyLevel(hObj->GetHandle(), outLevel);
	if (ret < 0) {
		s_trophyNetMgr->ReleaseContext(cObj);
		s_trophyNetMgr->ReleaseHandle(hObj);
		return ret;
	}
	s_trophyNetMgr->ReleaseContext(cObj);
	s_trophyNetMgr->ReleaseHandle(hObj);
	return SCE_OK;
}

static SceInt32 TrophyNetSetPrivacyLevelImpl(SceInt32 handleId, SceInt32 ctxId, SceInt32 level)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	TrophyNetHandleObj *hObj = NULL;
	TrophyNetContextObj *cObj = NULL;
	s_trophyNetMgr->m_mutex.Lock();
	ret = s_trophyNetMgr->AcquireHandle(handleId, &hObj);
	if (ret < 0) {
		s_trophyNetMgr->m_mutex.Unlock();
		s_trophyNetMgr->ReleaseContext(cObj);
		s_trophyNetMgr->ReleaseHandle(hObj);
		return ret;
	}
	ret = s_trophyNetMgr->AcquireContext(ctxId, &cObj);
	if (ret < 0) {
		s_trophyNetMgr->m_mutex.Unlock();
		s_trophyNetMgr->ReleaseContext(cObj);
		s_trophyNetMgr->ReleaseHandle(hObj);
		return ret;
	}
	s_trophyNetMgr->m_mutex.Unlock();

	ret = cObj->GetSession()->SetPrivacyLevel(hObj->GetHandle(), level);
	if (ret < 0) {
		s_trophyNetMgr->ReleaseContext(cObj);
		s_trophyNetMgr->ReleaseHandle(hObj);
		return ret;
	}
	s_trophyNetMgr->ReleaseContext(cObj);
	s_trophyNetMgr->ReleaseHandle(hObj);
	return SCE_OK;
}
#endif /* TROPHY_NET_WITH_PRIVACY */

} /* namespace */

/* --- Public embedded Trophy / TrophyNet client entry points --- */

/* 0x810379e2 */
SceInt32 TrophyClientInit(const void *opt)
{
	if (s_trophyInitState != 0)
		return kTrophyErrAlreadyInit;
	if (opt != NULL)
		return kTrophyErrInvalidArg;

	SceUID memId = sceKernelAllocMemBlock(
		"SceNpTrophy", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, 0x80000u, NULL);
	if (memId < 0)
		return memId;

	void *base = NULL;
	int ret = sceKernelGetMemBlockBase(memId, &base);
	if (ret < 0) {
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	ret = npTrophyHeapInit(base, 0x80000u);
	if (ret < 0) {
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	ret = NpTrophyIpcConnect();
	if (ret < 0) {
		npTrophyHeapTerm();
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	NpTrophyClientManager *mgr = new NpTrophyClientManager();
	if (mgr == NULL) {
		NpTrophyIpcTerm();
		npTrophyHeapTerm();
		sceKernelFreeMemBlock(memId);
		return kTrophyErrOutOfMemory;
	}

	ret = mgr->Init();
	if (ret < 0) {
		delete mgr;
		NpTrophyIpcTerm();
		npTrophyHeapTerm();
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	s_trophyMemId = memId;
	s_trophyClientMgr = mgr;
	s_trophyInitState = 0x01000003u;
	return SCE_OK;
}

/* 0x81037b12 */
SceInt32 TrophyClientTerm()
{
	if (s_trophyInitState == 0)
		return kTrophyErrNotInit;

	int ret = s_trophyClientMgr->Term();
	if (ret < 0)
		return ret;

	ret = NpTrophyIpcTerm();
	if (ret < 0)
		return ret;

	delete s_trophyClientMgr;
	s_trophyClientMgr = NULL;

	npTrophyHeapTerm();

	if (s_trophyMemId >= 0) {
		sceKernelFreeMemBlock(s_trophyMemId);
		s_trophyMemId = -1;
	}
	s_trophyInitState = 0;
	return SCE_OK;
}

/* 0x81038174 */
static bool TrophyHeapIsInitialized()
{
	return s_trophyInitState != 0;
}

/* 0x810367ae */
SceInt32 TrophyNetInit(const void *opt)
{
	(void)opt;
	if (s_trophyNetInitState != 0)
		return kTrophyNetErrAlready;

	bool ownHeap = false;
	SceUID memId = -1;
	if (!TrophyHeapIsInitialized()) {
		memId = sceKernelAllocMemBlock(
			"SceNpTrophyNet", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, 0x40000u, NULL);
		if (memId < 0)
			return memId;
		void *base = NULL;
		int ret = sceKernelGetMemBlockBase(memId, &base);
		if (ret < 0 || npTrophyHeapInit(base, 0x40000u) < 0) {
			sceKernelFreeMemBlock(memId);
			return (ret < 0) ? ret : kTrophyErrOutOfMemory;
		}
		ownHeap = true;
	}

	NpTrophyNetManager *mgr = new NpTrophyNetManager();
	if (mgr == NULL) {
		if (ownHeap) {
			npTrophyHeapTerm();
			sceKernelFreeMemBlock(memId);
		}
		return kTrophyErrOutOfMemory;
	}

	int ret = mgr->Init();
	if (ret < 0) {
		delete mgr;
		if (ownHeap) {
			npTrophyHeapTerm();
			sceKernelFreeMemBlock(memId);
		}
		return ret;
	}

	s_trophyNetMemId = memId;
	s_trophyNetMgr = mgr;
	s_trophyNetInitState = 0x01000000u | (ownHeap ? 1u : 0u);
	return SCE_OK;
}

/* 0x810368b8 */
SceInt32 TrophyNetTerm()
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	ret = s_trophyNetMgr->Term();
	if (ret < 0)
		return ret;

	delete s_trophyNetMgr;
	s_trophyNetMgr = NULL;

	if ((s_trophyNetInitState & 1u) != 0)
		npTrophyHeapTerm();

	if (s_trophyNetMemId >= 0) {
		sceKernelFreeMemBlock(s_trophyNetMemId);
		s_trophyNetMemId = -1;
	}
	s_trophyNetInitState = 0;
	return SCE_OK;
}

/* 0x81036b1e */
SceInt32 TrophyNetCreateContext(SceInt32 *outCtxId)
{
	int ret = TrophyNetCreateContextImpl(outCtxId);
	return (ret >= 0) ? SCE_OK : ret;
}

/* 0x81036b2c */
SceInt32 TrophyNetDestroyContext(SceInt32 ctxId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	TrophyNetContextObj *obj = NULL;
	ret = s_trophyNetMgr->AcquireContext(ctxId, &obj);
	if (ret < 0)
		return ret;

	obj->m_destroying = true;
	obj->Stop();
	obj->m_inPool = false;
	s_trophyNetMgr->ReleaseContext(obj);
	return SCE_OK;
}

/* 0x810363c8 */
SceInt32 TrophyNetCreateHandle(SceInt32 *outHandleId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret >= 0) {
		s_trophyNetMgr->m_mutex.Lock();
		TrophyNetHandleObj *obj = NULL;
		ret = s_trophyNetMgr->CreateHandle(&obj);
		if (ret >= 0) {
			*outHandleId = obj->m_id;
			s_trophyNetMgr->ReleaseHandle(obj);
			obj = NULL;
			s_trophyNetMgr->m_mutex.Unlock();
			ret = 0;
		} else {
			s_trophyNetMgr->ReleaseHandle(obj);
			obj = NULL;
			s_trophyNetMgr->m_mutex.Unlock();
		}
	}
	return (ret >= 0) ? 0 : ret;
}

/* 0x810364f2 */
SceInt32 TrophyNetDestroyHandle(SceInt32 handleId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	TrophyNetHandleObj *obj = NULL;
	ret = s_trophyNetMgr->AcquireHandle(handleId, &obj);
	if (ret < 0)
		return ret;

	if (obj->GetHandle() != NULL)
		obj->GetHandle()->Term();
	obj->m_destroying = true;
	obj->m_inPool = false;
	s_trophyNetMgr->ReleaseHandle(obj);
	return SCE_OK;
}

/* 0x81036658 */
SceInt32 TrophyNetAbortHandle(SceInt32 handleId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	TrophyNetHandleObj *obj = NULL;
	ret = s_trophyNetMgr->AcquireHandle(handleId, &obj);
	if (ret < 0)
		return ret;

	if (obj->GetHandle() != NULL)
		obj->GetHandle()->Cancel(kTrophyErrAborted);
	s_trophyNetMgr->ReleaseHandle(obj);
	return SCE_OK;
}

/* 0x8103700c */
SceInt32 TrophyNetGetMultiUserInfo(SceInt32 handleId, SceInt32 ctxId, const SceNpId *npIds,
				   SceUInt32 reqCount, MeTrophySummary *outInfos,
				   SceUInt32 *outCount)
{
	int ret = TrophyNetGetMultiUserInfoImpl(handleId, ctxId, npIds, reqCount, outInfos, outCount);
	return (ret >= 0) ? SCE_OK : ret;
}

#ifdef TROPHY_NET_WITH_PRIVACY
SceInt32 TrophyNetGetPrivacyLevel(SceInt32 handleId, SceInt32 ctxId, SceInt32 *outLevel)
{
	int ret = TrophyNetGetPrivacyLevelImpl(handleId, ctxId, outLevel);
	return (ret >= 0) ? SCE_OK : ret;
}

SceInt32 TrophyNetSetPrivacyLevel(SceInt32 handleId, SceInt32 ctxId, SceInt32 level)
{
	int ret = TrophyNetSetPrivacyLevelImpl(handleId, ctxId, level);
	return (ret >= 0) ? SCE_OK : ret;
}
#endif /* TROPHY_NET_WITH_PRIVACY */

/* 0x81037028 */
SceInt32 TrophyNetCheckNpEnv(bool *outValid)
{
	if (outValid == NULL)
		return kTrophyErrInvalidArg;
	*outValid = false;
	char envBuf[20];
	int ret = npTrophyGetNpEnvironment(envBuf);
	if (ret < 0)
		return ret;
	*outValid = npTrophyIsValidNpEnvironment(envBuf);
	return SCE_OK;
}

} /* namespace fl_dlg */
