/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SceSiCoreImpl, the session invitation WebAPI client: a thread that runs the
 * queued requests and reports them and the push events to its callback.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <np/np_error.h>
#include "si_core_impl.h"

extern "C" {
int sceNpWebApiGetErrorCode(int statusCode, const void *body, SceSize bodySize);
int sceNpWebApiCheckCallback(void);
int SceNpManager_E45E4003(char *outOnlineId);
}

namespace si_core {

SceSiCoreImpl::SceSiCoreImpl()
	: paf::thread::Thread(0x10000100, 0x8000, "SceSiCoreImpl", NULL)
	, m_libCtxId(0)
	, m_callback(DefaultCallback)
	, m_userData(NULL)
	, m_ops()
{
	m_queueSema.Create("SceSiCoreImpl", 0, 0x7FFFFFFF);
	m_queueMutex.Create("SceSiCoreImpl");
}

SceSiCoreImpl::~SceSiCoreImpl()
{
}

SceInt32 SceSiCoreImpl::Initialize(SceInt32 libCtxId, const SiWebApiOps *ops, SiCoreCallback cb,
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

SceInt32 SceSiCoreImpl::Terminate()
{
	Cancel();
	m_queueSema.Signal();
	Join();
	return 0;
}

void SceSiCoreImpl::AbortRequest(SceInt32 reqId)
{
	ScopedLock lock(&m_queueMutex);
	for (paf::list<IntrusivePtr<SiRequestBase> >::iterator it = m_queue.begin(); it != m_queue.end();
	     ++it) {
		if ((*it)->GetReqId() == reqId) {
			(*it)->Abort();
			break;
		}
	}
}

SceInt32 SceSiCoreImpl::EnqueueRequest(const IntrusivePtr<SiRequestBase> &req, SceUInt32 flags)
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

SceInt32 SceSiCoreImpl::RequestCreateSession(const ISiCreateSessionParam *param)
{
	if (param == NULL || !IsValidDataSource(param->GetSessionImage()) ||
	    !IsValidDataSource(param->GetSessionData()))
		return kErrInvalidArg;
	if (GetDataSourceSize(param->GetSessionImage()) > 0xA000000 ||
	    GetDataSourceSize(param->GetSessionData()) > 0x100000 ||
	    GetDataSourceSize(param->GetChangeableSessionData()) > 0x400)
		return kErrTooLarge;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new CreateSessionRequest(param)),
			      SI_REQ_FLAG_PROGRESS);
}

SceInt32 SceSiCoreImpl::RequestUpdateSession(const char *sessionId, const ISiUpdateSessionParam *param)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || param == NULL)
		return kErrInvalidArg;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new UpdateSessionRequest(sessionId, param)), 0);
}

SceInt32 SceSiCoreImpl::RequestDeleteSession(const char *sessionId)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new DeleteSessionRequest(sessionId)), 0);
}

SceInt32 SceSiCoreImpl::RequestJoinSession(const char *sessionId)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new JoinSessionRequest(sessionId)), 0);
}

SceInt32 SceSiCoreImpl::RequestLeaveSession(const char *sessionId, const char *onlineId)
{
	(void)onlineId;
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new LeaveSessionRequest(sessionId, m_onlineId.c_str())), 0);
}

SceInt32 SceSiCoreImpl::RequestSessionList(SceUInt32 fieldsMask)
{
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new SessionListRequest(m_onlineId.c_str(), fieldsMask)), 0);
}

SceInt32 SceSiCoreImpl::RequestSessionInfo(const char *sessionId, SceUInt32 fieldsMask)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new SessionInfoRequest(sessionId, fieldsMask)),
			      0);
}

SceInt32 SceSiCoreImpl::RequestSessionData(const char *sessionId, const DataSource *dest)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/sessions/%s/sessionData", sessionId).c_str(),
			SI_REQ_SESSION_DATA, dest)),
		0);
}

SceInt32 SceSiCoreImpl::RequestSessionImage(const char *sessionId, const DataSource *dest)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/sessions/%s/sessionImage", sessionId).c_str(),
			SI_REQ_SESSION_IMAGE, dest)),
		0);
}

SceInt32 SceSiCoreImpl::RequestChangeableSessionData(const char *sessionId, const DataSource *dest)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/sessions/%s/changeableSessionData", sessionId).c_str(),
			SI_REQ_CHANGEABLE_DATA, dest)),
		0);
}

SceInt32 SceSiCoreImpl::RequestUploadSessionImage(const char *sessionId, const DataSource *src)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || !IsValidDataSource(src))
		return kErrInvalidArg;
	if (GetDataSourceSize(src) > 0xA000000)
		return kErrTooLarge;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new BinaryUploadRequest(
			msg_api::FormatString("/v1/sessions/%s/sessionImage", sessionId).c_str(),
			SI_REQ_UPLOAD_SESSION_IMAGE, src, "image/jpeg")),
		0);
}

SceInt32 SceSiCoreImpl::RequestUploadChangeableSessionData(const char *sessionId, const DataSource *src)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || src == NULL || !IsValidDataSource(src))
		return kErrInvalidArg;
	if (GetDataSourceSize(src) > 0x400)
		return kErrTooLarge;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new BinaryUploadRequest(
			msg_api::FormatString("/v1/sessions/%s/changeableSessionData", sessionId).c_str(),
			SI_REQ_UPLOAD_CHANGEABLE, src, "application/octet-stream")),
		0);
}

SceInt32 SceSiCoreImpl::RequestSendInvitation(const char *sessionId, const ISiSendInvitationParam *param,
					      bool forward)
{
	if (sessionId == NULL || sce_paf_strlen(sessionId) == 0 || param == NULL)
		return kErrInvalidArg;
	if (GetDataSourceSize(param->GetInvitationData()) > 0x100000)
		return kErrTooLarge;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new SendInvitationRequest(m_onlineId, sessionId,
										     param, forward)),
			      SI_REQ_FLAG_PROGRESS);
}

SceInt32 SceSiCoreImpl::RequestUpdateInvitationFlag(const char *invitationId, SceUInt32 flagMask)
{
	if (invitationId == NULL || sce_paf_strlen(invitationId) == 0 || flagMask == 0)
		return kErrInvalidArg;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new UpdateInvitationFlagRequest(
				      m_onlineId.c_str(), invitationId, flagMask)),
			      0);
}

SceInt32 SceSiCoreImpl::RequestDeleteInvitation(const char *invitationId)
{
	if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(
				      new DeleteInvitationRequest(m_onlineId.c_str(), invitationId)),
			      0);
}

SceInt32 SceSiCoreImpl::RequestLastInvitationId()
{
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new LastInvitationIdRequest(m_onlineId.c_str())), 0);
}

SceInt32 SceSiCoreImpl::RequestInvitationList(SceUInt32 fieldsMask, SceUInt64 sinceUpdateTick,
					      SceInt32 seenFilter)
{
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new InvitationListRequest(
				      m_onlineId.c_str(), fieldsMask, sinceUpdateTick, seenFilter)),
			      0);
}

SceInt32 SceSiCoreImpl::RequestInvitationDetail(const char *invitationId, SceUInt32 fieldsMask)
{
	if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(IntrusivePtr<SiRequestBase>(new InvitationDetailRequest(
				      m_onlineId.c_str(), invitationId, fieldsMask)),
			      0);
}

SceInt32 SceSiCoreImpl::RequestInvitationData(const char *invitationId, const DataSource *dest)
{
	if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/users/%s/invitations/%s/invitationData", m_onlineId.c_str(), invitationId).c_str(),
			SI_REQ_INVITATION_DATA, dest)),
		0);
}

SceInt32 SceSiCoreImpl::RequestIndexIcon(const char *invitationId, const DataSource *dest)
{
	if (invitationId == NULL || sce_paf_strlen(invitationId) == 0)
		return kErrInvalidArg;
	return EnqueueRequest(
		IntrusivePtr<SiRequestBase>(new BinaryDownloadRequest(
			msg_api::FormatString("/v1/users/%s/invitations/%s/indexIcon", m_onlineId.c_str(), invitationId).c_str(),
			SI_REQ_INDEX_ICON, dest)),
		0);
}

SceInt32 SceSiCoreImpl::CreateRequest(int libCtxId, const char *apiGroup, const char *path,
				      SceNpWebApiHttpMethod method,
				      const SceNpWebApiContentParameter *content, const void *extraData,
				      SceInt64 *outReqId)
{
	if (m_ops.createRequest == NULL)
		return kErrInvalidArg;
	return m_ops.createRequest(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

void SceSiCoreImpl::InvokeCallback(const SiCallbackEvent &ev)
{
	m_callback(&ev, m_userData);
}

SceInt32 SceSiCoreImpl::ExecuteRequest(SiRequestBase *req)
{
	SceInt32 ret = req->SendBody();
	if (ret >= 0) {
		int status = 0;
		ret = req->GetHttpStatus(&status);
		if (ret >= 0) {
			switch (status) {
			case 200:
				if ((req->GetFlags() & SI_REQ_FLAG_STREAM) == 0) {
					ret = req->ReceiveBody();
					if (ret >= 0)
						ret = 0;
				} else {
					SiCallbackEvent ev;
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
				SiCallbackEvent ev;
				req->InitEvent(&ev);
				InvokeCallback(ev);
				ret = 0;
				break;
			}
			default: {
				SiCallbackEvent ev;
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
			SiCallbackEvent ev;
			req->InitEvent(&ev);
			ev.result = ret;
			InvokeCallback(ev);
		}
	} else {
		SiCallbackEvent ev;
		req->InitEvent(&ev);
		ev.result = ret;
		InvokeCallback(ev);
	}
	return ret;
}

void SceSiCoreImpl::EntryFunction()
{
	char dataTypes[4][65] = {
		"np:service:invitation",
		"np:service:session:game",
		"np:service:session:join",
		"np:service:session:remove",
	};
	SceInt32 handleId = kErrInvalidArg;
	SceInt32 filterId = kErrInvalidArg;
	SceInt32 cbId = kErrInvalidArg;

	if (m_ops.createHandle != NULL) {
		handleId = m_ops.createHandle(m_libCtxId);
		if (handleId >= 0 && m_ops.createPushFilter != NULL) {
			filterId = m_ops.createPushFilter(m_libCtxId, handleId, NULL, 0, dataTypes, 4);
			if (filterId >= 0 && m_ops.registerPushCb != NULL) {
				cbId = m_ops.registerPushCb(m_libCtxId, filterId,
							    reinterpret_cast<void *>(OnPush), this);
			}
		}
	}

	for (;;) {
		SceUInt timeout = 16000;
		if (m_queueSema.Wait(&timeout) != 0) {
			sceNpWebApiCheckCallback();
			continue;
		}
		if (IsCanceled())
			break;

		IntrusivePtr<SiRequestBase> req;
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

void SceSiCoreImpl::OnPushEvent(SceInt32 userCtxId, SceInt32 cbId, const char *serviceName,
				const PushUserInfo *fromUser, const PushUserInfo *toUser,
				const char *dataType, const char *body, SceSize bodyLen)
{
	(void)userCtxId;
	(void)cbId;
	(void)serviceName;
	SiCallbackEvent ev;
	sce_paf_memset(&ev, 0, sizeof(ev));
	if (sce_paf_strncmp(dataType, "np:service:session", sce_paf_strlen("np:service:session")) == 0) {
		ev.kind = SI_REQ_SESSION_PUSH;
		SiPushEvent push(dataType, fromUser, toUser, body, bodyLen);
		ev.argA = &push;
		InvokeCallback(ev);
	} else if (sce_paf_strcmp(dataType, "np:service:invitation") == 0) {
		ev.kind = SI_REQ_PUSH;
		SiInvitationPushEvent push(fromUser, toUser);
		ev.argA = &push;
		InvokeCallback(ev);
	}
}

void SceSiCoreImpl::OnPush(SceInt32 userCtxId, SceInt32 cbId, const char *serviceName,
			   const PushUserInfo *fromUser, const PushUserInfo *toUser,
			   const char *dataType, const char *body, SceSize bodyLen, void *userArg)
{
	if (userArg != NULL)
		static_cast<SceSiCoreImpl *>(userArg)->OnPushEvent(userCtxId, cbId, serviceName, fromUser,
								   toUser, dataType, body, bodyLen);
}

void SceSiCoreImpl::DefaultCallback(const SiCallbackEvent *, void *)
{
}

SceInt32 CreateSiCore(ISiCore **outCore)
{
	*outCore = new SceSiCoreImpl();
	return 0;
}

SceInt32 DestroySiCore(ISiCore **core)
{
	delete *core;
	*core = NULL;
	return 0;
}

} /* namespace si_core */
