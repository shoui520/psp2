/* The request that sets a message's flags. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "web_api_requests.h"

namespace msgmw {

SetMessageFlagsRequest::SetMessageFlagsRequest(SceUInt64 uid, SceUInt32 flags,
					       const paf::string &groupId,
					       const paf::string &onlineId)
{
	m_body = (flags & MESSAGE_FLAG_USED) != 0 ?
		"{\"seenFlag\":true,\"dataUsedFlag\":true}" : "{\"seenFlag\":true}";
	SetPath("/v1/messageGroups/%s/messages?messageUid=%llu", groupId.c_str(), uid);
}

SetMessageFlagsRequest::~SetMessageFlagsRequest()
{
}

SceSize SetMessageFlagsRequest::GetContentLength()
{
	return m_body.length();
}

const char *SetMessageFlagsRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

int SetMessageFlagsRequest::Send()
{
	return Write(m_body.c_str(), m_body.length());
}

}
