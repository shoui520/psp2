/* The requests to the message servers that one thread makes, one at a time. */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include "json_value.h"
#include "mw_buffer.h"
#include "mw_util.h"
#include "web_api_request.h"
#include "web_api_requests.h"
#include "web_api_session.h"

namespace msgmw {

/* the value as one of that type, or NULL */
template<class T>
inline T *JsonCast(JsonValue *value, int type)
{
	return value != NULL && (value->GetType() & type) != 0 ? static_cast<T *>(value) : NULL;
}

template<class T>
inline T *JsonCast(const IntrusivePtr<JsonValue> &value, int type)
{
	if (value.Get() != NULL && (value->GetType() & type) != 0)
		return static_cast<T *>(value.Get());
	return NULL;
}

/* whether the server has other messages in the group, or other flags of them */
inline bool HasOtherMessages(const MessageGroup &group, const MessageGroup &other)
{
	return group.m_latestUid != other.m_latestUid ||
		group.m_messageCount != other.m_messageCount ||
		group.m_unseenCount != other.m_unseenCount ||
		group.m_usedCount != other.m_usedCount;
}

WebApiSession::WebApiSession() :
	m_initialized(false), m_context(-1), m_request(NULL), m_requestIndex(0), m_requestCount(1)
{
	m_mutex.Create("SceMsgMwWebApiSession");
}

void WebApiSession::Term()
{
	m_initialized = false;
	if (m_context >= 0)
		m_context = -1;
}

WebApiSession::~WebApiSession()
{
	Term();
}

int WebApiSession::Init(const SceNpOnlineId *onlineId, int context)
{
	m_onlineId = *onlineId;
	m_context = context;
	if (m_context < 0)
		return MSG_ERROR_INIT_FAILED;
	m_initialized = true;
	return 0;
}

int WebApiSession::Abort()
{
	ScopedLock lock(&m_mutex);

	if (m_request != NULL)
		return m_request->Abort();
	return MSG_ERROR_INIT_FAILED;
}

void WebApiSession::ResetProgress()
{
	m_requestIndex = 0;
	m_requestCount = 1;
}

void WebApiSession::SetRequestCount(SceUInt16 count)
{
	m_requestCount = count;
}

SceUInt32 WebApiSession::GetProgress(int isReceiving)
{
	ScopedLock lock(&m_mutex);
	SceUInt32 percent = 0;

	if (m_request != NULL)
		percent = m_request->GetProgress(0x1000, isReceiving);

	float done = (float)percent / 100.0f;
	double unit = 100.0 / m_requestCount;

	return (SceUInt32)(m_requestIndex * unit + unit * done);
}

int WebApiSession::GetErrorCode()
{
	Buffer buffer(0x4000);
	int size = m_request->Read(buffer.m_data, buffer.m_size);

	if (size >= 0) {
		IntrusivePtr<JsonObject> root(JsonCast<JsonObject>(
			JsonValue::Parse((const char *)buffer.m_data, size), JsonValue::TYPE_OBJECT));

		if (root.Get() != NULL) {
			IntrusivePtr<JsonObject> error(JsonCast<JsonObject>(
				root->GetMember("error"), JsonValue::TYPE_OBJECT));

			if (error.Get() != NULL) {
				IntrusivePtr<JsonNumber> code(JsonCast<JsonNumber>(
					error->GetMember("code"), JsonValue::TYPE_NUMBER));

				if (code.Get() != NULL)
					return (int)code->m_integer;
			}
		}
	}
	return 0;
}

int WebApiSession::Execute(WebApiRequest *request)
{
	if (!request->IsNeeded())
		return 0;
	{
		ScopedLock lock(&m_mutex);

		m_request = request;
	}

	int err;

	if (request->Create(m_context) >= 0) {
		if (request->Send() >= 0) {
			int status = 0;

			if (request->GetStatusCode(&status) >= 0) {
				switch (status) {
				case 200:
					err = MSG_ERROR_RECEIVE_RESPONSE;
					if (request->Receive() >= 0)
						err = 0;
					break;
				case 204:
					err = 0;
					break;
				case 400:
					err = MSG_ERROR_BAD_REQUEST;
					break;
				case 403:
					switch (GetErrorCode()) {
					case 0x206211:
						err = MSG_ERROR_SERVER_211;
						break;
					default:
						err = MSG_ERROR_FORBIDDEN;
						break;
					}
					break;
				case 409:
					switch (GetErrorCode()) {
					case 0x206185:
					case 0x205185:
					case 0x204185:
						err = MSG_ERROR_SERVER_185;
						break;
					case 0x206803:
						err = 0;
						break;
					case 0x206804:
						err = MSG_ERROR_SERVER_804;
						break;
					case 0x204800:
						err = MSG_ERROR_SERVER_800;
						break;
					default:
						err = MSG_ERROR_HTTP;
						break;
					}
					break;
				case 429:
					switch (GetErrorCode()) {
					case 0x20620B:
					case 0x20520B:
					case 0x20420B:
						err = MSG_ERROR_FORBIDDEN;
						break;
					default:
						err = MSG_ERROR_HTTP;
						break;
					}
					break;
				case 503:
					switch (GetErrorCode()) {
					case 0x206340:
					case 0x205340:
					case 0x204340:
						err = MSG_ERROR_SERVER_340;
						break;
					case 0x206302:
					case 0x205302:
					case 0x204302:
						err = MSG_ERROR_SERVER_302;
						break;
					case 0x206303:
					case 0x205303:
					case 0x204303:
						err = MSG_ERROR_SERVER_302;
						break;
					case 0x206341:
					case 0x205341:
					case 0x204341:
						err = MSG_ERROR_SERVER_341;
						break;
					default:
						err = MSG_ERROR_HTTP;
						break;
					}
					break;
				default:
					err = MSG_ERROR_HTTP;
					if (status >= 500 && status < 600)
						err = MSG_ERROR_SERVER;
					break;
				}
			} else {
				err = MSG_ERROR_HTTP;
			}
		} else {
			err = MSG_ERROR_SEND_REQUEST;
		}
	} else {
		err = MSG_ERROR_INIT_FAILED;
	}
	{
		ScopedLock lock(&m_mutex);

		m_request = NULL;
	}
	return err;
}

int WebApiSession::ListGroups(MessageGroupMap *oldGroups, MessageGroupMap *newGroups,
			      GroupIdMap *localIds, SceUInt64 *checkDate, SceUInt64 flags,
			      const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new ListGroupsRequest(newGroups, localIds, checkDate, flags,
								   onlineId));
	int err = Execute(request.Get());

	if (err != 0)
		return err;

	MessageMap known;

	for (MessageGroupMap::iterator it = newGroups->begin(); it != newGroups->end(); ++it) {
		MessageGroupMap::iterator old = oldGroups->find(it->first);

		if (old == oldGroups->end() ||
		    HasOtherMessages(old->second, it->second)) {
			request = new GetMessagesRequest(&known, it->second, &it->second, NULL,
							 GetMessagesRequest::FIELDS_DEFAULT, onlineId);
			err = Execute(request.Get());
			if (err != 0)
				break;
		}
	}
	return err;
}

int WebApiSession::GetGroups(MessageGroupMap *oldGroups, MessageGroupMap *newGroups,
			     GroupIdMap *localIds, int *newCount, const paf::string &onlineId)
{
	MessageMap none;
	int err = 0;

	for (MessageGroupMap::iterator it = newGroups->begin(); it != newGroups->end(); ++it) {
		MessageGroupMap::iterator old = oldGroups->find(it->first);
		bool needsGroup = old == oldGroups->end() ||
			it->second.m_updateDate != old->second.m_updateDate;
		IntrusivePtr<WebApiRequest> request;
		MessageGroup wanted;

		wanted.m_groupId = it->second.m_groupId;

		MessageMap *known = &none;

		if (old != oldGroups->end())
			known = &old->second.m_messages;

		bool hasOther = old == oldGroups->end() || HasOtherMessages(old->second, it->second);

		if (hasOther) {
			for (MessageMap::iterator message = it->second.m_messages.begin();
			     message != it->second.m_messages.end(); ++message) {
				if (known->find(message->first) == known->end()) {
					wanted.m_messages[message->first];
					if (wanted.m_messages.size() >= 10) {
						request = new GetMessagesRequest(known, wanted,
							&it->second, newCount,
							needsGroup ?
								GetMessagesRequest::FIELDS_BODY_AND_GROUP :
								GetMessagesRequest::FIELDS_BODY,
							onlineId);
						err = Execute(request.Get());
						needsGroup = false;
						if (err != 0)
							break;
						wanted.m_messages.clear();
					}
				}
			}
		}
		if ((request.Get() == NULL && needsGroup) || wanted.m_messages.size() != 0) {
			request = new GetMessagesRequest(known, wanted, &it->second, newCount,
				needsGroup ? GetMessagesRequest::FIELDS_BODY_AND_GROUP :
					GetMessagesRequest::FIELDS_BODY, onlineId);
			err = Execute(request.Get());
			if (err != 0)
				break;
			wanted.m_messages.clear();
		}
	}
	return err;
}

int WebApiSession::AddMembers(const GroupMembersParam *param, const paf::string &groupId,
			      int reserved, paf::string *newGroupId)
{
	IntrusivePtr<WebApiRequest> request(new AddMembersRequest(param, groupId, reserved, newGroupId));

	return Execute(request.Get());
}

int WebApiSession::LeaveGroup(const void *param, const paf::string &groupId,
			      const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new LeaveGroupRequest(param, groupId, onlineId));

	return Execute(request.Get());
}

int WebApiSession::SetGroupName(const GroupNameParam *param, const paf::string &groupId,
				const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new SetGroupNameRequest(param, groupId, onlineId));

	return Execute(request.Get());
}

int WebApiSession::SetMessagesFlags(const SceUInt64 *uids, SceUInt32 count, SceUInt32 flags,
				    const paf::string &groupId, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new SetMessagesFlagsRequest(uids, count, flags, groupId,
									 onlineId));
	int err = Execute(request.Get());

	if (err != 0) {
		int status = 0;

		if (request->GetStatusCode(&status) == 0 && status == 404)
			return 0;
	}
	return err;
}

int WebApiSession::DeleteMessages(const SceUInt64 *uids, SceUInt32 count,
				  const paf::string &groupId, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new DeleteMessagesRequest(uids, count, groupId, onlineId));

	return Execute(request.Get());
}

int WebApiSession::SetMessageFlags(SceUInt64 uid, SceUInt32 flags, const paf::string &groupId,
				   const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new SetMessageFlagsRequest(uid, flags, groupId, onlineId));

	return Execute(request.Get());
}

int WebApiSession::SendMessage(const SendParam *param, paf::string *groupId,
			       paf::string *sentMessageId, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new SendMessageRequest(param, groupId, sentMessageId,
								    onlineId));

	return Execute(request.Get());
}

int WebApiSession::GetAttachment(SceUInt64 groupId, SceUInt64 serialId, SceUInt64 uid,
				 const paf::string &onlineId, const paf::string &serverGroupId,
				 const char *name, MessagesDb *db)
{
	IntrusivePtr<WebApiRequest> request(new GetAttachmentRequest(groupId, serialId, uid, onlineId,
								      serverGroupId, name, db));

	return Execute(request.Get());
}

int WebApiSession::CheckUpdates(SceUInt64 groupDate, SceUInt64 gameDataDate, SceUInt64 systemDate,
				SceUInt32 *targets, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new CheckUpdatesRequest(groupDate, gameDataDate,
								     systemDate, targets, onlineId));

	return Execute(request.Get());
}

int WebApiSession::GetLastInvitation(paf::string *invitationId, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new GetLastInvitationRequest(onlineId, invitationId));

	return Execute(request.Get());
}

int WebApiSession::ListInvitations(InvitationMap *invitations, SceUInt64 flags,
				   const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new ListInvitationsRequest(invitations, onlineId));

	return Execute(request.Get());
}

int WebApiSession::GetInvitations(const InvitationMap *oldInvitations, InvitationMap *newInvitations,
				  SyncStatus *status, const paf::string &onlineId)
{
	paf::vector<paf::string> ids;

	for (InvitationMap::iterator it = newInvitations->begin(); it != newInvitations->end();) {
		if (oldInvitations->find(it->first) == oldInvitations->end())
			ids.push_back(it->first);
		++it;
		if (ids.size() >= 20 || (it == newInvitations->end() && ids.size() != 0)) {
			IntrusivePtr<WebApiRequest> request(new GetInvitationsRequest(newInvitations,
				status, ids, onlineId));
			int err = Execute(request.Get());

			if (err != 0)
				return err;
			ids.clear();
		}
	}
	return 0;
}

int WebApiSession::SetInvitationFlags(const paf::string &invitationId, SceUInt32 flags,
				      const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new SetInvitationFlagsRequest(invitationId, flags,
									   onlineId));

	return Execute(request.Get());
}

int WebApiSession::DeleteInvitation(const paf::string &invitationId,
				    const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new DeleteInvitationRequest(invitationId, onlineId));

	return Execute(request.Get());
}

int WebApiSession::ListGameData(GameDataMap *items, SceUInt64 *checkDate, SceUInt64 flags,
				const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new ListGameDataRequest(items, checkDate, flags,
								     onlineId));

	return Execute(request.Get());
}

int WebApiSession::GetGameData(GameDataMap *oldItems, GameDataMap *newItems, SyncStatus *status,
			       const paf::string &onlineId)
{
	for (GameDataMap::iterator it = newItems->begin(); it != newItems->end(); ++it) {
		if (oldItems->find(it->first) == oldItems->end()) {
			IntrusivePtr<WebApiRequest> request(new GetGameDataRequest(newItems, status,
				it->first, onlineId));
			int err = Execute(request.Get());

			if (err != 0)
				return err;
		}
	}
	return 0;
}

int WebApiSession::SetGameDataFlags(SceUInt64 itemId, SceUInt32 flags,
				    const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new SetGameDataFlagsRequest(itemId, flags, onlineId));

	return Execute(request.Get());
}

int WebApiSession::DeleteGameData(SceUInt64 itemId, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new DeleteGameDataRequest(itemId, onlineId));

	return Execute(request.Get());
}

int WebApiSession::ListSystemMessages(SystemMessageMap *messages, SceUInt64 *checkDate,
				      SceUInt64 flags, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new ListSystemMessagesRequest(messages, checkDate, flags,
									   onlineId));

	return Execute(request.Get());
}

int WebApiSession::GetSystemMessages(SystemMessageMap *oldMessages, SystemMessageMap *newMessages,
				     SyncStatus *status, const paf::string &onlineId)
{
	paf::string uids;
	SceUInt32 count = 0;

	for (SystemMessageMap::iterator it = newMessages->begin(); it != newMessages->end();) {
		if (oldMessages->find(it->first) == oldMessages->end()) {
			uids.append(FormatString(uids.length() == 0 ? "%llu" : ",%llu", it->first));
			++count;
		}
		++it;
		if (count >= 10 || (count != 0 && it == newMessages->end())) {
			IntrusivePtr<WebApiRequest> request(new GetSystemMessagesRequest(newMessages,
				status, uids, onlineId));
			int err = Execute(request.Get());

			if (err != 0)
				return err;
			uids.clear();
			count = 0;
		}
	}
	return 0;
}

int WebApiSession::SetSystemMessageFlags(const paf::string &uids, SceUInt32 flags,
					 const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new SetSystemMessageFlagsRequest(uids, flags, onlineId));

	return Execute(request.Get());
}

int WebApiSession::DeleteSystemMessages(const paf::string &uids, const paf::string &onlineId)
{
	IntrusivePtr<WebApiRequest> request(new DeleteSystemMessagesRequest(uids, onlineId));

	return Execute(request.Get());
}

}
