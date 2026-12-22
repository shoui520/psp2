/* The request for messages of one group. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/string.h>
#include "directory_util.h"
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

static const char TITLE_ID_SUFFIX[] = "_00";

GetMessagesRequest::GetMessagesRequest(MessageMap *known, MessageGroup &wanted,
				       MessageGroup *group, int *newCount, int fields,
				       const paf::string &onlineId) :
	m_state(STATE_NONE), m_known(known), m_group(group), m_newCount(newCount),
	m_onlineId(onlineId)
{
	paf::string query;

	if (wanted.m_messages.size() != 0) {
		query = "&messageUid=";
		for (MessageMap::iterator it = wanted.m_messages.begin();
		     it != wanted.m_messages.end(); ++it)
			query.append(FormatString(it == wanted.m_messages.begin() ?
				"%llu" : ",%llu", it->first));
	} else {
		query = "&limit=1";
	}
	switch (fields) {
	case FIELDS_BODY:
		SetPath("/v1/messageGroups/%s/messages?fields=@default,body%s",
			wanted.m_groupId.c_str(), query.c_str());
		break;
	case FIELDS_BODY_AND_GROUP:
		SetPath("/v1/messageGroups/%s/messages?fields=@default,body,messageGroup%s",
			wanted.m_groupId.c_str(), query.c_str());
		break;
	case FIELDS_DEFAULT:
		SetPath("/v1/messageGroups/%s/messages", wanted.m_groupId.c_str());
		break;
	}
}

GetMessagesRequest::~GetMessagesRequest()
{
}

int GetMessagesRequest::Receive()
{
	return ParseResponse(this);
}

void GetMessagesRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "messageGroup", STATE_GROUP },
				{ "messages", STATE_MESSAGES }
			};

			FindNamedValue(event, &m_state, names, 2);
			break;
		}
		case STATE_GROUP: {
			const NamedValue names[] = {
				{ "messageGroupId", STATE_GROUP_ID },
				{ "messageGroupModifiedDate", STATE_UPDATE_DATE },
				{ "messageGroupDetail", STATE_GROUP_DETAIL },
				{ "totalUnseenMessages", STATE_UNSEEN_COUNT },
				{ "totalDataUsedMessages", STATE_USED_COUNT },
				{ "totalMessages", STATE_MESSAGE_COUNT }
			};

			FindNamedValue(event, &m_state, names, 6);
			break;
		}
		case STATE_GROUP_DETAIL: {
			const NamedValue names[] = {
				{ "messageGroupType", STATE_GROUP_TYPE },
				{ "messageGroupName", STATE_GROUP_NAME },
				{ "totalMembers", STATE_MEMBER_COUNT },
				{ "members", STATE_MEMBERS }
			};

			FindNamedValue(event, &m_state, names, 4);
			break;
		}
		case STATE_MEMBERS: {
			const NamedValue names[] = {
				{ "onlineId", STATE_MEMBER_ID }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_MESSAGES: {
			const NamedValue names[] = {
				{ "messageUid", STATE_MESSAGE_UID },
				{ "fakeMessageUid", STATE_FAKE_UID },
				{ "seenFlag", STATE_SEEN },
				{ "dataUsedFlag", STATE_USED },
				{ "messageKind", STATE_KIND },
				{ "senderOnlineId", STATE_SENDER },
				{ "sentMessageId", STATE_SENT_MESSAGE_ID },
				{ "messageSubject", STATE_SUBJECT },
				{ "receivedDate", STATE_DATE },
				{ "transferredFromPS3", STATE_FROM_PS3 },
				{ "expiredDate", STATE_EXPIRED_DATE },
				{ "contentKeys", STATE_CONTENT_KEYS },
				{ "npTitleDetail", STATE_TITLE },
				{ "voiceDataPlaybackTime", STATE_VOICE_SECONDS },
				{ "body", STATE_BODY }
			};

			FindNamedValue(event, &m_state, names, 15);
			break;
		}
		case STATE_TITLE: {
			const NamedValue names[] = {
				{ "npTitleId", STATE_TITLE_ID },
				{ "npTitleName", STATE_TITLE_NAME },
				{ "npCommunicationId", STATE_COMM_ID },
				{ "contentId", STATE_CONTENT_ID }
			};

			FindNamedValue(event, &m_state, names, 4);
			break;
		}
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_GROUP_ID:
			m_group->m_groupId.assign(event.text, event.length);
			m_state = STATE_GROUP;
			break;
		case STATE_UPDATE_DATE:
			m_group->m_updateDate = ParseDateTime(event.text);
			m_state = STATE_GROUP;
			break;
		case STATE_UNSEEN_COUNT:
			m_state = STATE_GROUP;
			break;
		case STATE_USED_COUNT:
			m_state = STATE_GROUP;
			break;
		case STATE_MESSAGE_COUNT:
			m_state = STATE_GROUP;
			break;
		case STATE_GROUP_TYPE:
			m_group->m_type = sce_paf_atoi(event.text);
			m_state = STATE_GROUP_DETAIL;
			break;
		case STATE_GROUP_NAME:
			m_group->m_name.assign(event.text, event.length);
			m_state = STATE_GROUP_DETAIL;
			break;
		case STATE_MEMBER_COUNT:
			m_state = STATE_GROUP_DETAIL;
			break;
		case STATE_MEMBER_ID: {
			paf::string &members = m_group->m_members;

			if (members.length() != 0)
				members.append(",");
			members.append(event.text, event.length);
			break;
		}
		case STATE_MESSAGE_UID:
			m_message.m_fakeUid = m_messageUid = sce_paf_atoll(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_FAKE_UID:
			m_fakeUid = sce_paf_atoll(event.text) | 0x4000000000000000ULL;
			m_state = STATE_MESSAGES;
			break;
		case STATE_SEEN:
			m_message.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_SEEN : 0;
			m_state = STATE_MESSAGES;
			break;
		case STATE_USED:
			m_message.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_USED : 0;
			m_state = STATE_MESSAGES;
			break;
		case STATE_KIND:
			m_message.m_kind = sce_paf_atoi(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_SENDER:
			m_message.m_onlineId.assign(event.text, event.length);
			if (m_message.m_onlineId == m_onlineId)
				m_message.m_states |= MESSAGE_STATE_SENT;
			m_state = STATE_MESSAGES;
			break;
		case STATE_SENT_MESSAGE_ID:
			m_message.m_sentMessageId.assign(event.text, event.length);
			m_state = STATE_MESSAGES;
			break;
		case STATE_SUBJECT:
			m_message.m_subject = Utf8ToUtf16(paf::string(event.text, event.length));
			m_state = STATE_MESSAGES;
			break;
		case STATE_DATE:
			m_message.m_date = ParseDateTime(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_FROM_PS3:
			m_message.m_states |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_STATE_FROM_PS3 : 0;
			m_state = STATE_MESSAGES;
			break;
		case STATE_EXPIRED_DATE:
			m_message.m_expiredDate = ParseDateTime(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_VOICE_SECONDS:
			m_message.m_voiceSeconds = sce_paf_atoi(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_BODY:
			m_message.m_body = Utf8ToUtf16(paf::string(event.text, event.length));
			m_state = STATE_MESSAGES;
			break;
		case STATE_CONTENT_KEYS:
			m_message.m_states |= sce_paf_strncmp(event.text, "index-icon-0", event.length) == 0 ?
				MESSAGE_STATE_INDEX_ICON : 0;
			if (sce_paf_strncmp(event.text, "message", event.length) != 0)
				m_message.m_contentKeys.push_back(paf::string(event.text, event.length));
			break;
		case STATE_TITLE_ID:
			m_message.m_npTitleId.assign(event.text, event.length);
			if (m_message.m_npTitleId.find(TITLE_ID_SUFFIX, 0,
						  sce_paf_strlen(TITLE_ID_SUFFIX)) == paf::string::npos)
				m_message.m_npTitleId.append(TITLE_ID_SUFFIX);
			m_state = STATE_TITLE;
			break;
		case STATE_TITLE_NAME:
			m_message.m_npTitleName.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_COMM_ID:
			m_message.m_npCommId.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_CONTENT_ID:
			m_message.m_contentId.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		}
		break;
	case EVENT_ARRAY_END:
		switch (m_state) {
		case STATE_MEMBERS:
			m_state = STATE_GROUP_DETAIL;
			break;
		case STATE_MESSAGES:
			m_state = STATE_NONE;
			break;
		case STATE_CONTENT_KEYS:
			m_state = STATE_MESSAGES;
			break;
		}
		break;
	case EVENT_OBJECT_BEGIN:
		if (m_state == STATE_MESSAGES)
			m_message = Message();
		break;
	case EVENT_OBJECT_END:
		switch (m_state) {
		case STATE_GROUP:
			m_state = STATE_NONE;
			break;
		case STATE_GROUP_DETAIL:
			m_state = STATE_GROUP;
			break;
		case STATE_MEMBER_ID:
			m_state = STATE_MEMBERS;
			break;
		case STATE_MESSAGES:
			/* a message that the user sent has another UID until the server has it */
			for (MessageMap::iterator it = m_known->begin(); it != m_known->end(); ++it) {
				if (it->second.m_fakeUid == m_fakeUid &&
				    it->second.m_sentMessageId == m_message.m_sentMessageId)
					m_message.m_fakeUid = m_fakeUid;
			}
			if ((m_message.m_states & MESSAGE_STATE_SENT) != 0 &&
			    (m_message.m_flags & MESSAGE_FLAG_SEEN) == 0)
				m_message.m_flags |= MESSAGE_FLAG_SEEN | MESSAGE_FLAG_SEEN_PENDING;
			if ((m_message.m_flags & MESSAGE_FLAG_SEEN) == 0 &&
			    m_message.m_kind != MESSAGE_KIND_PARTY && m_newCount != NULL)
				++*m_newCount;
			if (m_messageUid != 0)
				m_group->m_messages[m_messageUid] = m_message;
			m_messageUid = 0;
			m_fakeUid = 0;
			break;
		case STATE_TITLE:
			m_state = STATE_MESSAGES;
			break;
		}
		break;
	}
}

}
