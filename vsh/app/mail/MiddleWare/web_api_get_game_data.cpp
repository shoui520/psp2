/* The request for a game datum with all it has. */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/string.h>
#include <std/vector>
#include "directory_util.h"
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

static const char TITLE_ID_SUFFIX[] = "_00";

GetGameDataRequest::GetGameDataRequest(GameDataMap *items, SyncStatus *status, SceUInt64 itemId,
				       const paf::string &onlineId) :
	m_state(STATE_NONE), m_itemId(0), m_items(items), m_status(status), m_onlineId(onlineId)
{
	SetPath("/v1/users/%s/gameCustomData/items/%llu/message?fields=@default,gameDataDetail,"
		"npTitleDetail,message,toOnlineIds,attachmentDetail,postType",
		onlineId.c_str(), itemId);
}

GetGameDataRequest::~GetGameDataRequest()
{
}

int GetGameDataRequest::Receive()
{
	return ParseResponse(this);
}

void GetGameDataRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "item", STATE_ITEM }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_ITEM: {
			const NamedValue names[] = {
				{ "itemId", STATE_ITEM_ID },
				{ "fromUser", STATE_FROM_USER },
				{ "transferredFromPS3", STATE_FROM_PS3 },
				{ "toOnlineIds", STATE_TO_ONLINE_IDS },
				{ "seenFlag", STATE_SEEN },
				{ "datausedFlag", STATE_USED },
				{ "messageSubject", STATE_SUBJECT },
				{ "receivedDate", STATE_DATE },
				{ "contentKeys", STATE_CONTENT_KEYS },
				{ "message", STATE_MESSAGE },
				{ "gameDataDetail", STATE_GAME_DATA },
				{ "npTitleDetail", STATE_TITLE },
				{ "sentMessageId", STATE_SENT_MESSAGE_ID },
				{ "attachmentDetail", STATE_ATTACHMENT },
				{ "postType", STATE_POST_TYPE }
			};

			FindNamedValue(event, &m_state, names, 15);
			break;
		}
		case STATE_FROM_USER: {
			const NamedValue names[] = {
				{ "onlineId", STATE_ONLINE_ID }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_GAME_DATA: {
			const NamedValue names[] = {
				{ "expiredDate", STATE_EXPIRED_DATE },
				{ "availablePlatforms", STATE_PLATFORMS }
			};

			FindNamedValue(event, &m_state, names, 2);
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
		case STATE_ATTACHMENT: {
			const NamedValue names[] = {
				{ "type", STATE_ATTACHMENT_TYPE },
				{ "value", STATE_ATTACHMENT_VALUE }
			};

			FindNamedValue(event, &m_state, names, 2);
			break;
		}
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_ITEM_ID:
			m_itemId = sce_paf_atoll(event.text);
			m_state = STATE_ITEM;
			break;
		case STATE_FROM_PS3:
			m_item.m_states |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_STATE_FROM_PS3 : 0;
			m_state = STATE_ITEM;
			break;
		case STATE_SEEN:
			m_item.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_SEEN : 0;
			m_state = STATE_ITEM;
			break;
		case STATE_USED:
			m_item.m_flags |= sce_paf_strncmp(event.text, "true", event.length) == 0 ?
				MESSAGE_FLAG_USED : 0;
			m_state = STATE_ITEM;
			break;
		case STATE_SUBJECT:
			m_item.m_subject.assign(event.text, event.length);
			m_state = STATE_ITEM;
			break;
		case STATE_DATE:
			m_item.m_date = ParseDateTime(event.text);
			m_state = STATE_ITEM;
			break;
		case STATE_MESSAGE:
			m_item.m_message.assign(event.text, event.length);
			m_state = STATE_ITEM;
			break;
		case STATE_SENT_MESSAGE_ID:
			m_item.m_sentMessageId.assign(event.text, event.length);
			m_state = STATE_ITEM;
			break;
		case STATE_ONLINE_ID:
			m_item.m_onlineId.assign(event.text, event.length);
			m_state = STATE_FROM_USER;
			break;
		case STATE_TO_ONLINE_IDS:
			m_toOnlineIds.push_back(paf::string(event.text, event.length));
			break;
		case STATE_CONTENT_KEYS:
			m_item.m_states |= sce_paf_strncmp(event.text, "index-icon-0", event.length) == 0 ?
				MESSAGE_STATE_INDEX_ICON : 0;
			break;
		case STATE_EXPIRED_DATE:
			m_item.m_expiredDate = ParseDateTime(event.text);
			m_state = STATE_GAME_DATA;
			break;
		case STATE_PLATFORMS:
			m_item.m_platforms.append(FormatString(",%s", ToLower(event.text).c_str()));
			break;
		case STATE_TITLE_ID:
			m_item.m_npTitleId.assign(event.text, event.length);
			if (m_item.m_npTitleId.find(TITLE_ID_SUFFIX, 0,
						  sce_paf_strlen(TITLE_ID_SUFFIX)) == paf::string::npos)
				m_item.m_npTitleId.append(TITLE_ID_SUFFIX);
			m_state = STATE_TITLE;
			break;
		case STATE_TITLE_NAME:
			m_item.m_npTitleName.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_COMM_ID:
			m_item.m_npCommId.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_CONTENT_ID:
			m_item.m_contentId.assign(event.text, event.length);
			m_state = STATE_TITLE;
			break;
		case STATE_ATTACHMENT_TYPE:
			m_item.m_states |= sce_paf_strncmp(event.text, "url", event.length) == 0 ?
				MESSAGE_STATE_URL : 0;
			m_state = STATE_ATTACHMENT;
			break;
		case STATE_ATTACHMENT_VALUE:
			m_state = STATE_ATTACHMENT;
			break;
		case STATE_POST_TYPE:
			m_item.m_states |= sce_paf_strncmp(event.text, "1", event.length) == 0 ?
				MESSAGE_STATE_NO_LAUNCH : 0;
			m_state = STATE_ITEM;
			break;
		}
		break;
	case EVENT_ARRAY_END:
		switch (m_state) {
		case STATE_TO_ONLINE_IDS:
		case STATE_CONTENT_KEYS:
			m_state = STATE_ITEM;
			break;
		case STATE_PLATFORMS:
			m_state = STATE_GAME_DATA;
			break;
		}
		break;
	case EVENT_OBJECT_END:
		switch (m_state) {
		case STATE_ITEM:
			if (m_itemId > 0) {
				if (m_item.m_onlineId == m_onlineId) {
					m_item.m_states |= MESSAGE_STATE_SENT;
					/* what one sends to oneself is received, too */
					for (paf::vector<paf::string>::iterator it = m_toOnlineIds.begin();
					     it != m_toOnlineIds.end(); it++) {
						if (*it == m_onlineId) {
							m_item.m_states ^= MESSAGE_STATE_SENT;
							break;
						}
					}
				}
				m_item.m_platforms.append(",");
				if ((m_item.m_flags & MESSAGE_FLAG_SEEN) == 0) {
					++m_status->m_gameDataCount;
					if ((m_item.m_expiredDate == 0 ||
					     m_item.m_expiredDate >= GetCurrentTick()) &&
					    (m_item.m_flags & MESSAGE_FLAG_USED) == 0 &&
					    (m_item.m_states & MESSAGE_STATE_NO_LAUNCH) == 0 &&
					    m_item.m_platforms.find(",psvita,", 0, sce_paf_strlen(",psvita,")) != paf::string::npos)
						sceAppMgrSendSystemEvent2(
							m_item.m_npTitleId.substr(0, 9).c_str(),
							m_item.m_npCommId.c_str(),
							SYSTEM_EVENT_NEW_MESSAGE);
				}
				(*m_items)[m_itemId] = m_item;
				m_itemId = 0;
			}
			m_state = STATE_NONE;
			break;
		case STATE_FROM_USER:
		case STATE_GAME_DATA:
		case STATE_TITLE:
		case STATE_ATTACHMENT:
			m_state = STATE_ITEM;
			break;
		}
		break;
	}
}

}
