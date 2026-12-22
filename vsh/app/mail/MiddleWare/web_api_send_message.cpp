/* The request that sends a message. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include "directory_util.h"
#include "mw_util.h"
#include "web_api_requests.h"

namespace msgmw {

SendMessageRequest::SendMessageRequest(const SendParam *param, paf::string *groupId,
				       paf::string *sentMessageId, const paf::string &onlineId) :
	m_state(STATE_NONE), m_needed(false), m_groupId(groupId), m_sentMessageId(sentMessageId),
	m_param(param), m_onlineId(onlineId), m_apiGroup(API_GROUP_MESSAGING)
{
	switch (m_param->target) {
	case SendParam::TARGET_GROUP:
		SetPath("/v1/messageGroups/%s/messages", groupId->c_str());
		break;
	case SendParam::TARGET_ONLINE_IDS:
	case SendParam::TARGET_NP_IDS:
		switch (m_param->kind) {
		case MESSAGE_KIND_TEXT:
		case MESSAGE_KIND_IMAGE:
		case MESSAGE_KIND_8:
		case MESSAGE_KIND_9:
		case MESSAGE_KIND_VOICE:
		case MESSAGE_KIND_CALENDAR:
			SetPath("/v1/messageGroups");
			break;
		case MESSAGE_KIND_INVITATION:
			SetPath("/v1/legacy/users/%s/invitations", onlineId.c_str());
			m_apiGroup = API_GROUP_SESSION_INVITATION;
			break;
		case MESSAGE_KIND_GAME_DATA:
			SetPath("/v1/gameCustomDataForLegacy/items");
			m_apiGroup = API_GROUP_GAME_CUSTOM_DATA;
			break;
		default:
			break;
		}
		break;
	default:
		break;
	}
	AssignFormat(&m_contentType, "multipart/mixed; boundary=\"%s\"", m_param->boundary);
	m_needed = sce_paf_strlen(m_path.c_str()) != 0;
}

SendMessageRequest::~SendMessageRequest()
{
}

SceSize SendMessageRequest::GetContentLength()
{
	SceSize size = 0;

	FileExists(m_param->path, &size);
	return size;
}

const char *SendMessageRequest::GetContentType() const
{
	return m_contentType.c_str();
}

int SendMessageRequest::Send()
{
	Buffer buffer(0x8000);
	void *data = buffer.m_data;
	SceSize size = buffer.m_size;
	FileStream file;

	if (!file.Open(m_param->path, FileStream::OPEN_READ))
		return MSG_ERROR_FILE;

	/* the last byte goes alone: until then the request can be aborted */
	SceSize rest = file.GetSize() - 1;

	while (rest != 0) {
		SceSize chunk = size < rest ? size : rest;
		int result = file.Read(data, chunk);

		if (result < 0)
			return result;
		result = Write(data, chunk);
		if (result < 0)
			return result;
		rest -= chunk;
	}

	int result = file.Read(data, 1);

	if (result < 0)
		return result;
	result = Write(data, 1);
	return result < 0 ? result : 0;
}

int SendMessageRequest::Receive()
{
	return ParseResponse(this);
}

void SendMessageRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (m_state == STATE_NONE) {
			const NamedValue names[] = {
				{ "messageGroupId", STATE_GROUP_ID },
				{ "messageGroupModifiedDate", STATE_UPDATE_DATE },
				{ "sentMessageId", STATE_SENT_MESSAGE_ID }
			};

			FindNamedValue(event, &m_state, names, 3);
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_GROUP_ID:
			m_groupId->assign(event.text, event.length);
			m_state = STATE_NONE;
			break;
		case STATE_UPDATE_DATE:
			m_state = STATE_NONE;
			break;
		case STATE_SENT_MESSAGE_ID:
			m_sentMessageId->assign(event.text, event.length);
			m_state = STATE_NONE;
			break;
		}
		break;
	}
}

}
