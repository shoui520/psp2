/* The request that sets a flag of messages of the system. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

SetSystemMessageFlagsRequest::SetSystemMessageFlagsRequest(const paf::string &uids,
							   SceUInt32 flags,
							   const paf::string &onlineId)
{
	m_body = (flags & MESSAGE_FLAG_SEEN) != 0 ? "{\"seenFlag\":true" : "{\"openFlag\":true";
	m_body.append(FormatString(",\"messageUids\":[%s]}", uids.c_str()));
	SetPath("/v1/users/%s/systemMessages/messages", onlineId.c_str());
}

SetSystemMessageFlagsRequest::~SetSystemMessageFlagsRequest()
{
}

SceSize SetSystemMessageFlagsRequest::GetContentLength()
{
	return m_body.length();
}

const char *SetSystemMessageFlagsRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

int SetSystemMessageFlagsRequest::Send()
{
	return Write(m_body.c_str(), m_body.length());
}

}
