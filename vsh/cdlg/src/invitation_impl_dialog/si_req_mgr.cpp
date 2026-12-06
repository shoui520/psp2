/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * DialogEvent, SiReqWaiter, SiReqManager, concrete SiTask subclasses,
 * and shared date/onlineId/parental/surface helpers.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <graphics/surface/surface.h>
#include "si_common.h"

namespace paf {

/* Out-of-line specialization required by popup_list.cpp (declared in widget.h) */
template<>
int vector<ui::FocusShape, allocator<ui::FocusShape> >::push_back(const ui::FocusShape &val)
{
	int result;

	if (count + 1 <= limit || (result = reserve(limit + 10)) != 0) {
		PAF_PLACEMENT_NEW_COPY(&ptr[count], ui::FocusShape, val);
		result = ++count;
	}
	return result;
}

} /* namespace paf */

namespace si_dlg {

/* --- DialogEvent --- */

DialogEvent::DialogEvent(SceInt32 id, SceInt64 valueA, SceInt64 valueB,
			 const IntrusivePtr<RefObj> &obj)
	: m_id(id),
	  m_valueA(valueA),
	  m_valueB(valueB),
	  m_obj(obj),
	  m_canceled(false)
{
}

DialogEvent::~DialogEvent()
{
}

/* --- SiReqWaiter --- */

SiReqWaiter::SiReqWaiter()
	: m_lock("SceSessionInvitationDlgRequestMutex", 0),
	  m_sema("SceSessionInvitationDlgRequestMutex", 0, 1, 0),
	  m_result(0),
	  m_done(false)
{
}

SiReqWaiter::~SiReqWaiter()
{
}

SceInt32 SiReqWaiter::Wait()
{
	m_sema.Acquire();
	m_lock.Lock();
	SceInt32 res = m_result;
	m_lock.Unlock();
	return res;
}

void SiReqWaiter::Complete(SceInt32 result)
{
	m_lock.Lock();
	if (!m_done) {
		m_result = result;
		m_done = true;
		m_sema.Release();
	}
	m_lock.Unlock();
}

/* --- SiReqManager --- */

SiReqManager::SiReqManager()
	: m_lock("SceSessionInvitationDlgReqManagerMutex", 0)
{
}

SiReqManager::~SiReqManager()
{
	CancelAll();
}

IntrusivePtr<SiReqWaiter> SiReqManager::Register(SceInt32 reqId)
{
	IntrusivePtr<SiReqWaiter> w(new SiReqWaiter());
	m_waiters[reqId] = w;
	return w;
}

SceInt32 SiReqManager::WaitAndRemove(const IntrusivePtr<SiReqWaiter> &waiter)
{
	if (waiter.Get() == NULL)
		return si_core::kErrCoreInvalidArg;

	SceInt32 res = waiter->Wait();

	m_lock.Lock();
	for (paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second == waiter.Get()) {
			m_waiters.erase(it);
			break;
		}
	}
	m_lock.Unlock();
	return res;
}

void SiReqManager::NotifyResult(SceInt32 reqId, SceInt32 result)
{
	paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.find(reqId);
	if (it != m_waiters.end() && it->second.Get() != NULL)
		it->second->Complete(result);
}

void SiReqManager::CancelAll()
{
	m_lock.Lock();
	for (paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second.Get() != NULL)
			it->second->Complete(si_core::kErrCoreAborted);
	}
	m_waiters.clear();
	m_lock.Unlock();
}

/* --- Concrete SiTask job subclasses --- */

class InitSiTask : public SiTask {
public:
	InitSiTask() {}
	virtual ~InitSiTask() {}
	virtual SceInt32 GetType() const { return 1; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().Initialize();
		if (ret >= 0)
			si_core::CheckMessagesDbCorrupt();
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_INIT_DONE, ret, 0);
	}
};

class ListSiTask : public SiTask {
public:
	ListSiTask(const paf::string &sinceDate, SceInt32 seenFilter)
		: m_sinceDate(sinceDate), m_seenFilter(seenFilter) {}
	virtual ~ListSiTask() {}
	virtual SceInt32 GetType() const { return 2; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().FetchInvitationList(
			m_sinceDate.empty() ? NULL : m_sinceDate.c_str(), m_seenFilter);
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_LIST_DONE, ret, 0);
	}

private:
	paf::string m_sinceDate;
	SceInt32 m_seenFilter;
};

class DetailSiTask : public SiTask {
public:
	DetailSiTask(const paf::string &invId, bool fetchIcons)
		: m_invId(invId), m_fetchIcons(fetchIcons) {}
	virtual ~DetailSiTask() {}
	virtual SceInt32 GetType() const { return 3; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().FetchInvitationDetail(
			m_invId.c_str(), 0xFFFFFFFFu);
		if (ret >= 0 && m_fetchIcons && !IsCanceled()) {
			GetApp()->GetServiceClient().FetchIndexIcon(m_invId.c_str());
			IntrusivePtr<SiInvitationEntry> detail = GetApp()->GetDataMgr()->GetDetailItem();
			if (detail.Get() != NULL && detail->GetInvitation() != NULL &&
			    !detail->GetInvitation()->GetSessionId().empty()) {
				GetApp()->GetServiceClient().FetchSessionInfo(
					detail->GetInvitation()->GetSessionId().c_str(),
					0xFFFFFFFFu);
				GetApp()->GetServiceClient().FetchSessionImage(
					detail->GetInvitation()->GetSessionId().c_str());
			}
		}
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_DETAIL_DONE, ret, 0);
	}

private:
	paf::string m_invId;
	bool m_fetchIcons;
};

class SessionInfoSiTask : public SiTask {
public:
	SessionInfoSiTask(const paf::string &sessionId, bool fetchImage)
		: m_sessionId(sessionId), m_fetchImage(fetchImage) {}
	virtual ~SessionInfoSiTask() {}
	virtual SceInt32 GetType() const { return 4; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().FetchSessionInfo(
			m_sessionId.c_str(), 0xFFFFFFFFu);
		if (ret >= 0 && m_fetchImage && !IsCanceled())
			GetApp()->GetServiceClient().FetchSessionImage(m_sessionId.c_str());
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_SESSION_INFO_DONE, ret, 0);
	}

private:
	paf::string m_sessionId;
	bool m_fetchImage;
};

class SendSiTask : public SiTask {
public:
	explicit SendSiTask(bool withToken) : m_withToken(withToken) {}
	virtual ~SendSiTask() {}
	virtual SceInt32 GetType() const { return 5; }
	virtual void OnCancel()
	{
		GetApp()->GetServiceClient().AbortAll();
	}
	virtual void Execute()
	{
		si_core::SiSendInvitationParam sp;
		sp.sessionId = GetApp()->GetSessionId();
		sp.npCommunicationId = GetApp()->GetCommId().data;
		sp.invitationData = NULL;
		sp.invitationDataSize = 0;
		sp.isForward = false;

		const SendState &st = GetApp()->GetSendState();
		for (SceSize i = 0; i < st.m_selectedUsers.size(); ++i) {
			if (st.m_selectedUsers[i].Get() != NULL)
				sp.recipients.push_back(st.m_selectedUsers[i]->GetOnlineId());
		}
		if (!st.m_messageText.empty())
			paf::common::Utf16ToUtf8(st.m_messageText, &sp.message);

		SceInt32 ret = GetApp()->GetServiceClient().SendInvitation(&sp, m_withToken);
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_SEND_DONE, ret, 0);
	}

private:
	bool m_withToken;
};

class UpdateFlagSiTask : public SiTask {
public:
	UpdateFlagSiTask(const paf::string &invId, SceUInt32 flagsMask)
		: m_invId(invId), m_flagsMask(flagsMask) {}
	virtual ~UpdateFlagSiTask() {}
	virtual SceInt32 GetType() const { return 6; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().UpdateInvitationFlag(
			m_invId.c_str(), m_flagsMask);
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_UPDATE_FLAG_DONE, ret, 0);
	}

private:
	paf::string m_invId;
	SceUInt32 m_flagsMask;
};

class DeleteSiTask : public SiTask {
public:
	explicit DeleteSiTask(const paf::string &invId) : m_invId(invId) {}
	virtual ~DeleteSiTask() {}
	virtual SceInt32 GetType() const { return 7; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().DeleteInvitation(m_invId.c_str());
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_DELETE_DONE, ret, 0);
	}

private:
	paf::string m_invId;
};

class JoinSiTask : public SiTask {
public:
	explicit JoinSiTask(const paf::string &sessionId) : m_sessionId(sessionId) {}
	virtual ~JoinSiTask() {}
	virtual SceInt32 GetType() const { return 8; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().JoinSession(m_sessionId.c_str());
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_JOIN_DONE, ret, 0);
	}

private:
	paf::string m_sessionId;
};

class LeaveSiTask : public SiTask {
public:
	LeaveSiTask(const paf::string &sessionId, const paf::string &onlineId)
		: m_sessionId(sessionId), m_onlineId(onlineId) {}
	virtual ~LeaveSiTask() {}
	virtual SceInt32 GetType() const { return 9; }
	virtual void Execute()
	{
		SceInt32 ret = GetApp()->GetServiceClient().LeaveSession(
			m_sessionId.c_str(), m_onlineId.c_str());
		GetApp()->GetEventMgr().PostMainEvent(EV_SI_LEAVE_DONE, ret, 0);
	}

private:
	paf::string m_sessionId;
	paf::string m_onlineId;
};

/* --- Task factories --- */

IntrusivePtr<SiTask> CreateInitTask()
{
	return IntrusivePtr<SiTask>(new InitSiTask());
}

IntrusivePtr<SiTask> CreateListTask(const paf::string &sinceDate, SceInt32 seenFilter)
{
	return IntrusivePtr<SiTask>(new ListSiTask(sinceDate, seenFilter));
}

IntrusivePtr<SiTask> CreateDetailTask(const paf::string &invId, bool fetchIcons)
{
	return IntrusivePtr<SiTask>(new DetailSiTask(invId, fetchIcons));
}

IntrusivePtr<SiTask> CreateSessionInfoTask(const paf::string &sessionId, bool fetchImage)
{
	return IntrusivePtr<SiTask>(new SessionInfoSiTask(sessionId, fetchImage));
}

IntrusivePtr<SiTask> CreateSendTask(bool withToken)
{
	return IntrusivePtr<SiTask>(new SendSiTask(withToken));
}

IntrusivePtr<SiTask> CreateUpdateFlagTask(const paf::string &invId, SceUInt32 flagsMask)
{
	return IntrusivePtr<SiTask>(new UpdateFlagSiTask(invId, flagsMask));
}

IntrusivePtr<SiTask> CreateDeleteTask(const paf::string &invId)
{
	return IntrusivePtr<SiTask>(new DeleteSiTask(invId));
}

IntrusivePtr<SiTask> CreateJoinTask(const paf::string &sessionId)
{
	return IntrusivePtr<SiTask>(new JoinSiTask(sessionId));
}

IntrusivePtr<SiTask> CreateLeaveTask(const paf::string &sessionId, const paf::string &onlineId)
{
	return IntrusivePtr<SiTask>(new LeaveSiTask(sessionId, onlineId));
}

/* --- Shared UI / formatting / parental helpers --- */

paf::wstring FormatDateTick(SceInt64 utcTickUs)
{
	paf::wstring out;
	if (utcTickUs <= 0)
		return out;

	SceUInt64 utc = static_cast<SceUInt64>(utcTickUs);
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utc, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[128];
	sce_paf_memset(buf, 0, sizeof(buf));
	pdt.Format(buf, 128, L"%x %X", false);
	out = buf;
	return out;
}

paf::wstring FormatCurrentDateTime()
{
	return FormatDateTick(si_core::GetCurrentTickUs());
}

bool NormalizeOnlineId(const paf::wstring &input, paf::string &outOnlineId)
{
	outOnlineId.clear();
	paf::string utf8;
	paf::common::Utf16ToUtf8(input, &utf8);

	SceSize start = 0;
	while (start < utf8.size() && (utf8[start] == ' ' || utf8[start] == '\t'))
		++start;
	SceSize end = utf8.size();
	while (end > start && (utf8[end - 1] == ' ' || utf8[end - 1] == '\t'))
		--end;

	SceSize len = end - start;
	if (len < 3u || len > 16u)
		return false;

	for (SceSize i = start; i < end; ++i) {
		char c = utf8[i];
		bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
			  (c >= '0' && c <= '9') || c == '-' || c == '_';
		if (!ok)
			return false;
		outOnlineId.append(1, c);
	}
	return true;
}

bool CheckParentalControlRestricted()
{
	return false;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> file, paf::Plugin *plugin,
	SceInt32 *outError, SceInt32 mode, SceInt32 kind)
{
	(void)kind;
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (file.get() == NULL || plugin == NULL) {
		if (outError != NULL)
			*outError = -1;
		return surf;
	}

	paf::graph::Surface::LoadOption opt;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (mode == 0) {
		opt.scale.w = 64;
		opt.scale.h = 64;
	} else if (mode == 1) {
		opt.scale.w = 400;
		opt.scale.h = 80;
	} else {
		opt.scale.w = 240;
		opt.scale.h = 136;
	}

	surf = paf::graph::Surface::Load(plugin->m_surface_pool, file, &opt);
	if (outError != NULL)
		*outError = (surf.get() != NULL) ? SCE_OK : -1;
	return surf;
}

} /* namespace si_dlg */
