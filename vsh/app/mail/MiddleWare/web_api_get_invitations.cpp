/* The request for invitations with all they have. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include "directory_util.h"
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

static const char TITLE_ID_SUFFIX[] = "_00";

GetInvitationsRequest::GetInvitationsRequest(InvitationMap *invitations, SyncStatus *status,
					     paf::vector<paf::string> &invitationIds,
					     const paf::string &onlineId) :
	m_state(STATE_NONE), m_ids(invitationIds), m_invitations(invitations), m_status(status)
{
	paf::string list;

	for (paf::vector<paf::string>::iterator it = invitationIds.begin();
	     it != invitationIds.end(); ++it)
		list.append(FormatString(list.length() == 0 ? "%s" : ",%s", it->c_str()));
	SetPath("/v1/users/%s/multiple/invitations?invitationId=%s&fields=@default,npTitleDetail,"
		"expiredDate,indexIconFlag,postType", onlineId.c_str(), list.c_str());
}

GetInvitationsRequest::~GetInvitationsRequest()
{
}

int GetInvitationsRequest::Receive()
{
	return ParseResponse(this);
}

void GetInvitationsRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "invitations", STATE_INVITATIONS }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_INVITATIONS: {
			const NamedValue names[] = {
				{ "invitationId", STATE_INVITATION_ID },
				{ "receivedDate", STATE_DATE },
				{ "seenFlag", STATE_SEEN },
				{ "usedFlag", STATE_USED },
				{ "expired", STATE_EXPIRED },
				{ "message", STATE_MESSAGE },
				{ "availablePlatforms", STATE_PLATFORMS },
				{ "fromUser", STATE_FROM_USER },
				{ "transferredFromPS3", STATE_FROM_PS3 },
				{ "indexIconFlag", STATE_INDEX_ICON },
				{ "expiredDate", STATE_EXPIRED_DATE },
				{ "npTitleDetail", STATE_TITLE },
				{ "postType", STATE_POST_TYPE }
			};

			FindNamedValue(event, &m_state, names, 13);
			break;
		}
		case STATE_FROM_USER: {
			const NamedValue names[] = {
				{ "onlineId", STATE_ONLINE_ID }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_TITLE: {
			const NamedValue names[] = {
				{ "npTitleId", STATE_TITLE_ID },
				{ "npTitleName", STATE_TITLE_NAME },
				{ "npCommunicationId", STATE_COMM_ID },
				{ "contentId", STATE_CONTENT_ID }
			};

			FindNamedValue(event, &m_state, names, 4);
			break;
		}
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_INVITATION_ID:
			m_invitationId.assign(event.text, event.length);
			m_state = STATE_INVITATIONS;
			break;
		case STATE_DATE:
			m_invitation.m_date = ParseDateTime(event.text);
			m_state = STATE_INVITATIONS;
			break;
		case STATE_SEEN:
			m_invitation.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_SEEN : 0;
			m_state = STATE_INVITATIONS;
			break;
		case STATE_USED:
			m_invitation.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_USED : 0;
			m_state = STATE_INVITATIONS;
			break;
		case STATE_EXPIRED:
			m_invitation.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_EXPIRED : 0;
			m_state = STATE_INVITATIONS;
			break;
		case STATE_MESSAGE:
			m_invitation.m_message.assign(event.text, event.length);
			m_state = STATE_INVITATIONS;
			break;
		case STATE_FROM_PS3:
			m_invitation.m_states |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_STATE_FROM_PS3 : 0;
			m_state = STATE_INVITATIONS;
			break;
		case STATE_INDEX_ICON:
			m_invitation.m_states |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_STATE_INDEX_ICON : 0;
			m_state = STATE_INVITATIONS;
			break;
		case STATE_EXPIRED_DATE:
			m_invitation.m_expiredDate = ParseDateTime(event.text);
			m_state = STATE_INVITATIONS;
			break;
		case STATE_PLATFORMS:
			m_invitation.m_platforms.append(FormatString(",%s",
				ToLower(event.text).c_str()));
			break;
		case STATE_ONLINE_ID:
			m_invitation.m_onlineId.assign(event.text, event.length);
			m_state = STATE_FROM_USER;
			break;
		case STATE_TITLE_ID:
			m_invitation.m_npTitleId.assign(event.text, event.length);
			if (m_invitation.m_npTitleId.find(TITLE_ID_SUFFIX, 0,
						  sce_paf_strlen(TITLE_ID_SUFFIX)) == paf::string::npos)
				m_invitation.m_npTitleId.append(TITLE_ID_SUFFIX);
			m_state = STATE_TITLE;
			break;
		case STATE_TITLE_NAME:
			m_invitation.m_npTitleName.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_COMM_ID:
			m_invitation.m_npCommId.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_CONTENT_ID:
			m_invitation.m_contentId.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_POST_TYPE:
			m_invitation.m_states |= sce_paf_strncmp(event.text, "1", event.length) == 0 ?
				MESSAGE_STATE_NO_LAUNCH : 0;
			m_state = STATE_INVITATIONS;
			break;
		}
		break;
	case EVENT_ARRAY_END:
		switch (m_state) {
		case STATE_INVITATIONS:
			m_state = STATE_NONE;
			break;
		case STATE_PLATFORMS:
			m_state = STATE_INVITATIONS;
			break;
		}
		break;
	case EVENT_OBJECT_BEGIN:
		if (m_state == STATE_INVITATIONS)
			m_invitation = Invitation();
		break;
	case EVENT_OBJECT_END:
		switch (m_state) {
		case STATE_INVITATIONS:
			if (m_invitationId.length() == 0)
				break;
			m_invitation.m_platforms.append(",");
			if ((m_invitation.m_flags & MESSAGE_FLAG_EXPIRED) == 0) {
				const InvitationMap &invitations = *m_invitations;
				InvitationMap::iterator it = invitations.find(m_invitationId);

				if (it != invitations.end())
					m_invitation.m_sessionId = it->second.m_sessionId;
			}
			if ((m_invitation.m_flags & MESSAGE_FLAG_SEEN) == 0) {
				++m_status->m_invitations.count;
				if ((m_invitation.m_expiredDate == 0 ||
				     m_invitation.m_expiredDate >= GetCurrentTick()) &&
				    m_invitation.m_platforms.find(",psvita,", 0, sce_paf_strlen(",psvita,")) != paf::string::npos) {
					if (m_invitation.m_date > m_status->m_invitations.date) {
						m_status->m_invitations.date = m_invitation.m_date;
						m_status->m_invitations.isSingle = true;
						m_status->m_invitations.invitationId = m_invitationId;
						m_status->m_invitations.sessionId = m_invitation.m_sessionId;
						m_status->m_invitations.onlineId = m_invitation.m_onlineId;
						m_status->m_invitations.npTitleId = m_invitation.m_npTitleId;
						m_status->m_invitations.npCommId = m_invitation.m_npCommId;
					}
					if ((m_invitation.m_flags & MESSAGE_FLAG_USED) == 0 &&
					    (m_invitation.m_states & MESSAGE_STATE_NO_LAUNCH) == 0 &&
					    !IsPartyApp(m_invitation.m_npTitleId.c_str(),
							m_invitation.m_npCommId.c_str()))
						sceAppMgrSendSystemEvent2(
							m_invitation.m_npTitleId.substr(0, 9).c_str(),
							m_invitation.m_npCommId.c_str(),
							SYSTEM_EVENT_NEW_MESSAGE);
				}
			}
			(*m_invitations)[m_invitationId] = m_invitation;
			m_invitationId.clear();
			break;
		case STATE_FROM_USER:
		case STATE_TITLE:
			m_state = STATE_INVITATIONS;
			break;
		}
		break;
	}
}

}
