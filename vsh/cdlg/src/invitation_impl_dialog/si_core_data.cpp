/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * the sessions, invitations and push events the core reports.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <rtc.h>
#include "si_request.h"

namespace si_core {

/* --- SiSession --- */

SiSession::SiSession()
	: m_sessionType(SESSION_TYPE_NONE),
	  m_sessionPrivacy(SESSION_PRIVACY_NONE),
	  m_sessionMaxUser(0),
	  m_sessionCreateTick(0),
	  m_platformMask(0),
	  m_sessionLockFlag(false)
{
}

SiSession::~SiSession()
{
}

const char *SiSession::GetMemberOnlineId(SceSize idx) const
{
	return m_members[idx]->GetOnlineId();
}

SceInt32 SiSession::GetMemberPlatform(SceSize idx) const
{
	return m_members[idx]->GetPlatform();
}

void SiSession::SetSessionId(const char *str, SceSize len)
{
	m_sessionId.assign(str, len);
}

void SiSession::SetCreatorOnlineId(const char *str, SceSize len)
{
	m_creatorOnlineId.assign(str, len);
}

void SiSession::SetSessionTypeString(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "owner-bind", len) == 0)
		m_sessionType = SESSION_TYPE_OWNER_BIND;
	else if (sce_paf_strncmp(str, "owner-migration", len) == 0)
		m_sessionType = SESSION_TYPE_OWNER_MIGRATION;
}

void SiSession::SetSessionPrivacyString(const char *str, SceSize len)
{
	if (sce_paf_strncmp(str, "public", len) == 0)
		m_sessionPrivacy = SESSION_PRIVACY_PUBLIC;
	else if (sce_paf_strncmp(str, "private", len) == 0)
		m_sessionPrivacy = SESSION_PRIVACY_PRIVATE;
}

void SiSession::SetSessionMaxUserString(const char *str, SceSize len)
{
	paf::string s(str, len);
	m_sessionMaxUser = sce_paf_atoll(s.c_str());
}

void SiSession::SetSessionNameUtf8(const char *str)
{
	m_sessionName = msg_api::Utf8ToUtf16(paf::string(str));
}

void SiSession::SetSessionStatusUtf8(const char *str)
{
	m_sessionStatus = msg_api::Utf8ToUtf16(paf::string(str));
}

void SiSession::SetSessionCreateTimeMs(const char *str, SceSize len)
{
	paf::string s(str, len);
	SceUInt64 ms = static_cast<SceUInt64>(sce_paf_atoll(s.c_str()));
	SceDateTime dt;
	SceRtcTick tick;
	sce_paf_memset(&dt, 0, sizeof(dt));
	sceRtcSetTime64_t(&dt, ms / 1000);
	sceRtcSetMicrosecond(&dt, static_cast<SceUInt32>(ms % 1000) * 1000);
	sceRtcGetTick(&dt, &tick);
	m_sessionCreateTick = tick.tick;
}

void SiSession::SetNpTitleType(const char *str, SceSize len)
{
	m_npTitleType.assign(str, len);
}

void SiSession::AddAvailablePlatform(const char *str, SceSize len)
{
	PlatformBit plat = ParsePlatformName(str, len);
	m_platformMask |= plat;
	m_availablePlatforms.push_back(plat);
}

void SiSession::SetSessionLockFlagString(const char *str, SceSize len)
{
	m_sessionLockFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

void SiSession::SetNpTitleDetail(SiNpTitleDetail *detail)
{
	m_npTitleDetail = detail;
}

void SiSession::AddMember(SiMember *member)
{
	m_members.push_back(IntrusivePtr<SiMember>(member));
}

/* --- SiInvitationPushEvent --- */

SiInvitationPushEvent::SiInvitationPushEvent(const PushUserInfo *fromUser, const PushUserInfo *toUser)
	: m_fromPlatform(PLATFORM_NONE)
	, m_toPlatform(PLATFORM_NONE)
{
	if (fromUser != NULL) {
		m_fromOnlineId.assign(fromUser->onlineId, sce_paf_strlen(fromUser->onlineId));
		m_fromPlatform = MapPushPlatformType(fromUser->platformType);
	}
	if (toUser != NULL) {
		m_toOnlineId.assign(toUser->onlineId, sce_paf_strlen(toUser->onlineId));
		m_toPlatform = MapPushPlatformType(toUser->platformType);
	}
}

SiInvitationPushEvent::~SiInvitationPushEvent()
{
}

/* --- SiPushEvent --- */

SiPushEvent::SiPushEvent(const char *service, const PushUserInfo *fromUser,
			 const PushUserInfo *toUser, const char *jsonBody, SceSize jsonLen)
	: m_state(0)
	, m_serviceType(0)
	, m_date(0)
	, m_fromPlatform(PLATFORM_NONE)
	, m_toPlatform(PLATFORM_NONE)
{
	if (sce_paf_strcmp(service, "np:service:session:join") == 0)
		m_serviceType = 1;
	else if (sce_paf_strcmp(service, "np:service:session:remove") == 0)
		m_serviceType = 2;

	if (fromUser != NULL) {
		m_fromOnlineId.assign(fromUser->onlineId, sce_paf_strlen(fromUser->onlineId));
		m_fromPlatform = MapPushPlatformType(fromUser->platformType);
	}
	if (toUser != NULL) {
		m_toOnlineId.assign(toUser->onlineId, sce_paf_strlen(toUser->onlineId));
		m_toPlatform = MapPushPlatformType(toUser->platformType);
	}
	if (m_serviceType != 0)
		Feed(jsonBody, jsonLen, NULL);
}

SiPushEvent::~SiPushEvent()
{
}

void SiPushEvent::OnJsonToken(const JsonToken *tok, void *ctx)
{
	(void)ctx;
	switch (tok->tokenKind) {
	case JSON_TOK_KEY:
		if (m_state == 0) {
			JsonKeyState keys[] = {
				{ "sessionId", 1 },
				{ "date", 2 },
			};
			MatchJsonKey(tok, &m_state, keys, 2);
		}
		break;
	case JSON_TOK_VALUE:
		switch (m_state) {
		case 1:
			m_sessionId.assign(tok->data, tok->length);
			m_state = 0;
			break;
		case 2: {
			paf::string iso(tok->data, tok->length);
			m_date = ParseIsoDateToTick(iso.c_str());
			m_state = 0;
			break;
		}
		default:
			break;
		}
		break;
	default:
		break;
	}
}

/* --- SiInvitation --- */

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

SiInvitation::~SiInvitation()
{
}

void SiInvitation::SetInvitationId(const char *str, SceSize len)
{
	m_invitationId.assign(str, len);
}

void SiInvitation::SetSeenFlagString(const char *str, SceSize len)
{
	m_seenFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

void SiInvitation::SetUsedFlagString(const char *str, SceSize len)
{
	m_usedFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

void SiInvitation::SetSessionId(const char *str, SceSize len)
{
	m_sessionId.assign(str, len);
}

void SiInvitation::SetSubjectUtf8(const char *str)
{
	m_subject = msg_api::Utf8ToUtf16(paf::string(str));
}

void SiInvitation::SetReceivedDateIso(const char *str, SceSize len)
{
	paf::string iso(str, len);
	m_receivedDateTick = ParseIsoDateToTick(iso.c_str());
}

void SiInvitation::SetUpdateDateIso(const char *str, SceSize len)
{
	paf::string iso(str, len);
	m_updateDateTick = ParseIsoDateToTick(iso.c_str());
}

void SiInvitation::SetInvalidFlagString(const char *str, SceSize len)
{
	m_invalidFlag = (sce_paf_strncmp(str, "true", len) == 0);
}

void SiInvitation::SetMessageUtf8(const char *str)
{
	m_message = msg_api::Utf8ToUtf16(paf::string(str));
}

void SiInvitation::AddAvailablePlatform(const char *str, SceSize len)
{
	PlatformBit plat = ParsePlatformName(str, len);
	m_platformMask |= plat;
	m_availablePlatforms.push_back(plat);
}

void SiInvitation::SetFromOnlineId(const char *str, SceSize len)
{
	m_fromOnlineId.assign(str, len);
}

void SiInvitation::SetSession(SiSession *session)
{
	m_session = session;
}

void SiInvitation::SetNpTitleDetail(SiNpTitleDetail *detail)
{
	m_npTitleDetail = detail;
}

void SiInvitation::SetExpiredDateIso(const char *str, SceSize len)
{
	paf::string iso(str, len);
	m_expiredDateTick = ParseIsoDateToTick(iso.c_str());
}

void SiInvitation::SetHasIndexIconString(const char *str, SceSize len)
{
	m_hasIndexIcon = (sce_paf_strncmp(str, "true", len) == 0);
}

void SiInvitation::SetPostTypeString(const char *str, SceSize len)
{
	(void)len;
	m_postType = sce_paf_atoi(str);
}

/* --- SiSessionSummary --- */

SiSessionSummary::SiSessionSummary() : m_platform(PLATFORM_NONE)
{
}

SiSessionSummary::~SiSessionSummary()
{
}

void SiSessionSummary::SetNpTitleType(const char *str, SceSize len)
{
	m_npTitleType.assign(str, len);
}

void SiSessionSummary::SetPlatformString(const char *str, SceSize len)
{
	m_platform = ParsePlatformName(str, len);
}

void SiSessionSummary::SetSessionId(const char *str, SceSize len)
{
	m_sessionId.assign(str, len);
}

void SiSessionSummary::SetNpTitleDetail(SiNpTitleDetail *detail)
{
	m_npTitleDetail = detail;
}

} /* namespace si_core */
