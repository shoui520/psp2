/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdRequestBase, one WebAPI request of the core's queue.
 */
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "gcd_core_impl.h"

extern "C" {
int sceNpWebApiSendRequest(SceInt64 requestId, const void *pData, SceSize dataSize);
int sceNpWebApiGetHttpStatusCode(SceInt64 requestId, int *pStatus);
}

namespace gcd_core {

void GcdRequestBase::CloseRequest()
{
	if (m_webReqId >= 0) {
		sceNpWebApiDeleteRequest(m_webReqId);
		m_webReqId = -1;
	}
}

GcdRequestBase::~GcdRequestBase()
{
	CloseRequest();
	m_sendSizeLock.Destroy();
}

SceInt32 GcdRequestBase::Abort()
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

void GcdRequestBase::SetFlags(SceUInt32 flags)
{
	m_flags = flags;
}

SceInt32 GcdRequestBase::SendBody()
{
	return Write(NULL, 0);
}

SceInt32 GcdRequestBase::ReceiveBody()
{
	return 0;
}

SceInt32 GcdRequestBase::CreateWebRequest(SceInt32 libCtxId, SceGcdCoreImpl *core)
{
	m_core = core;
	SceInt64 requestId = 0;
	SceNpWebApiContentParameter content;
	sce_paf_memset(&content, 0, sizeof(content));
	content.contentLength = GetContentLength();
	content.pContentType = GetContentType();

	SceInt32 ret = m_core->CreateRequest(libCtxId, "gameCustomData", GetPath(), GetMethod(),
					     &content, NULL, &requestId);
	if (ret < 0)
		return ret;
	m_webReqId = requestId;
	return 0;
}

SceInt32 GcdRequestBase::GetHttpStatus(int *outStatus)
{
	return sceNpWebApiGetHttpStatusCode(m_webReqId, outStatus);
}

SceInt32 GcdRequestBase::GetContentLengthHeader(SceSize *outLen)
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
				*outLen = sce_paf_atoi(buf);
			sce_paf_free(buf);
		}
	}
	return ret;
}

SceInt32 GcdRequestBase::GetContentTypeHeader(paf::string &outType)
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

SceInt32 GcdRequestBase::Read(void *buf, SceSize size)
{
	return sceNpWebApiReadData(m_webReqId, buf, size);
}

void GcdRequestBase::DispatchEvent(const GcdCallbackEvent &ev)
{
	m_core->InvokeCallback(ev);
}

void GcdRequestBase::InitEvent(GcdCallbackEvent *ev)
{
	sce_paf_memset(ev, 0, sizeof(*ev));
	ev->kind = GetKind();
	ev->reqId = GetReqId();
}

SceInt32 GcdRequestBase::Write(const void *buf, SceSize size)
{
	SceInt32 ret = sceNpWebApiSendRequest(m_webReqId, buf, size);
	if (ret >= 0 && (m_flags & GCD_REQ_FLAG_PROGRESS) != 0) {
		ScopedLock lock(&m_sendSizeLock);
		GcdCallbackEvent ev;
		InitEvent(&ev);
		m_sentBytes += size;
		ev.result = kErrStreamItem;
		ev.progress = static_cast<SceUInt32>(static_cast<float>(m_sentBytes) /
						     static_cast<float>(GetContentLength()) * 97.0f) + 2;
		DispatchEvent(ev);
	}
	return ret;
}

paf::common::SharedPtr<paf::File> GcdRequestBase::CreateStreamFile()
{
	return paf::common::SharedPtr<paf::File>(new GcdWebApiFile(this));
}

void GcdRequestBase::SetPathFmt(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int length = sce_paf_vsnprintf(NULL, 0, fmt, ap);
	char path[length + 1];
	sce_paf_vsnprintf(path, length + 1, fmt, ap);
	va_end(ap);
	m_path = path;
}

SceInt32 GcdRequestBase::ReceiveToDataSource(const DataSource *dest)
{
	SceInt32 result = 0;
	SceSize received = 0;

	if (dest->ptr != NULL) {
		switch (dest->type) {
		case DATA_SOURCE_MEMORY: {
			SceInt32 ret = Read(const_cast<void *>(dest->ptr), dest->size);
			if (ret >= 0)
				received = ret;
			else
				result = ret;
			break;
		}
		case DATA_SOURCE_FILE: {
			msg_api::FileStream file;
			char buf[0x2000];
			if (!file.Open(static_cast<const char *>(dest->ptr),
				       msg_api::FileStream::OPEN_WRITE_NEW))
				return kErrIoFailed;
			for (;;) {
				SceInt32 size = Read(buf, sizeof(buf));
				if (size == 0)
					break;
				if (file.Write(buf, size) < 0)
					return kErrIoFailed;
			}
			break;
		}
		default:
			return kErrInvalidArg;
		}
	} else {
		result = kErrInvalidArg;
	}

	GcdCallbackEvent ev;
	InitEvent(&ev);
	ev.result = result;
	ev.argA = const_cast<DataSource *>(dest);
	ev.textLength = received;
	DispatchEvent(ev);
	return result;
}

GcdRequestBase::GcdRequestBase()
	: m_aborted(false)
	, m_reqId(reinterpret_cast<uintptr_t>(this) & 0x7FFFFFFF)
	, m_webReqId(-1)
	, m_flags(0)
	, m_sentBytes(0)
{
	m_sendSizeLock.Create("SceGcdCoreSendSizeLock");
}

} /* namespace gcd_core */
