/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdServiceClient implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "gcd_common.h"

namespace gcd_dlg {

static SceUInt8 *s_webApiPool = NULL;

/* --- GcdServiceClient --- */

GcdServiceClient::GcdServiceClient()
	: m_coreCreated(false),
	  m_initialized(false),
	  m_libCtxId(0),
	  m_core(NULL)
{
	s_webApiPool = new SceUInt8[0x4000];
}

GcdServiceClient::~GcdServiceClient()
{
	SceNpWebApi_66CEC1A6(m_libCtxId);
	delete[] s_webApiPool;
	s_webApiPool = NULL;
}

SceInt32 GcdServiceClient::CreateCore()
{
	gcd_core::CreateGcdCore(&m_core, 0x100000FB, 0x8000);
	if (m_core == NULL)
		return -1;
	m_coreCreated = true;
	return 0;
}

void GcdServiceClient::DestroyCore()
{
	if (!m_coreCreated)
		return;
	if (m_core != NULL) {
		m_core->Terminate();
		gcd_core::DestroyGcdCore(&m_core);
	}
	SceNpWebApi_B280EA3D(m_libCtxId);
}

void GcdServiceClient::AbortCurrent()
{
	SceInt32 reqId = m_reqMgr.GetActiveReqId();
	if (reqId > 0 && m_core != NULL)
		m_core->AbortRequest(reqId);
}

SceInt32 GcdServiceClient::Initialize()
{
	m_libCtxId = SceNpWebApi_A11FBA1A(0x4000, s_webApiPool, "SceGameCustomDataDialog");
	if (m_libCtxId < 0)
		return -1;
	if (SceNpWebApi_C42F1E67(m_libCtxId) < 0)
		return -1;

	gcd_core::GcdWebApiOps ops;
	sce_paf_memset(&ops, 0, sizeof(ops));
	ops.createRequest = StaticCreateRequest;
	ops.createHandle = StaticCreateHandle;
	ops.deleteHandle = StaticDeleteHandle;

	SceInt32 ret = m_core->Initialize(m_libCtxId, &ops, StaticCoreCallback, this);
	if (ret == 0) {
		m_initialized = true;
		return 0;
	}
	return ret;
}

SceInt32 GcdServiceClient::SendItem()
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GcdSendParamWrapper wrapper;
	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSend(&wrapper, true);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();

	SceInt32 res = m_reqMgr.Wait(waiter);
	if (res == (SceInt32)0x80552909u)
		return gcd_core::kErrCanceled;
	return res;
}

SceInt32 GcdServiceClient::FetchItemList()
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;
	if (SceNpWebApi_B280EA3D(m_libCtxId) < 0)
		return -1;

	GetApp()->GetDataMgr()->SetAllStale(true);

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestList(100, 0, 790);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::FetchItemDetail(const char *itemId)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetDetailItem(IntrusivePtr<GcdItemEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestDetail(itemId, 886);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::FetchIndexIcon(const char *itemId)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetIndexIcon(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestIndexIcon(itemId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::FetchThumbnail(const char *itemId)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetThumbnail(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestThumbnail(itemId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::UpdateItemFlag(const char *itemId, SceInt32 flagKind)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestUpdateFlag(itemId, flagKind);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

__attribute__((noinline)) void GcdServiceClient::OnSendProgress(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == gcd_core::kErrStreamItem) {
		SceInt32 percent = static_cast<SceInt32>(
			reinterpret_cast<intptr_t>(ev->argA));
		GetApp()->GetEventMgr().PostMain(EV_SEND_PROGRESS, percent);
	}
}

void GcdServiceClient::OnIndexIconCallback(const gcd_core::GcdCallbackEvent *ev)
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

void GcdServiceClient::OnThumbnailCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == 0 && ev->argB != NULL) {
		paf::common::SharedPtr<paf::File> fp =
			*static_cast<paf::common::SharedPtr<paf::File> *>(ev->argB);
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(fp, GetApp()->GetPlugin(), &err, NULL, 3);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleIdStr().c_str(), surf, paf::string("")));
		GetApp()->GetDataMgr()->SetThumbnail(icon);
	}
}

void GcdServiceClient::OnDetailCallback(const gcd_core::GcdCallbackEvent *ev)
{
	gcd_core::GcdItem *item = static_cast<gcd_core::GcdItem *>(ev->argA);
	if (item != NULL) {
		IntrusivePtr<GcdItemEntry> entry(new GcdItemEntry(item, true));
		GetApp()->GetDataMgr()->SetDetailItem(entry);
	}
}

void GcdServiceClient::OnListCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == gcd_core::kErrStreamItem) {
		gcd_core::GcdItem *item = static_cast<gcd_core::GcdItem *>(ev->argA);
		if (item != NULL) {
			IntrusivePtr<GcdItemEntry> entry(new GcdItemEntry(item, false));
			GetApp()->GetDataMgr()->AddOrUpdateListItem(entry);
		}
	} else {
		SceNpWebApi_C42F1E67(m_libCtxId);
		GetApp()->GetDataMgr()->FinalizeListRefresh(ev->result == 0);
	}
}

void GcdServiceClient::OnCoreCallback(const gcd_core::GcdCallbackEvent *ev)
{
	switch (ev->kind) {
	case gcd_core::GCD_REQ_LIST:
		OnListCallback(ev);
		break;
	case gcd_core::GCD_REQ_SEND:
		OnSendProgress(ev);
		break;
	case gcd_core::GCD_REQ_DETAIL:
		OnDetailCallback(ev);
		break;
	case gcd_core::GCD_REQ_THUMBNAIL:
		OnThumbnailCallback(ev);
		break;
	case gcd_core::GCD_REQ_INDEX_ICON:
		OnIndexIconCallback(ev);
		break;
	default:
		break;
	}

	if (ev->result != gcd_core::kErrStreamItem) {
		paf::thread::RMutex &lock = m_reqMgr.GetLock();
		lock.Lock();
		m_reqMgr.NotifyResult(ev->reqId, ev->result);
		lock.Unlock();
	}
}

void GcdServiceClient::StaticCoreCallback(const gcd_core::GcdCallbackEvent *ev, void *userData)
{
	if (userData != NULL)
		static_cast<GcdServiceClient *>(userData)->OnCoreCallback(ev);
}

int GcdServiceClient::StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
					  SceNpWebApiHttpMethod method,
					  const SceNpWebApiContentParameter *content,
					  const void *extraData, SceInt64 *outReqId)
{
	return SceNpWebApi_0D910413(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

int GcdServiceClient::StaticCreateHandle(int libCtxId)
{
	return SceNpWebApi_BED99F66(libCtxId);
}

int GcdServiceClient::StaticDeleteHandle(int libCtxId, int handleId)
{
	return SceNpWebApi_1D427258(libCtxId, handleId);
}

} /* namespace gcd_dlg */
