/* The request that deletes an invitation. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "web_api_requests.h"

namespace msgmw {

DeleteInvitationRequest::DeleteInvitationRequest(const paf::string &invitationId,
						 const paf::string &onlineId)
{
	SetPath("/v1/users/%s/invitations/%s", onlineId.c_str(), invitationId.c_str());
}

DeleteInvitationRequest::~DeleteInvitationRequest()
{
}

}
