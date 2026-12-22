/* The request that deletes messages of the system. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "web_api_requests.h"

namespace msgmw {

DeleteSystemMessagesRequest::DeleteSystemMessagesRequest(const paf::string &uids,
							 const paf::string &onlineId)
{
	SetPath("/v1/users/%s/systemMessages/messages?messageUid=%s", onlineId.c_str(), uids.c_str());
}

DeleteSystemMessagesRequest::~DeleteSystemMessagesRequest()
{
}

}
