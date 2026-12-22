/* The request for the ID of the latest invitation. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "directory_util.h"
#include "web_api_requests.h"

namespace msgmw {

GetLastInvitationRequest::GetLastInvitationRequest(const paf::string &onlineId,
						   paf::string *invitationId) :
	m_state(STATE_NONE), m_invitationId(invitationId)
{
	SetPath("/v1/users/%s/invitations/lastReceivedInvitationId", onlineId.c_str());
}

GetLastInvitationRequest::~GetLastInvitationRequest()
{
}

int GetLastInvitationRequest::Receive()
{
	return ParseResponse(this);
}

void GetLastInvitationRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
		if (m_state == STATE_NONE) {
			const NamedValue names[] = {
				{ "lastReceivedInvitationId", STATE_INVITATION_ID }
			};

			FindNamedValue(event, &m_state, names, 1);
		}
		break;
	case EVENT_VALUE:
		if (m_state == STATE_INVITATION_ID) {
			m_invitationId->assign(event.text, event.length);
			m_state = STATE_NONE;
		}
		break;
	}
}

}
