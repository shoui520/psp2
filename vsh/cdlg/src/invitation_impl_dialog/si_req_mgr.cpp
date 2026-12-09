/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SiReqWaiter, SiReqManager, SiTask + 8 concrete task subclasses, and
 * date/lowercase/surface decode/validation helpers.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <wchar.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <graphics/surface/surface.h>
#include "si_common.h"

namespace si_dlg {

/* --- SiReqWaiter --- */

SiReqWaiter::SiReqWaiter()
	: m_sema("SceSessionInvitationDlgRequestMutex", 0, 256, 0),
	  m_waiting(true),
	  m_result(0)
{
}

SiReqWaiter::~SiReqWaiter()
{
}

/* --- SiReqManager --- */

SiReqManager::SiReqManager()
	: m_lock("SceSessionInvitationDlgReqManagerMutex", 0),
	  m_activeReqId(-1)
{
	m_waiters.clear();
}

SiReqManager::~SiReqManager()
{
	for (paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		IntrusivePtr<SiReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
	}
	m_waiters.clear();
}

IntrusivePtr<SiReqWaiter> SiReqManager::Register(SceInt32 reqId)
{
	if (m_waiters[reqId].Get() != NULL)
		return IntrusivePtr<SiReqWaiter>();

	IntrusivePtr<SiReqWaiter> waiter(new SiReqWaiter());
	if (waiter.Get() == NULL)
		return IntrusivePtr<SiReqWaiter>();

	m_waiters[reqId] = waiter;
	return waiter;
}

SceInt32 SiReqManager::FindReqId(const IntrusivePtr<SiReqWaiter> &waiter)
{
	for (paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second == waiter)
			return it->first;
	}
	return -1;
}

SceInt32 SiReqManager::Wait(IntrusivePtr<SiReqWaiter> waiter)
{
	m_activeReqId = FindReqId(waiter);
	if (waiter->m_waiting) {
		waiter->m_waiting = true;
		waiter->m_sema.Acquire();
	}
	return waiter->m_result;
}

void SiReqManager::NotifyResult(SceInt32 reqId, SceInt32 result)
{
	paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.find(reqId);
	if (it != m_waiters.end()) {
		IntrusivePtr<SiReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_result = result;
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
		m_activeReqId = -1;
		m_waiters.erase(it);
	}
}

/* --- SiTask base --- */

__attribute__((noinline)) SiTask::SiTask()
	: m_taskId(-1),
	  m_canceled(false)
{
}

__attribute__((noinline)) SiTask::~SiTask()
{
}

void SiTask::Cancel()
{
	m_canceled = true;
	IntrusivePtr<RefObj> self(this);
	GetApp()->GetEventMgr().PostSub(EV_TASK_CANCEL, 0, 0, self);
}

bool SiTask::PruneQueueAndCurrent(paf::list<IntrusivePtr<SiTask> > &queue,
				  const IntrusivePtr<SiTask> &current)
{
	for (paf::list<IntrusivePtr<SiTask> >::iterator it = queue.begin();
	     it != queue.end(); ) {
		IntrusivePtr<SiTask> queued = *it;
		if (MatchesTask(queued))
			it = queue.erase(it);
		else
			++it;
	}

	if (MatchesTask(current))
		current->Cancel();

	return false;
}

bool SiTask::MatchesTask(const IntrusivePtr<SiTask> &other)
{
	SceInt32 otherType = 0;
	if (other.Get() != NULL)
		otherType = other->GetTypeBit();
	return otherType == GetTypeBit();
}

/* --- 8 concrete SiTask subclasses (exact binary layout) --- */

namespace {

class FetchIndexIconTask : public SiTask {
public:
	__attribute__((noinline)) explicit FetchIndexIconTask(IntrusivePtr<SiInvitationEntry> entry)
		: m_entry(entry)
	{
	}
	virtual ~FetchIndexIconTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_INDEX_ICON; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_INDEX_ICON_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_entry.Get() == NULL)
			return -1;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchIndexIcon(
			m_entry->GetInvitation()->GetInvitationId());
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
};

class FetchDetailTask : public SiTask {
public:
	__attribute__((noinline)) FetchDetailTask(IntrusivePtr<SiInvitationEntry> entry,
						  IntrusivePtr<SiSessionEntry> session)
		: m_entry(entry),
		  m_session(session)
	{
	}
	virtual ~FetchDetailTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_DETAIL; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_DETAIL_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		if (m_entry.Get() == NULL)
			return -1;
		return GetApp()->GetServiceClient()->FetchInvitationDetail(
			m_entry->GetInvitation()->GetInvitationId());
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
	IntrusivePtr<SiSessionEntry> m_session;
};

class FetchSessionImageTask : public SiTask {
public:
	__attribute__((noinline)) explicit FetchSessionImageTask(IntrusivePtr<SiSessionEntry> session)
		: m_session(session)
	{
	}
	explicit FetchSessionImageTask(const paf::string &sessionId)
		: m_sessionId(sessionId)
	{
	}
	virtual ~FetchSessionImageTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SESSION_IMAGE; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SESSION_IMAGE_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_session.Get() == NULL && m_sessionId.empty())
			return -1;
		const char *sid = m_sessionId.c_str();
		if (m_session.Get() != NULL)
			sid = m_session->GetSession()->GetSessionId();
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchSessionImage(sid);
	}

private:
	IntrusivePtr<SiSessionEntry> m_session;
	paf::string m_sessionId;
};

class FetchSessionInfoTask : public SiTask {
public:
	__attribute__((noinline)) explicit FetchSessionInfoTask(const paf::string &sessionId)
		: m_sessionId(sessionId)
	{
	}
	virtual ~FetchSessionInfoTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SESSION_INFO; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SESSION_INFO_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		const char *sid = NULL;
		if (!m_sessionId.empty()) {
			sid = m_sessionId.c_str();
		} else if (m_session.Get() != NULL) {
			sid = m_session->GetSession()->GetSessionId();
		} else if (m_entry.Get() != NULL) {
			sid = m_entry->GetSessionId().c_str();
		} else {
			return -1;
		}
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchSessionInfo(sid);
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
	IntrusivePtr<SiSessionEntry> m_session;
	paf::string m_sessionId;
};

class SendInvitationTask : public SiTask {
public:
	SendInvitationTask() {}
	virtual ~SendInvitationTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_SEND; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_SEND_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->SendInvitation();
	}
};

class FetchListTask : public SiTask {
public:
	FetchListTask() {}
	virtual ~FetchListTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_LIST; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_LIST_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->FetchInvitationList();
	}
};

class InitServiceTask : public SiTask {
public:
	InitServiceTask() {}
	virtual ~InitServiceTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_INIT; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_INIT_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_canceled)
			return 0;
		SceInt32 ret = GetApp()->GetServiceClient()->Initialize();
		if (si_core::CheckMessagesDbCorrupt())
			GetApp()->GetDataMgr()->SetDbCorrupt(true);
		return ret;
	}
};

class UpdateFlagTask : public SiTask {
public:
	__attribute__((noinline)) UpdateFlagTask(IntrusivePtr<SiInvitationEntry> entry,
						 SceUInt32 flagMask)
		: m_entry(entry),
		  m_flagMask(flagMask)
	{
	}
	virtual ~UpdateFlagTask() {}
	virtual SceInt32 GetTypeBit() const { return TASK_BIT_UPDATE_FLAG; }
	virtual SceInt32 GetDoneEventId() const { return EV_TASK_UPDATE_FLAG_DONE; }
	virtual SceInt32 Execute(IntrusivePtr<DialogEvent> ev)
	{
		(void)ev;
		if (m_entry.Get() == NULL)
			return -1;
		if ((m_flagMask & 1u) != 0 && m_entry->GetInvitation()->IsSeen())
			m_flagMask &= ~1u;
		if ((m_flagMask & 2u) != 0 && m_entry->GetInvitation()->IsUsed())
			m_flagMask &= ~2u;
		if (m_flagMask == 0)
			return 0;
		if (m_canceled)
			return 0;
		return GetApp()->GetServiceClient()->UpdateInvitationFlag(
			m_entry->GetInvitation()->GetInvitationId(), m_flagMask);
	}

private:
	IntrusivePtr<SiInvitationEntry> m_entry;
	SceUInt32 m_flagMask;
};

} /* anonymous namespace */

IntrusivePtr<SiTask> EnqueueFetchIndexIconTask(IntrusivePtr<SiInvitationEntry> entry)
{
	if (entry.Get() == NULL || !entry->GetInvitation()->HasIndexIcon())
		return IntrusivePtr<SiTask>();
	FetchIndexIconTask *task = new FetchIndexIconTask(entry);
	if (task == NULL)
		return IntrusivePtr<SiTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
}

IntrusivePtr<SiTask> EnqueueFetchDetailTask(IntrusivePtr<SiInvitationEntry> entry,
					    IntrusivePtr<SiSessionEntry> session)
{
	FetchDetailTask *task = new FetchDetailTask(entry, session);
	if (task == NULL)
		return IntrusivePtr<SiTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
}

IntrusivePtr<SiTask> EnqueueFetchSessionImageTask(IntrusivePtr<SiSessionEntry> session)
{
	if (session.Get() == NULL)
		return IntrusivePtr<SiTask>();
	FetchSessionImageTask *task = new FetchSessionImageTask(session);
	if (task == NULL)
		return IntrusivePtr<SiTask>();
	return GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
}

SceInt32 EnqueueFetchSessionImageTask(const paf::string &sessionId)
{
	if (sessionId.empty())
		return -1;
	FetchSessionImageTask *task = new FetchSessionImageTask(sessionId);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

SceInt32 EnqueueFetchSessionInfoTask(const paf::string &sessionId)
{
	FetchSessionInfoTask *task = new FetchSessionInfoTask(sessionId);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

SceInt32 EnqueueSendInvitationTask()
{
	SendInvitationTask *task = new SendInvitationTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

SceInt32 EnqueueFetchListTask()
{
	FetchListTask *task = new FetchListTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

SceInt32 EnqueueInitServiceTask()
{
	InitServiceTask *task = new InitServiceTask();
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

SceInt32 EnqueueUpdateFlagTask(IntrusivePtr<SiInvitationEntry> entry, SceUInt32 flagMask)
{
	if (entry.Get() == NULL)
		return -1;
	UpdateFlagTask *task = new UpdateFlagTask(entry, flagMask);
	if (task == NULL)
		return -1;
	GetApp()->GetTaskMgr()->Enqueue(IntrusivePtr<SiTask>(task));
	return 0;
}

/* --- Shared formatting / lowercase / surface / online-ID helpers --- */

paf::wstring FormatUtcDateTime(SceUInt64 utcTick, const wchar_t *fmt)
{
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64];
	buf[0] = L'\0';
	memset(&buf[1], 0, sizeof(buf) - sizeof(wchar_t));
	pdt.Format(buf, 64, fmt, false);
	return paf::wstring(buf);
}

paf::wstring FormatCurrentLocalDateTime()
{
	SceUInt64 nowUtc = 0;
	paf::rtc::GetCurrentTick(&nowUtc);
	SceUInt64 utcCopy = nowUtc;
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utcCopy, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64];
	buf[0] = L'\0';
	memset(&buf[1], 0, sizeof(buf) - sizeof(wchar_t));
	pdt.Format(buf, 64, L"%x %X", false);
	return paf::wstring(buf);
}

paf::string ToLowerAscii(const paf::string &src)
{
	SceSize allocSize = src.size() + 1;
	char *buf = static_cast<char *>(sce_paf_malloc(allocSize));
	if (buf != NULL)
		sce_paf_memset(buf, 0, allocSize);

	if (buf == NULL)
		return paf::string("");

	sce_paf_strncpy(buf, src.c_str(), src.size());
	SceSize len = src.size();
	for (SceSize i = 0; i < len; ++i) {
		if (buf[i] >= 'A' && buf[i] <= 'Z')
			buf[i] = static_cast<char>(buf[i] + 32);
	}
	paf::string out(buf);
	sce_paf_free(buf);
	return out;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> &file, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind)
{
	*outError = 0;
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (!file) {
		*outError = -1;
		return surf;
	}

	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = cancelCtx;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (kind == 2) {
		opt.scale.w = 96;
		opt.scale.h = 96;
	} else if (kind == 3) {
		opt.scale.w = 220;
		opt.scale.h = 124;
	}

	surf = paf::graph::Surface::Load(plugin->m_surface_pool, file, &opt);
	file->Close();
	file.reset();
	return surf;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromBuffer(
	const void *buf, SceInt64 size, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind)
{
	*outError = 0;
	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = cancelCtx;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (kind == 2) {
		opt.scale.w = 96;
		opt.scale.h = 96;
	} else if (kind == 3) {
		opt.scale.w = 220;
		opt.scale.h = 124;
	}

	return paf::graph::Surface::Load(
		plugin->m_surface_pool, const_cast<void *>(buf), size, &opt);
}

} /* namespace si_dlg */
