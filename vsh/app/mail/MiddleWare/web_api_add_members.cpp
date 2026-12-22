/* The request that puts users into a group. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "directory_util.h"
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

AddMembersRequest::AddMembersRequest(const GroupMembersParam *param, const paf::string &groupId,
				     const paf::string &onlineId, paf::string *newGroupId) :
	m_state(STATE_NONE), m_newGroupId(newGroupId)
{
	SetPath("/v1/messageGroups/%s/users", groupId.c_str());
	if (param->count == 1) {
		AssignFormat(&m_body, "{\"members\": [\"%s\"]}", param->users[0]);
	} else {
		m_body = "{\"members\": [";
		for (SceUInt32 i = 0; i < param->count; ++i)
			m_body.append(FormatString(i == 0 ? "\"%s\"" : ",\"%s\"", param->users[i]));
		m_body.append("]}");
	}
}

AddMembersRequest::~AddMembersRequest()
{
}

SceSize AddMembersRequest::GetContentLength()
{
	return m_body.length();
}

const char *AddMembersRequest::GetContentType() const
{
	return "application/json; charset=utf-8";
}

int AddMembersRequest::Send()
{
	return Write(m_body.c_str(), m_body.length());
}

int AddMembersRequest::Receive()
{
	return ParseResponse(this);
}

void AddMembersRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (m_state == STATE_NONE) {
			const NamedValue names[] = {
				{ "messageGroupId", STATE_GROUP_ID },
				{ "messageGroupUpdateDate", STATE_UPDATE_DATE }
			};

			FindNamedValue(event, &m_state, names, 2);
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_GROUP_ID:
			m_newGroupId->assign(event.text, event.length);
			m_state = STATE_NONE;
			break;
		case STATE_UPDATE_DATE:
			m_state = STATE_NONE;
			break;
		}
		break;
	}
}

}
