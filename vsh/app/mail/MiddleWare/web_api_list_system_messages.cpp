/* The request for the flags of the system's messages. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/string.h>
#include "directory_util.h"
#include "web_api_requests.h"

namespace msgmw {

ListSystemMessagesRequest::ListSystemMessagesRequest(SystemMessageMap *messages,
						     SceUInt64 *checkDate, SceUInt64 flags,
						     const paf::string &onlineId) :
	m_state(STATE_NONE), m_messages(messages), m_checkDate(checkDate), m_messageUid(0)
{
	SetPath("/v1/users/%s/systemMessages/messages?toPlatform=PSVITA&fields=messageUid,seenFlag,"
		"openFlag,lastCheckDate%s", onlineId.c_str(),
		(flags & WEB_API_FLAG_USE_CACHE) != 0 ? "" : "&ignoreCache=true");
}

ListSystemMessagesRequest::~ListSystemMessagesRequest()
{
}

int ListSystemMessagesRequest::Receive()
{
	return ParseResponse(this);
}

void ListSystemMessagesRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "systemMessages", STATE_MESSAGES },
				{ "lastCheckDate", STATE_CHECK_DATE }
			};

			FindNamedValue(event, &m_state, names, 2);
			break;
		}
		case STATE_MESSAGES: {
			const NamedValue names[] = {
				{ "messageUid", STATE_MESSAGE_UID },
				{ "seenFlag", STATE_SEEN },
				{ "openFlag", STATE_OPENED }
			};

			FindNamedValue(event, &m_state, names, 3);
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
		case STATE_CHECK_DATE:
			*m_checkDate = ParseDateTime(event.text);
			m_state = STATE_NONE;
			break;
		}
		break;
	case EVENT_ARRAY_END:
		if (m_state == STATE_MESSAGES)
			m_state = STATE_NONE;
		break;
	case EVENT_OBJECT_BEGIN:
		if (m_state == STATE_MESSAGES)
			m_message = SystemMessage();
		break;
	case EVENT_OBJECT_END:
		if (m_state == STATE_MESSAGES && m_messageUid > 0) {
			(*m_messages)[m_messageUid] = m_message;
			m_messageUid = 0;
		}
		break;
	}
}

}
