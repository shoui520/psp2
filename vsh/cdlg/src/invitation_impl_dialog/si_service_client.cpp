/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SiServiceClient and SiSendParamWrapper (0x810209d4..0x81022524).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "si_common.h"

namespace si_dlg {

static SceUInt8 *s_webApiPool = NULL;

SiSendParamWrapper::SiSendParamWrapper()
{
	m_dataSource.type = si_core::DATA_SOURCE_MEMORY;
	m_dataSource.ptr = NULL;
	m_dataSource.size = 0;
}

SiServiceClient::SiServiceClient()
	: m_initialized(false),
	  m_coreCreated(false),
	  m_libCtxId(0),
	  m_core(NULL)
{
	s_webApiPool = new SceUInt8[0x4000];
}

SiServiceClient::~SiServiceClient()
{
	SceNpWebApi_66CEC1A6(m_libCtxId);
	delete[] s_webApiPool;
	s_webApiPool = NULL;
}

SceInt32 SiServiceClient::CreateCore()
{
	si_core::CreateSiCore(&m_core);
	if (m_core == NULL)
		return -1;
	m_coreCreated = true;
	return 0;
}

void SiServiceClient::DestroyCore()
{
	if (!m_coreCreated)
		return;
	if (m_core != NULL) {
		m_core->Terminate();
		si_core::DestroySiCore(&m_core);
	}
	SceNpWebApi_B280EA3D(m_libCtxId);
}

void SiServiceClient::AbortCurrent()
{
	SceInt32 reqId = m_reqMgr.GetActiveReqId();
	if (reqId > 0 && m_core != NULL)
		m_core->AbortRequest(reqId);
}

SceInt32 SiServiceClient::Initialize()
{
	m_libCtxId = SceNpWebApi_A11FBA1A(0x4000, s_webApiPool, "SceInvitationDialog");
	if (m_libCtxId < 0)
		return -1;
	if (SceNpWebApi_C42F1E67(m_libCtxId) < 0)
		return -1;

	si_core::SiWebApiOps ops;
	sce_paf_memset(&ops, 0, sizeof(ops));
	ops.createRequest = StaticCreateRequest;
	ops.createHandle = StaticCreateHandle;
	ops.deleteHandle = StaticDeleteHandle;

	SceInt32 ret = m_core->Initialize(m_libCtxId, &ops, StaticCoreCallback, this);
	if (ret >= 0) {
		m_initialized = true;
		return 0;
	}
	return ret;
}

SceInt32 SiServiceClient::SendInvitation()
{
	SendState copy = GetApp()->GetSendState();
	SiSendParamWrapper wrapper;
	wrapper.m_message = si_core::Utf16ToUtf8(copy.m_body);

	for (SceSize i = 0; i < copy.m_recipients.size(); ++i)
		wrapper.m_recipients.push_back(copy.m_recipients[i]->GetOnlineId());

	if (ValidateSendParam(&wrapper) != 0)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSendInvitation(copy.m_sessionId.c_str(), &wrapper, true);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();

	SceInt32 res = m_reqMgr.Wait(waiter);
	if (res == static_cast<SceInt32>(0x80552909u))
		return si_core::kErrCanceled;
	return res;
}

SceInt32 SiServiceClient::FetchInvitationList()
{
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;
	if (SceNpWebApi_B280EA3D(m_libCtxId) < 0)
		return -1;

	GetApp()->GetDataMgr()->SetAllStale(true);

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestInvitationList(9712, 0, 0);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchSessionInfo(const char *sessionId)
{
	if (sessionId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetSessionInfo(IntrusivePtr<SiSessionEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSessionInfo(sessionId, 16392);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchInvitationDetail(const char *invitationId)
{
	if (invitationId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetDetailItem(IntrusivePtr<SiInvitationEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestInvitationDetail(invitationId, 30734);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchIndexIcon(const char *invitationId)
{
	if (invitationId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetIndexIcon(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestIndexIcon(invitationId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchSessionImage(const char *sessionId)
{
	if (sessionId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetSessionImage(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSessionImage(sessionId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::UpdateInvitationFlag(const char *invitationId, SceUInt32 flagMask)
{
	if (invitationId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestUpdateInvitationFlag(invitationId, flagMask);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

void SiServiceClient::OnSessionImageCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result == 0 && ev->argB != NULL) {
		paf::common::SharedPtr<paf::File> fp =
			*static_cast<paf::common::SharedPtr<paf::File> *>(ev->argB);
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(fp, GetApp()->GetPlugin(), &err, NULL, 3);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleIdStr().c_str(), surf, paf::string("")));
		GetApp()->GetDataMgr()->SetSessionImage(icon);
	}
}

void SiServiceClient::OnIndexIconCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result == 0 && ev->argB != NULL) {
		paf::common::SharedPtr<paf::File> fp =
			*static_cast<paf::common::SharedPtr<paf::File> *>(ev->argB);
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(fp, GetApp()->GetPlugin(), &err, NULL, 2);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleIdStr().c_str(), surf, paf::string("")));
		GetApp()->GetDataMgr()->SetIndexIcon(icon);
	}
}

void SiServiceClient::OnSessionInfoCallback(const si_core::SiCallbackEvent *ev)
{
	si_core::SiSession *sess = static_cast<si_core::SiSession *>(ev->argA);
	if (sess != NULL) {
		IntrusivePtr<SiSessionEntry> entry(
			new SiSessionEntry(IntrusivePtr<si_core::SiSession>(sess)));
		GetApp()->GetDataMgr()->SetSessionInfo(entry);
	}
}

void SiServiceClient::OnDetailCallback(const si_core::SiCallbackEvent *ev)
{
	si_core::SiInvitation *inv = static_cast<si_core::SiInvitation *>(ev->argA);
	if (inv != NULL) {
		IntrusivePtr<si_core::SiInvitation> invPtr(inv);
		IntrusivePtr<SiInvitationEntry> entry(new SiInvitationEntry(invPtr));
		GetApp()->GetDataMgr()->SetDetailItem(entry);
		GetApp()->GetDataMgr()->AddOrUpdateListItem(invPtr);
	}
}

void SiServiceClient::OnListCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result == si_core::kErrStreamItem) {
		si_core::SiInvitation *inv = static_cast<si_core::SiInvitation *>(ev->argA);
		if (inv != NULL)
			GetApp()->GetDataMgr()->AddOrUpdateListItem(
				IntrusivePtr<si_core::SiInvitation>(inv));
	} else {
		SceNpWebApi_C42F1E67(m_libCtxId);
		GetApp()->GetDataMgr()->FinalizeListRefresh(ev->result == 0);
	}
}

__attribute__((noinline)) void SiServiceClient::OnSendProgressCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result == si_core::kErrStreamItem) {
		SceInt32 progress = static_cast<SceInt32>(
			reinterpret_cast<intptr_t>(ev->argA));
		GetApp()->GetEventMgr().PostSub(EV_SEND_PROGRESS, progress);
	}
}

void SiServiceClient::OnCoreCallback(const si_core::SiCallbackEvent *ev)
{
	switch (ev->kind) {
	case si_core::SI_REQ_SESSION_INFO:
		OnSessionInfoCallback(ev);
		break;
	case si_core::SI_REQ_SESSION_IMAGE:
		OnSessionImageCallback(ev);
		break;
	case si_core::SI_REQ_SEND_INVITATION:
		OnSendProgressCallback(ev);
		break;
	case si_core::SI_REQ_INVITATION_LIST:
		OnListCallback(ev);
		break;
	case si_core::SI_REQ_INVITATION_DETAIL:
		OnDetailCallback(ev);
		break;
	case si_core::SI_REQ_INDEX_ICON:
		OnIndexIconCallback(ev);
		break;
	case si_core::SI_REQ_PUSH:
	case 21:
		return;
	default:
		break;
	}

	if (ev->result != si_core::kErrStreamItem) {
		paf::thread::RMutex &lock = m_reqMgr.GetLock();
		lock.Lock();
		m_reqMgr.NotifyResult(ev->reqId, ev->result);
		lock.Unlock();
	}
}

void SiServiceClient::StaticCoreCallback(const si_core::SiCallbackEvent *ev, void *userData)
{
	if (userData != NULL)
		static_cast<SiServiceClient *>(userData)->OnCoreCallback(ev);
}

int SiServiceClient::StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
					 SceNpWebApiHttpMethod method,
					 const SceNpWebApiContentParameter *content,
					 const void *extraData, SceInt64 *outReqId)
{
	return SceNpWebApi_0D910413(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

int SiServiceClient::StaticCreateHandle(int libCtxId)
{
	return SceNpWebApi_BED99F66(libCtxId);
}

int SiServiceClient::StaticDeleteHandle(int libCtxId, int handleId)
{
	return SceNpWebApi_1D427258(libCtxId, handleId);
}

} /* namespace si_dlg */
