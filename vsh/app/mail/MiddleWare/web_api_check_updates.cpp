/* The request for what has something new. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <rtc.h>
#include <std/string>
#include "command_request.h"
#include "directory_util.h"
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

CheckUpdatesRequest::CheckUpdatesRequest(SceUInt64 groupDate, SceUInt64 gameDataDate,
					 SceUInt64 systemDate, SceUInt32 *targets,
					 const paf::string &onlineId) :
	m_state(STATE_NONE), m_targets(targets)
{
	const struct {
		SceUInt64 date;
		const char *name;
	} dates[] = {
		{ groupDate, "?grpMsgUpdDate=" },
		{ gameDataDate, "&gcdMsgUpdDate=" },
		{ systemDate, "&sysMsgUpdDate=" }
	};
	paf::string query;

	for (SceUInt32 i = 0; i < 3; ++i) {
		SceRtcTick tick;
		char text[128];

		tick.tick = dates[i].date;
		sceRtcFormatRFC3339(text, &tick, 0);
		query.append(FormatString("%s%s", dates[i].name, text));
	}
	SetPath("/v1/users/%s/messageUpdateStatus%s", onlineId.c_str(), query.c_str());
}

CheckUpdatesRequest::~CheckUpdatesRequest()
{
}

int CheckUpdatesRequest::Receive()
{
	return ParseResponse(this);
}

void CheckUpdatesRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "messageService", STATE_SERVICE }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_SERVICE: {
			const NamedValue names[] = {
				{ "groupMessaging", STATE_GROUPS },
				{ "gameCustomData", STATE_GAME_DATA },
				{ "systemMessage", STATE_SYSTEM }
			};

			FindNamedValue(event, &m_state, names, 3);
			break;
		}
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_GROUPS:
			if (sce_paf_strncmp(event.text, "false", event.length) == 0 &&
			    (*m_targets & SYNC_TARGET_GROUPS) != 0)
				*m_targets ^= SYNC_TARGET_GROUPS;
			m_state = STATE_SERVICE;
			break;
		case STATE_GAME_DATA:
			if (sce_paf_strncmp(event.text, "false", event.length) == 0 &&
			    (*m_targets & SYNC_TARGET_GAME_DATA) != 0)
				*m_targets ^= SYNC_TARGET_GAME_DATA;
			m_state = STATE_SERVICE;
			break;
		case STATE_SYSTEM:
			if (sce_paf_strncmp(event.text, "false", event.length) == 0 &&
			    (*m_targets & SYNC_TARGET_SYSTEM) != 0)
				*m_targets ^= SYNC_TARGET_SYSTEM;
			m_state = STATE_SERVICE;
			break;
		}
		break;
	case EVENT_OBJECT_END:
		if (m_state == STATE_SERVICE)
			m_state = STATE_NONE;
		break;
	}
}

}
