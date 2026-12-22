/* The request that sets the flags of messages of one group. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

SetMessagesFlagsRequest::SetMessagesFlagsRequest(const SceUInt64 *uids, SceUInt32 count,
						 SceUInt32 flags, const paf::string &groupId,
						 const paf::string &onlineId) :
	m_needed(false)
{
	m_body = flags == MESSAGE_FLAG_SEEN ? "{\"seenFlag\":true}" :
		"{\"seenFlag\":true,\"dataUsedFlag\":true}";

	paf::string list;

	for (SceUInt32 i = 0; i < count; ++i) {
		/* the server does not have it yet */
		if (uids[i] >= 0x4000000000000000ULL)
			continue;
		list.append(FormatString(i == 0 ? "%llu" : ",%llu", uids[i]));
	}
	SetPath("/v1/messageGroups/%s/messages?messageUid=%s", groupId.c_str(), list.c_str());
	if (count != 0)
		m_needed = true;
}

SetMessagesFlagsRequest::~SetMessagesFlagsRequest()
{
}

SceSize SetMessagesFlagsRequest::GetContentLength()
{
	return m_body.length();
}

const char *SetMessagesFlagsRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

int SetMessagesFlagsRequest::Send()
{
	return Write(m_body.c_str(), m_body.length());
}

}
