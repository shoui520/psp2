/*
 * np_push_packet.cpp
 * JSON packet builder and parser for np_push_vsh.
 */
#include "../np_push_internal.h"

extern "C" {
extern void SceNpCommonPs4_FAE00F18(void *parser, void *alloc, const void *cfg);
extern int SceNpCommonPs4_9A770D9A(void *parser, const void *buf, SceSize size);
extern int SceNpCommonPs4_B3078188(void *parser, void **outObj);
extern void SceNpCommonPs4_B09D64DB(void *parser);
extern int SceNpCommonPs4_066F0583(void *obj, const char *key, int *outVal);
extern void SceNpCommonPs4_4A1E54C6(void *serializer, void *obj);
extern int SceNpCommonPs4_5F8A1E12(void *serializer);
extern int SceNpCommonPs4_4A94BDE6(void *serializer, void *buf, SceSize size, int *outLen);
extern void SceNpCommonPs4_74F1FA26(void *serializer);
extern void SceNpCommonPs4_D309C0B3(void *obj, void *alloc, int flags);
extern int SceNpCommonPs4_977CBCE6(void *obj, const char *key, const char *val, int flags);
extern int SceNpCommonPs4_13B11D92(void *obj, const char *key, int val, int flags);
extern int SceNpCommonPs4_8E8E16FF(void *obj, const char *key, int val, int flags);
extern int SceNpCommonPs4_27F98F80(void *obj, const char *key, SceUInt64 val, int flags);
extern void SceNpCommonPs4_108738F2(void *pkt);
extern void SceNpCommonPs4_BA23AD76(void *pkt);
extern int SceNpCommonPs4_C47C2F93(void *obj, const char *key, void **outSub);
extern int SceNpCommonPs4_42CAF6ED(void *obj, const char *key);
extern int SceNpCommonPs4_64EE86C7(void *obj, const char *key, int *outVal);
extern void *SceNpCommonPs4_E8740CE6(void *obj, const char *key);
extern const char *SceNpCommonPs4_ED539A9D(void *strObj);
extern int SceNpCommonPs4_86E584A0(void *strObj, char *outBuf, SceSize maxLen);
extern void *SceNpCommonPs4_C4525618(void *obj, const char *key);
extern int SceNpCommonPs4_63174832(void *obj, const char *key, void *outAccountId);
extern void SceNpCommonPs4_79576C83(void *commId);
extern int SceNpCommonPs4_54F72557(void *commId, const char *str);
extern void SceNpCommonPs4_511C5E91(void *commId);
extern int SceNpCommonPs4_9C3F1645(void *arrObj);
extern void *SceNpCommonPs4_24D09586(void *arrObj, int index, void *outElem);
}

namespace sce {
namespace Np {
namespace Push {

static const char *const kNpPushPacketFile =
	"W:\\Build\\" NP_PUSH_BUILD_ID "\\vsh\\app\\common\\src\\np\\np_push_vsh\\core\\np_push_packet.cpp";

static int s_packetSeqId = 0;
static int s_tranSeqId = 0;

struct JsonSchemaEntry {
	int a;
	int b;
	int c;
	int d;
	const char *empty;
	int e;
	int f;
	int g;
	int h;
};

static const JsonSchemaEntry s_jsonSchemaEntries[11] = {
	{ 1, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 },
	{ 2, 0, 1, 0, "", 0, 1, 0, 1 }
};

struct JsonSchemaPtrs {
	const JsonSchemaEntry *entries[11];
};

static const JsonSchemaPtrs s_jsonSchemaPtrs = {
	{
		&s_jsonSchemaEntries[0],
		&s_jsonSchemaEntries[1],
		&s_jsonSchemaEntries[2],
		&s_jsonSchemaEntries[3],
		&s_jsonSchemaEntries[4],
		&s_jsonSchemaEntries[5],
		&s_jsonSchemaEntries[6],
		&s_jsonSchemaEntries[7],
		&s_jsonSchemaEntries[8],
		&s_jsonSchemaEntries[9],
		&s_jsonSchemaEntries[10]
	}
};

struct JsonParserConfig {
	const JsonSchemaPtrs *ptrs;
	int count;
};

static const JsonParserConfig s_jsonParserConfig = {
	&s_jsonSchemaPtrs,
	11
};

struct PacketUser {
	SceUInt64 accountId;
	char onlineId[20];
	int platform;
};

struct PacketUserOpt {
	SceUInt64 accountId;
	char onlineId[20];
	char opt[4];
	char platformCode[4];
	bool hasPlatform;
};

class Packet {
public:
	__attribute__((noinline)) Packet();
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	static inline __attribute__((always_inline)) void *operator new(SceSize, void *p) { return p; }
	virtual ~Packet();

	int m_refCount; /* +0x04 */
	void *m_obj;    /* +0x08 */
	int m_method;   /* +0x0C */
	int m_seqId;    /* +0x10 */

	inline __attribute__((always_inline)) int Parse(const void *buf, SceSize size);
	int BuildBufSize(void);
	int Build(void *buf, SceSize size, int *outLen);
	int InitRequest(int method);
	int SetOnlineId(const char *onlineId);
	__attribute__((noinline)) int SetTranId(const char *tranId);
	int GetTranId(char *outTranId);
	int SetAuthAccessToken(const void *token);
	bool HasReturnCode(void);
	int GetReturnCode(int *outCode);
	bool HasRetryInterval(void);
	int GetRetryInterval(int *outSec);
	bool HasErrorSource(void);
	int GetErrorSource(int *outSrc);
	int GetQueryType(int *outType);
	bool HasDataType(void);
	int GetDataType(char *outBuf);
	bool MatchDataTypeExact(const char *target);
	bool MatchDataTypePrefix(const char *prefix);
	bool HasFrom(void);
	int GetFrom(PacketUser *outUser);
	__attribute__((noinline)) int GetFromWithOpt(PacketUserOpt *outUser);
	int GetTo(PacketUser *outUser);
	bool HasToNpComId(void);
	int GetToNpComId(unsigned char *outComId);
	bool HasStatus(void);
	int GetStatus(int *outStatus);
	__attribute__((noinline)) void *GetBodyData(void);
	int GetExtendedDataCount(void);
	void *GetExtendedDataValue(int index, void *outElem);
	bool IsResponseWithReturnCode(void);
	bool IsLoginResponse(void);
	bool IsPushNotification(void);
	bool IsQueryWithoutTypeOrCode(void);
	bool IsQueryRequest(void);
	bool IsQueryResponse(void);
};

static int NextPacketSeqId(void)
{
	int v = SceNpCommonPs4_741F88FE(&s_packetSeqId);
	if (v == -1)
		v = SceNpCommonPs4_741F88FE(&s_packetSeqId);
	return v + 1;
}

static int NextTranSeqId(void)
{
	int v = SceNpCommonPs4_741F88FE(&s_tranSeqId);
	if (v == -1)
		v = SceNpCommonPs4_741F88FE(&s_tranSeqId);
	return v + 1;
}

static int ParsePlatform(const char *str)
{
	if (sceClibStrncmp(str, "ORBIS", 6) == 0 || sceClibStrncmp(str, "PS4", 4) == 0)
		return 3;
	if (sceClibStrncmp(str, "PS3", 4) == 0)
		return 1;
	if (sceClibStrncmp(str, "PSVITA", 7) == 0)
		return 2;
	return 0;
}

static void AssertHasObj(const char *fn, int line, const void *obj)
{
	if (obj == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			fn, kNpPushPacketFile, line, "ASSERT", "m_obj != 0"));
	}
}

Packet::Packet()
{
	SceNpCommonPs4_108738F2(this);
	m_obj = NULL;
	m_seqId = NextPacketSeqId();
}

Packet::~Packet()
{
	if (m_obj != NULL) {
		delete static_cast<CalloutHandlerBase *>(m_obj);
	}
	SceNpCommonPs4_BA23AD76(this);
}

int Packet::Parse(const void *buf, SceSize size)
{
	void *obj = NULL;
	unsigned char parser[32];
	SceNpCommonPs4_FAE00F18(parser, GetAllocatorWithError(), &s_jsonParserConfig);
	int ret = SceNpCommonPs4_9A770D9A(parser, buf, size);
	if (ret >= 0) {
		ret = SceNpCommonPs4_B3078188(parser, &obj);
		SceNpCommonPs4_B09D64DB(parser);
		if (ret >= 0)
			ret = 0;
	} else {
		SceNpCommonPs4_B09D64DB(parser);
	}
	if (ret < 0)
		return ret;

	if (obj == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Parse", kNpPushPacketFile, 316, "ASSERT", "obj"));
	}
	if (m_obj != NULL) {
		delete static_cast<CalloutHandlerBase *>(m_obj);
	}
	m_obj = obj;
	ret = SceNpCommonPs4_066F0583(m_obj, "method", &m_method);
	return (ret < 0) ? ret : 0;
}

int Packet::BuildBufSize(void)
{
	if (m_obj == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"BuildBufSize", kNpPushPacketFile, 336, "ASSERT", "pkt->m_obj"));
	}
	unsigned char ser[8];
	SceNpCommonPs4_4A1E54C6(ser, m_obj);
	int sz = SceNpCommonPs4_5F8A1E12(ser);
	SceNpCommonPs4_74F1FA26(ser);
	return sz;
}

int Packet::Build(void *buf, SceSize size, int *outLen)
{
	if (m_obj == NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"Build", kNpPushPacketFile, 344, "ASSERT", "pkt->m_obj"));
	}
	unsigned char ser[8];
	SceNpCommonPs4_4A1E54C6(ser, m_obj);
	int ret = SceNpCommonPs4_4A94BDE6(ser, buf, size, outLen);
	SceNpCommonPs4_74F1FA26(ser);
	return ret;
}

int Packet::InitRequest(int method)
{
	if (m_obj != NULL) {
		SceNpCommonPs4_F50BD96A(sceClibPrintf(
			"Assertion in %s(%s:%d): %s(%s)\n",
			"InitRequest", kNpPushPacketFile, 1246, "ASSERT", "m_obj == 0"));
	}
	void *raw = SceNpCommonPs4_0C922423(20, GetAllocator());
	if (raw != NULL)
		SceNpCommonPs4_D309C0B3(raw, GetAllocatorWithError(), 5);
	m_obj = raw;
	if (m_obj == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;

	ProtocolVersion ver;
	ver = GetPushProtocolVersion(NULL);
	int ret = SceNpCommonPs4_977CBCE6(m_obj, "version", ver.str, 0);
	if (ret < 0)
		return ret;
	ret = SceNpCommonPs4_13B11D92(m_obj, "method", method, 0);
	if (ret < 0)
		return ret;
	m_method = method;
	return 0;
}

int Packet::SetOnlineId(const char *onlineId)
{
	AssertHasObj("SetOnlineId", 450, m_obj);
	return SceNpCommonPs4_977CBCE6(m_obj, "onlineId", onlineId, 0);
}

int Packet::SetTranId(const char *tranId)
{
	AssertHasObj("SetTranId", 380, m_obj);
	int ret = SceNpCommonPs4_977CBCE6(m_obj, "tranId", tranId, 0);
	return (ret >= 0) ? 0 : ret;
}

__attribute__((noinline)) int CopyTranId(char *dst, const char *src)
{
	if (sceClibStrnlen(src, (SceSize)-1) >= 32)
		return (int)0x8055A21Bu;
	sceClibStrncpy(dst, src, 32);
	dst[31] = '\0';
	return 0;
}

int Packet::GetTranId(char *outTranId)
{
	AssertHasObj("GetTranId", 398, m_obj);
	void *obj = SceNpCommonPs4_E8740CE6(m_obj, "tranId");
	if (obj == NULL)
		return (int)0x8055A206u;
	int ret = CopyTranId(outTranId, SceNpCommonPs4_ED539A9D(obj));
	return (ret >= 0) ? 0 : ret;
}

int Packet::SetAuthAccessToken(const void *token)
{
	struct AuthTokenData {
		SceUInt32 header[2];
		char accessToken[1];
	};
	AssertHasObj("SetAuthAccessToken", 466, m_obj);
	void *auth = NULL;
	int ret = SceNpCommonPs4_C47C2F93(m_obj, "auth", &auth);
	if (ret < 0)
		return ret;
	const AuthTokenData *tok = static_cast<const AuthTokenData *>(token);
	ret = SceNpCommonPs4_977CBCE6(auth, "accessToken", tok->accessToken, 0);
	return (ret >= 0) ? 0 : ret;
}

bool Packet::HasReturnCode(void)
{
	AssertHasObj("HasReturnCode", 489, m_obj);
	return SceNpCommonPs4_42CAF6ED(m_obj, "returnCode") != 0;
}

int Packet::GetReturnCode(int *outCode)
{
	AssertHasObj("GetReturnCode", 502, m_obj);
	int ret = SceNpCommonPs4_066F0583(m_obj, "returnCode", outCode);
	return (ret >= 0) ? 0 : ret;
}

bool Packet::HasRetryInterval(void)
{
	AssertHasObj("HasRetryInterval", 518, m_obj);
	return SceNpCommonPs4_42CAF6ED(m_obj, "retryInterval") != 0;
}

int Packet::GetRetryInterval(int *outSec)
{
	AssertHasObj("GetRetryInterval", 531, m_obj);
	int ret = SceNpCommonPs4_64EE86C7(m_obj, "retryInterval", outSec);
	return (ret >= 0) ? 0 : ret;
}

bool Packet::HasErrorSource(void)
{
	AssertHasObj("HasErrorSource", 547, m_obj);
	return SceNpCommonPs4_E8740CE6(m_obj, "errorSource") != NULL;
}

int Packet::GetErrorSource(int *outSrc)
{
	AssertHasObj("GetErrorSource", 560, m_obj);
	void *obj = SceNpCommonPs4_E8740CE6(m_obj, "errorSource");
	if (obj == NULL)
		return (int)0x8055A21Du;
	const char *s = SceNpCommonPs4_ED539A9D(obj);
	int v = 0;
	if (sceClibStrncmp(s, "client", 7) == 0)
		v = 1;
	else if (sceClibStrncmp(s, "server", 7) == 0)
		v = 2;
	*outSrc = v;
	return 0;
}

int Packet::GetQueryType(int *outType)
{
	AssertHasObj("GetQueryType", 591, m_obj);
	void *obj = SceNpCommonPs4_E8740CE6(m_obj, "query");
	if (obj == NULL)
		return (int)0x8055A21Eu;
	const char *s = SceNpCommonPs4_ED539A9D(obj);
	int v = 0;
	if (s != NULL) {
		if (sceClibStrncmp(s, "get", 4) == 0)
			v = 1;
		else if (sceClibStrncmp(s, "set", 4) == 0)
			v = 2;
		else if (sceClibStrncmp(s, "result", 7) == 0)
			v = 3;
		else if (sceClibStrncmp(s, "error", 6) == 0)
			v = 4;
	}
	*outType = v;
	return 0;
}

bool Packet::HasDataType(void)
{
	AssertHasObj("HasDataType", 609, m_obj);
	return SceNpCommonPs4_E8740CE6(m_obj, "dataType") != NULL;
}

int Packet::GetDataType(char *outBuf)
{
	AssertHasObj("GetDataType", 622, m_obj);
	void *obj = SceNpCommonPs4_E8740CE6(m_obj, "dataType");
	if (obj == NULL)
		return (int)0x8055A207u;
	if (SceNpCommonPs4_86E584A0(obj, outBuf, 65) >= 0)
		return 0;
	return (int)0x8055A226u;
}

bool Packet::MatchDataTypeExact(const char *target)
{
	void *obj = SceNpCommonPs4_E8740CE6(m_obj, "dataType");
	if (obj == NULL)
		return false;
	const char *s = SceNpCommonPs4_ED539A9D(obj);
	SceSize len = sceClibStrnlen(target, (SceSize)-1);
	return sceClibStrncmp(s, target, len + 1) == 0;
}

bool Packet::MatchDataTypePrefix(const char *prefix)
{
	void *obj = SceNpCommonPs4_E8740CE6(m_obj, "dataType");
	if (obj == NULL)
		return false;
	const char *s = SceNpCommonPs4_ED539A9D(obj);
	SceSize len = sceClibStrnlen(prefix, (SceSize)-1);
	return sceClibStrncmp(s, prefix, len) == 0;
}

bool Packet::HasFrom(void)
{
	return SceNpCommonPs4_C4525618(m_obj, "from") != NULL;
}

int Packet::GetFrom(PacketUser *outUser)
{
	void *from = SceNpCommonPs4_C4525618(m_obj, "from");
	if (from == NULL)
		return (int)0x8055A207u;
	int ret = SceNpCommonPs4_63174832(from, "accountId", &outUser->accountId);
	if (ret < 0)
		return ret;
	void *oid = SceNpCommonPs4_E8740CE6(from, "onlineId");
	if (oid == NULL)
		return (int)0x8055A207u;
	sceClibMemset(outUser->onlineId, 0, sizeof(outUser->onlineId));
	sceClibStrncpy(outUser->onlineId, SceNpCommonPs4_ED539A9D(oid), 16);
	void *plat = SceNpCommonPs4_E8740CE6(from, "platform");
	outUser->platform = (plat != NULL) ? ParsePlatform(SceNpCommonPs4_ED539A9D(plat)) : 0;
	return 0;
}

int Packet::GetFromWithOpt(PacketUserOpt *outUser)
{
	void *from = SceNpCommonPs4_C4525618(m_obj, "from");
	if (from == NULL)
		return (int)0x8055A207u;
	int ret = SceNpCommonPs4_63174832(from, "accountId", &outUser->accountId);
	if (ret < 0)
		return ret;
	sceClibMemset(outUser->onlineId, 0, 0x24);
	void *oid = SceNpCommonPs4_E8740CE6(from, "onlineId");
	if (oid == NULL)
		return (int)0x8055A207u;
	sceClibStrncpy(outUser->onlineId, SceNpCommonPs4_ED539A9D(oid), 16);
	void *opt = SceNpCommonPs4_E8740CE6(from, "opt");
	if (opt == NULL)
		return (int)0x8055A207u;
	const char *optStr = SceNpCommonPs4_ED539A9D(opt);
	if (sceClibStrnlen(optStr, (SceSize)-1) != 4)
		return (int)0x8055A207u;
	for (int i = 0; i < 4; i++)
		outUser->opt[i] = optStr[i];
	void *plat = SceNpCommonPs4_E8740CE6(from, "platform");
	if (plat == NULL)
		return (int)0x8055A207u;
	int p = ParsePlatform(SceNpCommonPs4_ED539A9D(plat));
	if (p == 1) {
		outUser->platformCode[0] = 'p'; outUser->platformCode[1] = 's';
		outUser->platformCode[2] = '3'; outUser->platformCode[3] = '\0';
	} else if (p == 2) {
		outUser->platformCode[0] = 'p'; outUser->platformCode[1] = 's';
		outUser->platformCode[2] = 'p'; outUser->platformCode[3] = '2';
	} else if (p == 3) {
		outUser->platformCode[0] = 'p'; outUser->platformCode[1] = 's';
		outUser->platformCode[2] = '4'; outUser->platformCode[3] = '\0';
	}
	outUser->hasPlatform = true;
	return 0;
}

int Packet::GetTo(PacketUser *outUser)
{
	void *to = SceNpCommonPs4_C4525618(m_obj, "to");
	if (to == NULL)
		return (int)0x8055A207u;
	int ret = SceNpCommonPs4_63174832(to, "accountId", &outUser->accountId);
	if (ret < 0)
		return ret;
	void *oid = SceNpCommonPs4_E8740CE6(to, "onlineId");
	if (oid == NULL)
		return (int)0x8055A207u;
	sceClibMemset(outUser->onlineId, 0, sizeof(outUser->onlineId));
	sceClibStrncpy(outUser->onlineId, SceNpCommonPs4_ED539A9D(oid), 16);
	void *plat = SceNpCommonPs4_E8740CE6(to, "platform");
	outUser->platform = (plat != NULL) ? ParsePlatform(SceNpCommonPs4_ED539A9D(plat)) : 0;
	return 0;
}

bool Packet::HasToNpComId(void)
{
	void *to = SceNpCommonPs4_C4525618(m_obj, "to");
	return to != NULL && SceNpCommonPs4_E8740CE6(to, "npComId") != NULL;
}

int Packet::GetToNpComId(unsigned char *outComId)
{
	unsigned char commId[28];
	SceNpCommonPs4_79576C83(commId);
	void *to = SceNpCommonPs4_C4525618(m_obj, "to");
	int ret;
	if (to == NULL) {
		ret = (int)0x8055A207u;
	} else {
		void *cid = SceNpCommonPs4_E8740CE6(to, "npComId");
		if (cid == NULL) {
			ret = (int)0x8055A207u;
		} else {
			ret = SceNpCommonPs4_54F72557(commId, SceNpCommonPs4_ED539A9D(cid));
			if (ret >= 0) {
				for (int i = 0; i < 12; i++)
					outComId[i] = commId[4 + i];
				ret = 0;
			}
		}
	}
	SceNpCommonPs4_511C5E91(commId);
	return ret;
}

bool Packet::HasStatus(void)
{
	return m_method == 1001 && SceNpCommonPs4_E8740CE6(m_obj, "status") != NULL;
}

int Packet::GetStatus(int *outStatus)
{
	if (m_method != 1001) {
		*outStatus = -1;
		return 0;
	}
	void *obj = SceNpCommonPs4_E8740CE6(m_obj, "status");
	if (obj == NULL) {
		*outStatus = 0;
		return 0;
	}
	const char *s = SceNpCommonPs4_ED539A9D(obj);
	int v = -1;
	if (sceClibStrncmp(s, "active", 7) == 0)
		v = 1;
	else if (sceClibStrncmp(s, "sleep", 6) == 0)
		v = 2;
	*outStatus = v;
	return 0;
}

void *Packet::GetBodyData(void)
{
	void *body = SceNpCommonPs4_C4525618(m_obj, "body");
	if (body == NULL)
		return NULL;
	return SceNpCommonPs4_C4525618(body, "data");
}

int Packet::GetExtendedDataCount(void)
{
	void *body = SceNpCommonPs4_C4525618(m_obj, "body");
	if (body == NULL)
		return 0;
	void *ext = SceNpCommonPs4_C4525618(body, "extendedData");
	if (ext == NULL)
		return 0;
	int count = SceNpCommonPs4_9C3F1645(ext);
	if (count <= 0)
		return 0;
	for (int i = 0; i < count; i++) {
		void *elemPtr = NULL;
		if (SceNpCommonPs4_24D09586(ext, i, &elemPtr) == NULL)
			return 0;
	}
	return count;
}

void *Packet::GetExtendedDataValue(int index, void *outElem)
{
	void *body = SceNpCommonPs4_C4525618(m_obj, "body");
	if (body == NULL)
		return NULL;
	void *ext = SceNpCommonPs4_C4525618(body, "extendedData");
	if (ext == NULL)
		return NULL;
	if (index >= GetExtendedDataCount())
		return NULL;
	void *elem = SceNpCommonPs4_24D09586(ext, index, outElem);
	if (elem == NULL)
		return NULL;
	return SceNpCommonPs4_C4525618(elem, "value");
}

bool Packet::IsResponseWithReturnCode(void)
{
	if (m_method >= 1000 && m_method < 2000)
		return HasReturnCode();
	return false;
}

bool Packet::IsLoginResponse(void)
{
	return m_method == 1001;
}

bool Packet::IsPushNotification(void)
{
	return m_method == 3001;
}

bool Packet::IsQueryWithoutTypeOrCode(void)
{
	if (m_method != 2001)
		return false;
	AssertHasObj("HasQuery", 578, m_obj);
	if (SceNpCommonPs4_E8740CE6(m_obj, "query") != NULL)
		return false;
	return !HasReturnCode();
}

bool Packet::IsQueryRequest(void)
{
	if (m_method != 2001)
		return false;
	AssertHasObj("HasQuery", 578, m_obj);
	if (SceNpCommonPs4_E8740CE6(m_obj, "query") == NULL)
		return false;
	int qtype = 0;
	return GetQueryType(&qtype) == 0 && (qtype == 1 || qtype == 2);
}

bool Packet::IsQueryResponse(void)
{
	if (m_method != 2001)
		return false;
	AssertHasObj("HasQuery", 578, m_obj);
	if (SceNpCommonPs4_E8740CE6(m_obj, "query") == NULL)
		return false;
	int qtype = 0;
	return GetQueryType(&qtype) == 0 && (qtype == 4 || qtype == 3);
}

int CreateLoginRequest(Packet **outPkt, const void *user, unsigned char flags)
{
	void *raw = SceNpCommonPs4_0C922423(sizeof(Packet), GetAllocator());
	if (raw == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	Packet *pkt = new (raw) Packet();
	SceNpCommonPs4_64BAC888(pkt);
	struct UserOnlineId {
		SceUInt32 header;
		char onlineId[1];
	};
	const UserOnlineId *userInfo = static_cast<const UserOnlineId *>(user);
	int ret = pkt->InitRequest(1001);
	if (ret >= 0)
		ret = pkt->SetOnlineId(userInfo->onlineId);
	if (ret >= 0)
		ret = SceNpCommonPs4_8E8E16FF(pkt->m_obj, "guest", (flags & 1) != 0, 0);
	if (ret >= 0 && (flags & 2) != 0)
		ret = SceNpCommonPs4_8E8E16FF(pkt->m_obj, "listen", 1, 0);
	if (ret < 0) {
		SceNpCommonPs4_93C97239(pkt);
		return ret;
	}
	if (*outPkt != pkt) {
		if (*outPkt != NULL)
			SceNpCommonPs4_93C97239(*outPkt);
		*outPkt = pkt;
		SceNpCommonPs4_64BAC888(pkt);
	}
	SceNpCommonPs4_93C97239(pkt);
	return 0;
}

int CreateLogoutRequest(Packet **outPkt, const void *user)
{
	void *raw = SceNpCommonPs4_0C922423(sizeof(Packet), GetAllocator());
	if (raw == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	Packet *pkt = new (raw) Packet();
	SceNpCommonPs4_64BAC888(pkt);
	struct UserOnlineId {
		SceUInt32 header;
		char onlineId[1];
	};
	const UserOnlineId *userInfo = static_cast<const UserOnlineId *>(user);
	int ret = pkt->InitRequest(1002);
	if (ret >= 0)
		ret = pkt->SetOnlineId(userInfo->onlineId);
	if (ret < 0) {
		SceNpCommonPs4_93C97239(pkt);
		return ret;
	}
	if (*outPkt != pkt) {
		if (*outPkt != NULL)
			SceNpCommonPs4_93C97239(*outPkt);
		*outPkt = pkt;
		SceNpCommonPs4_64BAC888(pkt);
	}
	SceNpCommonPs4_93C97239(pkt);
	return 0;
}

int CreateChangeStatusRequest(Packet **outPkt, const void *user, int sleepMode, const SceUInt64 *loginTime)
{
	void *raw = SceNpCommonPs4_0C922423(sizeof(Packet), GetAllocator());
	if (raw == NULL)
		return NP_PUSH_ERROR_OUT_OF_MEMORY;
	Packet *pkt = new (raw) Packet();
	SceNpCommonPs4_64BAC888(pkt);
	struct UserOnlineId {
		SceUInt32 header;
		char onlineId[1];
	};
	const UserOnlineId *userInfo = static_cast<const UserOnlineId *>(user);
	int ret = pkt->InitRequest(1003);
	if (ret >= 0)
		ret = pkt->SetOnlineId(userInfo->onlineId);
	if (ret >= 0) {
		if (sleepMode != 0) {
			ret = SceNpCommonPs4_977CBCE6(pkt->m_obj, "status", "sleep", 0);
		} else {
			if (loginTime == NULL) {
				SceNpCommonPs4_F50BD96A(sceClibPrintf(
					"Assertion in %s(%s:%d): %s(%s)\n",
					"CreateChangeStatusRequest", kNpPushPacketFile, 1389,
					"ASSERT", "loginTime != 0"));
			}
			ret = SceNpCommonPs4_977CBCE6(pkt->m_obj, "status", "active", 0);
			if (ret >= 0) {
				if (*loginTime == 0)
					ret = (int)0x8055A222u;
				else
					ret = SceNpCommonPs4_27F98F80(pkt->m_obj, "loginTime", *loginTime / 1000u, 0);
			}
		}
	}
	if (ret < 0) {
		SceNpCommonPs4_93C97239(pkt);
		return ret;
	}
	if (*outPkt != pkt) {
		if (*outPkt != NULL)
			SceNpCommonPs4_93C97239(*outPkt);
		*outPkt = pkt;
		SceNpCommonPs4_64BAC888(pkt);
	}
	SceNpCommonPs4_93C97239(pkt);
	return 0;
}

bool MatchTranId(const char *a, const char *b)
{
	return sceClibStrncmp(a, b, 32) == 0;
}

void GenerateTranId(char *outBuf)
{
	sceClibSnprintf(outBuf, 32, "%s%d", "psp2-", NextTranSeqId());
}

/* Ctl bridge wrappers */
int PacketHasRetryInterval(void *pkt) { return ((Packet *)pkt)->HasRetryInterval() ? 1 : 0; }
int PacketGetRetryInterval(void *pkt, int *outSec) { return ((Packet *)pkt)->GetRetryInterval(outSec); }
int PacketHasStatus(void *pkt) { return ((Packet *)pkt)->IsLoginResponse() ? 1 : 0; }
int PacketGetStatusObject(void *pkt) { return ((Packet *)pkt)->HasStatus() ? 1 : 0; }
int PacketGetStatus(void *pkt, int *outStatus) { return ((Packet *)pkt)->GetStatus(outStatus); }
int PacketHasNpId(void *pkt) { return ((Packet *)pkt)->HasFrom() ? 1 : 0; }
int PacketHasTitleId(void *pkt) { return ((Packet *)pkt)->HasToNpComId() ? 1 : 0; }
int PacketGetTitleId(void *pkt, void *outComId) { return ((Packet *)pkt)->GetToNpComId((unsigned char *)outComId); }
bool PacketHasDataType(void *pkt) { return ((Packet *)pkt)->HasDataType(); }
bool PacketMatchServiceExact(void *pkt, const char *service) { return ((Packet *)pkt)->MatchDataTypeExact(service); }
bool PacketMatchServicePrefix(void *pkt, const char *prefix) { return ((Packet *)pkt)->MatchDataTypePrefix(prefix); }
SceSize PacketBuildBufSize(void *pkt) { return static_cast<SceSize>(((Packet *)pkt)->BuildBufSize()); }
int PacketBuild(void *pkt, void *buf, SceSize bufSize, int *outSize) { return ((Packet *)pkt)->Build(buf, bufSize, outSize); }
void *PacketCreateInPlace(void *mem) { return new (mem) Packet(); }
int PacketParse(void *pkt, const void *buf, SceSize size) { return ((Packet *)pkt)->Parse(buf, size); }
int PacketGetReturnCode(void *pkt, int *outCode) { return ((Packet *)pkt)->GetReturnCode(outCode); }
int PacketHasResultCode(void *pkt) { return ((Packet *)pkt)->HasReturnCode() ? 1 : 0; }
bool PacketHasErrorSource(void *pkt) { return ((Packet *)pkt)->HasErrorSource(); }
int PacketGetErrorSource(void *pkt, int *outSrc) { return ((Packet *)pkt)->GetErrorSource(outSrc); }
int PacketSetAuthAccessToken(void *pkt, const void *token) { return ((Packet *)pkt)->SetAuthAccessToken(token); }
int PacketGetDataString(void *pkt, void *outBuf) { return ((Packet *)pkt)->GetDataType((char *)outBuf); }
int PacketGetAttrCount(void *pkt) { return ((Packet *)pkt)->GetExtendedDataCount(); }
int PacketIsResponse(void *pkt) { return ((Packet *)pkt)->IsResponseWithReturnCode() ? 1 : 0; }
int PacketIsNotification(void *pkt) { return ((Packet *)pkt)->IsPushNotification() ? 1 : 0; }
int PacketIsAck(void *pkt) { return ((Packet *)pkt)->IsQueryResponse() ? 1 : 0; }
int PacketIsKickout(void *pkt) { return ((Packet *)pkt)->IsQueryRequest() ? 1 : 0; }
bool MatchTranId(const void *lhs, const void *rhs) { return MatchTranId(static_cast<const char *>(lhs), static_cast<const char *>(rhs)); }

} /* namespace Push */
} /* namespace Np */
} /* namespace sce */
