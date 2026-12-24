/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * SceGcdCoreImpl, the game custom data WebAPI client: a thread that runs the
 * queued requests and reports them and the push events to its callback.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <np/np_error.h>
#include "gcd_core_impl.h"

extern "C" {
int sceNpWebApiGetErrorCode(int statusCode, const void *body, SceSize bodySize);
int sceNpWebApiCheckCallback(void);
int SceNpManager_E45E4003(char *outOnlineId);
}

namespace gcd_core {

SceGcdCoreImpl::SceGcdCoreImpl(SceInt32 priority, SceSize stackSize)
	: paf::thread::Thread(priority, stackSize, "SceGcdCoreImpl", NULL)
	, m_libCtxId(0)
	, m_callback(DefaultCallback)
	, m_userData(NULL)
	, m_ops()
{
	m_queueSema.Create("SceGcdCoreImpl", 0, 0x7FFFFFFF);
	m_queueMutex.Create("SceGcdCoreImpl");
}

SceGcdCoreImpl::~SceGcdCoreImpl()
{
}

SceInt32 SceGcdCoreImpl::Initialize(SceInt32 libCtxId, const GcdWebApiOps *ops, GcdCoreCallback cb,
				   void *userData)
{
	m_libCtxId = libCtxId;
	if (cb != NULL)
		m_callback = cb;
	m_userData = userData;
	if (ops == NULL)
		return kErrInvalidArg;
	m_ops = *ops;

	char onlineId[328];
	SceInt32 ret = SceNpManager_E45E4003(onlineId);
	if (ret < 0)
		return ret;
	m_onlineId.assign(onlineId, sce_paf_strlen(onlineId));
	if (m_onlineId.size() == 0)
		return SCE_NP_MANAGER_ERROR_NOT_SIGNIN;
	Start();
	return 0;
}

SceInt32 SceGcdCoreImpl::Terminate()
{
	Cancel();
	m_queueSema.Signal();
	Join();
	return 0;
}

void SceGcdCoreImpl::AbortRequest(SceInt32 reqId)
{
	ScopedLock lock(&m_queueMutex);
	for (paf::list<IntrusivePtr<GcdRequestBase> >::iterator it = m_queue.begin(); it != m_queue.end();
	     ++it) {
		if ((*it)->GetReqId() == reqId) {
			(*it)->Abort();
			break;
		}
	}
}

SceInt32 SceGcdCoreImpl::EnqueueRequest(const IntrusivePtr<GcdRequestBase> &req, SceUInt32 flags)
{
	if (req.Get() == NULL)
		return kErrOutOfMemory;
	req->SetFlags(req->GetFlags() | flags);
	SceInt32 ret = req->Prepare();
	if (ret < 0)
		return ret;
	ret = req->CreateWebRequest(m_libCtxId, this);
	if (ret < 0)
		return ret;
	ScopedLock lock(&m_queueMutex);
	m_queue.push_back(req);
	m_queueSema.Signal();
	return req->GetReqId();
}

SceInt32 SceGcdCoreImpl::RequestList(SceInt32 limit, SceInt32 offset, SceUInt32 fieldsMask)
{
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new ListRequest(m_onlineId.c_str(), limit, offset, fieldsMask)), 0);
}

static SceSize GetDataSourceSize(const DataSource *src)
{
	if (src == NULL)
		return 0;
	switch (src->type) {
	case DATA_SOURCE_MEMORY:
		return src->size;
	case DATA_SOURCE_FILE: {
		SceSize size = 0;
		msg_api::FileExists(paf::string(static_cast<const char *>(src->ptr)), &size);
		return size;
	}
	default:
		return 0;
	}
}

static bool IsValidDataSource(const DataSource *src)
{
	if (src == NULL)
		return false;
	switch (src->type) {
	case DATA_SOURCE_MEMORY:
		return src->ptr != NULL && src->size != 0;
	case DATA_SOURCE_FILE: {
		SceSize size = 0;
		return msg_api::FileExists(paf::string(static_cast<const char *>(src->ptr)), &size) &&
		       size != 0;
	}
	default:
		return false;
	}
}

SceInt32 SceGcdCoreImpl::RequestSend(const IGcdSendParam *param, bool forward)
{
	if (param == NULL || !IsValidDataSource(param->GetDataSource()) ||
	    !IsValidDataSource(param->GetThumbnailSource()))
		return kErrInvalidArg;
	if (GetDataSourceSize(param->GetDataSource()) > 0x100000 ||
	    GetDataSourceSize(param->GetThumbnailSource()) > 0x28000)
		return kErrTooLarge;
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new SendRequest(m_onlineId, param, forward)), GCD_REQ_FLAG_PROGRESS);
}

SceInt32 SceGcdCoreImpl::RequestDetail(const char *itemId, SceUInt32 fieldsMask)
{
	if (itemId == NULL || sce_paf_strlen(itemId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new DetailRequest(m_onlineId.c_str(), itemId, fieldsMask)), 0);
}

SceInt32 SceGcdCoreImpl::RequestGameData(const char *itemId, const DataSource *dest)
{
	if (itemId == NULL || sce_paf_strlen(itemId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/users/%s/gameCustomData/items/%s/gameData",
					      m_onlineId.c_str(), itemId).c_str(),
			GCD_REQ_GAME_DATA, dest)),
		0);
}

SceInt32 SceGcdCoreImpl::RequestThumbnail(const char *itemId, const DataSource *dest)
{
	if (itemId == NULL || sce_paf_strlen(itemId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/users/%s/gameCustomData/items/%s/thumbnailImage",
					      m_onlineId.c_str(), itemId).c_str(),
			GCD_REQ_THUMBNAIL, dest)),
		0);
}

SceInt32 SceGcdCoreImpl::RequestIndexIcon(const char *itemId, const DataSource *dest)
{
	if (itemId == NULL || sce_paf_strlen(itemId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/users/%s/gameCustomData/items/%s/indexIcon",
					      m_onlineId.c_str(), itemId).c_str(),
			GCD_REQ_INDEX_ICON, dest)),
		0);
}

SceInt32 SceGcdCoreImpl::RequestUpdateFlag(const char *itemId, SceInt32 flagKind)
{
	if (itemId == NULL || sce_paf_strlen(itemId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new UpdateFlagRequest(m_onlineId.c_str(), itemId, flagKind)), 0);
}

SceInt32 SceGcdCoreImpl::RequestDelete(const char *itemId)
{
	if (itemId == NULL || sce_paf_strlen(itemId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<GcdRequestBase>(new DeleteRequest(m_onlineId.c_str(), itemId)), 0);
}

SceInt32 SceGcdCoreImpl::CreateRequest(int libCtxId, const char *apiGroup, const char *path,
				      SceNpWebApiHttpMethod method,
				      const SceNpWebApiContentParameter *content, const void *extraData,
				      SceInt64 *outReqId)
{
	if (m_ops.createRequest == NULL)
		return kErrInvalidArg;
	return m_ops.createRequest(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

void SceGcdCoreImpl::InvokeCallback(const GcdCallbackEvent &ev)
{
	m_callback(&ev, m_userData);
}

SceInt32 SceGcdCoreImpl::ExecuteRequest(GcdRequestBase *req)
{
	SceInt32 ret = req->SendBody();
	if (ret >= 0) {
		int status = 0;
		ret = req->GetHttpStatus(&status);
		if (ret >= 0) {
			switch (status) {
			case 200:
				if ((req->GetFlags() & GCD_REQ_FLAG_STREAM) == 0) {
					ret = req->ReceiveBody();
					if (ret >= 0)
						ret = 0;
				} else {
					GcdCallbackEvent ev;
					req->InitEvent(&ev);
					paf::common::SharedPtr<paf::File> file = req->CreateStreamFile();
					ev.argB = &file;
					ev.imageType = 0;
					paf::string contentType;
					if (req->GetContentTypeHeader(contentType) == 0) {
						if (contentType == "image/jpeg")
							ev.imageType = 1;
						else if (contentType == "image/png")
							ev.imageType = 2;
						else if (contentType == "application/json")
							ev.imageType = 3;
					}
					InvokeCallback(ev);
				}
				break;
			case 204: {
				GcdCallbackEvent ev;
				req->InitEvent(&ev);
				InvokeCallback(ev);
				ret = 0;
				break;
			}
			default: {
				GcdCallbackEvent ev;
				req->InitEvent(&ev);
				char body[0x1000] = "";
				sce_paf_memset(body, 0, sizeof(body));
				ret = sceNpWebApiGetErrorCode(status, body, req->Read(body, sizeof(body)));
				ev.result = ret;
				InvokeCallback(ev);
				break;
			}
			}
		} else {
			GcdCallbackEvent ev;
			req->InitEvent(&ev);
			ev.result = ret;
			InvokeCallback(ev);
		}
	} else {
		GcdCallbackEvent ev;
		req->InitEvent(&ev);
		ev.result = ret;
		InvokeCallback(ev);
	}
	return ret;
}

void SceGcdCoreImpl::EntryFunction()
{
	char dataType[65] = "np:service:gameCustomData";
	bool hasPush = false;
	SceInt32 handleId = kErrInvalidArg;
	SceInt32 filterId = kErrInvalidArg;
	SceInt32 cbId = kErrInvalidArg;

	if (m_ops.createHandle != NULL) {
		handleId = m_ops.createHandle(m_libCtxId);
		if (handleId >= 0 && m_ops.createPushFilter != NULL) {
			filterId = m_ops.createPushFilter(m_libCtxId, handleId, "gameCustomData", 0, dataType,
							  1);
			if (filterId >= 0 && m_ops.registerPushCb != NULL) {
				cbId = m_ops.registerPushCb(m_libCtxId, filterId,
							    reinterpret_cast<void *>(OnPush), this);
				hasPush = cbId >= 0;
			}
		}
	}

	for (;;) {
		SceUInt timeout = 16000;
		if (m_queueSema.Wait(hasPush ? &timeout : NULL) != 0) {
			sceNpWebApiCheckCallback();
			continue;
		}
		if (IsCanceled())
			break;

		IntrusivePtr<GcdRequestBase> req;
		{
			ScopedLock lock(&m_queueMutex);
			if (m_queue.size() == 0)
				continue;
			req = m_queue.front();
		}
		if (req.Get() != NULL)
			ExecuteRequest(req.Get());
		{
			ScopedLock lock(&m_queueMutex);
			m_queue.pop_front();
		}
	}

	if (m_ops.unregisterPushCb != NULL && cbId >= 0)
		m_ops.unregisterPushCb(m_libCtxId, cbId);
	if (m_ops.deletePushFilter != NULL && filterId >= 0)
		m_ops.deletePushFilter(m_libCtxId, filterId);
	if (m_ops.deleteHandle != NULL && handleId >= 0)
		m_ops.deleteHandle(m_libCtxId, handleId);
}

void SceGcdCoreImpl::OnPush(SceInt32 userCtxId, SceInt32 cbId, const char *serviceName,
			    const PushUserInfo *fromUser, const PushUserInfo *toUser,
			    const char *dataType, const char *body, SceSize bodyLen, void *userArg)
{
	(void)userCtxId;
	(void)cbId;
	(void)serviceName;
	(void)body;
	(void)bodyLen;
	SceGcdCoreImpl *self = static_cast<SceGcdCoreImpl *>(userArg);
	if (self != NULL) {
		GcdCallbackEvent ev;
		sce_paf_memset(&ev, 0, sizeof(ev));
		if (sce_paf_strncmp(dataType, "np:service:gameCustomData",
				    sce_paf_strlen("np:service:gameCustomData")) == 0) {
			ev.kind = GCD_REQ_PUSH;
			GcdPushEvent push(dataType, fromUser, toUser);
			ev.argA = &push;
			self->InvokeCallback(ev);
		}
	}
}

void SceGcdCoreImpl::DefaultCallback(const GcdCallbackEvent *, void *)
{
}

SceInt32 CreateGcdCore(IGcdCore **outCore, SceInt32 threadPrio, SceSize stackSize)
{
	*outCore = new SceGcdCoreImpl(threadPrio, stackSize);
	return 0;
}

SceInt32 DestroyGcdCore(IGcdCore **core)
{
	delete *core;
	*core = NULL;
	return 0;
}

} /* namespace gcd_core */
