/* The request for the flags of the user's game data. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/string.h>
#include "directory_util.h"
#include "web_api_requests.h"

namespace msgmw {

ListGameDataRequest::ListGameDataRequest(GameDataMap *items, SceUInt64 *checkDate, SceUInt64 flags,
					 const paf::string &onlineId) :
	m_state(STATE_NONE), m_items(items), m_checkDate(checkDate), m_itemId(0)
{
	SetPath("/v1/users/%s/gameCustomData/items?fields=@default,lastCheckDate%s",
		onlineId.c_str(),
		(flags & WEB_API_FLAG_USE_CACHE) != 0 ? "" : "&ignoreCache=true");
}

ListGameDataRequest::~ListGameDataRequest()
{
}

int ListGameDataRequest::Receive()
{
	return ParseResponse(this);
}

void ListGameDataRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "items", STATE_ITEMS },
				{ "lastCheckDate", STATE_CHECK_DATE }
			};

			FindNamedValue(event, &m_state, names, 2);
			break;
		}
		case STATE_ITEMS: {
			const NamedValue names[] = {
				{ "itemId", STATE_ITEM_ID },
				{ "seenFlag", STATE_SEEN },
				{ "dataUsedFlag", STATE_USED }
			};

			FindNamedValue(event, &m_state, names, 3);
			break;
		}
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_ITEM_ID:
			m_itemId = sce_paf_atoll(event.text);
			m_state = STATE_ITEMS;
			break;
		case STATE_SEEN:
			m_item.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_SEEN : 0;
			m_state = STATE_ITEMS;
			break;
		case STATE_USED:
			m_item.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_USED : 0;
			m_state = STATE_ITEMS;
			break;
		case STATE_CHECK_DATE:
			*m_checkDate = ParseDateTime(event.text);
			m_state = STATE_NONE;
			break;
		}
		break;
	case EVENT_ARRAY_END:
		if (m_state == STATE_ITEMS)
			m_state = STATE_NONE;
		break;
	case EVENT_OBJECT_BEGIN:
		m_item = GameData();
		break;
	case EVENT_OBJECT_END:
		if (m_itemId > 0) {
			(*m_items)[m_itemId] = m_item;
			m_itemId = 0;
		}
		break;
	}
}

}
