/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * IconEntry, SiMemberInfo, SiSessionEntry, and SiInvitationEntry (0x81020030..0x810209d4).
 */
#include <stddef.h>
#include <scetypes.h>
#include <rtc/rtc.h>
#include "si_common.h"

namespace si_dlg {

IconEntry::~IconEntry()
{
}

SiMemberInfo::SiMemberInfo(const char *onlineId, SceInt32 platform)
	: m_onlineId(onlineId != NULL ? onlineId : ""),
	  m_platform(platform)
{
}

SiSessionEntry::SiSessionEntry(IntrusivePtr<si_core::SiSession> session)
	: m_session(session)
{
	if (session.Get() == NULL)
		return;

	if (session->GetCreatorOnlineId() != NULL)
		m_creator = GetApp()->GetDataMgr()->GetOrCreateUser(session->GetCreatorOnlineId());

	if (session->GetNpTitleDetail() != NULL)
		m_titleInfo = new SiTitleInfo(session->GetNpTitleDetail());

	GetApp()->GetDataMgr()->ClearSessionMembers();
	SceSize count = session->GetMemberCount();
	for (SceSize i = 0; i < count; ++i) {
		IntrusivePtr<SiMemberInfo> info(
			new SiMemberInfo(session->GetMemberOnlineId(i),
					 session->GetMemberPlatform(i)));
		if (info.Get() == NULL)
			break;
		GetApp()->GetDataMgr()->AddSessionMember(info);
	}
}

SiInvitationEntry::SiInvitationEntry(IntrusivePtr<si_core::SiInvitation> inv)
	: m_platformMask(0),
	  m_stale(false),
	  m_sessionId("")
{
	m_invitation = inv;
	if (inv.Get() == NULL)
		return;

	const char *sid = inv->GetSessionId();
	m_sessionId = (sid != NULL) ? sid : "";

	if (IsExpired())
		GetApp()->GetDataMgr()->ClearSessionMembers();

	if (inv->GetSession() != NULL) {
		IntrusivePtr<si_core::SiSession> sess(inv->GetSession());
		m_sessionEntry = new SiSessionEntry(sess);
	}

	if (inv->GetFromOnlineId() != NULL)
		m_sender = GetApp()->GetDataMgr()->GetOrCreateUser(inv->GetFromOnlineId());

	if (inv->GetNpTitleDetail() != NULL) {
		if (m_sessionEntry.Get() != NULL)
			m_titleInfo = m_sessionEntry->GetTitleInfo();
		else
			m_titleInfo = new SiTitleInfo(inv->GetNpTitleDetail());
	}

	m_platformMask = inv->GetPlatformMask();
}

void SiInvitationEntry::SetInvitation(IntrusivePtr<si_core::SiInvitation> inv)
{
	m_invitation = inv;
}

bool SiInvitationEntry::IsExpired() const
{
	if (m_invitation.Get() == NULL)
		return false;
	if (m_invitation->IsInvalid())
		return true;
	if (m_invitation->GetPostType() == 0 && m_invitation->GetExpiredDateTick() != 0) {
		SceUInt64 nowTick = 0;
		paf::rtc::GetCurrentTick(&nowTick);
		if (m_invitation->GetExpiredDateTick() < nowTick)
			return true;
	}
	return false;
}

bool SiInvitationEntry::HasVitaPlatform() const
{
	return (m_platformMask & 1u) != 0;
}

bool SiInvitationEntry::IsVitaSupported() const
{
	if ((m_platformMask & 1u) != 0)
		return !IsExpired();
	return false;
}

bool SiInvitationEntry::HasPs4Platform() const
{
	return (m_platformMask & 2u) != 0;
}

} /* namespace si_dlg */
