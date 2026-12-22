/* The request that deletes messages of a group. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

DeleteMessagesRequest::DeleteMessagesRequest(const SceUInt64 *uids, SceUInt32 count,
					     const paf::string &groupId,
					     const paf::string &onlineId)
{
	paf::string list;

	for (SceUInt32 i = 0; i < count; ++i) {
		/* the server does not have it yet */
		if (uids[i] >= 0x4000000000000000ULL)
			continue;
		list.append(FormatString(i == 0 ? "%llu" : ",%llu", uids[i]));
	}
	SetPath("/v1/messageGroups/%s/messages?messageUid=%s", groupId.c_str(), list.c_str());
}

DeleteMessagesRequest::~DeleteMessagesRequest()
{
}

}
