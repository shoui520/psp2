/* The request that sets an invitation's flags. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "web_api_requests.h"

namespace msgmw {

SetInvitationFlagsRequest::SetInvitationFlagsRequest(paf::string invitationId, SceUInt32 flags,
						     const paf::string &onlineId) :
	m_enabled(true)
{
	if ((flags & MESSAGE_FLAG_SEEN) != 0)
		m_body = "{\"seenFlag\":true";
	if ((flags & MESSAGE_FLAG_USED) != 0) {
		if (m_body.length() == 0)
			m_body = "{\"usedFlag\":true";
		else
			m_body.append(",\"usedFlag\":true");
	}
	if (m_body.length() != 0)
		m_body.append("}");
	SetPath("/v1/users/%s/invitations/%s", onlineId.c_str(), invitationId.c_str());
}

SetInvitationFlagsRequest::~SetInvitationFlagsRequest()
{
}

SceSize SetInvitationFlagsRequest::GetContentLength()
{
	return m_body.length();
}

const char *SetInvitationFlagsRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

int SetInvitationFlagsRequest::Send()
{
	return Write(m_body.c_str(), m_body.length());
}

}
