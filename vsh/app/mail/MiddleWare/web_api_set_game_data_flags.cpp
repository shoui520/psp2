/* The request that sets a game datum's flags. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "web_api_requests.h"

namespace msgmw {

SetGameDataFlagsRequest::SetGameDataFlagsRequest(SceUInt64 itemId, SceUInt32 flags,
						 const paf::string &onlineId)
{
	if ((flags & MESSAGE_FLAG_SEEN) != 0)
		m_body = "{\"seenFlag\":true";
	if ((flags & MESSAGE_FLAG_USED) != 0) {
		if (m_body.length() == 0)
			m_body = "{\"dataUsedFlag\":true";
		else
			m_body.append(",\"dataUsedFlag\":true");
	}
	if (m_body.length() != 0)
		m_body.append("}");
	SetPath("/v1/users/%s/gameCustomData/items/%llu", onlineId.c_str(), itemId);
}

SetGameDataFlagsRequest::~SetGameDataFlagsRequest()
{
}

SceSize SetGameDataFlagsRequest::GetContentLength()
{
	return m_body.length();
}

const char *SetGameDataFlagsRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

int SetGameDataFlagsRequest::Send()
{
	return Write(m_body.c_str(), m_body.length());
}

}
