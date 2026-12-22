/* The request for messages of the system with all they have. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/string.h>
#include "directory_util.h"
#include "web_api_requests.h"

namespace msgmw {

static const char TITLE_ID_SUFFIX[] = "_00";

GetSystemMessagesRequest::GetSystemMessagesRequest(SystemMessageMap *messages, SyncStatus *status,
						   const paf::string &uids,
						   const paf::string &onlineId) :
	m_state(STATE_NONE), m_messages(messages), m_status(status), m_messageUid(0)
{
	SetPath("/v1/users/%s/systemMessages/messages?toPlatform=PSVITA&fields=@default,openFlag,"
		"contentKeys&messageUid=%s", onlineId.c_str(), uids.c_str());
}

GetSystemMessagesRequest::~GetSystemMessagesRequest()
{
}

int GetSystemMessagesRequest::Receive()
{
	return ParseResponse(this);
}

void GetSystemMessagesRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "systemMessages", STATE_MESSAGES }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_MESSAGES: {
			const NamedValue names[] = {
				{ "messageUid", STATE_MESSAGE_UID },
				{ "fromUser", STATE_FROM_USER },
				{ "seenFlag", STATE_SEEN },
				{ "openFlag", STATE_OPENED },
				{ "messageKind", STATE_KIND },
				{ "receivedDate", STATE_DATE },
				{ "messageSubject", STATE_SUBJECT },
				{ "sentMessageId", STATE_SENT_MESSAGE_ID },
				{ "systemGroupName", STATE_GROUP_NAME },
				{ "contentKeys", STATE_CONTENT_KEYS },
				{ "expiredDate", STATE_EXPIRED_DATE },
				{ "npTitleDetail", STATE_TITLE },
				{ "avatarUrl", STATE_AVATAR_URL },
				{ "body", STATE_BODY }
			};

			FindNamedValue(event, &m_state, names, 14);
			break;
		}
		case STATE_FROM_USER: {
			const NamedValue names[] = {
				{ "displayName", STATE_DISPLAY_NAME }
			};

			FindNamedValue(event, &m_state, names, 1);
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
		case STATE_MESSAGE_UID:
			m_messageUid = sce_paf_atoll(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_SEEN:
			m_message.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_SEEN : 0;
			m_state = STATE_MESSAGES;
			break;
		case STATE_OPENED:
			m_message.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_OPENED : 0;
			m_state = STATE_MESSAGES;
			break;
		case STATE_KIND:
			m_message.m_kind = sce_paf_atoi(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_DATE:
			m_message.m_date = ParseDateTime(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_SUBJECT:
			m_message.m_subject.assign(event.text, event.length);
			m_state = STATE_MESSAGES;
			break;
		case STATE_SENT_MESSAGE_ID:
			m_message.m_sentMessageId.assign(event.text, event.length);
			m_state = STATE_MESSAGES;
			break;
		case STATE_GROUP_NAME:
			m_message.m_groupName.assign(event.text, event.length);
			m_state = STATE_MESSAGES;
			break;
		case STATE_EXPIRED_DATE:
			m_message.m_expiredDate = ParseDateTime(event.text);
			m_state = STATE_MESSAGES;
			break;
		case STATE_AVATAR_URL:
			m_message.m_avatarUrl.assign(event.text, event.length);
			m_state = STATE_MESSAGES;
			break;
		case STATE_BODY:
			m_message.m_body.assign(event.text, event.length);
			m_state = STATE_MESSAGES;
			break;
		case STATE_DISPLAY_NAME:
			m_message.m_displayName.assign(event.text, event.length);
			m_state = STATE_FROM_USER;
			break;
		case STATE_CONTENT_KEYS:
			m_message.m_states |= sce_paf_strncmp(event.text, "index-icon-0", event.length) == 0 ?
				MESSAGE_STATE_INDEX_ICON : 0;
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
			m_message = SystemMessage();
		break;
	case EVENT_OBJECT_END:
		switch (m_state) {
		case STATE_MESSAGES:
			if (m_messageUid > 0) {
				if ((m_message.m_flags & MESSAGE_FLAG_SEEN) == 0)
					++m_status->m_systemCount;
				(*m_messages)[m_messageUid] = m_message;
				m_messageUid = 0;
			}
			break;
		case STATE_FROM_USER:
		case STATE_TITLE:
			m_state = STATE_MESSAGES;
			break;
		}
		break;
	}
}

}
