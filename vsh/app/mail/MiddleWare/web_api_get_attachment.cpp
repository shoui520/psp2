/* The request for a message's attachment. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include "directory_util.h"
#include "messages_db.h"
#include "mw_buffer.h"
#include "web_api_requests.h"

namespace msgmw {

GetAttachmentRequest::GetAttachmentRequest(SceUInt64 groupId, SceUInt64 uid, SceUInt64 serialId,
					   const paf::string &onlineId,
					   const paf::string &serverGroupId, const char *name,
					   MessagesDb *db) :
	m_groupId(groupId), m_serialId(serialId), m_name(name), m_db(db),
	m_apiGroup(API_GROUP_MESSAGING), m_state(STATE_NONE), m_isText(false)
{
	switch (m_groupId & ~0xFFFFULL) {
	case LOCAL_GROUP_INVITATIONS: {
		paf::string invitationId;

		if (db->GetInvitationId(serialId, &invitationId) == 0)
			SetPath("/v1/users/%s/invitations/%s/%s", onlineId.c_str(),
				invitationId.c_str(), name);
		m_apiGroup = API_GROUP_SESSION_INVITATION;
		break;
	}
	case LOCAL_GROUP_GAME_DATA:
		SetPath("/v1/users/%s/gameCustomData/items/%llu/%s", onlineId.c_str(), uid, name);
		m_apiGroup = API_GROUP_GAME_CUSTOM_DATA;
		break;
	case LOCAL_GROUP_ROW_IDS:
		break;
	case LOCAL_GROUP_SYSTEM:
		SetPath("/v1/users/%s/systemMessages/messages/%llu?contentKey=%s", onlineId.c_str(),
			uid, name);
		if (sce_paf_strncmp(name, "systemMessage", sce_paf_strlen("systemMessage")) == 0)
			m_isText = true;
		break;
	default:
		SetPath("/v1/messageGroups/%s/messages/%llu?contentKey=%s", serverGroupId.c_str(),
			uid, name);
		break;
	}
}

GetAttachmentRequest::~GetAttachmentRequest()
{
}

inline int GetAttachmentRequest::ReceiveText(IntrusivePtr<FileStream> &stream)
{
	Buffer buffer(0x8000);
	char *data = (char *)buffer.m_data;
	SceSize size = buffer.m_size;
	int result;

	while ((result = Read(data, size)) > 0)
		Parse(data, result);
	if (result < 0)
		return result;

	int written = stream->Write(m_text.c_str(), m_text.length());

	if (written < 0)
		return written;
	return 0;
}

inline int GetAttachmentRequest::ReceiveFile(IntrusivePtr<FileStream> &stream)
{
	Buffer buffer(0x8000);
	void *data = buffer.m_data;
	SceSize size = buffer.m_size;
	int result = 0;

	for (;;) {
		if (m_aborted)
			break;
		result = Read(data, size);
		if (result <= 0)
			break;

		int written = stream->Write(data, result);

		if (written < 0)
			return written;
	}
	if (result < 0)
		return result;
	return 0;
}

int GetAttachmentRequest::Receive()
{
	paf::string type;

	if (GetResponseType(&type) >= 0) {
		SceSize end = type.find(';');

		if (end != paf::string::npos)
			type = type.substr(0, end);
	} else {
		type = "application/octet-stream";
	}

	MessagesDb *db = m_db;
	SceUInt32 size = 0;

	if (GetResponseLength(&size) < 0)
		size = 0x100000;
	{
		IntrusivePtr<FileStream> stream;
		int err = db->CreateAttachment(m_groupId, m_serialId, m_name.c_str(), type.c_str(), size,
					       &stream);

		if (err != 0)
			return err;
		if (m_isText)
			err = ReceiveText(stream);
		else
			err = ReceiveFile(stream);
		if (err < 0)
			return err;
	}
	if (m_aborted)
		return MSG_ERROR_CANCELED;
	return db->FinishAttachment(m_groupId, m_serialId, m_name.c_str(), size);
}

void GetAttachmentRequest::OnEvent(const Event &event)
{
	switch (event.type) {
	case EVENT_KEY:
		if (event.valueType != VALUE_STRING)
			break;
		switch (m_state) {
		case STATE_NONE: {
			const NamedValue names[] = {
				{ "systemMessage", STATE_MESSAGE }
			};

			FindNamedValue(event, &m_state, names, 1);
			break;
		}
		case STATE_MESSAGE: {
			const NamedValue names[] = {
				{ "urlLink", STATE_URL },
				{ "extendBody", STATE_BODY }
			};

			FindNamedValue(event, &m_state, names, 2);
			break;
		}
		}
		break;
	case EVENT_VALUE:
		switch (m_state) {
		case STATE_URL:
			m_text.assign(event.text, event.length);
			m_state = STATE_MESSAGE;
			break;
		case STATE_BODY:
			m_text.assign(event.text, event.length);
			m_state = STATE_MESSAGE;
			break;
		}
		break;
	}
}

}
