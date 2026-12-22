/* The request for the flags of the user's invitations. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include "directory_util.h"
#include "web_api_requests.h"

namespace msgmw {

ListInvitationsRequest::ListInvitationsRequest(InvitationMap *invitations,
					       const paf::string &onlineId) :
	m_state(STATE_NONE), m_invitations(invitations)
{
	SetPath("/v1/users/%s/invitations?fields=@default,sessionId,expired", onlineId.c_str());
}

ListInvitationsRequest::~ListInvitationsRequest()
{
}

int ListInvitationsRequest::Receive()
{
	return ParseResponse(this);
}

void ListInvitationsRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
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
				{ "sessionId", STATE_SESSION_ID },
				{ "seenFlag", STATE_SEEN },
				{ "usedFlag", STATE_USED },
				{ "expired", STATE_EXPIRED }
			};

			FindNamedValue(event, &m_state, names, 5);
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
		case STATE_SESSION_ID:
			m_invitation.m_sessionId.assign(event.text, event.length);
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
		}
		break;
	case EVENT_ARRAY_END:
		if (m_state == STATE_INVITATIONS)
			m_state = STATE_NONE;
		break;
	case EVENT_OBJECT_BEGIN:
		if (m_state == STATE_INVITATIONS)
			m_invitation = Invitation();
		break;
	case EVENT_OBJECT_END:
		if (m_state == STATE_INVITATIONS && m_invitationId.length() != 0) {
			(*m_invitations)[m_invitationId] = m_invitation;
			m_invitationId.clear();
		}
		break;
	}
}

}
