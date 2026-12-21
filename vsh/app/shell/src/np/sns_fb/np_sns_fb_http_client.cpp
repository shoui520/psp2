/*
 * np_sns_fb_http_client.cpp
 * Facebook REST/HTTP request signing, transport, JSON login/verify,
 * and XML response parsers for SceNpSnsFb
 * (3.650.011-CEX: 0x813F8920..0x813F9265, 0x813F9330..0x813F94B7,
 *  0x813F9658..0x813FA10B, 0x813FA1C2..0x813FA1FB, 0x813FA320..0x813FA5B5,
 *  0x813FA640..0x813FA7F7, 0x81455EAC..0x814567BF).
 */
#include "np_sns_fb_internal.h"
#include <kernel/threadmgr.h>

extern "C" {
int sceHttpCreateConnection(int tmplId, const char *serverName, const char *scheme,
			    unsigned short port, int enableKeepalive);
int sceHttpCreateRequest(int connId, int method, const char *path,
			 SceUInt64 contentLength);
int sceHttpDeleteConnection(int connId);
int sceHttpDeleteRequest(int reqId);
int sceHttpAddRequestHeader(int id, const char *name, const char *value,
			    unsigned int mode);
int sceHttpSetRequestContentLength(int id, SceUInt64 contentLength);
int sceHttpSendRequest(int reqId, const void *postData, unsigned int size);
int sceHttpGetStatusCode(int reqId, int *statusCode);
int sceHttpReadData(int reqId, void *data, unsigned int size);
int sceHttpUriEscape(char *out, unsigned int *require, unsigned int prepare,
		     const char *in);
int sceMd5BlockInit(void *ctx);
int sceMd5BlockUpdate(void *ctx, const void *data, SceSize len);
int sceMd5BlockResult(void *ctx, void *digest);
int SceNpCommon_55F7FCF7(SceUInt64 *outTick);
int SceNpCommon_CC8E6AC6(const char *str);
void *ScebXCe_B8DDE741(SceSize size);
int ScebXCe_C85586BD(void *parser);
int ScebXCe_FF7CB737(void *parser, int flag);
unsigned int ScebXCe_4E9A7061(void *parser, const void *buf, SceSize len,
			      int isFinal, void *userData);
int ScebXCe_928189AB(void *parser);
int ScebXCe_EC560647(void *parser);
int npSnsFbJsonClientCreate(const void *cfg, void **outClient);
int npSnsFbJsonClientDestroy(const void *cfg, void *client);
}

extern int g_snsFbHttpSubTmplId;

struct SnsFbHttpClientConfig {
	int tmplId;			/* +0x00 */
	const char *appKey;		/* +0x04 */
	const char *appSecret;		/* +0x08 */
	sce::Np::SnsFb::AllocFn alloc;	/* +0x0C */
	sce::Np::SnsFb::FreeFn free;	/* +0x10 */
	SceUInt32 flags;		/* +0x14 */
};

struct SnsFbSessionData {
	char sessionKey[151];		/* +0x000 */
	char sessionSecret[33];		/* +0x097 */
	char uid[21];			/* +0x0B8 */
	char accessToken[256];		/* +0x0CD */
};					/* sizeof == 0x1CD */

struct SnsFbRestErrorOut {
	int errorCode;			/* +0x00 */
	char *errorMsg;			/* +0x04 */
	SceSize errorMsgSize;		/* +0x08 */
	unsigned char truncated;	/* +0x0C */
};

struct SnsFbFeedErrorOut {
	int errorCode;			/* +0x00 */
	char *errorMsg;			/* +0x04 */
	SceSize errorMsgSize;		/* +0x08 */
	unsigned char truncated;	/* +0x0C */
};

namespace {

#define NP_SNS_FB_ERROR_OOM		(-2141875196)	/* 0x80559404 */
#define NP_SNS_FB_ERROR_ABORTED		(-2141875194)	/* 0x80559406 */
#define NP_SNS_FB_ERROR_INVALID_URL	(-2141875189)	/* 0x8055940B */
#define NP_SNS_FB_ERROR_NOT_INIT	(-2141875198)	/* 0x80559402 */
#define NP_SNS_FB_HTTP_ERROR_BAD_STATUS	(-2143088511)	/* 0x80431081 */
#define NP_SNS_FB_HTTP_ERROR_BUFFER	(-2143088606)	/* 0x80431022 */
#define NP_SNS_FB_XML_MORE_DATA		0x80852100u
#define NP_SNS_FB_XML_EOF_LIMIT		0x808520FFu

struct SnsFbJsonClientHandle {
	SceKernelLwMutexWork mutex;	/* +0x00 */
	unsigned char aborted;		/* +0x20 */
	unsigned char active;		/* +0x21 */
	unsigned char pad[2];		/* +0x22 */
	int connId;			/* +0x24 */
	int reqId;			/* +0x28 */
};

struct SnsFbFeedClientHandle {
	SnsFbJsonClientHandle *json;	/* +0x00 */
	int reserved;			/* +0x04 */
	SceKernelLwMutexWork mutex;	/* +0x08 */
	unsigned char aborted;		/* +0x28 */
};

struct SnsFbFeedConfig {
	const char *appKey;		/* +0x00 */
	const char *appSecret;		/* +0x04 */
	SceUInt32 flags;		/* +0x08 */
	int tmplId;			/* +0x0C */
};

struct SnsFbParamPair {
	const char *key;
	const char *val;
};

struct SnsFbParamList {
	SceUInt32 count;
	SnsFbParamPair *pairs;
};

struct SnsFbConnInfo {
	const char *scheme;		/* +0x00 */
	const char *host;		/* +0x04 */
	int unused0;			/* +0x08 */
	int unused1;			/* +0x0C */
	const char *path;		/* +0x10 */
	int port;			/* +0x14 */
};

struct SnsFbJsonResponseCtx {
	SnsFbParamList *params;		/* +0x00 */
	void *unused;			/* +0x04 */
	void *handler;			/* +0x08 */
	int parseFlags;			/* +0x0C */
	void *outData;			/* +0x10 */
	int httpStatus;			/* +0x14 */
	int errorCode;			/* +0x18 */
};

struct SnsFbPermNodeLayout : public sce::Np::SnsFb::SnsFbHeapObject {
	char name[65];			/* +0x004 */
	char grantUrl[256];		/* +0x045 */
	char permValue[256];		/* +0x145 */
	unsigned char granted;		/* +0x245 */
	SnsFbPermNodeLayout *prev;	/* +0x248 */
	SnsFbPermNodeLayout *next;	/* +0x24C */
};

struct SnsFbPermListLayout {
	void *vtable;			/* +0x000 */
	SnsFbPermNodeLayout sentinel;	/* +0x004..+0x253 */
};

struct SnsFbJsonLoginOut {
	SnsFbSessionData *session;	/* +0x00 */
	char pad[28];			/* +0x04 */
	int errorCode;			/* +0x20 */
};

struct SnsFbJsonVerifyOut {
	SnsFbSessionData *session;	/* +0x00 */
	char uid[24];			/* +0x04 */
	int errorCode;			/* +0x1C */
};

struct SnsFbProxyAuthBuf {
	char token[0x1001];		/* +0x0000 */
	char pad[7];			/* +0x1001 */
	SceUInt64 expiry;		/* +0x1008 */
};					/* sizeof == 0x1010 */

struct SnsFbStreamPublishOut {
	char *buf;			/* +0x00 */
	SceSize size;			/* +0x04 */
};

struct SnsFbXmlParserInternal {
	unsigned char pad[0xCC];
	void *userData;			/* +0xCC */
	void *handler;			/* +0xD0 */
	unsigned char stopped;		/* +0xD4 */
};

/* Parameter tables from .data (0x81549544 and 0x81549584) */
static const SnsFbParamPair kGetLoggedInUserParams[] = {
	{ "api_key",     NULL },
	{ "call_id",     NULL },
	{ "fields",      NULL },
	{ "method",      "facebook.users.getLoggedInUser" },
	{ "session_key", NULL },
	{ "v",           "1.0" },
};

static const SnsFbParamPair kStreamPublishParams[] = {
	{ "action_links", NULL },
	{ "api_key",      NULL },
	{ "attachment",   NULL },
	{ "message",      NULL },
	{ "method",       "facebook.stream.publish" },
	{ "session_key",  NULL },
	{ "target_id",    NULL },
	{ "uid",          NULL },
	{ "v",            "1.0" },
};

static inline __attribute__((always_inline)) void initFeedSubCfg(SnsFbHttpClientConfig *out,
						     const SnsFbFeedConfig *params)
{
	sceClibMemset(out, 0, sizeof(*out));
	out->tmplId = g_snsFbHttpSubTmplId;
	out->alloc = sce::Np::SnsFb::snsFbMalloc;
	out->free = sce::Np::SnsFb::snsFbFree;
	if (params != NULL) {
		out->appKey = params->appKey;
		out->appSecret = params->appSecret;
		out->flags = params->flags;
		if (params->tmplId != 0) {
			out->tmplId = params->tmplId;
		}
	}
}

static __attribute__((noinline)) void copySessionData(SnsFbSessionData *dst,
						      const SnsFbSessionData *src)
{
	sceClibMemset(dst, 0, sizeof(*dst));
	sceClibStrncpy(dst->uid, src->uid, 0x14u);
	sceClibStrncpy(dst->sessionKey, src->sessionKey, 0x96u);
	sceClibStrncpy(dst->sessionSecret, src->sessionSecret, 0x20u);
}

static __attribute__((noinline)) int feedClientResetJson(SnsFbFeedClientHandle *client,
							 SnsFbJsonClientHandle **outJson)
{
	if (g_snsFbHttpSubTmplId == 0) {
		return NP_SNS_FB_ERROR_NOT_INIT;
	}
	int ret = sceKernelLockLwMutex(&client->mutex, 1, NULL);
	if (ret < 0) {
		return ret;
	}
	if (client->aborted != 0) {
		ret = NP_SNS_FB_ERROR_ABORTED;
	} else {
		SnsFbHttpClientConfig cfg;
		initFeedSubCfg(&cfg, NULL);
		if (client->json != NULL) {
			npSnsFbJsonClientDestroy(&cfg, client->json);
			client->json = NULL;
		}
		ret = npSnsFbJsonClientCreate(&cfg, reinterpret_cast<void **>(&client->json));
		if (ret < 0) {
			client->json = NULL;
		} else {
			*outJson = client->json;
			ret = 0;
		}
	}
	sceKernelUnlockLwMutex(&client->mutex, 1);
	return ret;
}

static inline __attribute__((always_inline)) SnsFbPermNodeLayout *findOrCreatePermNode(SnsFbPermListLayout *list,
						 const char *name,
						 int *created)
{
	SnsFbPermNodeLayout *cur = list->sentinel.next;
	while (cur != NULL) {
		if (sceClibStrncmp(cur->name, name, 0x40u) == 0) {
			*created = 0;
			return cur;
		}
		cur = cur->next;
	}
	SnsFbPermNodeLayout *tail = &list->sentinel;
	while (tail->next != NULL) {
		tail = tail->next;
	}
	SnsFbPermNodeLayout *node = new SnsFbPermNodeLayout();
	if (node != NULL) {
		sceClibMemset(node->grantUrl, 0, sizeof(node->grantUrl));
		sceClibMemset(node->permValue, 0, sizeof(node->permValue));
		node->granted = 0;
		node->prev = NULL;
		node->next = NULL;
		sceClibMemset(node->name, 0, sizeof(node->name));
		sceClibStrncpy(node->name, name, 0x40u);
		tail->next = node;
		node->prev = tail;
		*created = 1;
		return node;
	}
	*created = 0;
	return NULL;
}

/* Text buffer helper (0x813F9D22, 0x813F9D74, 0x813F9DE4, 0x813F9EB2, 0x813FA00A) */
struct SnsFbTextBuffer {
	SceSize capacity;		/* +0x00 */
	SceSize length;			/* +0x04 */
	char *data;			/* +0x08 */

	SnsFbTextBuffer() : capacity(256), length(0), data(NULL) {}
	__attribute__((noinline)) ~SnsFbTextBuffer()
	{
		if (data != NULL) {
			sce::Np::SnsFb::snsFbFree(data);
			data = NULL;
		}
	}

	__attribute__((noinline)) int clear()
	{
		if (data != NULL) {
			sceClibMemset(data, 0, capacity);
		}
		length = 0;
		return 0;
	}

	inline int appendInline(const void *src, SceSize len)
	{
		if (data == NULL) {
			data = static_cast<char *>(sce::Np::SnsFb::snsFbMalloc(capacity));
			if (data != NULL) {
				sceClibMemset(data, 0, capacity);
			}
			if (data == NULL) {
				return NP_SNS_FB_ERROR_OOM;
			}
		}
		if (length + len >= capacity) {
			return NP_SNS_FB_ERROR_OOM;
		}
		sceClibMemcpy_safe(data + length, src, len);
		length += len;
		data[length] = '\0';
		return 0;
	}

	__attribute__((noinline)) int append(const void *src, SceSize len)
	{
		if (data == NULL) {
			data = static_cast<char *>(sce::Np::SnsFb::snsFbMalloc(capacity));
			if (data != NULL) {
				sceClibMemset(data, 0, capacity);
			}
			if (data == NULL) {
				return NP_SNS_FB_ERROR_OOM;
			}
		}
		if (length + len >= capacity) {
			return NP_SNS_FB_ERROR_OOM;
		}
		sceClibMemcpy_safe(data + length, src, len);
		length += len;
		data[length] = '\0';
		return 0;
	}

	__attribute__((noinline)) char *c_str()
	{
		if (data == NULL) {
			data = static_cast<char *>(sce::Np::SnsFb::snsFbMalloc(capacity));
			if (data != NULL) {
				sceClibMemset(data, 0, capacity);
			}
		}
		return data;
	}
};

/* Base XML SAX handler (vtable 0x81541960, 15 slots, sizeof == 0x24) */
class SnsFbSaxHandlerBase {
public:
	int lastError;			/* +0x04 */
	unsigned char inError;		/* +0x08 */
	int parseDepth;			/* +0x0C */
	int errorState;			/* +0x10 */
	SnsFbRestErrorOut *errOut;	/* +0x14 */
	SnsFbTextBuffer textBuf;	/* +0x18..+0x23 */

	__attribute__((noinline)) explicit SnsFbSaxHandlerBase(SnsFbRestErrorOut *out)
		: lastError(0), inError(0), parseDepth(0), errorState(0), errOut(out)
	{
		if (errOut != NULL) {
			errOut->errorCode = 0;
			if (errOut->errorMsg != NULL) {
				sceClibMemset(errOut->errorMsg, 0, errOut->errorMsgSize);
			}
			errOut->truncated = 0;
		}
	}

	__attribute__((noinline)) virtual ~SnsFbSaxHandlerBase() {}

	virtual void onStartDocument() {}

	virtual int onStartElement(void *userData, const char *name, SceSize len, int extra)
	{
		if (inError != 0) {
			if (len == 10 && sceClibStrncmp(name, "error_code", len) == 0) {
				if (textBuf.data != NULL) {
					sceClibMemset(textBuf.data, 0, textBuf.capacity);
				}
				textBuf.length = 0;
				errorState = 2;
			} else if (len == 9 && sceClibStrncmp(name, "error_msg", len) == 0) {
				if (textBuf.data != NULL) {
					sceClibMemset(textBuf.data, 0, textBuf.capacity);
				}
				textBuf.length = 0;
				errorState = 3;
			}
			return 0;
		}
		if (len == 14 && sceClibStrncmp(name, "error_response", len) == 0) {
			inError = 1;
			errorState = 1;
			return 0;
		}
		int ret = handleStartElement(userData, name, len, extra);
		if (ret < 0) {
			lastError = ret;
		}
		return ret;
	}

	virtual int onCharacters(void *userData, const void *src, SceSize len)
	{
		if (inError != 0) {
			int ret = 0;
			if (errorState == 2) {
				ret = textBuf.appendInline(src, len);
			} else if (errorState == 3) {
				ret = textBuf.appendInline(src, len);
			}
			if (ret < 0) {
				lastError = ret;
				return ret;
			}
			return 0;
		}
		int ret = handleCharacters(userData, src, len);
		if (ret < 0) {
			lastError = ret;
		}
		return ret;
	}

	virtual int onEndElement(void *userData)
	{
		if (inError != 0) {
			if (errorState == 2) {
				errorState = 1;
				if (errOut != NULL) {
					errOut->errorCode = SceNpCommon_CC8E6AC6(textBuf.c_str());
				}
				textBuf.clear();
			} else if (errorState == 3) {
				errorState = 1;
				if (errOut != NULL && errOut->errorMsg != NULL) {
					sceClibStrncpy(errOut->errorMsg, textBuf.c_str(),
						       errOut->errorMsgSize - 1);
					errOut->errorMsg[errOut->errorMsgSize - 1] = '\0';
					errOut->truncated = (textBuf.length >= errOut->errorMsgSize) ? 1 : 0;
				}
				textBuf.clear();
			}
			return 0;
		}
		int ret = handleEndElement(userData);
		if (ret < 0) {
			lastError = ret;
		}
		return ret;
	}

	virtual void onEndDocument() {}
	virtual void onComment() {}
	virtual int onEntity(void *, int, const char *, SceSize) { return 0; }
	virtual void onProcessingInstruction() {}
	virtual int onSkippedEntity(void *) { return 0; }
	virtual void onCdata() {}

	virtual int handleStartElement(void *userData, const char *name, SceSize len, int extra) = 0;
	virtual int handleCharacters(void *userData, const void *src, SceSize len) = 0;
	virtual int handleEndElement(void *userData) = 0;
};

/* permissions_info XML handler (vtable 0x8154180C) */
class SnsFbPermInfoHandler : public SnsFbSaxHandlerBase {
public:
	int state;			/* +0x24 */
	SnsFbTextBuffer permName;	/* +0x28 */
	SnsFbTextBuffer headerText;	/* +0x34 */

	explicit SnsFbPermInfoHandler(SnsFbRestErrorOut *out)
		: SnsFbSaxHandlerBase(out), state(0) {}

	virtual int onEntity(void *userData, int entityType, const char *text, SceSize len)
	{
		switch (entityType) {
		case 0:
			handleCharacters(userData, "&", 1);
			break;
		case 1:
			handleCharacters(userData, "\"", 1);
			break;
		case 2:
			handleCharacters(userData, "<", 1);
			break;
		case 3:
			handleCharacters(userData, ">", 1);
			break;
		case 4:
			handleCharacters(userData, "'", 1);
			break;
		case 6:
			handleCharacters(userData, text, len);
			break;
		default:
			handleCharacters(userData, "&", 1);
			handleCharacters(userData, text, len);
			handleCharacters(userData, ";", 1);
			break;
		}
		return 0;
	}

	virtual int handleStartElement(void *, const char *name, SceSize len, int)
	{
		if (len == 18 && sceClibStrncmp(name, "fql_query_response", len) == 0) {
			if (state == 0) {
				state = 1;
			}
		} else if (len == 16 && sceClibStrncmp(name, "permissions_info", len) == 0) {
			if (state == 1) {
				state = 2;
			}
		} else if (len == 15 && sceClibStrncmp(name, "permission_name", len) == 0) {
			if (state == 2) {
				permName.clear();
				state = 3;
			}
		} else if (len == 6 && sceClibStrncmp(name, "header", len) == 0) {
			if (state == 2) {
				headerText.clear();
				state = 4;
			}
		} else if (len == 7 && sceClibStrncmp(name, "summary", len) == 0) {
			if (state == 2) {
				textBuf.clear();
				state = 5;
			}
		}
		return 0;
	}

	virtual int handleCharacters(void *, const void *src, SceSize len)
	{
		int ret = 0;
		switch (state) {
		case 3:
			ret = permName.append(src, len);
			break;
		case 4:
			ret = headerText.append(src, len);
			break;
		case 5:
			ret = textBuf.append(src, len);
			break;
		default:
			return 0;
		}
		return (ret < 0) ? ret : 0;
	}

	virtual int handleEndElement(void *userData)
	{
		SnsFbPermListLayout *list = *static_cast<SnsFbPermListLayout **>(userData);
		if (state == 2) {
			int created = 0;
			const char *name = permName.c_str();
			SnsFbPermNodeLayout *node = findOrCreatePermNode(list, name, &created);
			char *dst = (node != NULL) ? node->grantUrl : list->sentinel.name;
			sceClibStrncpy(dst, headerText.c_str(), 0xFFu);

			node = findOrCreatePermNode(list, permName.c_str(), &created);
			dst = (node != NULL) ? node->permValue : (list->sentinel.name + 0x100);
			sceClibStrncpy(dst, textBuf.c_str(), 0xFFu);
			state = 1;
		} else if (state == 3 || state == 4 || state == 5) {
			state = 2;
		} else if (state == 1) {
			state = 0;
		}
		return 0;
	}
};

/* permissions XML handler (vtable 0x815418BC) */
class SnsFbPermHandler : public SnsFbSaxHandlerBase {
public:
	int state;			/* +0x24 */
	SnsFbTextBuffer permName;	/* +0x28 */

	explicit SnsFbPermHandler(SnsFbRestErrorOut *out)
		: SnsFbSaxHandlerBase(out), state(0) {}

	virtual int handleStartElement(void *, const char *name, SceSize len, int)
	{
		if (len == 18 && sceClibStrncmp(name, "fql_query_response", len) == 0) {
			if (state == 0) {
				state = 1;
			}
		} else if (len == 11 && sceClibStrncmp(name, "permissions", len) == 0) {
			if (state == 1) {
				state = 2;
			}
		} else if (state == 2) {
			permName.clear();
			permName.append(name, len);
			textBuf.clear();
			state = 3;
		}
		return 0;
	}

	virtual int handleCharacters(void *, const void *src, SceSize len)
	{
		if (state != 3) {
			return 0;
		}
		int ret = textBuf.append(src, len);
		return (ret < 0) ? ret : 0;
	}

	virtual int handleEndElement(void *userData)
	{
		if (state == 1) {
			state = 0;
		} else if (state == 2) {
			state = 1;
		} else if (state == 3) {
			state = 2;
			int granted = (SceNpCommon_CC8E6AC6(textBuf.c_str()) != 0) ? 1 : 0;
			SnsFbPermListLayout *list = *static_cast<SnsFbPermListLayout **>(userData);
			int created = 0;
			SnsFbPermNodeLayout *node = findOrCreatePermNode(list, permName.c_str(), &created);
			if (node != NULL) {
				node->granted = static_cast<unsigned char>(granted);
			}
		}
		return 0;
	}
};

/* proxy.authorize XML handler (vtable 0x81541910) */
class SnsFbProxyAuthHandler : public SnsFbSaxHandlerBase {
public:
	int state;			/* +0x24 */

	explicit SnsFbProxyAuthHandler(SnsFbRestErrorOut *out)
		: SnsFbSaxHandlerBase(out), state(0)
	{
		textBuf.capacity = 0x1001;
	}

	virtual int handleStartElement(void *, const char *name, SceSize len, int)
	{
		if (len == 12 && sceClibStrncmp(name, "access_token", len) == 0) {
			textBuf.clear();
			state = 3;
		} else if (len == 7 && sceClibStrncmp(name, "expires", len) == 0) {
			textBuf.clear();
			state = 4;
		}
		return 0;
	}

	virtual int handleCharacters(void *, const void *src, SceSize len)
	{
		if (state < 3 || state > 4) {
			return 0;
		}
		int ret = textBuf.append(src, len);
		return (ret < 0) ? ret : 0;
	}

	virtual int handleEndElement(void *userData)
	{
		SnsFbProxyAuthBuf *out = static_cast<SnsFbProxyAuthBuf *>(userData);
		if (state == 3) {
			state = 0;
			sceClibStrncpy(out->token, textBuf.c_str(), 0x1001u);
		} else if (state == 4) {
			state = 0;
			const char *p = textBuf.c_str();
			SceUInt64 val = 0;
			while (*p >= '0' && *p <= '9') {
				val = val * 10 + static_cast<SceUInt64>(*p - '0');
				p++;
			}
			out->expiry = val;
		}
		return 0;
	}
};

/* auth.grantExtendedPermission XML handler (vtable 0x815419A4) */
class SnsFbGrantPermHandler : public SnsFbSaxHandlerBase {
public:
	int state;			/* +0x24 */

	explicit SnsFbGrantPermHandler(SnsFbRestErrorOut *out)
		: SnsFbSaxHandlerBase(out), state(0) {}

	virtual int handleStartElement(void *, const char *name, SceSize len, int)
	{
		if (len == 37 && sceClibStrncmp(name, "auth_grantExtendedPermission_response", len) == 0) {
			textBuf.clear();
			state = 1;
		}
		return 0;
	}

	virtual int handleCharacters(void *, const void *src, SceSize len)
	{
		if (state != 1) {
			return 0;
		}
		int ret = textBuf.append(src, len);
		return (ret < 0) ? ret : 0;
	}

	virtual int handleEndElement(void *userData)
	{
		if (state == 1) {
			state = 0;
			*static_cast<int *>(userData) = SceNpCommon_CC8E6AC6(textBuf.c_str());
		}
		return 0;
	}
};

/* stream.publish XML handler (vtable 0x81541A10) */
class SnsFbStreamPublishHandler : public SnsFbSaxHandlerBase {
public:
	int state;			/* +0x24 */

	explicit SnsFbStreamPublishHandler(SnsFbRestErrorOut *out)
		: SnsFbSaxHandlerBase(out), state(0) {}

	virtual int handleStartElement(void *, const char *name, SceSize len, int)
	{
		if (len == 23 && sceClibStrncmp(name, "stream_publish_response", len) == 0) {
			textBuf.clear();
			state = 1;
		}
		return 0;
	}

	virtual int handleCharacters(void *, const void *src, SceSize len)
	{
		if (state != 1) {
			return 0;
		}
		int ret = textBuf.append(src, len);
		return (ret < 0) ? ret : 0;
	}

	virtual int handleEndElement(void *userData)
	{
		if (state == 1) {
			state = 0;
			SnsFbStreamPublishOut *out = static_cast<SnsFbStreamPublishOut *>(userData);
			if (out->buf != NULL) {
				if (textBuf.length >= out->size) {
					return NP_SNS_FB_ERROR_OOM;
				}
				sceClibMemcpy_safe(out->buf, textBuf.c_str(), textBuf.length);
				out->buf[textBuf.length] = '\0';
			}
		}
		return 0;
	}
};

static const char *const kSnsFbXmlLoginTags[15] = {
	NULL,
	"auth_login_response",
	"auth_expireSession_response",
	"users_getLoggedInUser_response",
	"secret",
	"session_key",
	"uid",
	"error_response",
	"error_code",
	"error_msg",
	"request_args",
	"arg",
	"key",
	"value",
	"access_token"
};

/* XML login/verify response handler (vtable 0x815417D4, 12 slots) */
class SnsFbJsonHandlerBase {
public:
	int tagId;			/* +0x04 */
	int bufLen;			/* +0x08 */
	char buf[256];			/* +0x0C */

	__attribute__((noinline)) SnsFbJsonHandlerBase() : tagId(0), bufLen(0) {}
	virtual ~SnsFbJsonHandlerBase() {}

	virtual int onStartDocument(void *userData)
	{
		return (userData != NULL) ? 0 : -1;
	}

	virtual int onStartElement(void *, const char *name, SceSize len)
	{
		bufLen = 0;
		int id = 1;
		while (id < 15) {
			if (sceClibStrncmp(name, kSnsFbXmlLoginTags[id], len) == 0) {
				break;
			}
			id++;
		}
		if (id >= 15) {
			id = 0;
		}
		tagId = id;
		return 0;
	}

	virtual int onCharacters(void *, const void *src, SceSize len)
	{
		int ret = 0;
		switch (tagId) {
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
		case 7:
		case 8:
			if (bufLen + static_cast<int>(len) >= 256) {
				ret = -1;
			} else {
				sceClibMemcpy_safe(buf + bufLen, src, len);
				bufLen += static_cast<int>(len);
				buf[bufLen] = '\0';
			}
			break;
		default:
			break;
		}
		return ret;
	}

	virtual int onEndElement(void *userData, const char *name, SceSize len)
	{
		if (userData == NULL) {
			return -1;
		}
		SnsFbJsonVerifyOut *out = static_cast<SnsFbJsonVerifyOut *>(userData);
		if (out->session == NULL) {
			return -1;
		}
		int id = 1;
		while (id < 15) {
			if (sceClibStrncmp(name, kSnsFbXmlLoginTags[id], len) == 0) {
				break;
			}
			id++;
		}
		if (id >= 15) {
			id = 0;
		}
		tagId = id;
		switch (id) {
		case 2:
			if (SceNpCommon_CC8E6AC6(buf) == 0) {
				out->errorCode = 1;
			}
			break;
		case 3:
			if (bufLen <= 20) {
				sceClibMemcpy_safe(out->uid, buf, static_cast<SceSize>(bufLen));
				out->uid[bufLen] = '\0';
			}
			break;
		case 4:
			if (bufLen <= 32) {
				sceClibMemcpy_safe(out->session->sessionSecret, buf, static_cast<SceSize>(bufLen));
				out->session->sessionSecret[bufLen] = '\0';
			}
			break;
		case 5:
			if (bufLen <= 150) {
				sceClibMemcpy_safe(out->session->sessionKey, buf, static_cast<SceSize>(bufLen));
				out->session->sessionKey[bufLen] = '\0';
			}
			break;
		case 6:
			if (bufLen <= 20) {
				sceClibMemcpy_safe(out->session->uid, buf, static_cast<SceSize>(bufLen));
				out->session->uid[bufLen] = '\0';
			}
			break;
		case 8:
			out->errorCode = SceNpCommon_CC8E6AC6(buf);
			break;
		case 14:
			out->session->accessToken[0] = '\0';
			break;
		default:
			break;
		}
		bufLen = 0;
		return 0;
	}

	virtual int onEndDocument() { return 0; }
	virtual int onComment() { return 0; }
	virtual int onEntity() { return 0; }
	virtual int onProcessingInstruction() { return 0; }
	virtual void onSkippedEntity() {}
	virtual int onCdata() { return 0; }
};

static inline __attribute__((always_inline)) int runXmlResponseParser(int reqId, void *userData, SnsFbSaxHandlerBase *handler)
{
	void *buf = sce::Np::SnsFb::snsFbMalloc(0x400u);
	if (buf == NULL) {
		return NP_SNS_FB_ERROR_OOM;
	}
	int ret = 0;
	SnsFbXmlParserInternal *parser =
		static_cast<SnsFbXmlParserInternal *>(ScebXCe_B8DDE741(216));
	if (parser == NULL) {
		ret = 12;
	} else {
		ret = ScebXCe_C85586BD(parser);
		if (ret == 0) {
			ScebXCe_FF7CB737(parser, 1);
			parser->userData = userData;
			parser->handler = handler;
			parser->stopped = 0;
			for (;;) {
				int readLen = sceHttpReadData(reqId, buf, 0x400u);
				if (readLen > 0) {
					ret = 0;
				} else if (readLen < 0) {
					ret = readLen;
					break;
				} else {
					ret = 0;
				}
				SceSize chunk = (readLen >= 0) ? static_cast<SceSize>(readLen) : 0;
				unsigned int xmlRet = ScebXCe_4E9A7061(
					parser, buf, chunk, (chunk == 0) ? 1 : 0, userData);
				if (xmlRet > NP_SNS_FB_XML_EOF_LIMIT) {
					if (xmlRet > NP_SNS_FB_XML_MORE_DATA) {
						ret = static_cast<int>(xmlRet);
						break;
					}
				} else {
					if (xmlRet != 0) {
						ret = static_cast<int>(xmlRet);
						break;
					}
					if (chunk == 0) {
						break;
					}
				}
			}
		}
		ScebXCe_928189AB(parser);
		ScebXCe_EC560647(parser);
	}
	sce::Np::SnsFb::snsFbFree(buf);
	return ret;
}

static __attribute__((noinline)) int computeRequestSig(const SnsFbParamList *params,
						       const char *secret,
						       char *outSig)
{
	unsigned char digest[16];
	unsigned char md5Ctx[112];
	int ret = sceMd5BlockInit(md5Ctx);
	if (ret != 0) {
		return ret;
	}
	for (SceUInt32 i = 0; i < params->count; i++) {
		const SnsFbParamPair *p = &params->pairs[i];
		if (p->key != NULL && p->val != NULL) {
			sceMd5BlockUpdate(md5Ctx, p->key, sceClibStrnlen(p->key, 0x7FFFFFFFu));
			sceMd5BlockUpdate(md5Ctx, "=", 1);
			sceMd5BlockUpdate(md5Ctx, p->val, sceClibStrnlen(p->val, 0x7FFFFFFFu));
		}
	}
	sceMd5BlockUpdate(md5Ctx, secret, sceClibStrnlen(secret, 0x7FFFFFFFu));
	sceMd5BlockResult(md5Ctx, digest);
	char *dst = outSig;
	for (int i = 0; i < 16; i++) {
		sceClibSnprintf(dst, 3u, "%02x", digest[i]);
		dst += 2;
	}
	outSig[32] = '\0';
	return 0;
}

static __attribute__((noinline)) int encodeRequestBody(const SnsFbParamList *params,
						       const char *sig,
						       char *dst,
						       SceSize len)
{
	if (params == NULL || sig == NULL || dst == NULL || len == 0) {
		return 22;
	}
	unsigned int require = 0;
	SceSize pos = 0;
	int ret = 0;
	sceClibMemset(dst, 0, len);
	for (SceUInt32 i = 0; i < params->count; i++) {
		const SnsFbParamPair *p = &params->pairs[i];
		if (p->key == NULL || p->val == NULL) {
			continue;
		}
		ret = sceHttpUriEscape(NULL, &require, 0, p->key);
		if (ret != 0) {
			break;
		}
		ret = sceHttpUriEscape(dst + pos, &require, len - pos, p->key);
		if (ret != 0) {
			break;
		}
		SceSize nextPos = pos + require;
		pos = nextPos - 1;
		if (len - pos < 2) {
			ret = NP_SNS_FB_HTTP_ERROR_BUFFER;
			break;
		}
		sceClibStrncat(dst, "=", len - pos);
		pos = nextPos;
		if (sceClibStrnlen(p->val, 0x7FFFFFFFu) != 0) {
			ret = sceHttpUriEscape(NULL, &require, 0, p->val);
			if (ret != 0) {
				break;
			}
			ret = sceHttpUriEscape(dst + pos, &require, len - pos, p->val);
			if (ret != 0) {
				break;
			}
			pos = pos + require - 1;
		}
		if (len - pos < 2) {
			ret = NP_SNS_FB_HTTP_ERROR_BUFFER;
			break;
		}
		sceClibStrncat(dst, "&", len - pos);
		pos++;
	}
	SceSize sigLen = sceClibStrnlen(sig, 0x7FFFFFFFu);
	if (sigLen + pos + 4 >= len) {
		return NP_SNS_FB_HTTP_ERROR_BUFFER;
	}
	sceClibStrncat(dst, "sig=", len - pos);
	sceClibStrncat(dst, sig, len - (pos + 4));
	return ret;
}

static __attribute__((noinline)) int sendHttpBody(int reqId, const unsigned char *body,
						  SceUInt64 totalLen)
{
	int ret = 0;
	if (totalLen != 0) {
		SceUInt64 sent = 0;
		while (sent < totalLen) {
			unsigned int chunk = static_cast<unsigned int>(totalLen - sent);
			ret = sceHttpSendRequest(reqId, body + sent, chunk);
			if (ret < 0) {
				break;
			}
			ret = 0;
			sent += chunk;
		}
	} else {
		ret = sceHttpSendRequest(reqId, NULL, 0);
		if (ret >= 0) {
			ret = 0;
		}
	}
	return ret;
}

static __attribute__((noinline)) int executeHttpRequest(int tmplId,
							SnsFbJsonClientHandle *handle,
							const SnsFbConnInfo *conn,
							const char *const *headers,
							const char *method,
							void *buf,
							SceSize bufSize,
							SceSize bodyLen,
							SnsFbJsonResponseCtx *ctx)
{
	int ret = sceKernelLockLwMutex(&handle->mutex, 1, NULL);
	if (ret != 0) {
		return ret;
	}
	if (handle->aborted != 0) {
		sceKernelUnlockLwMutex(&handle->mutex, 1);
		return 140;
	}
	handle->connId = 0;
	handle->reqId = 0;
	int httpMethod = (sceClibStrncmp(method, "POST", 4) == 0) ? 1 : 0;
	int connId = sceHttpCreateConnection(tmplId, conn->host, conn->scheme,
					     static_cast<unsigned short>(conn->port), 1);
	if (connId < 0) {
		ret = connId;
	} else {
		handle->connId = connId;
		int reqId = sceHttpCreateRequest(connId, httpMethod, conn->path, 0);
		if (reqId < 0) {
			sceHttpDeleteConnection(connId);
			ret = reqId;
		} else {
			handle->reqId = reqId;
			ret = 0;
		}
	}
	if (ret != 0) {
		sceKernelUnlockLwMutex(&handle->mutex, 1);
	} else {
		handle->active = 1;
		ret = sceKernelUnlockLwMutex(&handle->mutex, 1);
		for (const char *const *h = headers; h != NULL && h[0] != NULL; h += 2) {
			ret = sceHttpAddRequestHeader(handle->reqId, h[0], h[1], 1);
			if (ret != 0) {
				break;
			}
		}
		if (ret == 0 && sceClibStrncmp(method, "POST", 0x400) == 0) {
			ret = sceHttpSetRequestContentLength(handle->reqId, bodyLen);
		}
	}
	if (ret != 0) {
		if (sceKernelLockLwMutex(&handle->mutex, 1, NULL) == 0) {
			if (handle->reqId > 0) {
				sceHttpDeleteRequest(handle->reqId);
			}
			if (handle->connId > 0) {
				sceHttpDeleteConnection(handle->connId);
			}
			handle->connId = 0;
			handle->reqId = 0;
			handle->active = 0;
			sceKernelUnlockLwMutex(&handle->mutex, 1);
		}
		return ret;
	}

	ret = sendHttpBody(handle->reqId, static_cast<const unsigned char *>(buf), bodyLen);
	if (ret == 0) {
		ret = sceHttpGetStatusCode(handle->reqId, &ctx->httpStatus);
	}
	if (ret == 0 && ctx->httpStatus != 200) {
		ret = NP_SNS_FB_HTTP_ERROR_BAD_STATUS;
	}
	if (ret == 0) {
		ret = runXmlResponseParser(
			handle->reqId, ctx->outData,
			static_cast<SnsFbSaxHandlerBase *>(ctx->handler));
		(void)bufSize;
	}
	if (sceKernelLockLwMutex(&handle->mutex, 1, NULL) == 0) {
		if (handle->reqId > 0) {
			sceHttpDeleteRequest(handle->reqId);
		}
		if (handle->connId > 0) {
			sceHttpDeleteConnection(handle->connId);
		}
		handle->connId = 0;
		handle->reqId = 0;
		handle->active = 0;
		sceKernelUnlockLwMutex(&handle->mutex, 1);
	}
	return ret;
}

static __attribute__((noinline)) int sendSignedRestRequest(const SnsFbHttpClientConfig *cfg,
							   const SnsFbSessionData *session,
							   SnsFbJsonClientHandle *handle,
							   SnsFbParamList *baseParams,
							   const SnsFbParamList *extraParams,
							   SnsFbJsonResponseCtx *ctx,
							   int useHttps)
{
	if (ctx != NULL) {
		ctx->httpStatus = 200;
		ctx->errorCode = 0;
	}
	if (cfg->alloc == NULL || cfg->free == NULL ||
	    cfg->appKey == NULL || cfg->appSecret == NULL ||
	    handle == NULL || ctx == NULL) {
		return 22;
	}
	SceSize bufSize = (cfg->flags != 0) ? cfg->flags : 0x2000u;
	char *buf = static_cast<char *>(cfg->alloc(bufSize));
	if (buf == NULL) {
		cfg->free(NULL);
		return 12;
	}
	SnsFbConnInfo conn;
	conn.scheme = useHttps ? "https" : "http";
	conn.host = "api.facebook.com";
	conn.unused0 = 0;
	conn.unused1 = 0;
	conn.path = "/restserver.php";
	conn.port = useHttps ? 443 : 80;
	const char *headers[4];
	headers[0] = "Content-Type";
	headers[1] = "application/x-www-form-urlencoded";
	headers[2] = NULL;
	headers[3] = NULL;

	SceUInt64 tick = 0;
	SceNpCommon_55F7FCF7(&tick);
	char callId[32];
	sceClibSnprintf(callId, 0x1Fu, "%llu", tick / 1000u);
	for (SceUInt32 i = 0; i < baseParams->count; i++) {
		if (sceClibStrncmp(baseParams->pairs[i].key, "call_id", 0x400) == 0) {
			baseParams->pairs[i].val = callId;
			break;
		}
	}
	if (extraParams != NULL) {
		for (SceUInt32 j = 0; j < extraParams->count; j++) {
			for (SceUInt32 i = 0; i < baseParams->count; i++) {
				if (sceClibStrncmp(baseParams->pairs[i].key,
						   extraParams->pairs[j].key, 0x400) == 0) {
					baseParams->pairs[i].val = extraParams->pairs[j].val;
					break;
				}
			}
		}
	}

	const char *secret = (session->sessionSecret[0] != '\0')
		? session->sessionSecret
		: cfg->appSecret;
	char sig[33];
	int ret = computeRequestSig(baseParams, secret, sig);
	if (ret == 0) {
		ret = encodeRequestBody(baseParams, sig, buf, bufSize);
	}
	if (ret == 0) {
		SceSize bodyLen = sceClibStrnlen(buf, 0x7FFFFFFFu);
		ret = executeHttpRequest(cfg->tmplId, handle, &conn, headers, "POST",
					 buf, bufSize, bodyLen, ctx);
	}
	cfg->free(buf);
	sceKernelLockLwMutex(&handle->mutex, 1, NULL);
	if (handle->aborted != 0) {
		ret = 140;
	}
	sceKernelUnlockLwMutex(&handle->mutex, 1);
	return ret;
}

static __attribute__((noinline)) int sendAuthLogin(const SnsFbHttpClientConfig *cfg,
						   SnsFbSessionData *session,
						   SnsFbJsonClientHandle *handle,
						   SnsFbParamList *extraParams,
						   SnsFbJsonResponseCtx *ctx)
{
	SnsFbParamPair pairs[5];
	pairs[0].key = "api_key";
	pairs[0].val = cfg->appKey;
	pairs[1].key = "email";
	pairs[1].val = NULL;
	pairs[2].key = "method";
	pairs[2].val = "facebook.auth.login";
	pairs[3].key = "password";
	pairs[3].val = NULL;
	pairs[4].key = "v";
	pairs[4].val = "1.0";
	SnsFbParamList base = { 5, pairs };
	sceClibMemset(session, 0, sizeof(*session));
	return sendSignedRestRequest(cfg, session, handle, &base, extraParams, ctx, 1);
}

static __attribute__((noinline)) int sendGrantExtendedPerm(const SnsFbHttpClientConfig *cfg,
							   const SnsFbSessionData *session,
							   SnsFbJsonClientHandle *handle,
							   SnsFbParamList *extraParams,
							   SnsFbJsonResponseCtx *ctx)
{
	SnsFbParamPair pairs[5];
	pairs[0].key = "api_key";
	pairs[0].val = cfg->appKey;
	pairs[1].key = "method";
	pairs[1].val = "facebook.auth.grantExtendedPermission";
	pairs[2].key = "perm";
	pairs[2].val = NULL;
	pairs[3].key = "session_key";
	pairs[3].val = (session != NULL) ? session->sessionKey : NULL;
	pairs[4].key = "v";
	pairs[4].val = "1.0";
	SnsFbParamList base = { 5, pairs };
	return sendSignedRestRequest(cfg, session, handle, &base, extraParams, ctx, 1);
}

static __attribute__((noinline)) int sendGetLoggedInUser(const SnsFbHttpClientConfig *cfg,
							 const SnsFbSessionData *session,
							 SnsFbJsonClientHandle *handle,
							 SnsFbParamList *extraParams,
							 SnsFbJsonResponseCtx *ctx)
{
	if (cfg == NULL) {
		return 22;
	}
	SnsFbParamPair pairs[6];
	sceClibMemcpy_safe(pairs, kGetLoggedInUserParams, sizeof(pairs));
	pairs[0].val = cfg->appKey;
	pairs[4].val = session->sessionKey;
	SnsFbParamList base = { 6, pairs };
	return sendSignedRestRequest(cfg, session, handle, &base, extraParams, ctx, 1);
}

static __attribute__((noinline)) int callGrantExtendedPerm(const SnsFbHttpClientConfig *cfg,
							   const SnsFbSessionData *session,
							   SnsFbJsonClientHandle *handle,
							   SnsFbParamList *extraParams,
							   SnsFbRestErrorOut *errOut)
{
	int granted = -1;
	SnsFbGrantPermHandler handler(errOut);
	SnsFbJsonResponseCtx ctx;
	sceClibMemset(&ctx, 0, sizeof(ctx));
	ctx.handler = &handler;
	ctx.outData = &granted;
	int ret = sendGrantExtendedPerm(cfg, session, handle, extraParams, &ctx);
	if (ret >= 0) {
		return (handler.inError != 0) ? NP_SNS_FB_ERROR_INVALID_URL : 0;
	}
	if (handler.lastError < 0) {
		ret = handler.lastError;
	}
	return ret;
}

static __attribute__((noinline)) int callStreamPublish(const SnsFbHttpClientConfig *cfg,
						       const SnsFbSessionData *session,
						       SnsFbJsonClientHandle *handle,
						       SnsFbParamList *extraParams,
						       char *outBuf,
						       SceSize outSize,
						       SnsFbRestErrorOut *errOut)
{
	SnsFbStreamPublishOut pubOut = { outBuf, outSize };
	SnsFbStreamPublishHandler handler(errOut);
	SnsFbJsonResponseCtx ctx;
	sceClibMemset(&ctx, 0, sizeof(ctx));
	ctx.handler = &handler;
	ctx.outData = &pubOut;
	SnsFbParamPair pairs[9];
	sceClibMemcpy_safe(pairs, kStreamPublishParams, sizeof(pairs));
	pairs[1].val = cfg->appKey;
	pairs[5].val = (session != NULL) ? session->sessionKey : NULL;
	SnsFbParamList base = { 9, pairs };
	int ret = sendSignedRestRequest(cfg, session, handle, &base, extraParams, &ctx, 1);
	if (ret >= 0) {
		return (handler.inError != 0) ? NP_SNS_FB_ERROR_INVALID_URL : 0;
	}
	if (handler.lastError < 0) {
		ret = handler.lastError;
	}
	return ret;
}

} /* namespace */

int npSnsFbJsonClientLogin(const SnsFbHttpClientConfig *cfg, SnsFbSessionData *outSession,
			   void *client, const char *account, const char *password,
			   int *outHttpStatus)
{
	SnsFbParamPair pairs[2];
	pairs[0].key = "email";
	pairs[0].val = account;
	pairs[1].key = "password";
	pairs[1].val = password;
	SnsFbParamList extra = { 2, pairs };
	SnsFbJsonHandlerBase jsonHandler;
	SnsFbJsonLoginOut loginOut;
	sceClibMemset(&loginOut, 0, sizeof(loginOut));
	loginOut.session = outSession;
	SnsFbJsonResponseCtx ctx;
	sceClibMemset(&ctx, 0, sizeof(ctx));
	ctx.handler = &jsonHandler;
	ctx.outData = &loginOut;
	if (outHttpStatus != NULL) {
		*outHttpStatus = 0;
	}
	if (account == NULL || password == NULL) {
		return 22;
	}
	int ret = sendAuthLogin(cfg, outSession, static_cast<SnsFbJsonClientHandle *>(client),
				&extra, &ctx);
	if (ret != 0) {
		sceClibMemset(outSession, 0, sizeof(*outSession));
	}
	if (loginOut.errorCode != 0) {
		ret = -1;
		if (outHttpStatus != NULL) {
			*outHttpStatus = (loginOut.errorCode == 1) ? 401 : loginOut.errorCode;
		}
	}
	return ret;
}

int npSnsFbJsonClientVerify(const SnsFbHttpClientConfig *cfg, const char *sessionRaw,
			    void *client, char *outUid, int *outErrorCode)
{
	const SnsFbSessionData *session =
		reinterpret_cast<const SnsFbSessionData *>(sessionRaw);
	SnsFbJsonHandlerBase jsonHandler;
	SnsFbJsonVerifyOut verifyOut;
	sceClibMemset(&verifyOut, 0, sizeof(verifyOut));
	verifyOut.session = const_cast<SnsFbSessionData *>(session);
	SnsFbJsonResponseCtx ctx;
	sceClibMemset(&ctx, 0, sizeof(ctx));
	ctx.handler = &jsonHandler;
	ctx.outData = &verifyOut;
	if (outErrorCode != NULL) {
		*outErrorCode = 0;
	}
	sceClibMemset(outUid, 0, 0x15u);
	int ret = sendGetLoggedInUser(cfg, session, static_cast<SnsFbJsonClientHandle *>(client),
				      NULL, &ctx);
	if (ret == 0) {
		if (verifyOut.errorCode != 0) {
			ret = -1;
		}
		if (outErrorCode != NULL) {
			*outErrorCode = verifyOut.errorCode;
		}
		sceClibMemcpy_safe(outUid, verifyOut.uid, 0x15u);
	}
	return ret;
}

struct SnsFbXmlBuf {
	SceSize capacity;
	SceSize length;
	void *data;
	__attribute__((noinline)) SnsFbXmlBuf() : capacity(0x100u), length(0), data(NULL) {}
};

int npSnsFbParsePermInfoResponse(int connId, int reqId, void *list,
				 SnsFbRestErrorOut *errOut)
{
	(void)connId;
	SnsFbXmlBuf bufA;
	SnsFbXmlBuf bufB;
	(void)bufA;
	(void)bufB;
	SnsFbPermInfoHandler handler(errOut);
	int ret = runXmlResponseParser(reqId, &list, &handler);
	if (ret >= 0 && handler.inError != 0) {
		ret = NP_SNS_FB_ERROR_INVALID_URL;
	}
	return ret;
}

int npSnsFbParsePermResponse(int connId, int reqId, void *list,
			     SnsFbRestErrorOut *errOut)
{
	(void)connId;
	SnsFbXmlBuf buf;
	(void)buf;
	SnsFbPermHandler handler(errOut);
	int ret = runXmlResponseParser(reqId, &list, &handler);
	if (ret >= 0 && handler.inError != 0) {
		ret = NP_SNS_FB_ERROR_INVALID_URL;
	}
	return ret;
}

int npSnsFbParseProxyAuthResponse(int connId, int reqId, void *outToken,
				  SceUInt64 *outExpiry, SnsFbRestErrorOut *errOut)
{
	(void)connId;
	SnsFbProxyAuthHandler handler(errOut);
	SnsFbProxyAuthBuf *buf =
		static_cast<SnsFbProxyAuthBuf *>(sce::Np::SnsFb::snsFbMalloc(sizeof(SnsFbProxyAuthBuf)));
	if (buf == NULL) {
		return NP_SNS_FB_ERROR_OOM;
	}
	int ret = runXmlResponseParser(reqId, buf, &handler);
	if (ret >= 0) {
		if (handler.inError != 0) {
			ret = NP_SNS_FB_ERROR_INVALID_URL;
		} else {
			sceClibStrncpy(static_cast<char *>(outToken), buf->token, 0x1000u);
			*outExpiry = buf->expiry;
		}
	} else if (handler.lastError < 0) {
		ret = handler.lastError;
	}
	sce::Np::SnsFb::snsFbFree(buf);
	return ret;
}

int npSnsFbFeedPostExecute(void *client, const void *cfg, const char *sessionKey,
			   int, const char *message, const char *attachment,
			   const char *actionLinks, int optA, int optB,
			   SnsFbFeedErrorOut *errOut)
{
	int ret = (g_snsFbHttpSubTmplId != 0) ? 0 : NP_SNS_FB_ERROR_NOT_INIT;
	if (ret < 0) {
		return ret;
	}
	SnsFbRestErrorOut localErr;
	sceClibMemset(&localErr, 0, sizeof(localErr));
	if (errOut != NULL) {
		localErr.errorMsg = errOut->errorMsg;
		localErr.errorMsgSize = errOut->errorMsgSize;
	}

	const SnsFbFeedConfig *feedCfg = static_cast<const SnsFbFeedConfig *>(cfg);
	SnsFbFeedClientHandle *feedClient = static_cast<SnsFbFeedClientHandle *>(client);
	const SnsFbSessionData *srcSession = reinterpret_cast<const SnsFbSessionData *>(sessionKey);

	SnsFbParamPair pairs[3];
	pairs[0].key = "message";
	pairs[0].val = message;
	pairs[1].key = "attachment";
	pairs[1].val = attachment;
	pairs[2].key = "action_links";
	pairs[2].val = actionLinks;
	SnsFbParamList extra = { 3, pairs };

	SnsFbHttpClientConfig subCfg;
	SnsFbSessionData sessionCopy;
	SnsFbJsonClientHandle *jsonHandle = NULL;
	initFeedSubCfg(&subCfg, feedCfg);
	copySessionData(&sessionCopy, srcSession);
	ret = feedClientResetJson(feedClient, &jsonHandle);
	if (ret >= 0) {
		int pubRet = callStreamPublish(&subCfg, &sessionCopy, jsonHandle, &extra,
					       reinterpret_cast<char *>(optA),
					       static_cast<SceSize>(optB), &localErr);
		ret = (pubRet < 0) ? pubRet : 0;
	}
	if (ret == NP_SNS_FB_ERROR_INVALID_URL && localErr.errorCode == 200) {
		SnsFbParamPair permPair = { "perm", "publish_stream" };
		SnsFbParamList permExtra = { 1, &permPair };
		initFeedSubCfg(&subCfg, feedCfg);
		copySessionData(&sessionCopy, srcSession);
		ret = feedClientResetJson(feedClient, &jsonHandle);
		if (ret >= 0) {
			int grantRet = callGrantExtendedPerm(&subCfg, &sessionCopy, jsonHandle,
							     &permExtra, &localErr);
			ret = (grantRet < 0) ? grantRet : 0;
		}
		if (ret >= 0) {
			initFeedSubCfg(&subCfg, feedCfg);
			copySessionData(&sessionCopy, srcSession);
			ret = feedClientResetJson(feedClient, &jsonHandle);
			if (ret >= 0) {
				int retryRet = callStreamPublish(&subCfg, &sessionCopy, jsonHandle,
								 &extra,
								 reinterpret_cast<char *>(optA),
								 static_cast<SceSize>(optB),
								 &localErr);
				ret = (retryRet < 0) ? retryRet : 0;
			}
		}
	}
	if (ret == NP_SNS_FB_ERROR_INVALID_URL && errOut != NULL) {
		errOut->errorCode = localErr.errorCode;
		errOut->truncated = localErr.truncated;
	}
	return ret;
}
