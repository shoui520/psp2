/* The request that names a group. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "directory_util.h"
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

SetGroupNameRequest::SetGroupNameRequest(const GroupNameParam *param, const paf::string &groupId,
					 const paf::string &onlineId)
{
	SetPath("/v1/messageGroups/%s/name", groupId.c_str());

	wchar_t buf[257] = { 0 };
	paf::wstring name;

	AppendEscaped(&name, buf, 257, param->name);
	AssignFormat(&m_body, "{\"messageGroupName\":\"%s\"}", Utf16ToUtf8(name).c_str());
}

SetGroupNameRequest::~SetGroupNameRequest()
{
}

SceSize SetGroupNameRequest::GetContentLength()
{
	return m_body.length();
}

const char *SetGroupNameRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

int SetGroupNameRequest::Send()
{
	return Write(m_body.c_str(), m_body.length());
}

int SetGroupNameRequest::Receive()
{
	return 0;
}

}
