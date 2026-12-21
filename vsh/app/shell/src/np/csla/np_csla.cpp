/*
 * np_csla.cpp
 * SceNpCsla console session / lwConsoleToken client library
 * (3.650.011-CEX: 0x813BA81C..0x813BC123).
 */
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <kernel/sysmem.h>
#include <kernel/module_info.h>
extern "C" {
#include <kernel/openpsid.h>
}
#include <std/new>
#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <rtc.h>
#include <sbl/libaes.h>
#include <stddef.h>
#include <string.h>

#define NP_CSLA_ERR_HTTP_ALREADY_INIT		(-2141870846)	/* 0x8055A502 */
#define NP_CSLA_ERR_HTTP_NOT_INIT		(-2141870845)	/* 0x8055A503 */
#define NP_CSLA_ERR_HTTP_BUSY			(-2141870844)	/* 0x8055A504 */
#define NP_CSLA_ERR_HTTP_OUT_OF_MEMORY		(-2141870843)	/* 0x8055A505 */
#define NP_CSLA_ERR_HTTP_BUFFER_TOO_SMALL	(-2141870842)	/* 0x8055A506 */
#define NP_CSLA_ERR_HTTP_INVALID_HANDLE		(-2141870841)	/* 0x8055A507 */

#define NP_CSLA_ERR_ALREADY_INIT		(-2141870783)	/* 0x8055A541 */
#define NP_CSLA_ERR_NOT_INIT			(-2141870782)	/* 0x8055A542 */
#define NP_CSLA_ERR_INVALID_ARG			(-2141870781)	/* 0x8055A543 */
#define NP_CSLA_ERR_OUT_OF_MEMORY		(-2141870780)	/* 0x8055A544 */
#define NP_CSLA_ERR_INVALID_HANDLE		(-2141870779)	/* 0x8055A545 */
#define NP_CSLA_ERR_CLIENT_ALREADY_INIT		(-2141870778)	/* 0x8055A546 */
#define NP_CSLA_ERR_BUSY			(-2141870777)	/* 0x8055A547 */
#define NP_CSLA_ERR_ABORTED			(-2141870776)	/* 0x8055A548 */

#define NP_CSLA_UNIX_EPOCH_TICKS		62135596800000000ULL
#define NP_CSLA_TOKEN_DATA_SIZE			0x1810U
#define NP_CSLA_TOKEN_BUF_SIZE			0x1801U
#define NP_CSLA_RESP_BUF_SIZE			0x1820U
#define NP_CSLA_REQ_BUF_SIZE			0x900U
#define NP_CSLA_TICKET_BUF_SIZE			0x600U

struct NpCslaAllocator {
	void *(*alloc)(SceSize size, void *userCtx);		/* +0x00 */
	void *(*realloc)(void *ptr, SceSize size, void *userCtx); /* +0x04 */
	void (*free)(void *ptr, void *userCtx);			/* +0x08 */
	void *userCtx;						/* +0x0C */
};

extern "C" {
extern void *SceNpCommonPs4_0C922423(SceSize size, void *alloc);
extern void *SceNpCommonPs4_AA980113(void *alloc, SceSize size);
extern void SceNpCommonPs4_6B428829(void *alloc, void *ptr);
extern void SceNpCommonPs4_BB5282C8(void *ptr);
extern void *sce_paf_memset(void *dst, int ch, SceSize len);
extern int SceNpCommonPs4_4858EFB6(SceKernelLwMutexWork *work, const char *name, int attr);
extern int SceNpCommonPs4_29895EBB(SceKernelLwMutexWork *work);
extern int SceNpCommonPs4_F5840D6E(SceKernelLwMutexWork *work);
extern int SceNpCommonPs4_4A1C1C3C(SceKernelLwMutexWork *work);
extern int SceNpCommonPs4_EC456A83(const void *src, char *dst, SceSize srcSize);
extern int SceNpCommonPs4_2E65CBA6(const char *src, SceSize srcLen);
extern int SceNpCommonPs4_4A7DB2EF(const char *src, SceSize srcLen, void *dst, SceSize dstSize);
extern int SceNpCommonPs4_738FF77D(void *parser, const void *schema, void *cb, void *userData);
extern int SceNpCommonPs4_6C941C30(void *parser, const char *json, SceSize len);
extern int SceNpCommonPs4_8BF34333(void *parser, const void *schema, void *cb, void *userData);
extern int SceNpCommonPs4_40E4EF01(void *parser, const char *json, SceSize len);
extern long long SceNpCommonPs4_80F6D82E(const void *val, char **endptr, int base);
extern int SceNpCommonPs4_32155BF8(const void *val, char **endptr, int base);
extern int SceNpCommonPs4_A25DA29A(unsigned int *outSeed);
extern int SceNpCommon_0624AE44(char *outBuf);
extern int sceNpCommonGetNpEnviroment(char *outEnv);
extern int sceKernelGetSystemSwVersion(SceKernelSystemSwVersion *info);
extern int sceRtcGetCurrentRetainedNetworkTick(SceRtcTick *tick);
extern int sceRtcTickAddTicks(SceRtcTick *pTick0, const SceRtcTick *pTick1, SceLong64 lAdd);
extern int sceRtcFormatRFC3339LocalTime(char *pszDateTime, const SceRtcTick *tick);
extern int sceSfmt19937InitGenRand(void *ctx, unsigned int seed);
extern unsigned int sceSfmt19937GenRand32(void *ctx);
extern int sceHmacSha256Digest(const void *key, SceSize keyLen, const void *msg, SceSize msgLen, void *out);
}

extern int npAccountCopyCachedTicket(void *outTicket, unsigned int *ioSize);

/* 0x81549254..0x81549294: CSLA AES/HMAC keys for prod (np/mgmt) and non-prod */
static const unsigned char kCslaProdKey[32] = {
	0xea, 0x11, 0x3e, 0x3c, 0x77, 0x58, 0x8c, 0x21,
	0x0a, 0xc4, 0x0c, 0x71, 0x2b, 0xed, 0x0e, 0xa6,
	0x26, 0x93, 0xe8, 0xa5, 0xee, 0x18, 0x08, 0xba,
	0x0e, 0xfa, 0x9e, 0x2c, 0x4f, 0xf4, 0xe1, 0xaa,
};
static const unsigned char kCslaDevKey[32] = {
	0x04, 0x5d, 0x3c, 0x86, 0x9c, 0xfc, 0x4d, 0x53,
	0x87, 0x64, 0xd7, 0xed, 0xfb, 0x1a, 0x90, 0x13,
	0xbb, 0xe6, 0x04, 0x0f, 0x0b, 0x73, 0xa7, 0x14,
	0xe6, 0x87, 0x25, 0xe7, 0xc3, 0x43, 0x33, 0x2d,
};

struct CslaJsonSchemaEntry {
	SceUInt32 depth;
	const char *parent;
	SceUInt32 flags;
	SceUInt32 type;
	const char *key;
	SceUInt32 minItems;
	SceUInt32 maxItems;
};

struct CslaJsonSchema {
	const CslaJsonSchemaEntry *const *entries;
	SceUInt32 count;
};

static const CslaJsonSchemaEntry kTokenSchemaEntries[2] = {
	{ 1, NULL, 1, 0, "", 0, 0 },
	{ 1, NULL, 0, 4, "consoleToken", 0, 0 },
};
static const CslaJsonSchemaEntry *const kTokenSchemaPtrs[2] = {
	&kTokenSchemaEntries[0],
	&kTokenSchemaEntries[1],
};
static const CslaJsonSchema kTokenSchema = { kTokenSchemaPtrs, 2 };

static const CslaJsonSchemaEntry kErrorSchemaEntries[3] = {
	{ 1, NULL, 1, 0, "", 0, 0 },
	{ 1, "error", 1, 0, "", 0, 0 },
	{ 1, "code", 0, 0, "", 0, 0 },
};
static const CslaJsonSchemaEntry *const kErrorSchemaPtrs[3] = {
	&kErrorSchemaEntries[0],
	&kErrorSchemaEntries[1],
	&kErrorSchemaEntries[2],
};
static const CslaJsonSchema kErrorSchema = { kErrorSchemaPtrs, 3 };

static const CslaJsonSchemaEntry kJwtSchemaEntries[2] = {
	{ 1, NULL, 1, 0, "", 0, 0 },
	{ 1, NULL, 0, 3, "exp", 0, 0 },
};
static const CslaJsonSchemaEntry *const kJwtSchemaPtrs[2] = {
	&kJwtSchemaEntries[0],
	&kJwtSchemaEntries[1],
};
static const CslaJsonSchema kJwtSchema = { kJwtSchemaPtrs, 2 };

struct CslaHttpReq {
	CslaHttpReq *self;		/* +0x00 */
	void *alloc;			/* +0x04 */
	int tmplId;			/* +0x08 */
	int connId;			/* +0x0C */
	int reqId;			/* +0x10 */
	unsigned char inFlight;		/* +0x14 */
	unsigned char aborted;		/* +0x15 */
	unsigned char pad[2];		/* +0x16 */
};

struct CslaTokenJsonOut {
	char *buf;
	SceSize cap;
	SceSize len;
};

static unsigned int s_nextReqId = 0;		/* 0x815CB340 */

class CslaClient;

class CslaRequest {
public:
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	__attribute__((noinline)) CslaRequest(const int *optArg, CslaClient *client);
	virtual ~CslaRequest() {}

	int GetHandle(void) const { return m_reqId; }
	CslaRequest *GetNext(void) const { return m_next; }
	void SetNext(CslaRequest *next) { m_next = next; }
	__attribute__((noinline)) unsigned char IsBusy(void) const { return m_busy; }
	__attribute__((noinline)) void SetBusy(void) { m_busy = 1; }
	void ClearBusy(void) { m_busy = 0; }
	__attribute__((noinline)) unsigned char IsAborted(void) const { return m_aborted; }
	void SetHttpReq(CslaHttpReq *req) { m_httpReq = req; }
	CslaHttpReq *GetHttpReq(void) const { return m_httpReq; }

	__attribute__((noinline)) int Abort(void);

private:
	CslaClient *m_client;		/* +0x04 */
	int m_reqId;			/* +0x08 */
	CslaRequest *m_next;		/* +0x0C */
	unsigned char m_busy;		/* +0x10 */
	unsigned char m_aborted;	/* +0x11 */
	CslaHttpReq *m_httpReq;		/* +0x14 */
	int m_optVal;			/* +0x18 */
};

class WsObjectBase {
public:
	__attribute__((noinline)) WsObjectBase() {}
	virtual ~WsObjectBase() {}
	static inline __attribute__((always_inline)) void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
};

class CslaTokenCache : public WsObjectBase {
public:
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	__attribute__((noinline)) CslaTokenCache(CslaClient *client)
		: m_client(client)
	{
		sce_paf_memset(m_tokenData, 0, sizeof(m_tokenData));
		m_expireTick = 0;
		m_issuedTick = 0;
	}
	virtual ~CslaTokenCache() {}

	__attribute__((noinline)) void Clear(void)
	{
		sce_paf_memset(m_tokenData, 0, sizeof(m_tokenData));
		m_expireTick = 0;
		m_issuedTick = 0;
	}

	int GetToken(CslaRequest *req, void *outBuf, unsigned char forceRefresh);

private:
	CslaClient *m_client;			/* +0x04 */
	unsigned char m_tokenData[0x1810];	/* +0x08 */
	SceUInt64 m_expireTick;			/* +0x1818 */
	SceUInt64 m_issuedTick;			/* +0x1820 */
};

class CslaClient {
public:
	static void operator delete(void *p) { SceNpCommonPs4_BB5282C8(p); }
	CslaClient()
		: m_cache(NULL),
		  m_req(NULL)
	{
		sceClibMemset(&m_mutex, 0, sizeof(m_mutex));
	}
	virtual ~CslaClient() {}

	__attribute__((noinline)) void Lock(void) { SceNpCommonPs4_F5840D6E(&m_mutex); }
	__attribute__((noinline)) void Unlock(void) { SceNpCommonPs4_4A1C1C3C(&m_mutex); }
	static __attribute__((noinline)) CslaClient *GetInstance(void);

	__attribute__((noinline)) void AddRequest(CslaRequest *req)
	{
		SceNpCommonPs4_F5840D6E(&m_mutex);
		if (m_req != NULL)
			req->SetNext(m_req);
		m_req = req;
		SceNpCommonPs4_4A1C1C3C(&m_mutex);
	}
	__attribute__((noinline)) void RemoveRequest(CslaRequest *req)
	{
		SceNpCommonPs4_F5840D6E(&m_mutex);
		CslaRequest *cur = m_req;
		CslaRequest *prev = NULL;
		while (cur != NULL) {
			if (cur == req)
				break;
			prev = cur;
			cur = cur->GetNext();
		}
		if (cur != NULL) {
			if (prev != NULL)
				prev->SetNext(cur->GetNext());
			else
				m_req = cur->GetNext();
		}
		SceNpCommonPs4_4A1C1C3C(&m_mutex);
	}
	__attribute__((noinline)) CslaRequest *FindRequest(int handle)
	{
		SceNpCommonPs4_F5840D6E(&m_mutex);
		CslaRequest *cur = m_req;
		while (cur != NULL) {
			if (cur->GetHandle() == handle)
				break;
			cur = cur->GetNext();
		}
		SceNpCommonPs4_4A1C1C3C(&m_mutex);
		return cur;
	}
	__attribute__((noinline)) bool HasRequest(int handle)
	{
		SceNpCommonPs4_F5840D6E(&m_mutex);
		CslaRequest *cur = FindRequest(handle);
		SceNpCommonPs4_4A1C1C3C(&m_mutex);
		return cur != NULL;
	}

	CslaTokenCache *m_cache;		/* +0x04 */
	SceKernelLwMutexWork m_mutex;		/* +0x08 */
	CslaRequest *m_req;			/* +0x28 */
};

__attribute__((noinline)) CslaRequest::CslaRequest(const int *optArg, CslaClient *client)
	: m_client(client)
{
	client->Lock();
	for (;;) {
		s_nextReqId++;
		if (s_nextReqId > 0xEFFFFFFFu)
			s_nextReqId = 1u;
		if (!client->HasRequest(static_cast<int>(s_nextReqId)))
			break;
	}
	client->Unlock();
	m_reqId = static_cast<int>(s_nextReqId);
	m_aborted = 0;
	m_busy = 0;
	m_next = NULL;
	m_httpReq = NULL;
	m_optVal = *optArg;
}

static unsigned char s_cslaInitialized = 0;	/* 0x81549214 */
static unsigned char s_httpLayerInit = 0;	/* 0x81549218 */
static unsigned char s_httpMutexInit = 0;	/* 0x81549220 */
static SceKernelLwMutexWork s_httpMutex;	/* 0x81549228 */
static int s_httpTmplId = 0;			/* 0x81549248 */
static CslaClient *s_client = NULL;

__attribute__((noinline)) CslaClient *CslaClient::GetInstance(void)
{
	return s_client;
}		/* 0x81549250 */
static NpCslaAllocator s_allocator;		/* 0x815CBD0C */
static unsigned char s_sfmtState[0x9C4];	/* 0x815CB348 */

static __attribute__((noinline)) void *cslaGetAlloc(void)
{
	return &s_allocator;
}

static int cslaHttpSubInit(void)
{
	char env[8];
	char ua[32];
	sceClibMemset(ua, 0, sizeof(ua));
	if (s_httpMutexInit != 0) {
		return NP_CSLA_ERR_HTTP_ALREADY_INIT;
	}
	int ret = SceNpCommonPs4_4858EFB6(&s_httpMutex, "SceNpCslaLock", 1);
	if (ret >= 0) {
		sceClibMemset(env, 0, sizeof(env));
		SceNpCommon_0624AE44(env);
		sceClibMemset(ua, 0, sizeof(ua));
		sceClibSnprintf(ua, sizeof(ua), "NpCsla/%s", env);
		ret = sceHttpCreateTemplate(ua, 2, 1);
		if (ret >= 0) {
			s_httpTmplId = ret;
			s_httpMutexInit = 1;
			return ret;
		}
		SceNpCommonPs4_29895EBB(&s_httpMutex);
	}
	if (s_httpTmplId != 0) {
		sceHttpDeleteTemplate(s_httpTmplId);
	}
	return ret;
}

static __attribute__((noinline)) int cslaHttpSubTerm(void)
{
	if (s_httpMutexInit == 0) {
		return NP_CSLA_ERR_HTTP_NOT_INIT;
	}
	sceHttpDeleteTemplate(s_httpTmplId);
	SceNpCommonPs4_29895EBB(&s_httpMutex);
	return 0;
}

static __attribute__((noinline)) int cslaHttpInit(void)
{
	if (s_httpLayerInit != 0) {
		return NP_CSLA_ERR_HTTP_ALREADY_INIT;
	}
	int ret = cslaHttpSubInit();
	if (ret >= 0) {
		s_httpLayerInit = 1;
	}
	return ret;
}

static __attribute__((noinline)) int cslaHttpTerm(void)
{
	if (s_httpLayerInit == 0) {
		return NP_CSLA_ERR_HTTP_NOT_INIT;
	}
	int ret = cslaHttpSubTerm();
	s_httpLayerInit = 0;
	return ret;
}

static __attribute__((noinline)) int cslaHttpAbortReq(CslaHttpReq *req)
{
	if (req == NULL || req->self != req) {
		return NP_CSLA_ERR_HTTP_INVALID_HANDLE;
	}
	SceNpCommonPs4_F5840D6E(&s_httpMutex);
	int ret = 0;
	if (req->aborted == 0) {
		req->aborted = 1;
		if (req->reqId != 0) {
			ret = sceHttpAbortRequest(req->reqId);
		}
	}
	SceNpCommonPs4_4A1C1C3C(&s_httpMutex);
	return ret;
}

static __attribute__((noinline)) int cslaHttpAbort(CslaHttpReq *req)
{
	if (s_httpLayerInit != 0)
		return cslaHttpAbortReq(req);
	return NP_CSLA_ERR_HTTP_NOT_INIT;
}

int CslaRequest::Abort(void)
{
	int ret = 0;
	s_client->Lock();
	if (m_aborted == 0 && (m_httpReq == NULL || (ret = cslaHttpAbort(m_httpReq)) >= 0)) {
		m_aborted = 1;
	}
	s_client->Unlock();
	return ret;
}

static __attribute__((noinline)) int cslaHttpCreateReq(void *alloc, CslaHttpReq **outReq)
{
	if (outReq == NULL) {
		return NP_CSLA_ERR_HTTP_BUSY;
	}
	CslaHttpReq *req = static_cast<CslaHttpReq *>(SceNpCommonPs4_AA980113(alloc, sizeof(CslaHttpReq)));
	if (req == NULL) {
		return NP_CSLA_ERR_HTTP_OUT_OF_MEMORY;
	}
	sceClibMemset(req, 0, sizeof(*req));
	req->self = req;
	req->alloc = alloc;
	req->aborted = 0;
	*outReq = req;
	return 0;
}

static __attribute__((noinline)) int cslaHttpDestroyReq(CslaHttpReq *req)
{
	if (req == NULL || req->self != req) {
		return NP_CSLA_ERR_HTTP_INVALID_HANDLE;
	}
	SceNpCommonPs4_6B428829(req->alloc, req);
	return 0;
}

static __attribute__((noinline)) int cslaHttpOpenPost(CslaHttpReq *req, const char *url, SceUInt64 contentLen)
{
	int connId = sceHttpCreateConnectionWithURL(s_httpTmplId, url, 1);
	if (connId < 0) {
		return connId;
	}
	int reqId = sceHttpCreateRequestWithURL(connId, SCE_HTTP_METHOD_POST, url, contentLen);
	if (reqId < 0) {
		sceHttpDeleteConnection(connId);
		return reqId;
	}
	int ret = 0;
	if (contentLen != 0) {
		ret = sceHttpSetRequestContentLength(reqId, contentLen);
		if (ret >= 0) {
			ret = sceHttpAddRequestHeader(reqId, "Content-Type",
						      "application/json; charset=utf-8", 0);
		}
	}
	if (ret >= 0) {
		SceNpCommonPs4_F5840D6E(&s_httpMutex);
		if (req->aborted == 0) {
			req->connId = connId;
			req->reqId = reqId;
			SceNpCommonPs4_4A1C1C3C(&s_httpMutex);
			return ret;
		}
		ret = -2141870840; /* 0x8055A508 */
		SceNpCommonPs4_4A1C1C3C(&s_httpMutex);
	}
	if (reqId != 0) {
		sceHttpDeleteRequest(reqId);
	}
	if (connId != 0) {
		sceHttpDeleteConnection(connId);
	}
	return ret;
}

static int cslaTokenJsonCb(void *parser, int type, int depth, int arrayIdx,
			   const char *key, const int *val, int reserved,
			   void *userCtx, CslaTokenJsonOut *out)
{
	(void)parser;
	(void)type;
	(void)depth;
	(void)arrayIdx;
	(void)reserved;
	(void)userCtx;
	int ret = 0;
	SceSize remain = out->cap - out->len;
	if (val != NULL && val[0] == 4 && sceClibStrncmp(key, "consoleToken", 12) == 0) {
		const char *tok = reinterpret_cast<const char *>(val[1]);
		if (tok != NULL) {
			if (sceClibStrnlen(tok, 0xFFFFFFFFU) > remain) {
				return NP_CSLA_ERR_HTTP_BUFFER_TOO_SMALL;
			}
			const char *tok2 = reinterpret_cast<const char *>(val[1]);
			sceClibMemcpy_safe(out->buf + out->len, tok2,
					   sceClibStrnlen(tok2, 0xFFFFFFFFU));
			out->len += sceClibStrnlen(
				reinterpret_cast<const char *>(val[1]), 0xFFFFFFFFU);
		}
	}
	return ret;
}

static int cslaErrorJsonCb(void *parser, int type, int depth, int arrayIdx,
			   const char *key, const int *val, int reserved, int *outCode)
{
	(void)parser;
	(void)type;
	(void)depth;
	(void)arrayIdx;
	(void)reserved;
	if (val != NULL && val[0] == 3) {
		SceSize keyLen = sceClibStrnlen("code", 0xFFFFFFFFU);
		if (sceClibStrncmp(key, "code", keyLen) == 0 && (val + 1) != NULL) {
			*outCode = SceNpCommonPs4_32155BF8(val + 1, NULL, 10);
		}
	}
	return 0;
}

static int cslaJwtExpCb(void *parser, int type, int depth, int arrayIdx,
			const char *key, const int *val, int reserved, SceRtcTick *outTick)
{
	(void)parser;
	(void)type;
	(void)depth;
	(void)arrayIdx;
	(void)reserved;
	if (val != NULL && val[0] == 3) {
		SceSize keyLen = sceClibStrnlen("exp", 0xFFFFFFFFU);
		if (sceClibStrncmp(key, "exp", keyLen) == 0 && (val + 1) != NULL) {
			unsigned long long expSec = static_cast<unsigned long long>(
				SceNpCommonPs4_80F6D82E(val + 1, NULL, 10));
			outTick->tick = expSec * 1000000ULL + NP_CSLA_UNIX_EPOCH_TICKS;
			char tmp[64];
			sceClibMemset(tmp, 0, sizeof(tmp));
			sceRtcFormatRFC3339LocalTime(tmp, outTick);
		}
	}
	return 0;
}

static __attribute__((noinline)) int cslaParseTokenJson(const char *json, SceSize len, char *outBuf, SceSize outCap)
{
	unsigned char parser[0x740];
	CslaTokenJsonOut out = { outBuf, outCap, 0 };
	sceClibMemset(parser, 0, sizeof(parser));
	int ret = SceNpCommonPs4_8BF34333(parser, &kTokenSchema,
					  reinterpret_cast<void *>(cslaTokenJsonCb), &out);
	if (ret >= 0) {
		ret = SceNpCommonPs4_40E4EF01(parser, json, len);
	}
	return ret;
}

static __attribute__((noinline)) int cslaParseErrorJson(int httpStatus, const char *json, SceSize len, unsigned int *outErr)
{
	unsigned char parser[0x740];
	int code;
	sceClibMemset(parser, 0, sizeof(parser));
	int ret = SceNpCommonPs4_738FF77D(parser, &kErrorSchema,
					  reinterpret_cast<void *>(cslaErrorJsonCb), &code);
	if (ret >= 0) {
		ret = SceNpCommonPs4_6C941C30(parser, json, len);
		if (ret >= 0) {
			if (code > 0 && code <= 255) {
				*outErr = static_cast<unsigned int>(code) | 0x8055A800U;
			} else if (code == -1) {
				*outErr = (httpStatus >= 100 && httpStatus <= 599)
					? (static_cast<unsigned int>(httpStatus) | 0x82F00000U)
					: 0x82FFFFFFU;
			} else {
				*outErr = (code >= 0 && code <= 0xBFFFFF)
					? (static_cast<unsigned int>(code) | 0x82000000U)
					: 0x82FFFFFFU;
			}
		}
	}
	return ret;
}

static __attribute__((noinline)) int cslaParseJwtPayload(SceRtcTick *outExp, const char *payload, SceSize len)
{
	unsigned char parser[0x740];
	SceRtcTick expTick;
	sceClibMemset(parser, 0, sizeof(parser));
	sceClibMemset(&expTick, 0, sizeof(expTick));
	int ret = SceNpCommonPs4_738FF77D(parser, &kJwtSchema,
					  reinterpret_cast<void *>(cslaJwtExpCb), &expTick);
	if (ret >= 0) {
		ret = SceNpCommonPs4_6C941C30(parser, payload, len);
		*outExp = expTick;
	}
	return ret;
}

static __attribute__((noinline)) int cslaExtractJwtExpiry(void *alloc, SceRtcTick *outExp, const char *jwt)
{
	const char *dot1 = sceClibStrchr(jwt, '.');
	const char *payloadStart = dot1 + 1;
	const char *dot2 = sceClibStrchr(payloadStart, '.');
	SceSize encLen = static_cast<SceSize>(dot2 - dot1 - 1);
	int decSize = SceNpCommonPs4_2E65CBA6(payloadStart, encLen);
	int ret = decSize;
	if (decSize >= 0) {
		SceSize bufSize = static_cast<SceSize>(decSize) + 1;
		char *decoded = static_cast<char *>(SceNpCommonPs4_AA980113(alloc, bufSize));
		if (decoded != NULL) {
			sceClibMemset(decoded, 0, bufSize);
			ret = SceNpCommonPs4_4A7DB2EF(payloadStart, encLen, decoded, bufSize);
			if (ret >= 0) {
				SceSize trimmedLen = (encLen & ~3U) - (encLen >> 2) + 1;
				ret = cslaParseJwtPayload(outExp, decoded, trimmedLen);
			}
		} else {
			ret = NP_CSLA_ERR_OUT_OF_MEMORY;
		}
		if (decoded != NULL) {
			SceNpCommonPs4_6B428829(alloc, decoded);
		}
	}
	return ret;
}

static __attribute__((noinline)) int cslaGetEncodedTicket(void *alloc, char **outTicketB64)
{
	unsigned int ticketSize = NP_CSLA_TICKET_BUF_SIZE;
	void *ticketBuf = SceNpCommonPs4_AA980113(alloc, ticketSize);
	if (ticketBuf == NULL) {
		return NP_CSLA_ERR_OUT_OF_MEMORY;
	}
	sceClibMemset(ticketBuf, 0, ticketSize);
	int ret = npAccountCopyCachedTicket(ticketBuf, &ticketSize);
	if (ret >= 0) {
		SceSize encodedSize = 4U * ((ticketSize + 2U) / 3U) + 1U;
		char *encoded = static_cast<char *>(SceNpCommonPs4_AA980113(alloc, encodedSize));
		*outTicketB64 = encoded;
		if (encoded != NULL) {
			sceClibMemset(encoded, 0, encodedSize);
			ret = SceNpCommonPs4_EC456A83(ticketBuf, encoded, ticketSize);
			if (ret >= 0) {
				encoded[ret] = '\0';
			} else {
				SceNpCommonPs4_6B428829(alloc, encoded);
				*outTicketB64 = NULL;
			}
		} else {
			ret = NP_CSLA_ERR_OUT_OF_MEMORY;
		}
	}
	SceNpCommonPs4_6B428829(alloc, ticketBuf);
	return ret;
}

static void cslaSelectKey(unsigned char outKey[32])
{
	char env[20];
	sceClibMemset(env, 0, 0x11);
	if (sceNpCommonGetNpEnviroment(env) >= 0) {
		if (sceClibStrncmp("np", env, 16) == 0 ||
		    sceClibStrncmp("mgmt", env, 16) == 0) {
			sceClibMemcpy_safe(outKey, kCslaProdKey, 32);
		} else {
			sceClibMemcpy_safe(outKey, kCslaDevKey, 32);
		}
	}
}

static __attribute__((noinline)) int cslaGetEncryptedOpenPsId(void *alloc, char **outIdB64, char **outIvB64)
{
	SceKernelOpenPsId psid;
	unsigned char plain[32];
	unsigned char iv[16];
	unsigned char cipher[32];
	unsigned char block[16];
	unsigned char key[32];
	SceAesContext aesCtx;

	*outIdB64 = NULL;
	*outIvB64 = NULL;
	int ret = sceKernelGetOpenPsId(&psid);
	if (ret < 0) {
		return ret;
	}
	sceClibMemset(plain, 0, sizeof(plain));
	sceClibMemcpy_safe(plain, &psid, 16);
	sceClibMemset(plain + 16, 0x10, 16);

	for (int i = 0; i < 4; ++i) {
		unsigned int r = sceSfmt19937GenRand32(s_sfmtState);
		sceClibMemcpy_safe(iv + i * 4, &r, 4);
	}
	cslaSelectKey(key);
	sceClibMemset(&aesCtx, 0, sizeof(aesCtx));
	ret = sceAesScheduleKey(&aesCtx, 128U, 256U, key);
	if (ret < 0) {
		return ret;
	}
	for (int b = 0; b < 2; ++b) {
		const unsigned char *prev = (b == 0) ? iv : (cipher + 0);
		for (int i = 0; i < 16; ++i) {
			block[i] = static_cast<unsigned char>(plain[b * 16 + i] ^ prev[i]);
		}
		sceAesEncrypt(&aesCtx, block, cipher + b * 16);
	}

	char *idB64 = static_cast<char *>(SceNpCommonPs4_AA980113(alloc, 45));
	*outIdB64 = idB64;
	if (idB64 == NULL) {
		return NP_CSLA_ERR_OUT_OF_MEMORY;
	}
	sceClibMemset(idB64, 0, 45);
	ret = SceNpCommonPs4_EC456A83(cipher, idB64, 32);
	if (ret >= 0) {
		char *ivB64 = static_cast<char *>(SceNpCommonPs4_AA980113(alloc, 25));
		*outIvB64 = ivB64;
		if (ivB64 == NULL) {
			SceNpCommonPs4_6B428829(alloc, idB64);
			*outIdB64 = NULL;
			return NP_CSLA_ERR_OUT_OF_MEMORY;
		}
		sceClibMemset(ivB64, 0, 25);
		ret = SceNpCommonPs4_EC456A83(iv, ivB64, 16);
		if (ret >= 0) {
			return ret;
		}
		SceNpCommonPs4_6B428829(alloc, ivB64);
		*outIvB64 = NULL;
	}
	SceNpCommonPs4_6B428829(alloc, idB64);
	*outIdB64 = NULL;
	return ret;
}

static __attribute__((noinline)) int cslaFormatSystemSwVersion(char outVer[11])
{
	SceKernelSystemSwVersion info;
	info.size = sizeof(info);
	int ret = sceKernelGetSystemSwVersion(&info);
	if (ret >= 0) {
		unsigned int maj = static_cast<unsigned int>(info.version) >> 24;
		unsigned int min = (static_cast<unsigned int>(info.version) >> 12) & 0xFFFU;
		unsigned int pat = static_cast<unsigned int>(info.version) & 0xFFFU;
		sceClibMemset(outVer, 0, 11);
		sceClibSnprintf(outVer, 11, "%x.%03x.%03x", maj, min, pat);
	}
	return ret;
}

static __attribute__((noinline)) int cslaSignRequest(void *alloc, char **outSigB64, const char *idB64,
			   const char *ivB64, unsigned int appType, unsigned long long tsMs)
{
	char tsBuf[32];
	char atBuf[8];
	unsigned char key[32];
	unsigned char digest[32];

	sceClibMemset(atBuf, 0, sizeof(atBuf));
	sceClibMemset(tsBuf, 0, sizeof(tsBuf));
	sceClibMemset(key, 0, sizeof(key));
	sceClibMemset(digest, 0, sizeof(digest));
	sceClibSnprintf(tsBuf, sizeof(tsBuf), "%lld", static_cast<long long>(tsMs));
	sceClibSnprintf(atBuf, sizeof(atBuf), "%u", appType);

	SceSize msgLen = sceClibStrnlen(idB64, 0xFFFFFFFFU) +
			 sceClibStrnlen(ivB64, 0xFFFFFFFFU) +
			 sceClibStrnlen(atBuf, 0xFFFFFFFFU) +
			 sceClibStrnlen(tsBuf, 0xFFFFFFFFU) + 4U;
	char *msg = static_cast<char *>(SceNpCommonPs4_AA980113(alloc, msgLen));
	if (msg == NULL) {
		return NP_CSLA_ERR_OUT_OF_MEMORY;
	}
	sceClibMemset(msg, 0, msgLen);
	sceClibSnprintf(msg, msgLen, "%s.%s.%s.%s", idB64, ivB64, atBuf, tsBuf);
	cslaSelectKey(key);
	int ret = sceHmacSha256Digest(key, 32, msg, sceClibStrnlen(msg, 0xFFFFFFFFU), digest);
	if (ret >= 0 && outSigB64 != NULL) {
		char *sigB64 = static_cast<char *>(SceNpCommonPs4_AA980113(alloc, 45));
		*outSigB64 = sigB64;
		if (sigB64 != NULL) {
			sceClibMemset(sigB64, 0, 45);
			ret = SceNpCommonPs4_EC456A83(digest, sigB64, 32);
			if (ret < 0) {
				SceNpCommonPs4_6B428829(alloc, sigB64);
				*outSigB64 = NULL;
			}
		} else {
			ret = NP_CSLA_ERR_OUT_OF_MEMORY;
		}
	}
	SceNpCommonPs4_6B428829(alloc, msg);
	return ret;
}

static __attribute__((noinline)) int cslaHttpRequestToken(CslaHttpReq *req, const char *ticketB64,
				const char *idB64, const char *ivB64, const char *swVer,
				unsigned int appType, unsigned int slotIdx,
				unsigned long long tsMs, const char *sigB64,
				char *outToken, SceSize outTokenSize)
{
	char env[20];
	char host[48];
	char url[256];
	char *reqBody = NULL;
	char *respBody = NULL;
	int statusCode = 0;
	unsigned long long contentLen = 0;

	sceClibMemset(host, 0, sizeof(host));
	sceClibMemset(url, 0, sizeof(url));
	if (req == NULL || req->self != req) {
		return NP_CSLA_ERR_HTTP_INVALID_HANDLE;
	}
	SceNpCommonPs4_F5840D6E(&s_httpMutex);
	if (req->aborted != 0) {
		SceNpCommonPs4_4A1C1C3C(&s_httpMutex);
		return NP_CSLA_ERR_HTTP_BUSY;
	}
	SceNpCommonPs4_4A1C1C3C(&s_httpMutex);

	sceClibMemset(env, 0, 0x11);
	int ret = sceNpCommonGetNpEnviroment(env);
	if (ret < 0) {
		return ret;
	}
	sceClibSnprintf(host, sizeof(host), "csla.%s.community.playstation.net", env);
	if (sceClibSnprintf(url, sizeof(url), "%s://%s/csla/%s/console/lwConsoleToken",
			    "https", host, "v1") >= static_cast<int>(sizeof(url))) {
		return NP_CSLA_ERR_HTTP_BUFFER_TOO_SMALL;
	}
	reqBody = static_cast<char *>(SceNpCommonPs4_AA980113(req->alloc, NP_CSLA_REQ_BUF_SIZE));
	if (reqBody == NULL) {
		return NP_CSLA_ERR_HTTP_OUT_OF_MEMORY;
	}
	sceClibMemset(reqBody, 0, NP_CSLA_REQ_BUF_SIZE);
	if (sceClibSnprintf(reqBody, NP_CSLA_REQ_BUF_SIZE,
			    "{\"ticket\":\"%s\",\"id\":\"%s\",\"iv\":\"%s\",\"sv\":\"%s\","
			    "\"at\":%u,\"si\":\"%02u\",\"requestTimestamp\":%llu,\"signature\":\"%s\"}",
			    ticketB64, idB64, ivB64, swVer, appType, slotIdx, tsMs, sigB64) >=
	    static_cast<int>(NP_CSLA_REQ_BUF_SIZE)) {
		ret = NP_CSLA_ERR_HTTP_BUFFER_TOO_SMALL;
	} else {
		SceSize bodyLen = sceClibStrnlen(reqBody, 0xFFFFFFFFU);
		ret = cslaHttpOpenPost(req, url, bodyLen);
		if (ret >= 0) {
			respBody = static_cast<char *>(SceNpCommonPs4_AA980113(req->alloc, NP_CSLA_RESP_BUF_SIZE));
			if (respBody == NULL) {
				ret = NP_CSLA_ERR_HTTP_OUT_OF_MEMORY;
			} else {
				sceClibMemset(respBody, 0, NP_CSLA_RESP_BUF_SIZE);
				ret = sceHttpSendRequest(req->reqId, reqBody, bodyLen);
				if (ret >= 0) {
					ret = sceHttpGetStatusCode(req->reqId, &statusCode);
				}
				if (ret >= 0) {
					ret = sceHttpGetResponseContentLength(req->reqId, &contentLen);
				}
				SceSize totalRead = 0;
				while (ret >= 0 && totalRead < NP_CSLA_RESP_BUF_SIZE - 1) {
					int n = sceHttpReadData(req->reqId, respBody + totalRead,
								NP_CSLA_RESP_BUF_SIZE - 1 - totalRead);
					if (n < 0) {
						ret = n;
						break;
					}
					if (n == 0) {
						break;
					}
					totalRead += static_cast<SceSize>(n);
				}
				if (ret >= 0) {
					if (statusCode == 200) {
						ret = cslaParseTokenJson(respBody, totalRead, outToken, outTokenSize);
					} else {
						unsigned int apiErr = 0;
						ret = cslaParseErrorJson(statusCode, respBody, totalRead, &apiErr);
						if (ret >= 0) {
							ret = static_cast<int>(apiErr);
						}
					}
				}
			}
		}
	}

	if (req->reqId != 0) {
		sceHttpDeleteRequest(req->reqId);
		req->reqId = 0;
	}
	if (req->connId != 0) {
		sceHttpDeleteConnection(req->connId);
		req->connId = 0;
	}
	if (respBody != NULL) {
		SceNpCommonPs4_6B428829(req->alloc, respBody);
	}
	if (reqBody != NULL) {
		SceNpCommonPs4_6B428829(req->alloc, reqBody);
	}
	return ret;
}

static __attribute__((noinline)) int cslaFreePair(void *alloc, void *idB64, void *ivB64)
{
	SceNpCommonPs4_6B428829(alloc, idB64);
	SceNpCommonPs4_6B428829(alloc, ivB64);
	return 0;
}

int CslaTokenCache::GetToken(CslaRequest *req, void *outBuf, unsigned char forceRefresh)
{
	SceRtcTick nowTick;
	SceRtcTick refreshTick;
	char swVer[11];
	char *ticketB64 = NULL;
	char *idB64 = NULL;
	char *ivB64 = NULL;
	char *sigB64 = NULL;
	char *tokenBuf = NULL;
	CslaHttpReq *httpReq = NULL;
	void *alloc = cslaGetAlloc();

	int ret = sceRtcGetCurrentRetainedNetworkTick(&nowTick);
	if (ret < 0) {
		return ret;
	}
	m_client->Lock();
	SceLong64 halfLife = static_cast<SceLong64>((m_expireTick - m_issuedTick) >> 1);
	ret = sceRtcTickAddTicks(&refreshTick, reinterpret_cast<const SceRtcTick *>(&m_issuedTick), halfLife);
	if (ret < 0) {
		m_client->Unlock();
		return ret;
	}
	if (forceRefresh == 0 && nowTick.tick < refreshTick.tick) {
		sceClibMemcpy_safe(outBuf, m_tokenData, NP_CSLA_TOKEN_DATA_SIZE);
		m_client->Unlock();
		return 0;
	}
	m_client->Unlock();

	tokenBuf = static_cast<char *>(SceNpCommonPs4_AA980113(alloc, NP_CSLA_TOKEN_BUF_SIZE));
	if (tokenBuf == NULL) {
		return NP_CSLA_ERR_OUT_OF_MEMORY;
	}
	sceClibMemset(tokenBuf, 0, NP_CSLA_TOKEN_BUF_SIZE);

	ret = cslaGetEncodedTicket(alloc, &ticketB64);
	if (ret >= 0) {
		ret = cslaGetEncryptedOpenPsId(alloc, &idB64, &ivB64);
	}
	if (ret >= 0) {
		ret = cslaFormatSystemSwVersion(swVer);
	}
	if (ret >= 0) {
		ret = cslaHttpCreateReq(alloc, &httpReq);
	}
	if (ret >= 0) {
		m_client->Lock();
		if (req->IsAborted() != 0) {
			m_client->Unlock();
			ret = NP_CSLA_ERR_ABORTED;
		} else {
			req->SetHttpReq(httpReq);
			m_client->Unlock();
			unsigned long long tsMs = (nowTick.tick - NP_CSLA_UNIX_EPOCH_TICKS) / 1000ULL;
			ret = cslaSignRequest(alloc, &sigB64, idB64, ivB64, 6U, tsMs);
			if (ret >= 0) {
				ret = cslaHttpRequestToken(httpReq, ticketB64, idB64, ivB64, swVer, 6U, 0U,
							   tsMs, sigB64, tokenBuf, NP_CSLA_TOKEN_BUF_SIZE - 1);
			}
			if (ret >= 0) {
				SceRtcTick expTick;
				expTick.tick = 0;
				ret = cslaExtractJwtExpiry(alloc, &expTick, tokenBuf);
				if (ret >= 0) {
					m_client->Lock();
					sceClibMemcpy_safe(m_tokenData, tokenBuf, NP_CSLA_TOKEN_DATA_SIZE);
					m_issuedTick = nowTick.tick;
					m_expireTick = expTick.tick;
					sceClibMemcpy_safe(outBuf, m_tokenData, NP_CSLA_TOKEN_DATA_SIZE);
					m_client->Unlock();
				}
			}
		}
	}

	if (sigB64 != NULL) {
		SceNpCommonPs4_6B428829(alloc, sigB64);
	}
	cslaFreePair(alloc, idB64, ivB64);
	if (ticketB64 != NULL) {
		SceNpCommonPs4_6B428829(alloc, ticketB64);
	}
	if (httpReq != NULL) {
		cslaHttpDestroyReq(httpReq);
		m_client->Lock();
		req->SetHttpReq(NULL);
		m_client->Unlock();
	}
	if (tokenBuf != NULL) {
		SceNpCommonPs4_6B428829(alloc, tokenBuf);
	}
	return ret;
}

static __attribute__((noinline)) int cslaInitRng(void)
{
	unsigned int seed = 0;
	int ret = SceNpCommonPs4_A25DA29A(&seed);
	if (ret >= 0) {
		sceSfmt19937InitGenRand(s_sfmtState, seed);
	}
	return ret;
}

static __attribute__((noinline)) int cslaClientInit(const NpCslaAllocator *alloc)
{
	if (s_client != NULL) {
		return NP_CSLA_ERR_CLIENT_ALREADY_INIT;
	}
	s_allocator = *alloc;
	void *raw = SceNpCommonPs4_0C922423(sizeof(CslaClient), s_allocator.alloc);
	if (raw == NULL) {
		return NP_CSLA_ERR_OUT_OF_MEMORY;
	}
	s_client = new (raw) CslaClient();
	void *cacheRaw = SceNpCommonPs4_0C922423(sizeof(CslaTokenCache), s_allocator.alloc);
	if (cacheRaw != NULL) {
		s_client->m_cache = new (cacheRaw) CslaTokenCache(s_client);
	}
	if (s_client->m_cache == NULL) {
		delete s_client;
		s_client = NULL;
		return NP_CSLA_ERR_OUT_OF_MEMORY;
	}
	int ret = SceNpCommonPs4_4858EFB6(&s_client->m_mutex, "SceNpCslaClientLock", 1);
	if (ret < 0) {
		delete s_client->m_cache;
		s_client->m_cache = NULL;
		delete s_client;
		s_client = NULL;
	}
	return ret;
}

static __attribute__((noinline)) int cslaCoreInit(const NpCslaAllocator *alloc)
{
	int ret = cslaHttpInit();
	if (ret < 0) {
		return ret;
	}
	cslaInitRng();
	ret = cslaClientInit(alloc);
	if (ret < 0) {
		cslaHttpTerm();
	}
	return ret;
}

static __attribute__((noinline)) int cslaCoreCreate(int *optArg)
{
	CslaClient *client = CslaClient::GetInstance();
	client->Lock();
	CslaRequest *req = NULL;
	if (optArg != NULL && *optArg != 0) {
		void *raw = SceNpCommonPs4_0C922423(sizeof(CslaRequest),
						    reinterpret_cast<void *>(static_cast<uintptr_t>(*optArg)));
		if (raw != NULL)
			req = new (raw) CslaRequest(optArg, client);
	} else {
		void *alloc = cslaGetAlloc();
		void *raw = SceNpCommonPs4_0C922423(sizeof(CslaRequest), alloc);
		if (raw != NULL)
			req = new (raw) CslaRequest(optArg, client);
	}
	int res = NP_CSLA_ERR_OUT_OF_MEMORY;
	if (req != NULL) {
		client->AddRequest(req);
		res = req->GetHandle();
	}
	client->Unlock();
	return res;
}

static __attribute__((noinline)) int cslaCoreDestroy(int handle)
{
	int ret = 0;
	CslaClient *client = CslaClient::GetInstance();
	client->Lock();
	CslaRequest *req = client->FindRequest(handle);
	if (req != NULL) {
		client->RemoveRequest(req);
		req->Abort();
		delete req;
	} else {
		ret = NP_CSLA_ERR_INVALID_HANDLE;
	}
	client->Unlock();
	return ret;
}

static __attribute__((noinline)) int cslaCoreAbort(int handle)
{
	CslaClient *client = CslaClient::GetInstance();
	CslaRequest *req = client->FindRequest(handle);
	if (req == NULL) {
		return NP_CSLA_ERR_INVALID_HANDLE;
	}
	return req->Abort();
}

static __attribute__((noinline)) int cslaCoreGet(int handle, void *outBuf, unsigned char forceRefresh)
{
	CslaClient *client = CslaClient::GetInstance();
	CslaRequest *req = client->FindRequest(handle);
	if (req == NULL) {
		return NP_CSLA_ERR_INVALID_HANDLE;
	}
	client->Lock();
	unsigned char busy = req->IsBusy();
	if (busy == 0) {
		req->SetBusy();
	}
	client->Unlock();
	if (busy != 0) {
		return NP_CSLA_ERR_BUSY;
	}
	int ret = client->m_cache->GetToken(req, outBuf, forceRefresh);
	req->ClearBusy();
	return ret;
}

static __attribute__((noinline)) void cslaCoreTerm(void)
{
	CslaClient *client = CslaClient::GetInstance();
	client->Lock();
	client->m_cache->Clear();
	client->Unlock();
}

int npOAuthConsoleTokenInit(void *alloc)
{
	if (s_cslaInitialized != 0) {
		return NP_CSLA_ERR_ALREADY_INIT;
	}
	if (alloc == NULL) {
		return NP_CSLA_ERR_INVALID_ARG;
	}
	int ret = cslaCoreInit(static_cast<const NpCslaAllocator *>(alloc));
	if (ret >= 0) {
		s_cslaInitialized = 1;
	}
	return ret;
}

int npOAuthConsoleTokenCreate(int *outHandle)
{
	if (s_cslaInitialized == 0) {
		return NP_CSLA_ERR_NOT_INIT;
	}
	return cslaCoreCreate(outHandle);
}

int npOAuthConsoleTokenDestroy(int handle)
{
	if (s_cslaInitialized == 0) {
		return NP_CSLA_ERR_NOT_INIT;
	}
	return cslaCoreDestroy(handle);
}

int npOAuthConsoleTokenAbort(int handle)
{
	if (s_cslaInitialized == 0) {
		return NP_CSLA_ERR_NOT_INIT;
	}
	return cslaCoreAbort(handle);
}

int npOAuthConsoleTokenGet(int handle, void *outBuf, bool forceRefresh)
{
	if (s_cslaInitialized == 0) {
		return NP_CSLA_ERR_NOT_INIT;
	}
	if (outBuf == NULL) {
		return NP_CSLA_ERR_INVALID_ARG;
	}
	return cslaCoreGet(handle, outBuf, static_cast<unsigned char>(forceRefresh));
}

int npOAuthConsoleTokenTerm(void)
{
	if (s_cslaInitialized == 0) {
		return NP_CSLA_ERR_NOT_INIT;
	}
	cslaCoreTerm();
	return 0;
}
