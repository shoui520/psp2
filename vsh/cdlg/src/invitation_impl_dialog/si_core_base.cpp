/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Out-of-line implementations for StreamingJsonParser, SiRequestBase, and
 * SiWebApiFile.
 */
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "si_core_base.h"

extern "C" {
int sceNpWebApiSendRequest(SceInt64 requestId, const void *pData, SceSize dataSize);
int sceNpWebApiGetHttpStatusCode(SceInt64 requestId, int *pStatus);
}

namespace si_core {

/* --- StreamingJsonParser --- */

StreamingJsonParser::~StreamingJsonParser()
{
}

void StreamingJsonParser::EmitSimple(SceInt32 kind, void *ctx)
{
	JsonToken tok;
	tok.kind = kind;
	tok.data = NULL;
	tok.length = 0;
	OnJsonToken(&tok, ctx);
}

void StreamingJsonParser::EmitAccum(SceInt32 kind, void *ctx)
{
	JsonToken tok;
	tok.kind = kind;
	tok.data = m_accum.c_str();
	tok.length = m_accum.size();
	OnJsonToken(&tok, ctx);
	m_accum.clear();
}

void StreamingJsonParser::Feed(const char *buf, SceSize len, void *ctx)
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

/* --- SiRequestBase --- */

SiRequestBase::SiRequestBase()
	: m_aborted(false),
	  m_reqId(static_cast<SceInt32>(reinterpret_cast<uintptr_t>(this) & 0x7FFFFFFFu)),
	  m_webReqId(-1),
	  m_core(NULL),
	  m_flags(0),
	  m_sentBytes(0)
{
	m_sendSizeLock.Create("SceSessionInvitationCoreSendSizeLock");
}

__attribute__((noinline)) SiRequestBase::~SiRequestBase()
{
	CloseRequest();
	m_sendSizeLock.Destroy();
}

SceInt32 SiRequestBase::Read(void *buf, SceSize size)
{
	return sceNpWebApiReadData(m_webReqId, buf, size);
}

SceInt32 SiRequestBase::Write(const void *buf, SceSize size)
{
	SceInt32 ret = sceNpWebApiSendRequest(m_webReqId, buf, size);
	if (ret >= 0 && (m_flags & 1u) != 0) {
		ScopedLock lock(&m_sendSizeLock);
		SiCallbackEvent ev;
		sce_paf_memset(&ev, 0, sizeof(ev));
		ev.kind = GetKind();
		ev.reqId = GetReqId();
		m_sentBytes += size;
		ev.result = kErrStreamItem;
		SceUInt32 progress = static_cast<SceUInt32>(
			(static_cast<float>(m_sentBytes) /
			 static_cast<float>(GetContentLength())) * 97.0f) + 2u;
		ev.argA = reinterpret_cast<void *>(static_cast<uintptr_t>(progress));
		SiCoreInvokeCallback(m_core, ev);
	}
	return ret;
}

__attribute__((noinline)) void SiRequestBase::CloseRequest()
{
	if (m_webReqId >= 0) {
		sceNpWebApiDeleteRequest(m_webReqId);
		m_webReqId = -1;
	}
}

SceInt32 SiRequestBase::Abort()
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

SceInt32 SiRequestBase::CreateWebRequest(SceInt32 libCtxId, void *core)
{
	m_core = core;
	SceNpWebApiContentParameter contentParam;
	sce_paf_memset(&contentParam, 0, sizeof(contentParam));
	contentParam.contentLength = GetContentLength();
	contentParam.pContentType = GetContentType();

	SceInt64 reqId = -1;
	SceInt32 ret = SiCoreCreateRequestViaOps(
		m_core, libCtxId, "sessionInvitation", GetPath(), GetMethod(),
		&contentParam, NULL, &reqId);
	if (ret >= 0) {
		m_webReqId = reqId;
		return 0;
	}
	return ret;
}

SceInt32 SiRequestBase::GetHttpStatus(int *outStatus)
{
	return sceNpWebApiGetHttpStatusCode(m_webReqId, outStatus);
}

__attribute__((noinline)) SceInt32 SiRequestBase::GetContentLengthHeader(SceSize *outLen)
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

SceInt32 SiRequestBase::GetContentTypeHeader(paf::string &outType)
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

void SiRequestBase::InitEvent(SiCallbackEvent *dst)
{
	sce_paf_memset(dst, 0, sizeof(*dst));
	dst->kind = GetKind();
	dst->reqId = GetReqId();
}

void SiRequestBase::SetPathFmt(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int needed = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);

	char stackBuf[512];
	char *buf = stackBuf;
	SceSize bufSize = static_cast<SceSize>(needed) + 1;
	if (bufSize > sizeof(stackBuf))
		buf = static_cast<char *>(CoreAlloc(bufSize));

	if (buf != NULL) {
		va_start(ap, fmt);
		sce_paf_vsnprintf(buf, bufSize, fmt, ap);
		va_end(ap);
		SceSize len = sce_paf_strlen(buf);
		m_path.assign(buf, len);
		if (buf != stackBuf)
			CoreFree(buf);
	}
}

__attribute__((noinline)) paf::common::SharedPtr<paf::File> SiRequestBase::CreateStreamFile()
{
	SiWebApiFile *file = new SiWebApiFile(this);
	return paf::common::SharedPtr<paf::File>(file);
}

SceInt32 SiRequestBase::SaveBinaryToDest(const DataSource *dest)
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

	paf::common::SharedPtr<paf::File> streamFile = CreateStreamFile();
	SiCallbackEvent ev;
	InitEvent(&ev);
	ev.result = 0;
	ev.argA = &streamFile;
	DispatchEvent(ev);
	return 0;
}

void SiRequestBase::DispatchEvent(const SiCallbackEvent &ev)
{
	SiCoreInvokeCallback(m_core, ev);
}

/* --- SiWebApiFile --- */

SiWebApiFile::SiWebApiFile(SiRequestBase *req)
	: m_opened(false),
	  m_totalSize(0),
	  m_pos(0),
	  m_req(req)
{
	if (m_req.Get() != NULL) {
		SceSize len = 0;
		if (m_req->GetContentLengthHeader(&len) >= 0)
			m_totalSize = len;
	}
}

int64_t SiWebApiFile::GetFileSize() const
{
	if (m_totalSize == 0)
		return static_cast<int64_t>(static_cast<int32_t>(0x80AF5051u));
	return static_cast<int64_t>(m_totalSize);
}

int32_t SiWebApiFile::Close()
{
	if (m_opened)
		m_req->CloseRequest();
	m_opened = false;
	return 0;
}

int32_t SiWebApiFile::Abort()
{
	if (m_req.Get() != NULL)
		m_req->Abort();
	return 0;
}

int32_t SiWebApiFile::Read(void *buf, size_t nbyte)
{
	if (!m_opened || m_req.Get() == NULL)
		return static_cast<int32_t>(0x80AF5001u);
	SceInt32 rd = m_req->Read(buf, static_cast<SceSize>(nbyte));
	if (rd > 0)
		m_pos += static_cast<SceSize>(rd);
	return rd;
}

int64_t SiWebApiFile::Seek(int64_t offset, int32_t whence)
{
	SceInt32 off = static_cast<SceInt32>(offset);
	SceInt32 total = static_cast<SceInt32>(m_totalSize);
	if (whence == 0) {
		if (off < 0 || off >= total)
			m_pos = 0;
		else
			m_pos = static_cast<SceSize>(off);
	} else if (whence == 1) {
		SceInt32 next = static_cast<SceInt32>(m_pos) + off;
		if (next >= 0 && next < total)
			m_pos = static_cast<SceSize>(next);
	} else if (whence == 2) {
		SceInt32 next = total - 1 + off;
		if (next < 0 || next >= total)
			m_pos = static_cast<SceSize>(total - 1);
		else
			m_pos = static_cast<SceSize>(next);
	}
	return static_cast<int64_t>(static_cast<SceInt32>(m_pos));
}

} /* namespace si_core */
