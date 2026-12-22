/* The request that takes the user out of a group. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "web_api_requests.h"

namespace msgmw {

LeaveGroupRequest::LeaveGroupRequest(const void *param, const paf::string &groupId,
				     const paf::string &onlineId)
{
	SetPath("/v1/messageGroups/%s/users/%s", groupId.c_str(), onlineId.c_str());
}

LeaveGroupRequest::~LeaveGroupRequest()
{
}

}
