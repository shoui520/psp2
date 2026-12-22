/* The request for the user's groups. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string>
#include "directory_util.h"
#include "web_api_requests.h"

namespace msgmw {

ListGroupsRequest::ListGroupsRequest(MessageGroupMap *groups, GroupIdMap *localIds,
				     SceUInt64 *checkDate, SceUInt64 flags,
				     const paf::string &onlineId) :
	m_state(STATE_NONE), m_groups(groups), m_localIds(localIds), m_checkDate(checkDate),
	m_nextLocalId(0xFFFFFFFFFFFF0001ULL)
{
	SetPath("/v1/users/%s/messageGroups?fields=@default,latestMessage.messageUid,"
		"totalUnseenMessages,totalMessages,lastCheckDate,totalDataUsedMessages%s",
		onlineId.c_str(),
		(flags & WEB_API_FLAG_USE_CACHE) != 0 ? "" : "&ignoreCache=true");
}

ListGroupsRequest::~ListGroupsRequest()
{
}

int ListGroupsRequest::Receive()
{
	return ParseResponse(this);
}

void ListGroupsRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "messageGroups", STATE_GROUPS },
				{ "lastCheckDate", STATE_CHECK_DATE }
			};

			FindNamedValue(event, &m_state, names, 2);
			break;
		}
		case STATE_GROUPS: {
			const NamedValue names[] = {
				{ "messageGroupId", STATE_GROUP_ID },
				{ "messageGroupModifiedDate", STATE_UPDATE_DATE },
				{ "totalUnseenMessages", STATE_UNSEEN_COUNT },
				{ "totalDataUsedMessages", STATE_USED_COUNT },
				{ "totalMessages", STATE_MESSAGE_COUNT },
				{ "latestMessage", STATE_LATEST }
			};

			FindNamedValue(event, &m_state, names, 6);
			break;
		}
		case STATE_LATEST: {
			const NamedValue names[] = {
				{ "messageUid", STATE_LATEST_UID }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_GROUP_ID:
			m_group.m_groupId.assign(event.text, event.length);
			m_state = STATE_GROUPS;
			break;
		case STATE_UPDATE_DATE:
			m_group.m_updateDate = ParseDateTime(event.text);
			m_state = STATE_GROUPS;
			break;
		case STATE_UNSEEN_COUNT:
			m_group.m_unseenCount = (int)sce_paf_atoll(event.text);
			m_state = STATE_GROUPS;
			break;
		case STATE_USED_COUNT:
			m_group.m_usedCount = (int)sce_paf_atoll(event.text);
			m_state = STATE_GROUPS;
			break;
		case STATE_MESSAGE_COUNT:
			m_group.m_messageCount = (int)sce_paf_atoll(event.text);
			m_state = STATE_GROUPS;
			break;
		case STATE_LATEST_UID:
			m_group.m_latestUid = sce_paf_atoll(event.text);
			m_state = STATE_LATEST;
			break;
		case STATE_CHECK_DATE:
			*m_checkDate = ParseDateTime(event.text);
			m_state = STATE_NONE;
			break;
		}
		break;
	case EVENT_ARRAY_END:
		if (m_state == STATE_GROUPS)
			m_state = STATE_NONE;
		break;
	case EVENT_OBJECT_BEGIN:
		if (m_state == STATE_GROUPS)
			m_group = MessageGroup();
		break;
	case EVENT_OBJECT_END:
		switch (m_state) {
		case STATE_GROUPS:
			if (m_group.m_groupId.length() != 0) {
				SceUInt64 localId = 0;
				GroupIdMap::iterator it = m_localIds->find(m_group.m_groupId);

				if (it == m_localIds->end()) {
					localId = m_nextLocalId++;
					(*m_localIds)[m_group.m_groupId] = localId;
				} else {
					localId = it->second;
				}
				m_group.m_localId = localId;
				(*m_groups)[localId] = m_group;
			}
			break;
		case STATE_LATEST:
			m_state = STATE_GROUPS;
			break;
		}
		break;
	}
}

}
