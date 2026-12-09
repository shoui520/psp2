/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Core Session Invitation WebAPI client (SceSiCoreImpl), streaming JSON parser,
 * multipart encoder, request hierarchy, sync wrappers, IoFile, and data models.
 */
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <wchar.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <rtc.h>
#include <common/char_encoding.h>
#include "si_core.h"

extern "C" {
int sceNpWebApiSendRequest(SceInt64 requestId, const void *pData, SceSize dataSize);
int sceNpWebApiGetHttpStatusCode(SceInt64 requestId, int *pStatus);
int sceNpWebApiGetErrorCode(int statusCode, const void *body, SceSize bodySize);
int sceNpWebApiCheckCallback(void);
int SceNpManager_E45E4003(char *outOnlineId);
int SceNpCommonPs4_639086A3(const void *param);
int SceNpCommonPs4_13798894(int handle, const char *onlineId, char *outToken, int flags);
int SceNpCommonPs4_530CAFDA(int handle);
int sceAppMgrAppDataMount(SceUInt32 mountId, const char *mountPoint);
int sceRegMgrSystemParamGetInt(SceInt32 id, SceInt32 *outVal);
}

namespace si_core {

namespace {

/* --- Static JSON / field-mask / platform helpers --- */

struct FieldMaskEntry {
	SceUInt32 bit;
	const char *name;
};

struct JsonKeyEntry {
	const char *key;
	SceInt32 state;
};

enum JsonTokenKind {
	JSON_TOK_OBJECT_BEGIN = 1,
	JSON_TOK_OBJECT_END   = 2,
	JSON_TOK_ARRAY_BEGIN  = 3,
	JSON_TOK_ARRAY_END    = 4,
	JSON_TOK_KEY          = 5,
	JSON_TOK_STRING       = 6,
	JSON_TOK_PRIMITIVE    = 7
};

enum JsonValKind {
	JSON_VAL_NONE   = 0,
	JSON_VAL_KEY    = 1,
	JSON_VAL_STRING = 2,
	JSON_VAL_PRIM   = 3
};

struct JsonToken {
	SceInt32 kind;
	const char *data;
	SceSize length;
};

static SceUInt64 ParseIsoDateToTick(const paf::string &iso)
{
	SceRtcTick tick;
	tick.tick = 0;
	if (!iso.empty())
		sceRtcParseDateTime(&tick, iso.c_str());
	return tick.tick;
}

__attribute__((noinline)) static SceInt32 ParsePlatformName(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "PSVITA", len) == 0)
		return PLATFORM_PSVITA;
	if (sce_paf_strncmp(str, "PS4", len) == 0)
		return PLATFORM_PS4;
	return PLATFORM_NONE;
}

__attribute__((noinline)) static const char *FormatPlatformName(SceInt32 plat)
{
	if (plat == PLATFORM_PSVITA)
		return "PSVITA";
	if (plat == PLATFORM_PS4)
		return "PS4";
	return "";
}

__attribute__((noinline)) static SceInt32 CountUtf8Chars(const char *str, SceSize byteLen)
{
	const char *end = str + byteLen;
	SceInt32 count = 0;
	while (str < end) {
		SceUInt8 ch = static_cast<SceUInt8>(*str);
		SceInt32 lead = 0;
		while ((ch & 0x80u) != 0 && lead < 8) {
			ch = static_cast<SceUInt8>(ch << 1);
			++lead;
		}
		if (lead == 0)
			lead = 1;
		str += lead;
		++count;
	}
	return count;
}

__attribute__((noinline)) static SceInt32 MapPushPlatformType(SceInt32 raw)
{
	if (raw == 2)
		return PLATFORM_PSVITA;
	if (raw == 3)
		return PLATFORM_PS4;
	return PLATFORM_NONE;
}

__attribute__((noinline)) static void BuildFieldsQuery(const FieldMaskEntry *entries, SceSize count,
						       SceUInt32 mask, paf::string &out)
{
	out.assign("@default", sce_paf_strlen("@default"));
	for (SceSize i = 0; i < count; ++i) {
		if ((mask & entries[i].bit) != 0) {
			paf::string item = FormatString("%s%s", ",", entries[i].name);
			out.append(item.c_str(), item.size());
		}
	}
}

__attribute__((noinline)) static bool MatchJsonKey(const JsonKeyEntry *table, SceSize count,
						   const JsonToken *tok, SceInt32 *outState)
{
	for (SceSize i = 0; i < count; ++i) {
		SceSize keyLen = sce_paf_strlen(table[i].key);
		SceSize cmpLen = (keyLen >= tok->length) ? keyLen : tok->length;
		if (sce_paf_strncmp(tok->data, table[i].key, cmpLen) == 0) {
			*outState = table[i].state;
			return true;
		}
	}
	return false;
}

class StreamingJsonParser {
public:
	__attribute__((noinline)) StreamingJsonParser()
		: m_inString(false),
		  m_valKind(JSON_VAL_NONE),
		  m_prevChar('\0')
	{
	}

	virtual ~StreamingJsonParser() {}
	virtual void OnJsonToken(const JsonToken *tok, void *ctx) = 0;

	void Feed(const char *buf, SceSize len, void *ctx)
	{
		const char *cur = buf;
		const char *end = buf + len;
		const char *segStart = buf;

		while (cur < end && cur != NULL) {
			char ch = *cur;
			if (m_inString) {
				if (ch == '"' && m_prevChar != '\\') {
					m_inString = false;
					if (segStart < cur)
						m_accum.append(segStart, static_cast<SceSize>(cur - segStart));
					if (m_valKind == JSON_VAL_KEY)
						m_valKind = JSON_VAL_STRING;
					EmitAccum(m_valKind == JSON_VAL_STRING ? JSON_TOK_STRING : JSON_TOK_KEY, ctx);
					m_valKind = JSON_VAL_NONE;
				}
				m_prevChar = ch;
				++cur;
				continue;
			}

			if (m_valKind == JSON_VAL_PRIM) {
				if (ch == ',' || ch == '}' || ch == ']' || ch == ' ' ||
				    ch == '\t' || ch == '\r' || ch == '\n') {
					if (segStart < cur)
						m_accum.append(segStart, static_cast<SceSize>(cur - segStart));
					EmitAccum(JSON_TOK_PRIMITIVE, ctx);
					m_valKind = JSON_VAL_NONE;
				}
			}

			switch (ch) {
			case '{':
				EmitSimple(JSON_TOK_OBJECT_BEGIN, ctx);
				break;
			case '}':
				EmitSimple(JSON_TOK_OBJECT_END, ctx);
				break;
			case '[':
				EmitSimple(JSON_TOK_ARRAY_BEGIN, ctx);
				break;
			case ']':
				EmitSimple(JSON_TOK_ARRAY_END, ctx);
				break;
			case '"':
				m_inString = true;
				m_valKind = (m_valKind == JSON_VAL_KEY) ? JSON_VAL_STRING : JSON_VAL_KEY;
				m_accum.clear();
				segStart = cur + 1;
				break;
			case ':':
				if (!m_accum.empty())
					EmitAccum(JSON_TOK_KEY, ctx);
				m_valKind = JSON_VAL_KEY;
				break;
			case ',':
			case ' ':
			case '\t':
			case '\r':
			case '\n':
				break;
			default:
				if (m_valKind != JSON_VAL_PRIM) {
					m_valKind = JSON_VAL_PRIM;
					m_accum.clear();
					segStart = cur;
				}
				break;
			}

			m_prevChar = ch;
			++cur;
		}

		if ((m_inString || m_valKind == JSON_VAL_PRIM) && segStart < end)
			m_accum.append(segStart, static_cast<SceSize>(end - segStart));
	}

private:
	void EmitSimple(SceInt32 kind, void *ctx)
	{
		JsonToken tok;
		tok.kind = kind;
		tok.data = NULL;
		tok.length = 0;
		OnJsonToken(&tok, ctx);
	}

	void EmitAccum(SceInt32 kind, void *ctx)
	{
		JsonToken tok;
		tok.kind = kind;
		tok.data = m_accum.c_str();
		tok.length = m_accum.size();
		OnJsonToken(&tok, ctx);
		m_accum.clear();
	}

	bool m_inString;
	SceInt32 m_valKind;
	paf::string m_accum;
	char m_prevChar;
};

/* --- Stream abstraction for multipart & request body writes --- */

class SiIoStream {
public:
	virtual ~SiIoStream() {}
	virtual SceInt32 Read(void *buf, SceSize size) = 0;
	virtual SceInt32 Write(const void *buf, SceSize size) = 0;
};

class NullIoStream : public SiIoStream {
public:
	virtual ~NullIoStream() {}
	virtual SceInt32 Read(void *buf, SceSize size)
	{
		(void)buf;
		(void)size;
		return 0;
	}
	virtual SceInt32 Write(const void *buf, SceSize size)
	{
		(void)buf;
		return static_cast<SceInt32>(size);
	}
};

static SceInt32 WriteStreamRaw(SiIoStream *stream, const char *data, SceSize len)
{
	if (stream == NULL || len == 0)
		return static_cast<SceInt32>(len);
	return stream->Write(data, len);
}

static SceInt32 WriteStreamFormatted(char **scratch, SceSize *cap, SiIoStream *stream,
				     const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return needed;

	SceSize req = static_cast<SceSize>(needed) + 1;
	if (req > *cap) {
		if (*scratch != NULL)
			CoreFree(*scratch);
		*scratch = static_cast<char *>(CoreAlloc(req));
		if (*scratch == NULL) {
			*cap = 0;
			return kErrOutOfMemory;
		}
		*cap = req;
	}

	va_start(ap, fmt);
	sce_paf_vsnprintf(*scratch, *cap, fmt, ap);
	va_end(ap);

	if (stream != NULL) {
		SceInt32 wr = stream->Write(*scratch, static_cast<SceSize>(needed));
		if (wr < 0)
			return wr;
	}
	return needed;
}

static SceInt32 WriteJsonEscaped(SceSize *totalBytes, char **scratch, SceSize *cap,
				 SiIoStream *stream, const char *str)
{
	if (str == NULL)
		return 0;
	paf::string escaped;
	for (const char *p = str; *p != '\0'; ++p) {
		char c = *p;
		if (c == '"' || c == '\\') {
			escaped.append("\\", 1);
			escaped.append(&c, 1);
		} else if (c == '\n') {
			escaped.append("\\n", 2);
		} else if (c == '\r') {
			escaped.append("\\r", 2);
		} else if (c == '\t') {
			escaped.append("\\t", 2);
		} else {
			escaped.append(&c, 1);
		}
	}
	SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "%s", escaped.c_str());
	if (ret < 0)
		return ret;
	*totalBytes += static_cast<SceSize>(ret);
	return 0;
}

__attribute__((noinline)) static SceSize GetDataSourceSize(const DataSource *src)
{
	if (src == NULL || src->ptr == NULL)
		return 0;
	if (src->type == DATA_SOURCE_MEMORY)
		return src->size;
	if (src->type == DATA_SOURCE_FILE) {
		SceSize sz = 0;
		paf::string path(static_cast<const char *>(src->ptr));
		GetFileSizePath(path, &sz);
		return sz;
	}
	return 0;
}

__attribute__((noinline)) static bool IsValidDataSource(const DataSource *src)
{
	if (src == NULL || src->ptr == NULL)
		return false;
	if (src->type == DATA_SOURCE_MEMORY)
		return src->size != 0;
	if (src->type == DATA_SOURCE_FILE) {
		SceSize sz = 0;
		paf::string path(static_cast<const char *>(src->ptr));
		return GetFileSizePath(path, &sz) && sz != 0;
	}
	return false;
}

__attribute__((noinline)) static SceInt32 WriteDataSourcePayload(
	SceSize *totalBytes, char **scratch, SceSize *cap,
	SiIoStream *stream, const DataSource *src, SceSize chunkHint)
{
	if (src == NULL || src->ptr == NULL)
		return kErrInvalidArg;

	if (src->type == DATA_SOURCE_MEMORY) {
		if (src->size == 0)
			return kErrInvalidArg;
		SceInt32 wr = WriteStreamRaw(stream, static_cast<const char *>(src->ptr), src->size);
		if (wr < 0)
			return wr;
		*totalBytes += src->size;
		return 0;
	}

	if (src->type == DATA_SOURCE_FILE) {
		paf::string path(static_cast<const char *>(src->ptr));
		SceSize dataSize = 0;
		if (!GetFileSizePath(path, &dataSize) || dataSize == 0)
			return kErrIoFailed;

		IoFile file;
		if (file.Open(path.c_str(), 1) < 0)
			return kErrIoFailed;

		SceSize bufSize = (chunkHint != 0) ? chunkHint : 0x1000;
		if (bufSize > *cap) {
			if (*scratch != NULL)
				CoreFree(*scratch);
			*scratch = static_cast<char *>(CoreAlloc(bufSize));
			if (*scratch == NULL) {
				*cap = 0;
				return kErrOutOfMemory;
			}
			*cap = bufSize;
		}

		SceSize remain = dataSize;
		while (remain > 0) {
			SceSize toRead = (remain < bufSize) ? remain : bufSize;
			SceSSize rd = file.Read(*scratch, toRead);
			if (rd <= 0)
				return kErrIoFailed;
			SceInt32 wr = WriteStreamRaw(stream, *scratch, static_cast<SceSize>(rd));
			if (wr < 0)
				return wr;
			*totalBytes += static_cast<SceSize>(rd);
			remain -= static_cast<SceSize>(rd);
		}
		return 0;
	}

	return kErrInvalidArg;
}

__attribute__((noinline)) static SceInt32 WriteMultipartBinaryPart(
	SceSize *totalBytes, char **scratch, SceSize *cap,
	SiIoStream *stream, const DataSource *src, SceSize chunkHint,
	const char *boundary, const char *contentType,
	const char *contentDesc, const char *contentDisp)
{
	SceSize partSize = GetDataSourceSize(src);
	if (partSize == 0)
		return kErrInvalidArg;

	SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "--%s\r\n", boundary);
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "Content-Type: %s\r\n", contentType);
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "Content-Description: %s\r\n", contentDesc);
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "Content-Disposition: %s\r\n", contentDisp);
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "Content-Length: %u\r\n",
				   static_cast<unsigned int>(partSize));
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);

	ret = WriteDataSourcePayload(totalBytes, scratch, cap, stream, src, chunkHint);
	if (ret < 0) return ret;

	ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
	if (ret < 0) return ret;
	*totalBytes += static_cast<SceSize>(ret);
	return 0;
}

/* --- Push notification event object (0x8103ca44..0x8103cce4) --- */

class SiPushEventBase {
public:
	virtual ~SiPushEventBase() {}
	virtual const char *GetServiceType() const = 0;
	virtual const char *GetSessionId() const = 0;
	virtual const char *GetFromOnlineId() const = 0;
	virtual SceInt32 GetFromPlatform() const = 0;
};

struct PushUserInfo {
	char onlineId[20];
	SceInt32 platformType;
};

class SiPushEvent : public SiPushEventBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) SiPushEvent(const char *service, const PushUserInfo *fromUser,
					      const char *jsonBody, SceSize jsonLen)
		: m_fromPlatform(0), m_parseKey(0)
	{
		if (service != NULL)
			m_serviceType.assign(service, sce_paf_strlen(service));
		if (fromUser != NULL) {
			m_fromOnlineId.assign(fromUser->onlineId,
					      sce_paf_strlen(fromUser->onlineId));
			m_fromPlatform = MapPushPlatformType(fromUser->platformType);
		}
		if (jsonBody != NULL && jsonLen != 0)
			Feed(jsonBody, jsonLen, NULL);
	}

	virtual ~SiPushEvent() {}

	virtual const char *GetServiceType() const { return m_serviceType.c_str(); }
	virtual const char *GetSessionId() const { return m_sessionId.c_str(); }
	virtual const char *GetFromOnlineId() const { return m_fromOnlineId.c_str(); }
	virtual SceInt32 GetFromPlatform() const { return m_fromPlatform; }

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		static const JsonKeyEntry kPushKeys[] = {
			{ "sessionId", 1 },
			{ "date", 2 }
		};
		if (tok->kind == JSON_TOK_KEY) {
			m_parseKey = 0;
			MatchJsonKey(kPushKeys, 2, tok, &m_parseKey);
		} else if (tok->kind == JSON_TOK_STRING) {
			if (m_parseKey == 1)
				m_sessionId.assign(tok->data, tok->length);
			else if (m_parseKey == 2)
				m_date.assign(tok->data, tok->length);
			m_parseKey = 0;
		}
	}

	paf::string m_serviceType;
	paf::string m_sessionId;
	paf::string m_date;
	paf::string m_fromOnlineId;
	SceInt32 m_fromPlatform;
	SceInt32 m_parseKey;
};

/* --- Request hierarchy (0x81037bb8..0x8103c4e0) --- */

class SceSiCoreImpl;

class SiRequestBase : public RefObj, public SiIoStream {
public:
	__attribute__((noinline)) SiRequestBase()
		: m_aborted(false),
		  m_reqId(static_cast<SceInt32>(reinterpret_cast<uintptr_t>(this) & 0x7FFFFFFFu)),
		  m_webReqId(-1),
		  m_core(NULL),
		  m_flags(0),
		  m_sentBytes(0)
	{
		m_sendSizeLock.Create("SceSessionInvitationCoreSendSizeLock");
	}

	__attribute__((noinline)) virtual ~SiRequestBase()
	{
		CloseRequest();
		m_sendSizeLock.Destroy();
	}

	virtual SceInt32 Prepare() { return 0; }
	virtual SceInt32 GetKind() const = 0;
	virtual SceInt32 GetReqId() const { return m_reqId; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_GET; }
	virtual const char *GetPath() const { return m_path.c_str(); }
	virtual SceSize GetContentLength() const { return 0; }
	virtual const char *GetContentType() const { return NULL; }
	virtual void SetFlags(SceUInt32 flags) { m_flags = flags; }
	virtual SceUInt32 GetFlags() const { return m_flags; }
	virtual SceInt32 SendBody() { return Write(NULL, 0); }
	virtual SceInt32 ReceiveBody() { return 0; }

	virtual SceInt32 Read(void *buf, SceSize size)
	{
		return sceNpWebApiReadData(m_webReqId, buf, size);
	}

	virtual SceInt32 Write(const void *buf, SceSize size);

	__attribute__((noinline)) void CloseRequest()
	{
		if (m_webReqId >= 0) {
			sceNpWebApiDeleteRequest(m_webReqId);
			m_webReqId = -1;
		}
	}

	__attribute__((noinline)) SceInt32 Abort()
	{
		if (GetContentLength() != 0) {
			ScopedLock lock(&m_sendSizeLock);
			if (m_sentBytes + 2 == GetContentLength() || m_sentBytes == GetContentLength())
				return 0;
			m_aborted = true;
			return sceNpWebApiAbortRequest(m_webReqId);
		}
		m_aborted = true;
		return sceNpWebApiAbortRequest(m_webReqId);
	}

	SceInt32 CreateWebRequest(SceInt32 libCtxId, SceSiCoreImpl *core);

	__attribute__((noinline)) SceInt32 GetHttpStatus(int *outStatus)
	{
		return sceNpWebApiGetHttpStatusCode(m_webReqId, outStatus);
	}

	__attribute__((noinline)) SceInt32 GetContentLengthHeader(SceSize *outLen)
	{
		*outLen = 0;
		SceSize hdrLen = 0;
		SceInt32 ret = sceNpWebApiGetHttpResponseHeaderValueLength(
			m_webReqId, "Content-Length", &hdrLen);
		if (ret >= 0) {
			char *buf = static_cast<char *>(sce_paf_malloc(hdrLen + 1));
			if (buf != NULL) {
				sce_paf_memset(buf, 0, hdrLen + 1);
				ret = sceNpWebApiGetHttpResponseHeaderValue(
					m_webReqId, "Content-Length", buf, hdrLen);
				if (ret >= 0)
					*outLen = static_cast<SceSize>(sce_paf_atoi(buf));
				sce_paf_free(buf);
			}
		}
		return ret;
	}

	__attribute__((noinline)) SceInt32 GetContentTypeHeader(paf::string &outType)
	{
		SceSize hdrLen = 0;
		if (sceNpWebApiGetHttpResponseHeaderValueLength(
			    m_webReqId, "Content-Type", &hdrLen) >= 0) {
			char *buf = static_cast<char *>(sce_paf_malloc(hdrLen + 1));
			if (buf != NULL) {
				sce_paf_memset(buf, 0, hdrLen + 1);
				if (sceNpWebApiGetHttpResponseHeaderValue(
					    m_webReqId, "Content-Type", buf, hdrLen) >= 0) {
					outType.assign(buf, sce_paf_strlen(buf));
				}
				sce_paf_free(buf);
			}
		}
		return 0;
	}

	__attribute__((always_inline)) inline SceInt32 ReadResponseToBuffer(char **outBuf, SceSize *outLen)
	{
		*outBuf = NULL;
		*outLen = 0;
		SceSize cap = 0x1000;
		char *buf = static_cast<char *>(CoreAlloc(cap));
		if (buf == NULL)
			return kErrOutOfMemory;

		SceSize total = 0;
		for (;;) {
			if (total + 0x400 > cap) {
				SceSize newCap = cap * 2;
				char *nb = static_cast<char *>(CoreAlloc(newCap));
				if (nb == NULL) {
					CoreFree(buf);
					return kErrOutOfMemory;
				}
				sce_paf_memcpy(nb, buf, total);
				CoreFree(buf);
				buf = nb;
				cap = newCap;
			}
			SceInt32 rd = Read(buf + total, cap - total);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			total += static_cast<SceSize>(rd);
		}
		*outBuf = buf;
		*outLen = total;
		return 0;
	}

	SceInt32 SaveBinaryToDest(const DataSource *dest);
	void DispatchEvent(const SiCallbackEvent &ev);

protected:
	bool m_aborted;
	SceInt32 m_reqId;
	SceInt64 m_webReqId;
	SceSiCoreImpl *m_core;
	paf::string m_path;
	SceUInt32 m_flags;
	SceSize m_sentBytes;
	LwMutex m_sendSizeLock;
};

/* --- Streaming paf::File wrapper over a WebAPI response (0x8103cd5c..0x8103cff6) --- */

class SiWebApiFile : public paf::File {
public:
	__attribute__((noinline)) SiWebApiFile(SiRequestBase *req, SceSize totalSize)
		: m_opened(true),
		  m_totalSize(totalSize),
		  m_pos(0),
		  m_req(req)
	{
	}

	__attribute__((noinline)) virtual ~SiWebApiFile()
	{
		m_req.Reset(NULL);
	}

	virtual int32_t GetFileType() const { return 3; }
	virtual int32_t GetCapability() const { return 87; }
	virtual int64_t GetFileSize() const
	{
		if (m_totalSize == 0)
			return static_cast<int64_t>(static_cast<int32_t>(0x80AF5051u));
		return static_cast<int64_t>(m_totalSize);
	}

	virtual int32_t Open(const OpenArg *arg) { (void)arg; return 0; }
	virtual int32_t OpenAsync(const OpenArg *arg) { (void)arg; return 0; }

	virtual int32_t Close()
	{
		m_opened = false;
		m_req.Reset(NULL);
		return 0;
	}

	virtual int32_t CloseAsync() { return static_cast<int32_t>(0x80AF5004u); }
	virtual bool IsOpened() const { return m_opened; }
	virtual bool IsEof() { return m_totalSize != 0 && m_pos >= m_totalSize; }

	virtual int32_t Abort()
	{
		if (m_req.Get() != NULL)
			m_req->Abort();
		return 0;
	}

	virtual int32_t Read(void *buf, size_t nbyte)
	{
		if (!m_opened || m_req.Get() == NULL)
			return static_cast<int32_t>(0x80AF5001u);
		SceInt32 rd = m_req->Read(buf, static_cast<SceSize>(nbyte));
		if (rd > 0)
			m_pos += static_cast<SceSize>(rd);
		return rd;
	}

	virtual int32_t ReadAsync(void *buf, size_t nbyte)
	{
		(void)buf; (void)nbyte;
		return static_cast<int32_t>(0x80AF5004u);
	}

	virtual int32_t Write(const void *buf, size_t nbyte)
	{
		(void)buf; (void)nbyte;
		return static_cast<int32_t>(0x80AF5004u);
	}

	virtual int32_t WriteAsync(const void *buf, size_t nbyte)
	{
		(void)buf; (void)nbyte;
		return static_cast<int32_t>(0x80AF5004u);
	}

	virtual int64_t Seek(int64_t offset, int32_t whence)
	{
		(void)offset; (void)whence;
		return static_cast<int64_t>(static_cast<int32_t>(0x80AF5004u));
	}

	virtual int32_t SeekAsync(int64_t offset, int32_t whence)
	{
		(void)offset; (void)whence;
		return static_cast<int32_t>(0x80AF5004u);
	}

	virtual int32_t Flush() { return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t FlushAsync() { return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t WaitAsync(int64_t *result) { (void)result; return static_cast<int32_t>(0x80AF5004u); }
	virtual int32_t PollAsync(int64_t *result) { (void)result; return static_cast<int32_t>(0x80AF5004u); }

private:
	bool m_opened;
	SceSize m_totalSize;
	SceSize m_pos;
	IntrusivePtr<SiRequestBase> m_req;
};

__attribute__((noinline)) SceInt32 SiRequestBase::SaveBinaryToDest(const DataSource *dest)
{
	if (dest != NULL && dest->ptr != NULL && dest->type == DATA_SOURCE_FILE) {
		IoFile outFile;
		if (outFile.Open(static_cast<const char *>(dest->ptr), 2) < 0)
			return kErrIoFailed;

		char *buf = static_cast<char *>(CoreAlloc(0x1000));
		if (buf == NULL)
			return kErrOutOfMemory;

		for (;;) {
			SceInt32 rd = Read(buf, 0x1000);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			if (outFile.Write(buf, static_cast<SceSize>(rd)) < 0) {
				CoreFree(buf);
				return kErrIoFailed;
			}
		}
		CoreFree(buf);
		return 0;
	}

	SceSize contentLen = 0;
	GetContentLengthHeader(&contentLen);
	paf::common::SharedPtr<paf::File> streamFile(new SiWebApiFile(this, contentLen));
	SiCallbackEvent ev;
	ev.reqId = m_reqId;
	ev.kind = GetKind();
	ev.result = 0;
	ev.argA = &streamFile;
	ev.argB = NULL;
	DispatchEvent(ev);
	return 0;
}

/* --- Concrete WebAPI Request Classes (15 classes matching 0x81038290..0x8103c4e0) --- */

/* 1. CreateSessionRequest (POST /v1/sessions, multipart) */
class CreateSessionRequest : public SiRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) CreateSessionRequest(const ISiCreateSessionParam *param)
		: m_param(param), m_contentLen(0), m_parseKey(0)
	{
		m_path.assign("/v1/sessions", sce_paf_strlen("/v1/sessions"));
		GenerateMultipartBoundary(m_boundary);
		m_contentType = FormatString("multipart/mixed; boundary=\"%s\"", m_boundary.c_str());
	}

	__attribute__((noinline)) virtual ~CreateSessionRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_CREATE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
	virtual SceSize GetContentLength() const { return m_contentLen; }
	virtual const char *GetContentType() const { return m_contentType.c_str(); }

	virtual SceInt32 Prepare()
	{
		NullIoStream counter;
		SceSize total = 0;
		char *scratch = NULL;
		SceSize cap = 0;
		SceInt32 ret = EncodeBody(&total, &scratch, &cap, &counter);
		if (scratch != NULL)
			CoreFree(scratch);
		if (ret < 0)
			return ret;
		m_contentLen = total;
		return 0;
	}

	virtual SceInt32 SendBody()
	{
		SceSize total = 0;
		char *scratch = NULL;
		SceSize cap = 0;
		SceInt32 ret = EncodeBody(&total, &scratch, &cap, this);
		if (scratch != NULL)
			CoreFree(scratch);
		return ret;
	}

	virtual SceInt32 ReceiveBody()
	{
		char *buf = static_cast<char *>(CoreAlloc(0x1000));
		if (buf == NULL)
			return kErrOutOfMemory;
		for (;;) {
			SceInt32 rd = Read(buf, 0x1000);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			Feed(buf, static_cast<SceSize>(rd), NULL);
		}
		CoreFree(buf);

		SiCallbackEvent ev;
		ev.reqId = m_reqId;
		ev.kind = SI_REQ_CREATE_SESSION;
		if (m_outSessionId.empty())
			ev.result = m_aborted ? static_cast<SceInt32>(0x80102C05)
					      : static_cast<SceInt32>(0x80102C02);
		else
			ev.result = 0;
		ev.argA = const_cast<char *>(m_outSessionId.c_str());
		ev.argB = NULL;
		DispatchEvent(ev);
		return 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		static const JsonKeyEntry kKeys[] = { { "sessionId", 1 } };
		if (tok->kind == JSON_TOK_KEY) {
			m_parseKey = 0;
			MatchJsonKey(kKeys, 1, tok, &m_parseKey);
		} else if (tok->kind == JSON_TOK_STRING && m_parseKey == 1) {
			m_outSessionId.assign(tok->data, tok->length);
			m_parseKey = 0;
		}
	}

private:
	__attribute__((noinline)) SceInt32 EncodeBody(SceSize *totalBytes, char **scratch,
						      SceSize *cap, SiIoStream *stream)
	{
		if (m_param == NULL)
			return kErrInvalidArg;
		const char *b = m_boundary.c_str();

		SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "--%s\r\n", b);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream,
					   "Content-Type: application/json; charset=utf-8\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream,
					   "Content-Description: session-request\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		ret = WriteStreamFormatted(scratch, cap, stream, "{");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		const char *typeStr = (m_param->GetSessionType() == SESSION_TYPE_OWNER_MIGRATION)
			? "owner-migration" : "owner-bind";
		ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionType\":\"%s\",", typeStr);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		const char *privStr = (m_param->GetSessionPrivacy() == SESSION_PRIVACY_PRIVATE)
			? "private" : "public";
		ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionPrivacy\":\"%s\",", privStr);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionMaxUser\":%u,",
					   static_cast<unsigned int>(m_param->GetSessionMaxUser()));
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		const char *sessName = m_param->GetSessionName();
		if (sessName != NULL && sessName[0] != '\0') {
			ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionName\":\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			ret = WriteJsonEscaped(totalBytes, scratch, cap, stream, sessName);
			if (ret < 0) return ret;
			ret = WriteStreamFormatted(scratch, cap, stream, "\",");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}

		SceSize locNameCount = m_param->GetLocalizedSessionNameCount();
		if (locNameCount != 0) {
			ret = WriteStreamFormatted(scratch, cap, stream, "\"localizedSessionNames\":[");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			for (SceSize i = 0; i < locNameCount; ++i) {
				const char *lang = GetNpLanguageString(m_param->GetLocalizedSessionNameLang(i));
				ret = WriteStreamFormatted(scratch, cap, stream,
							   "{\"npLanguage\":\"%s\",\"sessionName\":\"", lang);
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
				ret = WriteJsonEscaped(totalBytes, scratch, cap, stream,
						       m_param->GetLocalizedSessionName(i));
				if (ret < 0) return ret;
				ret = WriteStreamFormatted(scratch, cap, stream, "\"}%s",
							   (i + 1 < locNameCount) ? "," : "");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "],");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}

		const char *sessStatus = m_param->GetSessionStatus();
		if (sessStatus != NULL && sessStatus[0] != '\0') {
			ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionStatus\":\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			ret = WriteJsonEscaped(totalBytes, scratch, cap, stream, sessStatus);
			if (ret < 0) return ret;
			ret = WriteStreamFormatted(scratch, cap, stream, "\",");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}

		SceSize locStatCount = m_param->GetLocalizedSessionStatusCount();
		if (locStatCount != 0) {
			ret = WriteStreamFormatted(scratch, cap, stream, "\"localizedSessionStatus\":[");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			for (SceSize i = 0; i < locStatCount; ++i) {
				const char *lang = GetNpLanguageString(m_param->GetLocalizedSessionStatusLang(i));
				ret = WriteStreamFormatted(scratch, cap, stream,
							   "{\"npLanguage\":\"%s\",\"sessionStatus\":\"", lang);
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
				ret = WriteJsonEscaped(totalBytes, scratch, cap, stream,
						       m_param->GetLocalizedSessionStatus(i));
				if (ret < 0) return ret;
				ret = WriteStreamFormatted(scratch, cap, stream, "\"}%s",
							   (i + 1 < locStatCount) ? "," : "");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "],");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}

		ret = WriteStreamFormatted(scratch, cap, stream, "\"availablePlatforms\":[");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		SceSize platCount = m_param->GetAvailablePlatformCount();
		for (SceSize i = 0; i < platCount; ++i) {
			const char *pn = FormatPlatformName(m_param->GetAvailablePlatform(i));
			ret = WriteStreamFormatted(scratch, cap, stream, "\"%s\"%s",
						   pn, (i + 1 < platCount) ? "," : "");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}
		ret = WriteStreamFormatted(scratch, cap, stream, "]}\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		if (IsValidDataSource(m_param->GetSessionImage())) {
			ret = WriteMultipartBinaryPart(totalBytes, scratch, cap, stream,
						       m_param->GetSessionImage(), 0x1000, b,
						       "image/jpeg", "session-image", "attachment");
			if (ret < 0) return ret;
		}
		if (IsValidDataSource(m_param->GetSessionData())) {
			ret = WriteMultipartBinaryPart(totalBytes, scratch, cap, stream,
						       m_param->GetSessionData(), 0x1000, b,
						       "application/octet-stream", "session-data",
						       "attachment");
			if (ret < 0) return ret;
		}
		if (IsValidDataSource(m_param->GetChangeableSessionData())) {
			ret = WriteMultipartBinaryPart(totalBytes, scratch, cap, stream,
						       m_param->GetChangeableSessionData(), 0x1000, b,
						       "application/octet-stream",
						       "changeable-session-data", "attachment");
			if (ret < 0) return ret;
		}

		ret = WriteStreamFormatted(scratch, cap, stream, "--%s--", b);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		return 0;
	}

	const ISiCreateSessionParam *m_param;
	paf::string m_boundary;
	paf::string m_contentType;
	SceSize m_contentLen;
	SceInt32 m_parseKey;
	paf::string m_outSessionId;
};

/* 2. DeleteInvitationRequest (DELETE /v1/users/%s/invitations/%s) */
class DeleteInvitationRequest : public SiRequestBase {
public:
	__attribute__((noinline)) DeleteInvitationRequest(const char *onlineId, const char *invId)
	{
		m_path = FormatString("/v1/users/%s/invitations/%s", onlineId, invId);
	}
	virtual ~DeleteInvitationRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_DELETE_INVITATION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

/* 3. DeleteSessionRequest (DELETE /v1/sessions/%s) */
class DeleteSessionRequest : public SiRequestBase {
public:
	__attribute__((noinline)) DeleteSessionRequest(const char *sessionId)
	{
		m_path = FormatString("/v1/sessions/%s", sessionId);
	}
	virtual ~DeleteSessionRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_DELETE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

/* 4. BinaryDownloadRequest (GET sessionData / sessionImage / changeableSessionData / invitationData / indexIcon) */
class BinaryDownloadRequest : public SiRequestBase {
public:
	__attribute__((noinline)) BinaryDownloadRequest(SceInt32 kind, const paf::string &path,
							const DataSource *dest)
		: m_kind(kind), m_hasDest(false)
	{
		m_path = path;
		if (dest != NULL) {
			m_dest = *dest;
			m_hasDest = true;
		}
	}
	virtual ~BinaryDownloadRequest() {}
	virtual SceInt32 GetKind() const { return m_kind; }
	virtual SceInt32 ReceiveBody()
	{
		return SaveBinaryToDest(m_hasDest ? &m_dest : NULL);
	}

private:
	SceInt32 m_kind;
	bool m_hasDest;
	DataSource m_dest;
};

/* 5. InvitationDetailRequest (GET /v1/users/%s/invitations/%s?fields=...) */
class InvitationDetailRequest : public SiRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) InvitationDetailRequest(const char *onlineId, const char *invId,
							  SceUInt32 fieldsMask)
		: m_depth(0), m_section(0), m_field(0), m_inArray(false)
	{
		static const FieldMaskEntry kFields[] = {
			{ 0x0002u, "npTitleDetail" },
			{ 0x0004u, "session" },
			{ 0x0008u, "members" },
			{ 0x0400u, "expiredDate" },
			{ 0x0800u, "indexIconFlag" },
			{ 0x1000u, "postType" },
			{ 0x2000u, "session.sessionLockFlag" }
		};
		paf::string fields;
		BuildFieldsQuery(kFields, 7, fieldsMask, fields);
		m_path = FormatString(
			"/v1/users/%s/invitations/%s?fields=%s&npLanguage=%s&psVitaTitleIcon=circled&titleIconSize=s",
			onlineId, invId, fields.c_str(), GetNpSystemLanguage());
		m_invId.assign(invId, sce_paf_strlen(invId));
	}

	__attribute__((noinline)) virtual ~InvitationDetailRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_INVITATION_DETAIL; }

	virtual SceInt32 ReceiveBody()
	{
		m_item = new SiInvitation();
		m_item->SetInvitationId(m_invId.c_str(), m_invId.size());
		char *buf = static_cast<char *>(CoreAlloc(0x1000));
		if (buf == NULL)
			return kErrOutOfMemory;
		for (;;) {
			SceInt32 rd = Read(buf, 0x1000);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			Feed(buf, static_cast<SceSize>(rd), NULL);
		}
		CoreFree(buf);

		SiCallbackEvent ev;
		ev.reqId = m_reqId;
		ev.kind = SI_REQ_INVITATION_DETAIL;
		ev.result = 0;
		ev.argA = m_item.Get();
		ev.argB = NULL;
		DispatchEvent(ev);
		return 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		static const JsonKeyEntry kRootKeys[] = {
			{ "receivedDate", 1 },
			{ "expiredDate", 2 },
			{ "seenFlag", 3 },
			{ "usedFlag", 4 },
			{ "expired", 5 },
			{ "message", 6 },
			{ "availablePlatforms", 7 },
			{ "fromUser", 8 },
			{ "sessionId", 9 },
			{ "session", 10 },
			{ "npTitleDetail", 11 },
			{ "indexIconFlag", 12 },
			{ "postType", 13 },
			{ "subject", 14 },
			{ "updateDate", 15 }
		};
		static const JsonKeyEntry kSessionKeys[] = {
			{ "sessionId", 20 },
			{ "npTitleType", 21 },
			{ "sessionType", 22 },
			{ "sessionPrivacy", 23 },
			{ "sessionMaxUser", 24 },
			{ "sessionName", 25 },
			{ "sessionStatus", 26 },
			{ "sessionCreateTimestamp", 27 },
			{ "sessionCreator", 28 },
			{ "sessionLockFlag", 29 },
			{ "availablePlatforms", 30 },
			{ "members", 31 },
			{ "npTitleDetail", 32 }
		};
		static const JsonKeyEntry kTitleKeys[] = {
			{ "npTitleId", 40 },
			{ "npTitleName", 41 },
			{ "npTitleIconUrl", 42 },
			{ "npCommunicationId", 43 },
			{ "contentId", 44 }
		};
		static const JsonKeyEntry kUserKeys[] = {
			{ "onlineId", 50 },
			{ "platform", 51 }
		};

		if (tok->kind == JSON_TOK_OBJECT_BEGIN) {
			++m_depth;
			if (m_field == 8) {
				m_section = 1; /* fromUser */
			} else if (m_field == 10) {
				m_section = 2; /* session */
				if (m_session.Get() == NULL) {
					m_session = new SiSession();
					m_item->SetSession(m_session.Get());
				}
			} else if (m_field == 11 || m_field == 32) {
				m_section = 3; /* npTitleDetail */
				m_titleDetail = new SiNpTitleDetail();
				if (m_field == 32 && m_session.Get() != NULL)
					m_session->SetNpTitleDetail(m_titleDetail.Get());
				else
					m_item->SetNpTitleDetail(m_titleDetail.Get());
			} else if (m_field == 28) {
				m_section = 4; /* sessionCreator */
			} else if (m_section == 5) {
				m_curMember = new SiMember();
				if (m_session.Get() != NULL)
					m_session->AddMember(m_curMember.Get());
			}
			m_field = 0;
		} else if (tok->kind == JSON_TOK_OBJECT_END) {
			if (m_section == 5 && m_curMember.Get() != NULL)
				m_curMember.Reset(NULL);
			else if (m_depth <= 2)
				m_section = 0;
			else if (m_section == 3 || m_section == 4)
				m_section = 2;
			--m_depth;
			m_field = 0;
		} else if (tok->kind == JSON_TOK_ARRAY_BEGIN) {
			m_inArray = true;
			if (m_field == 31)
				m_section = 5;
		} else if (tok->kind == JSON_TOK_ARRAY_END) {
			m_inArray = false;
			if (m_section == 5)
				m_section = 2;
			m_field = 0;
		} else if (tok->kind == JSON_TOK_KEY) {
			m_field = 0;
			if (m_section == 0)
				MatchJsonKey(kRootKeys, 15, tok, &m_field);
			else if (m_section == 2)
				MatchJsonKey(kSessionKeys, 13, tok, &m_field);
			else if (m_section == 3)
				MatchJsonKey(kTitleKeys, 5, tok, &m_field);
			else
				MatchJsonKey(kUserKeys, 2, tok, &m_field);
		} else if (tok->kind == JSON_TOK_STRING || tok->kind == JSON_TOK_PRIMITIVE) {
			if (m_section == 0) {
				switch (m_field) {
				case 1: m_item->SetReceivedDateIso(tok->data, tok->length); break;
				case 2: m_item->SetExpiredDateIso(tok->data, tok->length); break;
				case 3: m_item->SetSeenFlagString(tok->data, tok->length); break;
				case 4: m_item->SetUsedFlagString(tok->data, tok->length); break;
				case 5: m_item->SetInvalidFlagString(tok->data, tok->length); break;
				case 6: {
					paf::string u;
					UnescapeJsonRange(tok->data, tok->data + tok->length, u);
					m_item->SetMessageUtf8(u.c_str());
					break;
				}
				case 7: m_item->AddAvailablePlatform(tok->data, tok->length); break;
				case 9: m_item->SetSessionId(tok->data, tok->length); break;
				case 12: m_item->SetHasIndexIconString(tok->data, tok->length); break;
				case 13: m_item->SetPostTypeString(tok->data, tok->length); break;
				case 14: {
					paf::string u;
					UnescapeJsonRange(tok->data, tok->data + tok->length, u);
					m_item->SetSubjectUtf8(u.c_str());
					break;
				}
				case 15: m_item->SetUpdateDateIso(tok->data, tok->length); break;
				default: break;
				}
			} else if (m_section == 1) {
				if (m_field == 50)
					m_item->SetFromOnlineId(tok->data, tok->length);
			} else if (m_section == 2 && m_session.Get() != NULL) {
				switch (m_field) {
				case 20: m_session->SetSessionId(tok->data, tok->length); break;
				case 21: m_session->SetNpTitleType(tok->data, tok->length); break;
				case 22: m_session->SetSessionTypeString(tok->data, tok->length); break;
				case 23: m_session->SetSessionPrivacyString(tok->data, tok->length); break;
				case 24: m_session->SetSessionMaxUserString(tok->data, tok->length); break;
				case 25: {
					paf::string u;
					UnescapeJsonRange(tok->data, tok->data + tok->length, u);
					m_session->SetSessionNameUtf8(u.c_str());
					break;
				}
				case 26: {
					paf::string u;
					UnescapeJsonRange(tok->data, tok->data + tok->length, u);
					m_session->SetSessionStatusUtf8(u.c_str());
					break;
				}
				case 27: m_session->SetSessionCreateTimeMs(tok->data, tok->length); break;
				case 29: m_session->SetSessionLockFlagString(tok->data, tok->length); break;
				case 30: m_session->AddAvailablePlatform(tok->data, tok->length); break;
				default: break;
				}
			} else if (m_section == 3 && m_titleDetail.Get() != NULL) {
				switch (m_field) {
				case 40: m_titleDetail->SetNpTitleId(tok->data, tok->length); break;
				case 41: m_titleDetail->SetNpTitleName(tok->data, tok->length); break;
				case 42: m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length); break;
				case 43: m_titleDetail->SetNpCommunicationId(tok->data, tok->length); break;
				case 44: m_titleDetail->SetContentId(tok->data, tok->length); break;
				default: break;
				}
			} else if (m_section == 4 && m_session.Get() != NULL) {
				if (m_field == 50)
					m_session->SetCreatorOnlineId(tok->data, tok->length);
			} else if (m_section == 5 && m_curMember.Get() != NULL) {
				if (m_field == 50)
					m_curMember->SetOnlineId(tok->data, tok->length);
				else if (m_field == 51)
					m_curMember->SetPlatformString(tok->data, tok->length);
			}
			if (!m_inArray)
				m_field = 0;
		}
	}

private:
	paf::string m_invId;
	IntrusivePtr<SiInvitation> m_item;
	IntrusivePtr<SiSession> m_session;
	IntrusivePtr<SiNpTitleDetail> m_titleDetail;
	IntrusivePtr<SiMember> m_curMember;
	SceInt32 m_depth;
	SceInt32 m_section;
	SceInt32 m_field;
	bool m_inArray;
};

/* 6. InvitationListRequest (GET /v1/users/%s/invitations?fields=...) */
class InvitationListRequest : public SiRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) InvitationListRequest(const char *onlineId, SceUInt32 fieldsMask,
							SceUInt64 sinceUpdateTick, SceInt32 seenFilter)
		: m_depth(0), m_section(0), m_field(0), m_inArray(false)
	{
		static const FieldMaskEntry kFields[] = {
			{ 0x0002u, "sessionId" },
			{ 0x0004u, "receivedDate" },
			{ 0x0008u, "expired" },
			{ 0x0010u, "updateDate" },
			{ 0x0020u, "fromUser" },
			{ 0x0040u, "subject" },
			{ 0x0080u, "npTitleDetail" },
			{ 0x0100u, "availablePlatforms" },
			{ 0x0200u, "postType" }
		};
		paf::string fields;
		BuildFieldsQuery(kFields, 9, fieldsMask, fields);
		paf::string extra;
		if (sinceUpdateTick != 0) {
			SceRtcTick utc;
			utc.tick = sinceUpdateTick;
			char dateBuf[132];
			sceRtcFormatRFC3339(dateBuf, &utc, 0);
			paf::string part = FormatString("&sinceUpdateDate=%s", dateBuf);
			extra.append(part.c_str(), part.size());
		}
		if (seenFilter == 1)
			extra += "&seenFlag=true";
		else if (seenFilter == 2)
			extra += "&seenFlag=false";

		m_path = FormatString("/v1/users/%s/invitations?fields=%s&npLanguage=%s%s",
				      onlineId, fields.c_str(), GetNpSystemLanguage(), extra.c_str());
	}

	__attribute__((noinline)) virtual ~InvitationListRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_INVITATION_LIST; }

	virtual SceInt32 ReceiveBody()
	{
		char *buf = static_cast<char *>(CoreAlloc(0x1000));
		if (buf == NULL)
			return kErrOutOfMemory;
		for (;;) {
			SceInt32 rd = Read(buf, 0x1000);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			Feed(buf, static_cast<SceSize>(rd), NULL);
		}
		CoreFree(buf);
		return 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		static const JsonKeyEntry kItemKeys[] = {
			{ "invitations", 1 },
			{ "invitationId", 2 },
			{ "sessionId", 3 },
			{ "receivedDate", 4 },
			{ "expiredDate", 5 },
			{ "expired", 6 },
			{ "updateDate", 7 },
			{ "seenFlag", 8 },
			{ "usedFlag", 9 },
			{ "subject", 10 },
			{ "availablePlatforms", 11 },
			{ "postType", 12 },
			{ "fromUser", 13 },
			{ "npTitleDetail", 14 }
		};
		static const JsonKeyEntry kSubKeys[] = {
			{ "npTitleId", 20 },
			{ "npTitleName", 21 },
			{ "npTitleIconUrl", 22 },
			{ "npCommunicationId", 23 },
			{ "contentId", 24 },
			{ "onlineId", 25 },
			{ "platform", 26 }
		};

		if (tok->kind == JSON_TOK_OBJECT_BEGIN) {
			++m_depth;
			if (m_depth == 2) {
				m_curItem = new SiInvitation();
				m_section = 0;
			} else if (m_field == 13) {
				m_section = 1;
			} else if (m_field == 14) {
				m_section = 2;
				m_curTitle = new SiNpTitleDetail();
				if (m_curItem.Get() != NULL)
					m_curItem->SetNpTitleDetail(m_curTitle.Get());
			}
			m_field = 0;
		} else if (tok->kind == JSON_TOK_OBJECT_END) {
			if (m_depth == 2 && m_curItem.Get() != NULL) {
				SiCallbackEvent ev;
				ev.reqId = m_reqId;
				ev.kind = SI_REQ_INVITATION_LIST;
				ev.result = kErrStreamItem;
				ev.argA = m_curItem.Get();
				ev.argB = NULL;
				DispatchEvent(ev);
				m_curItem.Reset(NULL);
				m_curTitle.Reset(NULL);
			}
			if (m_depth == 3)
				m_section = 0;
			--m_depth;
			m_field = 0;
		} else if (tok->kind == JSON_TOK_ARRAY_BEGIN) {
			m_inArray = true;
		} else if (tok->kind == JSON_TOK_ARRAY_END) {
			m_inArray = false;
			m_field = 0;
		} else if (tok->kind == JSON_TOK_KEY) {
			m_field = 0;
			if (m_section == 0)
				MatchJsonKey(kItemKeys, 14, tok, &m_field);
			else
				MatchJsonKey(kSubKeys, 7, tok, &m_field);
		} else if ((tok->kind == JSON_TOK_STRING || tok->kind == JSON_TOK_PRIMITIVE) &&
			   m_curItem.Get() != NULL) {
			if (m_section == 0) {
				switch (m_field) {
				case 2: m_curItem->SetInvitationId(tok->data, tok->length); break;
				case 3: m_curItem->SetSessionId(tok->data, tok->length); break;
				case 4: m_curItem->SetReceivedDateIso(tok->data, tok->length); break;
				case 5: m_curItem->SetExpiredDateIso(tok->data, tok->length); break;
				case 6: m_curItem->SetInvalidFlagString(tok->data, tok->length); break;
				case 7: m_curItem->SetUpdateDateIso(tok->data, tok->length); break;
				case 8: m_curItem->SetSeenFlagString(tok->data, tok->length); break;
				case 9: m_curItem->SetUsedFlagString(tok->data, tok->length); break;
				case 10: {
					paf::string u;
					UnescapeJsonRange(tok->data, tok->data + tok->length, u);
					m_curItem->SetSubjectUtf8(u.c_str());
					break;
				}
				case 11: m_curItem->AddAvailablePlatform(tok->data, tok->length); break;
				case 12: m_curItem->SetPostTypeString(tok->data, tok->length); break;
				default: break;
				}
			} else if (m_section == 1) {
				if (m_field == 25)
					m_curItem->SetFromOnlineId(tok->data, tok->length);
			} else if (m_section == 2 && m_curTitle.Get() != NULL) {
				switch (m_field) {
				case 20: m_curTitle->SetNpTitleId(tok->data, tok->length); break;
				case 21: m_curTitle->SetNpTitleName(tok->data, tok->length); break;
				case 22: m_curTitle->SetNpTitleIconUrl(tok->data, tok->length); break;
				case 23: m_curTitle->SetNpCommunicationId(tok->data, tok->length); break;
				case 24: m_curTitle->SetContentId(tok->data, tok->length); break;
				default: break;
				}
			}
			if (!m_inArray)
				m_field = 0;
		}
	}

private:
	IntrusivePtr<SiInvitation> m_curItem;
	IntrusivePtr<SiNpTitleDetail> m_curTitle;
	SceInt32 m_depth;
	SceInt32 m_section;
	SceInt32 m_field;
	bool m_inArray;
};

/* 7. SessionListRequest (GET /v1/users/%s/sessions?fields=...) */
class SessionListRequest : public SiRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) SessionListRequest(const char *onlineId, SceUInt32 fieldsMask)
		: m_depth(0), m_section(0), m_field(0)
	{
		static const FieldMaskEntry kFields[] = { { 0x0002u, "npTitleDetail" } };
		paf::string fields;
		BuildFieldsQuery(kFields, 1, fieldsMask, fields);
		m_path = FormatString("/v1/users/%s/sessions?fields=%s&npLanguage=%s",
				      onlineId, fields.c_str(), GetNpSystemLanguage());
	}

	__attribute__((noinline)) virtual ~SessionListRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_SESSION_LIST; }

	virtual SceInt32 ReceiveBody()
	{
		char *buf = static_cast<char *>(CoreAlloc(0x1000));
		if (buf == NULL)
			return kErrOutOfMemory;
		for (;;) {
			SceInt32 rd = Read(buf, 0x1000);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			Feed(buf, static_cast<SceSize>(rd), NULL);
		}
		CoreFree(buf);
		return 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		static const JsonKeyEntry kKeys[] = {
			{ "sessions", 1 },
			{ "npTitleType", 2 },
			{ "platform", 3 },
			{ "sessionId", 4 },
			{ "npTitleDetail", 5 },
			{ "npTitleId", 6 },
			{ "npTitleName", 7 },
			{ "npTitleIconUrl", 8 },
			{ "npCommunicationId", 9 },
			{ "contentId", 10 }
		};
		if (tok->kind == JSON_TOK_OBJECT_BEGIN) {
			++m_depth;
			if (m_depth == 2) {
				m_curSummary = new SiSessionSummary();
				m_section = 0;
			} else if (m_field == 5) {
				m_section = 1;
				m_curTitle = new SiNpTitleDetail();
				if (m_curSummary.Get() != NULL)
					m_curSummary->SetNpTitleDetail(m_curTitle.Get());
			}
			m_field = 0;
		} else if (tok->kind == JSON_TOK_OBJECT_END) {
			if (m_depth == 2 && m_curSummary.Get() != NULL) {
				SiCallbackEvent ev;
				ev.reqId = m_reqId;
				ev.kind = SI_REQ_SESSION_LIST;
				ev.result = kErrStreamItem;
				ev.argA = m_curSummary.Get();
				ev.argB = NULL;
				DispatchEvent(ev);
				m_curSummary.Reset(NULL);
				m_curTitle.Reset(NULL);
			}
			if (m_depth == 3)
				m_section = 0;
			--m_depth;
			m_field = 0;
		} else if (tok->kind == JSON_TOK_KEY) {
			m_field = 0;
			MatchJsonKey(kKeys, 10, tok, &m_field);
		} else if (tok->kind == JSON_TOK_STRING && m_curSummary.Get() != NULL) {
			if (m_section == 0) {
				if (m_field == 2)
					m_curSummary->SetNpTitleType(tok->data, tok->length);
				else if (m_field == 3)
					m_curSummary->SetPlatformString(tok->data, tok->length);
				else if (m_field == 4)
					m_curSummary->SetSessionId(tok->data, tok->length);
			} else if (m_curTitle.Get() != NULL) {
				if (m_field == 6) m_curTitle->SetNpTitleId(tok->data, tok->length);
				else if (m_field == 7) m_curTitle->SetNpTitleName(tok->data, tok->length);
				else if (m_field == 8) m_curTitle->SetNpTitleIconUrl(tok->data, tok->length);
				else if (m_field == 9) m_curTitle->SetNpCommunicationId(tok->data, tok->length);
				else if (m_field == 10) m_curTitle->SetContentId(tok->data, tok->length);
			}
			m_field = 0;
		}
	}

private:
	IntrusivePtr<SiSessionSummary> m_curSummary;
	IntrusivePtr<SiNpTitleDetail> m_curTitle;
	SceInt32 m_depth;
	SceInt32 m_section;
	SceInt32 m_field;
};

/* 8. LastInvitationIdRequest (GET /v1/users/%s/invitations/lastReceivedInvitationId) */
class LastInvitationIdRequest : public SiRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) LastInvitationIdRequest(const char *onlineId)
		: m_field(0)
	{
		m_path = FormatString("/v1/users/%s/invitations/lastReceivedInvitationId", onlineId);
	}
	virtual ~LastInvitationIdRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_LAST_INVITATION_ID; }

	virtual SceInt32 ReceiveBody()
	{
		char *buf = static_cast<char *>(CoreAlloc(0x1000));
		if (buf == NULL)
			return kErrOutOfMemory;
		for (;;) {
			SceInt32 rd = Read(buf, 0x1000);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			Feed(buf, static_cast<SceSize>(rd), NULL);
		}
		CoreFree(buf);

		SiCallbackEvent ev;
		ev.reqId = m_reqId;
		ev.kind = SI_REQ_LAST_INVITATION_ID;
		ev.result = 0;
		ev.argA = const_cast<char *>(m_lastId.c_str());
		ev.argB = NULL;
		DispatchEvent(ev);
		return 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		static const JsonKeyEntry kKeys[] = { { "lastReceivedInvitationId", 1 } };
		if (tok->kind == JSON_TOK_KEY) {
			m_field = 0;
			MatchJsonKey(kKeys, 1, tok, &m_field);
		} else if (tok->kind == JSON_TOK_STRING && m_field == 1) {
			m_lastId.assign(tok->data, tok->length);
			m_field = 0;
		}
	}

private:
	SceInt32 m_field;
	paf::string m_lastId;
};

/* 9. SessionInfoRequest (GET /v1/sessions/%s?fields=...) */
class SessionInfoRequest : public SiRequestBase, public StreamingJsonParser {
public:
	__attribute__((noinline)) SessionInfoRequest(const char *sessionId, SceUInt32 fieldsMask)
		: m_depth(0), m_section(0), m_field(0), m_inArray(false)
	{
		static const FieldMaskEntry kFields[] = {
			{ 0x0008u, "members" },
			{ 0x0010u, "npTitleDetail" },
			{ 0x4000u, "sessionLockFlag" }
		};
		paf::string fields;
		BuildFieldsQuery(kFields, 3, fieldsMask, fields);
		m_path = FormatString(
			"/v1/sessions/%s?fields=%s&npLanguage=%s&psVitaTitleIcon=circled&titleIconSize=s",
			sessionId, fields.c_str(), GetNpSystemLanguage());
		m_sessionId.assign(sessionId, sce_paf_strlen(sessionId));
	}

	__attribute__((noinline)) virtual ~SessionInfoRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_SESSION_INFO; }

	virtual SceInt32 ReceiveBody()
	{
		m_session = new SiSession();
		m_session->SetSessionId(m_sessionId.c_str(), m_sessionId.size());
		char *buf = static_cast<char *>(CoreAlloc(0x1000));
		if (buf == NULL)
			return kErrOutOfMemory;
		for (;;) {
			SceInt32 rd = Read(buf, 0x1000);
			if (rd < 0) {
				CoreFree(buf);
				return rd;
			}
			if (rd == 0)
				break;
			Feed(buf, static_cast<SceSize>(rd), NULL);
		}
		CoreFree(buf);

		SiCallbackEvent ev;
		ev.reqId = m_reqId;
		ev.kind = SI_REQ_SESSION_INFO;
		ev.result = 0;
		ev.argA = m_session.Get();
		ev.argB = NULL;
		DispatchEvent(ev);
		return 0;
	}

	virtual void OnJsonToken(const JsonToken *tok, void *ctx)
	{
		(void)ctx;
		static const JsonKeyEntry kRootKeys[] = {
			{ "npTitleType", 1 },
			{ "sessionType", 2 },
			{ "sessionPrivacy", 3 },
			{ "sessionMaxUser", 4 },
			{ "sessionName", 5 },
			{ "sessionStatus", 6 },
			{ "sessionCreateTimestamp", 7 },
			{ "sessionCreator", 8 },
			{ "sessionLockFlag", 9 },
			{ "availablePlatforms", 10 },
			{ "members", 11 },
			{ "npTitleDetail", 12 }
		};
		static const JsonKeyEntry kTitleKeys[] = {
			{ "npTitleId", 20 },
			{ "npTitleName", 21 },
			{ "npTitleIconUrl", 22 },
			{ "npCommunicationId", 23 },
			{ "contentId", 24 }
		};
		static const JsonKeyEntry kUserKeys[] = {
			{ "onlineId", 30 },
			{ "platform", 31 }
		};

		if (tok->kind == JSON_TOK_OBJECT_BEGIN) {
			++m_depth;
			if (m_field == 8) {
				m_section = 1;
			} else if (m_field == 12) {
				m_section = 2;
				m_titleDetail = new SiNpTitleDetail();
				m_session->SetNpTitleDetail(m_titleDetail.Get());
			} else if (m_section == 3) {
				m_curMember = new SiMember();
				m_session->AddMember(m_curMember.Get());
			}
			m_field = 0;
		} else if (tok->kind == JSON_TOK_OBJECT_END) {
			if (m_section == 3 && m_curMember.Get() != NULL)
				m_curMember.Reset(NULL);
			else if (m_depth <= 2)
				m_section = 0;
			--m_depth;
			m_field = 0;
		} else if (tok->kind == JSON_TOK_ARRAY_BEGIN) {
			m_inArray = true;
			if (m_field == 11)
				m_section = 3;
		} else if (tok->kind == JSON_TOK_ARRAY_END) {
			m_inArray = false;
			if (m_section == 3)
				m_section = 0;
			m_field = 0;
		} else if (tok->kind == JSON_TOK_KEY) {
			m_field = 0;
			if (m_section == 0)
				MatchJsonKey(kRootKeys, 12, tok, &m_field);
			else if (m_section == 2)
				MatchJsonKey(kTitleKeys, 5, tok, &m_field);
			else
				MatchJsonKey(kUserKeys, 2, tok, &m_field);
		} else if (tok->kind == JSON_TOK_STRING || tok->kind == JSON_TOK_PRIMITIVE) {
			if (m_section == 0) {
				switch (m_field) {
				case 1: m_session->SetNpTitleType(tok->data, tok->length); break;
				case 2: m_session->SetSessionTypeString(tok->data, tok->length); break;
				case 3: m_session->SetSessionPrivacyString(tok->data, tok->length); break;
				case 4: m_session->SetSessionMaxUserString(tok->data, tok->length); break;
				case 5: {
					paf::string u;
					UnescapeJsonRange(tok->data, tok->data + tok->length, u);
					m_session->SetSessionNameUtf8(u.c_str());
					break;
				}
				case 6: {
					paf::string u;
					UnescapeJsonRange(tok->data, tok->data + tok->length, u);
					m_session->SetSessionStatusUtf8(u.c_str());
					break;
				}
				case 7: m_session->SetSessionCreateTimeMs(tok->data, tok->length); break;
				case 9: m_session->SetSessionLockFlagString(tok->data, tok->length); break;
				case 10: m_session->AddAvailablePlatform(tok->data, tok->length); break;
				default: break;
				}
			} else if (m_section == 1) {
				if (m_field == 30)
					m_session->SetCreatorOnlineId(tok->data, tok->length);
			} else if (m_section == 2 && m_titleDetail.Get() != NULL) {
				switch (m_field) {
				case 20: m_titleDetail->SetNpTitleId(tok->data, tok->length); break;
				case 21: m_titleDetail->SetNpTitleName(tok->data, tok->length); break;
				case 22: m_titleDetail->SetNpTitleIconUrl(tok->data, tok->length); break;
				case 23: m_titleDetail->SetNpCommunicationId(tok->data, tok->length); break;
				case 24: m_titleDetail->SetContentId(tok->data, tok->length); break;
				default: break;
				}
			} else if (m_section == 3 && m_curMember.Get() != NULL) {
				if (m_field == 30)
					m_curMember->SetOnlineId(tok->data, tok->length);
				else if (m_field == 31)
					m_curMember->SetPlatformString(tok->data, tok->length);
			}
			if (!m_inArray)
				m_field = 0;
		}
	}

private:
	paf::string m_sessionId;
	IntrusivePtr<SiSession> m_session;
	IntrusivePtr<SiNpTitleDetail> m_titleDetail;
	IntrusivePtr<SiMember> m_curMember;
	SceInt32 m_depth;
	SceInt32 m_section;
	SceInt32 m_field;
	bool m_inArray;
};

/* 10. JoinSessionRequest (POST /v1/sessions/%s/members) */
class JoinSessionRequest : public SiRequestBase {
public:
	__attribute__((noinline)) JoinSessionRequest(const char *sessionId)
	{
		m_path = FormatString("/v1/sessions/%s/members", sessionId);
	}
	virtual ~JoinSessionRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_JOIN_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
};

/* 11. LeaveSessionRequest (DELETE /v1/sessions/%s/members/%s) */
class LeaveSessionRequest : public SiRequestBase {
public:
	__attribute__((noinline)) LeaveSessionRequest(const char *sessionId, const char *onlineId)
	{
		m_path = FormatString("/v1/sessions/%s/members/%s", sessionId, onlineId);
	}
	virtual ~LeaveSessionRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_LEAVE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_DELETE; }
};

/* 12. SendInvitationRequest (POST /v1/sessions/%s/invitations[?forward=true]) */
class SendInvitationRequest : public SiRequestBase {
public:
	__attribute__((noinline)) SendInvitationRequest(const char *onlineId,
							const char *sessionId,
							const ISiSendInvitationParam *param,
							bool forward)
		: m_onlineId(onlineId != NULL ? onlineId : ""),
		  m_param(param), m_contentLen(0), m_forward(forward)
	{
		m_path = FormatString("/v1/sessions/%s/invitations", sessionId);
		if (forward)
			m_path += "?forward=true";
		GenerateMultipartBoundary(m_boundary);
		m_contentType = FormatString("multipart/mixed; boundary=\"%s\"", m_boundary.c_str());
	}

	__attribute__((noinline)) virtual ~SendInvitationRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_SEND_INVITATION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_POST; }
	virtual SceSize GetContentLength() const { return m_contentLen; }
	virtual const char *GetContentType() const { return m_contentType.c_str(); }

	virtual SceInt32 Prepare()
	{
		NullIoStream counter;
		SceSize total = 0;
		char *scratch = NULL;
		SceSize cap = 0;
		SceInt32 ret = EncodeBody(&total, &scratch, &cap, &counter);
		if (scratch != NULL)
			CoreFree(scratch);
		if (ret < 0)
			return ret;
		m_contentLen = total;
		return 0;
	}

	virtual SceInt32 SendBody()
	{
		SceSize total = 0;
		char *scratch = NULL;
		SceSize cap = 0;
		SceInt32 ret = EncodeBody(&total, &scratch, &cap, this);
		if (scratch != NULL)
			CoreFree(scratch);
		return ret;
	}

private:
	__attribute__((noinline)) SceInt32 EncodeBody(SceSize *totalBytes, char **scratch,
						      SceSize *cap, SiIoStream *stream)
	{
		if (m_param == NULL)
			return kErrInvalidArg;
		const char *b = m_boundary.c_str();

		SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "--%s\r\n", b);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream,
					   "Content-Type: application/json; charset=utf-8\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream,
					   "Content-Description: invitation-request\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "{");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		ret = WriteStreamFormatted(scratch, cap, stream, "\"to\":[");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		SceSize rcptCount = m_param->GetRecipientCount();
		for (SceSize i = 0; i < rcptCount; ++i) {
			ret = WriteStreamFormatted(scratch, cap, stream, "\"%s\"%s",
						   m_param->GetRecipient(i),
						   (i + 1 < rcptCount) ? "," : "");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}
		ret = WriteStreamFormatted(scratch, cap, stream, "]");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		const char *msg = m_param->GetMessage();
		if (msg != NULL && msg[0] != '\0') {
			SceSize msgLen = sce_paf_strlen(msg);
			if (CountUtf8Chars(msg, msgLen) > 512)
				return kErrTooLarge;
			ret = WriteStreamFormatted(scratch, cap, stream, ",\"message\":\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			ret = WriteJsonEscaped(totalBytes, scratch, cap, stream, msg);
			if (ret < 0) return ret;
			ret = WriteStreamFormatted(scratch, cap, stream, "\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}

		if (m_forward) {
			SceUInt8 initParam[8];
			char npIdBuf[24];
			char tokenBuf[1040];
			sce_paf_memset(initParam, 0, sizeof(initParam));
			sce_paf_memset(npIdBuf, 0, 20);
			sce_paf_strncpy(npIdBuf, m_onlineId.c_str(), 16);
			sce_paf_memset(tokenBuf, 0, sizeof(tokenBuf));
			SceInt32 ctx = SceNpCommonPs4_639086A3(initParam);
			if (ctx < 0)
				return ctx;
			SceInt32 tokRet = SceNpCommonPs4_13798894(ctx, npIdBuf, tokenBuf, 0);
			SceNpCommonPs4_530CAFDA(ctx);
			if (tokRet < 0)
				return tokRet;
			if (sce_paf_strlen(tokenBuf) != 0) {
				ret = WriteStreamFormatted(scratch, cap, stream, ",\"token\":\"%s\"",
							   tokenBuf);
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
		}

		ret = WriteStreamFormatted(scratch, cap, stream, "}");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		if (IsValidDataSource(m_param->GetInvitationData())) {
			ret = WriteMultipartBinaryPart(totalBytes, scratch, cap, stream,
						       m_param->GetInvitationData(), 0x1000, b,
						       "application/octet-stream",
						       "invitation-data", "attachment");
			if (ret < 0) return ret;
		}

		ret = WriteStreamFormatted(scratch, cap, stream, "--%s--", b);
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		ret = WriteStreamFormatted(scratch, cap, stream, "\r\n");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		return 0;
	}

	paf::string m_onlineId;
	const ISiSendInvitationParam *m_param;
	paf::string m_boundary;
	paf::string m_contentType;
	SceSize m_contentLen;
	bool m_forward;
};

/* 13. BinaryUploadRequest (PUT /v1/sessions/%s/{sessionImage,changeableSessionData}) */
class BinaryUploadRequest : public SiRequestBase {
public:
	__attribute__((noinline)) BinaryUploadRequest(SceInt32 kind, const paf::string &path,
						      const char *contentType,
						      const DataSource *src)
		: m_kind(kind), m_contentLen(0)
	{
		m_path = path;
		m_contentType.assign(contentType, sce_paf_strlen(contentType));
		if (src != NULL) {
			m_src = *src;
			m_contentLen = GetDataSourceSize(&m_src);
		}
	}
	virtual ~BinaryUploadRequest() {}
	virtual SceInt32 GetKind() const { return m_kind; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const { return m_contentLen; }
	virtual const char *GetContentType() const { return m_contentType.c_str(); }

	virtual SceInt32 SendBody()
	{
		SceSize total = 0;
		char *scratch = NULL;
		SceSize cap = 0;
		SceInt32 ret = WriteDataSourcePayload(&total, &scratch, &cap, this, &m_src, 0x1000);
		if (scratch != NULL)
			CoreFree(scratch);
		return ret;
	}

private:
	SceInt32 m_kind;
	paf::string m_contentType;
	DataSource m_src;
	SceSize m_contentLen;
};

/* 14. UpdateInvitationFlagRequest (PUT /v1/users/%s/invitations/%s) */
class UpdateInvitationFlagRequest : public SiRequestBase {
public:
	__attribute__((noinline)) UpdateInvitationFlagRequest(const char *onlineId,
							      const char *invId,
							      SceUInt32 flagMask)
	{
		m_path = FormatString("/v1/users/%s/invitations/%s", onlineId, invId);
		bool hasSeen = ((flagMask & 1u) != 0);
		bool hasUsed = ((flagMask & 2u) != 0);
		if (hasSeen)
			m_body.assign("{\"seenFlag\":true", sce_paf_strlen("{\"seenFlag\":true"));
		if (hasUsed) {
			char sep = hasSeen ? ',' : '{';
			paf::string part = FormatString("%c\"usedFlag\":true", sep);
			m_body.append(part.c_str(), part.size());
		}
		if (!m_body.empty())
			m_body += "}";
	}
	virtual ~UpdateInvitationFlagRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_UPDATE_INVITATION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const { return m_body.size(); }
	virtual const char *GetContentType() const { return "application/json; charset=utf-8"; }
	virtual SceInt32 SendBody() { return Write(m_body.c_str(), m_body.size()); }

private:
	paf::string m_body;
};

/* 15. UpdateSessionRequest (PUT /v1/sessions/%s) */
class UpdateSessionRequest : public SiRequestBase {
public:
	__attribute__((noinline)) UpdateSessionRequest(const char *sessionId,
						       const ISiUpdateSessionParam *param)
		: m_param(param), m_contentLen(0)
	{
		m_path = FormatString("/v1/sessions/%s", sessionId);
	}
	virtual ~UpdateSessionRequest() {}
	virtual SceInt32 GetKind() const { return SI_REQ_UPDATE_SESSION; }
	virtual SceNpWebApiHttpMethod GetMethod() const { return SCE_NP_WEBAPI_HTTP_METHOD_PUT; }
	virtual SceSize GetContentLength() const { return m_contentLen; }
	virtual const char *GetContentType() const { return "application/json"; }

	virtual SceInt32 Prepare()
	{
		NullIoStream counter;
		SceSize total = 0;
		char *scratch = NULL;
		SceSize cap = 0;
		SceInt32 ret = EncodeBody(&total, &scratch, &cap, &counter);
		if (scratch != NULL)
			CoreFree(scratch);
		if (ret < 0)
			return ret;
		m_contentLen = total;
		return 0;
	}

	virtual SceInt32 SendBody()
	{
		SceSize total = 0;
		char *scratch = NULL;
		SceSize cap = 0;
		SceInt32 ret = EncodeBody(&total, &scratch, &cap, this);
		if (scratch != NULL)
			CoreFree(scratch);
		return ret;
	}

private:
	__attribute__((noinline)) SceInt32 EncodeBody(SceSize *totalBytes, char **scratch,
						      SceSize *cap, SiIoStream *stream)
	{
		if (m_param == NULL)
			return kErrInvalidArg;
		SceInt32 ret = WriteStreamFormatted(scratch, cap, stream, "{");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);

		bool needComma = false;
		const char *name = m_param->GetSessionName();
		if (name != NULL) {
			ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionName\":\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			ret = WriteJsonEscaped(totalBytes, scratch, cap, stream, name);
			if (ret < 0) return ret;
			ret = WriteStreamFormatted(scratch, cap, stream, "\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			needComma = true;
		}

		SceSize locNameCount = m_param->GetLocalizedSessionNameCount();
		if (locNameCount != 0) {
			if (needComma) {
				ret = WriteStreamFormatted(scratch, cap, stream, ",");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "\"localizedSessionNames\":[");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			for (SceSize i = 0; i < locNameCount; ++i) {
				const char *lang = GetNpLanguageString(m_param->GetLocalizedSessionNameLang(i));
				ret = WriteStreamFormatted(scratch, cap, stream,
							   "{\"npLanguage\":\"%s\",\"sessionName\":\"", lang);
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
				ret = WriteJsonEscaped(totalBytes, scratch, cap, stream,
						       m_param->GetLocalizedSessionName(i));
				if (ret < 0) return ret;
				ret = WriteStreamFormatted(scratch, cap, stream, "\"}%s",
							   (i + 1 < locNameCount) ? "," : "");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "]");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			needComma = true;
		}

		const char *status = m_param->GetSessionStatus();
		if (status != NULL) {
			if (needComma) {
				ret = WriteStreamFormatted(scratch, cap, stream, ",");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionStatus\":\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			ret = WriteJsonEscaped(totalBytes, scratch, cap, stream, status);
			if (ret < 0) return ret;
			ret = WriteStreamFormatted(scratch, cap, stream, "\"");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			needComma = true;
		}

		SceSize locStatCount = m_param->GetLocalizedSessionStatusCount();
		if (locStatCount != 0) {
			if (needComma) {
				ret = WriteStreamFormatted(scratch, cap, stream, ",");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "\"localizedSessionStatus\":[");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			for (SceSize i = 0; i < locStatCount; ++i) {
				const char *lang = GetNpLanguageString(m_param->GetLocalizedSessionStatusLang(i));
				ret = WriteStreamFormatted(scratch, cap, stream,
							   "{\"npLanguage\":\"%s\",\"sessionStatus\":\"", lang);
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
				ret = WriteJsonEscaped(totalBytes, scratch, cap, stream,
						       m_param->GetLocalizedSessionStatus(i));
				if (ret < 0) return ret;
				ret = WriteStreamFormatted(scratch, cap, stream, "\"}%s",
							   (i + 1 < locStatCount) ? "," : "");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "]");
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
			needComma = true;
		}

		if (m_param->HasSessionLockFlag()) {
			if (needComma) {
				ret = WriteStreamFormatted(scratch, cap, stream, ",");
				if (ret < 0) return ret;
				*totalBytes += static_cast<SceSize>(ret);
			}
			ret = WriteStreamFormatted(scratch, cap, stream, "\"sessionStatus\":\"%d\"",
						   m_param->GetSessionLockFlag() ? 1 : 0);
			if (ret < 0) return ret;
			*totalBytes += static_cast<SceSize>(ret);
		}

		ret = WriteStreamFormatted(scratch, cap, stream, "}");
		if (ret < 0) return ret;
		*totalBytes += static_cast<SceSize>(ret);
		return 0;
	}

	const ISiUpdateSessionParam *m_param;
	SceSize m_contentLen;
};

/* --- SceSiCoreImpl worker thread (0x81036000..0x81037bb8) --- */

class SceSiCoreImpl : public ISiCore, public paf::thread::Thread {
public:
	__attribute__((noinline)) SceSiCoreImpl()
		: paf::thread::Thread(0x10000102, 0x8000, "SceSiCoreImpl", NULL),
		  m_libCtxId(-1),
		  m_callback(NULL),
		  m_userData(NULL)
	{
		sce_paf_memset(&m_ops, 0, sizeof(m_ops));
		m_queueMutex.Create("SceSiCoreImpl");
		m_queueSema.Create("SceSiCoreImpl", 0, 256);
	}

	__attribute__((noinline)) virtual ~SceSiCoreImpl()
	{
		Terminate();
		m_queueSema.Destroy();
		m_queueMutex.Destroy();
	}

	virtual SceInt32 Initialize(SceInt32 libCtxId, const SiWebApiOps *ops,
				    SiCoreCallback cb, void *userData)
	{
		m_libCtxId = libCtxId;
		if (cb != NULL)
			m_callback = cb;
		m_userData = userData;
		if (ops == NULL)
			return kErrInvalidArg;
		m_ops = *ops;

		char onlineId[328];
		sce_paf_memset(onlineId, 0, sizeof(onlineId));
		SceInt32 ret = SceNpManager_E45E4003(onlineId);
		if (ret < 0)
			return ret;

		m_onlineId.assign(onlineId, sce_paf_strlen(onlineId));
		if (m_onlineId.empty())
			return kErrInvalidArg;

		paf::thread::Thread::Start();
		return 0;
	}

	virtual SceInt32 Terminate()
	{
		Cancel();
		m_queueSema.Unlock();
		Join();
		return 0;
	}

	virtual void AbortRequest(SceInt32 reqId)
	{
		ScopedLock lock(&m_queueMutex);
		if (m_activeReq.Get() != NULL &&
		    (reqId == -1 || m_activeReq->GetReqId() == reqId)) {
			m_activeReq->Abort();
		}
		for (paf::list<IntrusivePtr<SiRequestBase> >::iterator it = m_queue.begin();
		     it != m_queue.end(); ++it) {
			if (reqId == -1 || (*it)->GetReqId() == reqId)
				(*it)->Abort();
		}
	}

	virtual SceInt32 RequestCreateSession(const ISiCreateSessionParam *param)
	{
		if (param == NULL)
			return kErrInvalidArg;
		if (param->GetSessionImage() != NULL && !IsValidDataSource(param->GetSessionImage()))
			return kErrInvalidArg;
		if (param->GetSessionData() != NULL && !IsValidDataSource(param->GetSessionData()))
			return kErrInvalidArg;
		if (param->GetChangeableSessionData() != NULL &&
		    !IsValidDataSource(param->GetChangeableSessionData()))
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(new CreateSessionRequest(param));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestUpdateSession(const char *sessionId,
					      const ISiUpdateSessionParam *param)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || param == NULL)
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(new UpdateSessionRequest(sessionId, param));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestDeleteSession(const char *sessionId)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(new DeleteSessionRequest(sessionId));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestJoinSession(const char *sessionId)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(new JoinSessionRequest(sessionId));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestLeaveSession(const char *sessionId, const char *onlineId)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
			return kErrInvalidArg;
		const char *uid = (onlineId != NULL && onlineId[0] != '\0')
			? onlineId : m_onlineId.c_str();
		IntrusivePtr<SiRequestBase> req(new LeaveSessionRequest(sessionId, uid));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestSessionList(SceUInt32 fieldsMask)
	{
		IntrusivePtr<SiRequestBase> req(new SessionListRequest(m_onlineId.c_str(), fieldsMask));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestSessionInfo(const char *sessionId, SceUInt32 fieldsMask)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(new SessionInfoRequest(sessionId, fieldsMask));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestSessionData(const char *sessionId, const DataSource *dest)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString("/v1/sessions/%s/sessionData", sessionId);
		IntrusivePtr<SiRequestBase> req(
			new BinaryDownloadRequest(SI_REQ_SESSION_DATA, path, dest));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestSessionImage(const char *sessionId, const DataSource *dest)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString("/v1/sessions/%s/sessionImage", sessionId);
		IntrusivePtr<SiRequestBase> req(
			new BinaryDownloadRequest(SI_REQ_SESSION_IMAGE, path, dest));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestChangeableSessionData(const char *sessionId,
						      const DataSource *dest)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString("/v1/sessions/%s/changeableSessionData", sessionId);
		IntrusivePtr<SiRequestBase> req(
			new BinaryDownloadRequest(SI_REQ_CHANGEABLE_DATA, path, dest));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestUploadSessionImage(const char *sessionId,
						   const DataSource *src)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || !IsValidDataSource(src))
			return kErrInvalidArg;
		paf::string path = FormatString("/v1/sessions/%s/sessionImage", sessionId);
		IntrusivePtr<SiRequestBase> req(
			new BinaryUploadRequest(SI_REQ_UPLOAD_SESSION_IMAGE, path, "image/jpeg", src));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestUploadChangeableSessionData(const char *sessionId,
							    const DataSource *src)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || !IsValidDataSource(src))
			return kErrInvalidArg;
		paf::string path = FormatString("/v1/sessions/%s/changeableSessionData", sessionId);
		IntrusivePtr<SiRequestBase> req(
			new BinaryUploadRequest(SI_REQ_UPLOAD_CHANGEABLE, path,
						"application/octet-stream", src));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestSendInvitation(const char *sessionId,
					       const ISiSendInvitationParam *param,
					       bool forward)
	{
		if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || param == NULL)
			return kErrInvalidArg;
		if (param->GetInvitationData() != NULL && !IsValidDataSource(param->GetInvitationData()))
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(
			new SendInvitationRequest(m_onlineId.c_str(), sessionId, param, forward));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestUpdateInvitationFlag(const char *invitationId,
						     SceUInt32 flagMask)
	{
		if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(
			new UpdateInvitationFlagRequest(m_onlineId.c_str(), invitationId, flagMask));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestDeleteInvitation(const char *invitationId)
	{
		if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(
			new DeleteInvitationRequest(m_onlineId.c_str(), invitationId));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestLastInvitationId()
	{
		IntrusivePtr<SiRequestBase> req(new LastInvitationIdRequest(m_onlineId.c_str()));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestInvitationList(SceUInt32 fieldsMask, SceUInt64 sinceUpdateTick,
					       SceInt32 seenFilter)
	{
		IntrusivePtr<SiRequestBase> req(
			new InvitationListRequest(m_onlineId.c_str(), fieldsMask,
						  sinceUpdateTick, seenFilter));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestInvitationDetail(const char *invitationId,
						 SceUInt32 fieldsMask)
	{
		if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
			return kErrInvalidArg;
		IntrusivePtr<SiRequestBase> req(
			new InvitationDetailRequest(m_onlineId.c_str(), invitationId, fieldsMask));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestInvitationData(const char *invitationId,
					       const DataSource *dest)
	{
		if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString("/v1/users/%s/invitations/%s/invitationData",
						m_onlineId.c_str(), invitationId);
		IntrusivePtr<SiRequestBase> req(
			new BinaryDownloadRequest(SI_REQ_INVITATION_DATA, path, dest));
		return EnqueueRequest(req);
	}

	virtual SceInt32 RequestIndexIcon(const char *invitationId,
					  const DataSource *dest)
	{
		if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
			return kErrInvalidArg;
		paf::string path = FormatString("/v1/users/%s/invitations/%s/indexIcon",
						m_onlineId.c_str(), invitationId);
		IntrusivePtr<SiRequestBase> req(
			new BinaryDownloadRequest(SI_REQ_INDEX_ICON, path, dest));
		return EnqueueRequest(req);
	}

	__attribute__((noinline)) SceInt32 CreateRequestViaOps(
		SceInt32 libCtxId, const char *apiGroup, const char *path,
		SceNpWebApiHttpMethod method, const SceNpWebApiContentParameter *content,
		const void *extraData, SceInt64 *outReqId)
	{
		if (m_ops.createRequest == NULL)
			return kErrInvalidArg;
		return m_ops.createRequest(libCtxId, apiGroup, path, method, content, extraData, outReqId);
	}

	__attribute__((noinline)) void InvokeCallback(const SiCallbackEvent &ev)
	{
		if (m_callback != NULL)
			m_callback(&ev, m_userData);
	}

	__attribute__((noinline)) virtual void EntryFunction()
	{
		const char *kPushTypes[4] = {
			"np:service:invitation",
			"np:service:session:game",
			"np:service:session:join",
			"np:service:session:remove"
		};
		SceInt32 handleId = -1;
		SceInt32 filterId = -1;
		SceInt32 cbId = -1;
		if (m_ops.createHandle != NULL && m_ops.createPushFilter != NULL &&
		    m_ops.registerPushCb != NULL) {
			handleId = m_ops.createHandle(m_libCtxId);
			if (handleId >= 0) {
				filterId = m_ops.createPushFilter(
					m_libCtxId, handleId, "sessionInvitation", 0, kPushTypes, 4);
				if (filterId >= 0) {
					cbId = m_ops.registerPushCb(
						m_libCtxId, filterId,
						reinterpret_cast<void *>(OnPushEventThunk), this);
				}
			}
		}

		while (!IsCanceled()) {
			SceUInt32 timeout = 100000;
			if (m_queueSema.Lock(&timeout) == 0) {
				IntrusivePtr<SiRequestBase> req;
				{
					ScopedLock lock(&m_queueMutex);
					if (m_queue.size() != 0) {
						req = m_queue.front();
						m_queue.pop_front();
						m_activeReq = req;
					}
				}
				if (req.Get() != NULL) {
					ExecuteRequest(req);
					ScopedLock lock(&m_queueMutex);
					m_activeReq.Reset(NULL);
				}
			}
			sceNpWebApiCheckCallback();
		}

		if (cbId >= 0 && m_ops.unregisterPushCb != NULL)
			m_ops.unregisterPushCb(m_libCtxId, cbId);
		if (filterId >= 0 && m_ops.deletePushFilter != NULL)
			m_ops.deletePushFilter(m_libCtxId, filterId);
		if (handleId >= 0 && m_ops.deleteHandle != NULL)
			m_ops.deleteHandle(m_libCtxId, handleId);
	}

private:
	__attribute__((noinline)) SceInt32 EnqueueRequest(IntrusivePtr<SiRequestBase> &req)
	{
		if (req.Get() == NULL)
			return kErrOutOfMemory;
		SceInt32 id = req->GetReqId();
		ScopedLock lock(&m_queueMutex);
		m_queue.push_back(req);
		m_queueSema.Unlock();
		return id;
	}

	__attribute__((noinline)) void ExecuteRequest(IntrusivePtr<SiRequestBase> &req)
	{
		SceInt32 err = req->Prepare();
		if (err >= 0)
			err = req->CreateWebRequest(m_libCtxId, this);
		if (err >= 0)
			err = req->SendBody();

		if (err >= 0) {
			int status = 0;
			err = req->GetHttpStatus(&status);
			if (err >= 0) {
				if (status >= 200 && status < 300) {
					paf::string contentType;
					req->GetContentTypeHeader(contentType);
					if (sce_paf_strcmp(contentType.c_str(), "image/jpeg") == 0 ||
					    sce_paf_strcmp(contentType.c_str(), "image/png") == 0 ||
					    sce_paf_strcmp(contentType.c_str(), "application/json") == 0 ||
					    req->GetKind() == SI_REQ_SESSION_DATA ||
					    req->GetKind() == SI_REQ_CHANGEABLE_DATA ||
					    req->GetKind() == SI_REQ_INVITATION_DATA ||
					    req->GetKind() == SI_REQ_SESSION_IMAGE ||
					    req->GetKind() == SI_REQ_INDEX_ICON) {
						err = req->ReceiveBody();
					} else {
						err = req->ReceiveBody();
					}
				} else {
					char *errBody = NULL;
					SceSize errLen = 0;
					req->ReadResponseToBuffer(&errBody, &errLen);
					err = sceNpWebApiGetErrorCode(status, errBody, errLen);
					if (errBody != NULL)
						CoreFree(errBody);
				}
			}
		}

		req->CloseRequest();
		SiCallbackEvent ev;
		ev.reqId = req->GetReqId();
		ev.kind = req->GetKind();
		ev.result = err;
		ev.argA = NULL;
		ev.argB = NULL;
		InvokeCallback(ev);
	}

	static void OnPushEventThunk(SceInt32 userCtxId, SceInt32 cbId, const char *serviceName,
				     const char *dataType, const PushUserInfo *fromUser,
				     const char *body, SceSize bodyLen, void *userArg)
	{
		(void)userCtxId;
		(void)cbId;
		(void)serviceName;
		SceSiCoreImpl *self = static_cast<SceSiCoreImpl *>(userArg);
		if (self == NULL || dataType == NULL)
			return;
		if (sce_paf_strncmp(dataType, "np:service:session", 18) == 0 ||
		    sce_paf_strcmp(dataType, "np:service:invitation") == 0) {
			SiPushEvent pushEv(dataType, fromUser, body, bodyLen);
			SiCallbackEvent ev;
			ev.reqId = -1;
			ev.kind = SI_REQ_PUSH;
			ev.result = 0;
			ev.argA = &pushEv;
			ev.argB = NULL;
			self->InvokeCallback(ev);
		}
	}

	SceInt32 m_libCtxId;
	SiCoreCallback m_callback;
	void *m_userData;
	paf::string m_onlineId;
	paf::list<IntrusivePtr<SiRequestBase> > m_queue;
	IntrusivePtr<SiRequestBase> m_activeReq;
	LwMutex m_queueMutex;
	Sema m_queueSema;
	SiWebApiOps m_ops;
};

SceInt32 SiRequestBase::Write(const void *buf, SceSize size)
{
	ScopedLock lock(&m_sendSizeLock);
	if (m_aborted)
		return kErrCanceled;
	SceInt32 ret = sceNpWebApiSendRequest(m_webReqId, buf, size);
	if (ret >= 0)
		m_sentBytes += size;
	return ret;
}

__attribute__((noinline)) SceInt32 SiRequestBase::CreateWebRequest(SceInt32 libCtxId,
								   SceSiCoreImpl *core)
{
	m_core = core;
	SceNpWebApiContentParameter contentParam;
	sce_paf_memset(&contentParam, 0, sizeof(contentParam));
	contentParam.contentLength = GetContentLength();
	contentParam.pContentType = GetContentType();

	SceInt64 reqId = -1;
	SceInt32 ret = m_core->CreateRequestViaOps(
		libCtxId, "sessionInvitation", GetPath(), GetMethod(),
		&contentParam, NULL, &reqId);
	if (ret >= 0) {
		m_webReqId = reqId;
		return 0;
	}
	return ret;
}

__attribute__((noinline)) void SiRequestBase::DispatchEvent(const SiCallbackEvent &ev)
{
	m_core->InvokeCallback(ev);
}

} /* anonymous namespace */

/* --- Public helpers --- */

__attribute__((noinline)) void *CoreAlloc(SceSize size)
{
	return sce_paf_malloc(size);
}

__attribute__((noinline)) void CoreFree(void *ptr)
{
	sce_paf_free(ptr);
}

paf::string FormatString(const char *fmt, ...)
{
	paf::string out;
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return out;

	char *buf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(needed) + 1));
	if (buf == NULL)
		return out;

	va_start(ap, fmt);
	sce_paf_vsnprintf(buf, static_cast<SceSize>(needed) + 1, fmt, ap);
	va_end(ap);

	out.assign(buf, sce_paf_strlen(buf));
	sce_paf_free(buf);
	return out;
}

SceInt32 FormatStringV(paf::string &out, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return needed;

	char *buf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(needed) + 1));
	if (buf == NULL)
		return kErrOutOfMemory;

	va_start(ap, fmt);
	sce_paf_vsnprintf(buf, static_cast<SceSize>(needed) + 1, fmt, ap);
	va_end(ap);

	out.assign(buf, sce_paf_strlen(buf));
	sce_paf_free(buf);
	return needed;
}

SceInt32 FormatWStringV(paf::wstring &out, const wchar_t *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vswprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (needed < 0)
		return needed;

	wchar_t *buf = static_cast<wchar_t *>(
		sce_paf_malloc((static_cast<SceSize>(needed) + 1) * sizeof(wchar_t)));
	if (buf == NULL)
		return kErrOutOfMemory;

	va_start(ap, fmt);
	sce_paf_vswprintf(buf, static_cast<SceSize>(needed) + 1, fmt, ap);
	va_end(ap);

	out.assign(buf, sce_paf_wcslen(buf));
	sce_paf_free(buf);
	return needed;
}

__attribute__((noinline)) bool GetFileSizePath(const paf::string &path, SceSize *outSize)
{
	bool ok = true;
	SceIoStat *st = static_cast<SceIoStat *>(CoreAlloc(sizeof(SceIoStat)));
	if (st != NULL) {
		if (sceIoGetstat(path.c_str(), st) != 0) {
			ok = false;
		} else if (outSize != NULL) {
			*outSize = static_cast<SceSize>(st->st_size);
		}
		CoreFree(st);
	}
	return ok;
}

bool CheckMessagesDbCorrupt()
{
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	SceInt32 ret = sceAppMgrAppDataMount(102, mountPoint);
	if (ret < 0 && ret != static_cast<SceInt32>(0x80800003u))
		return false;

	paf::string path(mountPoint);
	path += "/messages.db-corrupt";

	bool exists = true;
	SceIoStat *st = static_cast<SceIoStat *>(CoreAlloc(sizeof(SceIoStat)));
	if (st != NULL) {
		exists = (sceIoGetstat(path.c_str(), st) == 0);
		CoreFree(st);
	}
	return exists;
}

paf::string Utf16ToUtf8(const paf::wstring &src)
{
	paf::string dst;
	paf::common::Utf16ToUtf8(src, &dst);
	return dst;
}

paf::wstring Utf8ToUtf16(const paf::string &src)
{
	paf::wstring dst;
	paf::common::Utf8ToUtf16(src, &dst, 0);
	return dst;
}

__attribute__((noinline)) SceUInt64 GetCurrentTickUs()
{
	SceRtcTick tick;
	if (sceRtcGetCurrentNetworkTick(&tick) == 0)
		return tick.tick;
	if (sceRtcGetCurrentTick(&tick) == 0)
		return tick.tick;
	return 0;
}

/* --- LwMutex & Sema & ScopedLock --- */

LwMutex::LwMutex() : m_created(false)
{
	sce_paf_memset(&m_work, 0, sizeof(m_work));
}

__attribute__((noinline)) LwMutex::~LwMutex()
{
	Destroy();
}

SceInt32 LwMutex::Create(const char *name)
{
	SceInt32 ret = sceKernelCreateLwMutex(&m_work, name, 2, 0, NULL);
	if (ret == 0)
		m_created = true;
	return ret;
}

__attribute__((noinline)) SceInt32 LwMutex::Destroy()
{
	if (!m_created)
		return 0;
	m_created = false;
	return sceKernelDeleteLwMutex(&m_work);
}

SceInt32 LwMutex::Lock(SceUInt32 *timeout)
{
	return sceKernelLockLwMutex(&m_work, 1, timeout);
}

SceInt32 LwMutex::TryLock()
{
	if (!m_created)
		return -3;
	SceInt32 ret = sceKernelTryLockLwMutex(&m_work, 1);
	switch (ret) {
	case 0:
		return 0;
	case static_cast<SceInt32>(0x80010074):
		return -4;
	case static_cast<SceInt32>(0x8001008C):
		return -5;
	default:
		return -7;
	}
}

SceInt32 LwMutex::Unlock()
{
	return sceKernelUnlockLwMutex(&m_work, 1);
}

Sema::Sema() : m_created(false), m_uid(-1) {}

__attribute__((noinline)) Sema::~Sema()
{
	Destroy();
}

SceInt32 Sema::Create(const char *name, SceInt32 initCount, SceInt32 maxCount)
{
	SceUID uid = sceKernelCreateSema(name, 0, initCount, maxCount, NULL);
	if (uid < 0)
		return uid;
	m_uid = uid;
	m_created = true;
	return 0;
}

__attribute__((noinline)) SceInt32 Sema::Destroy()
{
	if (m_uid < 0)
		return 0;
	SceUID uid = m_uid;
	m_uid = -1;
	m_created = false;
	return sceKernelDeleteSema(uid);
}

SceInt32 Sema::Lock(SceUInt32 *timeout)
{
	return sceKernelWaitSemaCB(m_uid, 1, timeout);
}

SceInt32 Sema::TryLock()
{
	if (!m_created)
		return -3;
	SceInt32 ret = sceKernelPollSema(m_uid, 1);
	switch (ret) {
	case 0:
		return 0;
	case static_cast<SceInt32>(0x80010074):
		return -4;
	case static_cast<SceInt32>(0x8001008C):
		return -5;
	default:
		return -7;
	}
}

SceInt32 Sema::Unlock()
{
	return sceKernelSignalSema(m_uid, 1);
}

ScopedLock::ScopedLock(SyncBase *sync) : m_sync(sync)
{
	if (m_sync != NULL)
		m_sync->Lock(NULL);
}

ScopedLock::~ScopedLock()
{
	if (m_sync != NULL)
		m_sync->Unlock();
}

/* --- IoFile (0x8103f000..0x8103f140) --- */

__attribute__((noinline)) IoFile::IoFile() : m_reserved(0), m_fd(-1) {}

__attribute__((noinline)) IoFile::~IoFile()
{
	if (m_fd >= 0) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
}

__attribute__((noinline)) SceInt32 IoFile::Open(const char *path, SceInt32 mode)
{
	if (m_fd >= 0) {
		sceIoClose(m_fd);
		m_fd = -1;
	}
	int flags = 0;
	if (mode == 1)
		flags = 0x00010202;
	else if (mode == 2)
		flags = 0x00010602;
	else if (mode == 3)
		flags = 0x00010603;
	else
		return -1;

	SceUID fd = sceIoOpen(path, flags, 0666);
	if (fd < 0)
		return fd;
	m_fd = fd;
	return 0;
}

SceSSize IoFile::Read(void *buf, SceSize size)
{
	if (m_fd < 0)
		return -1;
	return sceIoRead(m_fd, buf, size);
}

SceSSize IoFile::Write(const void *buf, SceSize size)
{
	if (m_fd < 0)
		return -1;
	return sceIoWrite(m_fd, buf, size);
}

SceOff IoFile::Seek(SceInt32 offset, SceInt32 whence)
{
	if (m_fd < 0)
		return -1;
	return sceIoLseek(m_fd, offset, whence);
}

SceOff IoFile::Tell()
{
	if (m_fd < 0)
		return -1;
	return sceIoLseek(m_fd, 0, SCE_SEEK_CUR);
}

/* --- Language / boundary / JSON unescape utilities --- */

const char *GetNpLanguageString(SceInt32 langId)
{
	static const char *const kLangs[20] = {
		"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko",
		"zh-TW", "zh-CN", "fi", "sv", "da", "no", "pl", "pt-BR", "en-GB", "tr"
	};
	if (langId >= 0 && langId < 20)
		return kLangs[langId];
	return "en";
}

__attribute__((noinline)) const char *GetNpSystemLanguage()
{
	SceInt32 langId = 1;
	if (sceRegMgrSystemParamGetInt(0x00037502, &langId) != 0)
		return "en";
	return GetNpLanguageString(langId);
}

__attribute__((noinline)) void GenerateMultipartBoundary(paf::string &outBoundary)
{
	char buf[49];
	sce_paf_memset(buf, 0, sizeof(buf));
	char chars[68] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890'+_-.";
	sce_paf_srand(static_cast<unsigned int>(GetCurrentTickUs()));
	for (SceSize i = 0; i < 48; ++i) {
		SceUInt32 t = sceKernelGetProcessTimeLow();
		SceUInt32 r = static_cast<SceUInt32>(sce_paf_rand());
		buf[i] = chars[(t + r) % 67u];
	}
	buf[48] = '\0';
	outBoundary.assign(buf, sce_paf_strlen(buf));
}

void UnescapeJsonRange(const char *begin, const char *end, paf::string &out)
{
	out.clear();
	for (const char *p = begin; p < end; ++p) {
		if (*p == '\\' && p + 1 < end) {
			++p;
			char ch = *p;
			switch (ch) {
			case 'n': ch = '\n'; break;
			case 'r': ch = '\r'; break;
			case 't': ch = '\t'; break;
			case '"': ch = '"'; break;
			case '\\': ch = '\\'; break;
			case '/': ch = '/'; break;
			default: break;
			}
			out.append(&ch, 1);
		} else {
			out.append(p, 1);
		}
	}
}

/* --- Data model implementations --- */

SiNpTitleDetail::SiNpTitleDetail() {}
SiNpTitleDetail::~SiNpTitleDetail() {}

__attribute__((noinline)) void SiNpTitleDetail::SetNpTitleId(const char *str, SceSize len) { m_npTitleId.assign(str, len); }
__attribute__((noinline)) void SiNpTitleDetail::SetNpTitleName(const char *str, SceSize len) { m_npTitleName.assign(str, len); }
__attribute__((noinline)) void SiNpTitleDetail::SetNpTitleIconUrl(const char *str, SceSize len) { m_npTitleIconUrl.assign(str, len); }
__attribute__((noinline)) void SiNpTitleDetail::SetNpCommunicationId(const char *str, SceSize len) { m_npCommunicationId.assign(str, len); }
__attribute__((noinline)) void SiNpTitleDetail::SetContentId(const char *str, SceSize len) { m_contentId.assign(str, len); }

SiMember::SiMember() : m_platform(PLATFORM_NONE) {}
SiMember::~SiMember() {}
__attribute__((noinline)) const char *SiMember::GetOnlineId() const { return m_onlineId.c_str(); }
__attribute__((noinline)) SceInt32 SiMember::GetPlatform() const { return m_platform; }
__attribute__((noinline)) void SiMember::SetOnlineId(const char *str, SceSize len) { m_onlineId.assign(str, len); }
__attribute__((noinline)) void SiMember::SetPlatformString(const char *str, SceSize len) { m_platform = ParsePlatformName(str, len); }

SiSessionSummary::SiSessionSummary() : m_platform(PLATFORM_NONE) {}
SiSessionSummary::~SiSessionSummary() {}
__attribute__((noinline)) void SiSessionSummary::SetNpTitleType(const char *str, SceSize len) { m_npTitleType.assign(str, len); }
__attribute__((noinline)) void SiSessionSummary::SetPlatformString(const char *str, SceSize len) { m_platform = ParsePlatformName(str, len); }
__attribute__((noinline)) void SiSessionSummary::SetSessionId(const char *str, SceSize len) { m_sessionId.assign(str, len); }
__attribute__((noinline)) void SiSessionSummary::SetNpTitleDetail(SiNpTitleDetail *detail) { m_npTitleDetail = detail; }

SiSession::SiSession()
	: m_sessionType(SESSION_TYPE_NONE),
	  m_sessionPrivacy(SESSION_PRIVACY_NONE),
	  m_sessionMaxUser(0),
	  m_sessionCreateTick(0),
	  m_platformMask(0),
	  m_sessionLockFlag(false)
{
}

SiSession::~SiSession() {}

const char *SiSession::GetMemberOnlineId(SceSize idx) const
{
	return m_members[idx]->GetOnlineId();
}

SceInt32 SiSession::GetMemberPlatform(SceSize idx) const
{
	return m_members[idx]->GetPlatform();
}

__attribute__((noinline)) void SiSession::SetSessionId(const char *str, SceSize len) { m_sessionId.assign(str, len); }
__attribute__((noinline)) void SiSession::SetCreatorOnlineId(const char *str, SceSize len) { m_creatorOnlineId.assign(str, len); }

__attribute__((noinline)) void SiSession::SetSessionTypeString(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "owner-bind", len) == 0)
		m_sessionType = SESSION_TYPE_OWNER_BIND;
	else if (sce_paf_strncmp(str, "owner-migration", len) == 0)
		m_sessionType = SESSION_TYPE_OWNER_MIGRATION;
}

__attribute__((noinline)) void SiSession::SetSessionPrivacyString(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "public", len) == 0)
		m_sessionPrivacy = SESSION_PRIVACY_PUBLIC;
	else if (sce_paf_strncmp(str, "private", len) == 0)
		m_sessionPrivacy = SESSION_PRIVACY_PRIVATE;
}

__attribute__((noinline)) void SiSession::SetSessionMaxUserString(const char *str, SceSize len)
{
	paf::string s;
	s.assign(str, len);
	m_sessionMaxUser = static_cast<SceUInt32>(sce_paf_atoll(s.c_str()));
}

__attribute__((noinline)) void SiSession::SetSessionNameUtf8(const char *str)
{
	paf::string s(str != NULL ? str : "");
	m_sessionName = Utf8ToUtf16(s);
}

__attribute__((noinline)) void SiSession::SetSessionStatusUtf8(const char *str)
{
	paf::string s(str != NULL ? str : "");
	m_sessionStatus = Utf8ToUtf16(s);
}

__attribute__((noinline)) void SiSession::SetSessionCreateTimeMs(const char *str, SceSize len)
{
	paf::string s;
	s.assign(str, len);
	SceUInt64 ms = static_cast<SceUInt64>(sce_paf_atoll(s.c_str()));
	SceDateTime dt;
	sce_paf_memset(&dt, 0, sizeof(dt));
	sceRtcSetTime64_t(&dt, ms / 1000ULL);
	SceUInt32 us = static_cast<SceUInt32>((ms % 1000ULL) * 1000ULL);
	if (us <= 999999u)
		dt.microsecond = us;
	SceRtcTick tick;
	sceRtcGetTick(&dt, &tick);
	m_sessionCreateTick = tick.tick;
}

__attribute__((noinline)) void SiSession::SetNpTitleType(const char *str, SceSize len) { m_npTitleType.assign(str, len); }

__attribute__((noinline)) void SiSession::AddAvailablePlatform(const char *str, SceSize len)
{
	SceInt32 plat = ParsePlatformName(str, len);
	m_availablePlatforms.push_back(plat);
	m_platformMask |= static_cast<SceUInt32>(plat);
}

__attribute__((noinline)) void SiSession::SetSessionLockFlagString(const char *str, SceSize len)
{
	m_sessionLockFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

__attribute__((noinline)) void SiSession::SetNpTitleDetail(SiNpTitleDetail *detail)
{
	m_npTitleDetail = detail;
}

__attribute__((noinline)) void SiSession::AddMember(SiMember *member)
{
	m_members.push_back(IntrusivePtr<SiMember>(member));
}

SiInvitation::SiInvitation()
	: m_seenFlag(false),
	  m_usedFlag(false),
	  m_receivedDateTick(0),
	  m_updateDateTick(0),
	  m_invalidFlag(false),
	  m_expiredDateTick(0),
	  m_hasIndexIcon(false),
	  m_postType(0),
	  m_platformMask(0)
{
}

SiInvitation::~SiInvitation() {}

__attribute__((noinline)) void SiInvitation::SetInvitationId(const char *str, SceSize len) { m_invitationId.assign(str, len); }
__attribute__((noinline)) void SiInvitation::SetSeenFlagString(const char *str, SceSize len) { m_seenFlag = (sce_paf_strncmp(str, "true", len) == 0); }
__attribute__((noinline)) void SiInvitation::SetUsedFlagString(const char *str, SceSize len) { m_usedFlag = (sce_paf_strncmp(str, "true", len) == 0); }
__attribute__((noinline)) void SiInvitation::SetSessionId(const char *str, SceSize len) { m_sessionId.assign(str, len); }
__attribute__((noinline)) void SiInvitation::SetSubjectUtf8(const char *str) { paf::string s(str != NULL ? str : ""); m_subject = Utf8ToUtf16(s); }
__attribute__((noinline)) void SiInvitation::SetReceivedDateIso(const char *str, SceSize len) { paf::string iso; iso.assign(str, len); m_receivedDateTick = ParseIsoDateToTick(iso); }
__attribute__((noinline)) void SiInvitation::SetUpdateDateIso(const char *str, SceSize len) { paf::string iso; iso.assign(str, len); m_updateDateTick = ParseIsoDateToTick(iso); }
__attribute__((noinline)) void SiInvitation::SetInvalidFlagString(const char *str, SceSize len) { m_invalidFlag = (sce_paf_strncmp(str, "true", len) == 0); }
__attribute__((noinline)) void SiInvitation::SetMessageUtf8(const char *str) { paf::string s(str != NULL ? str : ""); m_message = Utf8ToUtf16(s); }

__attribute__((noinline)) void SiInvitation::AddAvailablePlatform(const char *str, SceSize len)
{
	SceInt32 plat = ParsePlatformName(str, len);
	m_availablePlatforms.push_back(plat);
	m_platformMask |= static_cast<SceUInt32>(plat);
}

__attribute__((noinline)) void SiInvitation::SetFromOnlineId(const char *str, SceSize len) { m_fromOnlineId.assign(str, len); }
__attribute__((noinline)) void SiInvitation::SetSession(SiSession *session) { m_session = session; }
__attribute__((noinline)) void SiInvitation::SetNpTitleDetail(SiNpTitleDetail *detail) { m_npTitleDetail = detail; }
__attribute__((noinline)) void SiInvitation::SetExpiredDateIso(const char *str, SceSize len) { paf::string iso; iso.assign(str, len); m_expiredDateTick = ParseIsoDateToTick(iso); }
__attribute__((noinline)) void SiInvitation::SetHasIndexIconString(const char *str, SceSize len) { m_hasIndexIcon = (sce_paf_strncmp(str, "true", len) == 0); }
__attribute__((noinline)) void SiInvitation::SetPostTypeString(const char *str, SceSize len) { (void)len; m_postType = sce_paf_atoi(str); }

/* --- Factory entrypoints --- */

SceInt32 CreateSiCore(ISiCore **outCore)
{
	if (outCore == NULL)
		return kErrInvalidArg;
	*outCore = new SceSiCoreImpl();
	return (*outCore != NULL) ? 0 : kErrOutOfMemory;
}

SceInt32 DestroySiCore(ISiCore **core)
{
	if (core != NULL && *core != NULL) {
		delete *core;
		*core = NULL;
	}
	return 0;
}

} /* namespace si_core */
