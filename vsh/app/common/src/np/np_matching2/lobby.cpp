/*
 * SceNpMatching2: a lobby the title joined, a session of its own on the lobby's connection.
 */

#include "np_matching2_internal.h"

Lobby::Lobby(SceNpMatching2WorldNumber worldNumber, SceNpMatching2LobbyNumber lobbyNumber)
	: Session(SESSION_KIND_LOBBY, worldNumber, lobbyNumber, 0), m_state(0)
{
	sceClibMemset(&m_lobby, 0, sizeof(m_lobby));
}

Lobby::~Lobby()
{
	npMatching2FreeLobbyDataInternal(&m_lobby);
}

int Lobby::visit(CtxVisitor *visitor)
{
	return visitor->visitLobby(this);
}

int Lobby::accept(CtxVisitor *visitor)
{
	return visitor->visitLobby(this);
}

int Lobby::handleSetDataInternalReply(const void *data, SceSize size, void *param,
	SceUInt32 paramNum, ServerDataSet *serverData)
{
	return 0;
}

int Lobby::handleDataInternalUpdated(const void *data, SceSize size)
{
	return 0;
}

int Lobby::handleMemberDataInternalUpdated(const void *data, SceSize size)
{
	return 0;
}

int Lobby::handleMemberJoined(const void *data, SceSize size)
{
	struct NpMatching2LobbyMemberDataInternalElement *element =
		(struct NpMatching2LobbyMemberDataInternalElement *)npMatching2Malloc(sizeof(*element));
	int ret;

	if (element == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	LobbyMemberElementPtr member(element);
	Ticket *ticket = new Ticket;

	if (ticket == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(ticket);
	SceNpMatching2PresenceOptionData optData;

	sceClibMemset(&optData, 0, sizeof(optData));
	ret = _sceNpMatching2ParsePushLobbyMemberJoinPresence(data, size, 0, element, ticket->getTicket(),
		&optData);
	if (ret < 0)
		return ret;
	/* the server is told with the ticket the notification brought */
	if (ticket->getTicket()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_LOBBY_JOINED, serverData);

		acceptParent(&visitor);
	}
	if (s_eventCallback != NULL) {
		LobbyMemberUpdateEvent event(getWorldNumber(), getLobbyNumber());

		ret = event.init(0, element, &optData);
		if (ret >= 0) {
			LobbyEventVisitor visitor(SCE_NP_MATCHING2_LOBBY_EVENT_MEMBER_JOINED, &event,
				s_eventCallback, s_eventCallbackArg);

			acceptParent(&visitor);
		}
	}
	return ret;
}

int Lobby::handleMemberLeft(const void *data, SceSize size)
{
	Ticket *ticket = new Ticket;
	SceNpMatching2EventCause cause;
	SceNpMatching2PresenceOptionData optData;
	SceNpId npId;
	struct NpMatching2LobbyMemberDataInternalElement member;
	int ret;

	if (ticket == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(ticket);

	sceClibMemset(&member, 0, sizeof(member));
	cause = 0;
	sceClibMemset(&optData, 0, sizeof(optData));
	ret = _sceNpMatching2ParsePushLobbyMemberLeavePresence(data, size, 0, &member, &cause,
		ticket->getTicket(), &optData);
	if (ret < 0)
		return ret;
	if (ticket->getTicket()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_LOBBY_LEFT, serverData);

		acceptParent(&visitor);
	}
	if (s_eventCallback != NULL) {
		LobbyMemberUpdateEvent event(getWorldNumber(), getLobbyNumber());

		/* npId is never set: the member's id goes to the title as the stack left it */
		sceClibMemcpy_safe(&member.npId, &npId, sizeof(member.npId));
		ret = event.init(cause, &member, &optData);
		if (ret >= 0) {
			LobbyEventVisitor visitor(SCE_NP_MATCHING2_LOBBY_EVENT_MEMBER_LEFT, &event,
				s_eventCallback, s_eventCallbackArg);

			acceptParent(&visitor);
		}
	}
	return ret;
}

/* the lobby's notification that the title itself left it */
int Lobby::handleOwnerChanged(const void *data, SceSize size)
{
	Ticket *ticket = new Ticket;
	SceNpMatching2EventCause cause;
	SceNpMatching2LobbyMemberId memberId;
	SceNpMatching2PresenceOptionData optData;
	SceNpId npId;
	int ret;

	if (ticket == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(ticket);

	memberId = 0;
	sceClibMemset(&optData, 0, sizeof(optData));
	ret = npMatching2DecodeLobbyLeftNotify(data, size, &memberId, &npId, &cause,
		ticket->getTicket(), &optData);
	if (ret >= 0 && ticket->getTicket()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_LOBBY_LEFT, serverData);

		acceptParent(&visitor);
	}
	return ret;
}

int Lobby::handleMessage(const void *data, SceSize size, SceUShort16 type, SceUChar8 option)
{
	SceUChar8 filtered = 0;
	SceNpMatching2LobbyMemberId memberId;
	int withDestination;
	void *msg;
	SceSize msgLen;
	SceNpId npId;
	struct NpMatching2OptionElement element;
	SceUChar8 destination[64];
	int ret;

	sceClibMemset(&element, 0, sizeof(element));
	sceClibMemset(&element, 0, sizeof(element));
	if (type != NP_MATCHING2_COMMAND_LOBBY_CHAT_MESSAGE)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	msg = NULL;
	msgLen = 0;
	memberId = 0;
	withDestination = 0;
	ret = _sceNpMatching2ParsePushLobbyChatMessage(data, size, &npId, &memberId, destination,
		&withDestination, &msg, &msgLen, &element, &filtered);
	if (ret >= 0)
		ret = postMessage(memberId, element.withNpId != 0 ? &element.npId : NULL,
			SCE_NP_MATCHING2_LOBBY_MSG_EVENT_CHAT_MESSAGE, element.data, destination,
			filtered == 2, msg, msgLen, option);
	if (msg != NULL)
		npMatching2Free(msg);
	return ret;
}

int Lobby::handleDestroyed(const void *data, SceSize size)
{
	Ticket *ticket = new Ticket;
	SceNpMatching2EventCause cause;
	SceNpMatching2PresenceOptionData optData;
	int ret;

	if (ticket == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> serverData(ticket);

	cause = 0;
	sceClibMemset(&optData, 0, sizeof(optData));
	ret = _sceNpMatching2ParsePushLobbyDeletePresence(data, size, &cause, ticket->getTicket(),
		&optData);
	if (ret < 0)
		return ret;

	LobbyUpdateEvent event(getWorldNumber(), getLobbyNumber());

	ret = event.init(cause, SCE_NP_MATCHING2_ERROR_SESSION_DESTROYED);
	if (ret < 0)
		return ret;
	if (ticket->getTicket()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_LOBBY_CLOSED, serverData);

		acceptParent(&visitor);
	}
	if (s_eventCallback != NULL) {
		LobbyEventVisitor visitor(SCE_NP_MATCHING2_LOBBY_EVENT_LOBBY_DESTROYED, &event,
			s_eventCallback, s_eventCallbackArg);

		acceptParent(&visitor);
	}
	leave(SCE_NP_MATCHING2_ERROR_SESSION_DESTROYED);
	return 0;
}

int Lobby::postMessage(SceNpMatching2LobbyMemberId srcMemberId, const SceNpId *srcMember,
	SceNpMatching2Event event, SceNpMatching2CastType castType, const void *multicastTarget,
	bool filtered, const void *msg, SceSize msgLen, SceUChar8 source)
{
	int ret;

	if (s_messageCallback == NULL)
		return 0;

	LobbyMessageEvent message(getWorldNumber(), getLobbyNumber());

	ret = message.init(castType, getReplyType(), multicastTarget, filtered, msg, msgLen,
		srcMember);
	if (ret < 0)
		return ret;

	LobbyMessageVisitor visitor(source, srcMemberId, event, &message, s_messageCallback,
		s_messageCallbackArg);

	acceptParent(&visitor);
	return 0;
}

/* the lobby entered: the session key, the lobby and the title's own member */
int Lobby::handleCreateJoinReply(const void *data, SceSize size, const NpMatching2ServerData *key,
	ServerDataSet *serverData)
{
	struct NpMatching2LobbyMemberDataInternalElement *element =
		(struct NpMatching2LobbyMemberDataInternalElement *)npMatching2Malloc(sizeof(*element));
	NpMatching2ServerData sessionKey;
	NpMatching2ServerData targetData;
	int ret;

	if (element == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	LobbyMemberElementPtr member(element);

	sceClibMemset(&sessionKey, 0, sizeof(sessionKey));
	ret = npMatching2DecodeEnterLobbyReply(data, size, 0, &sessionKey,
		serverData != NULL ? serverData->getTicket() : NULL, &targetData, &m_lobby, element);
	if (ret >= 0) {
		ret = setSessionKey(key, &sessionKey);
		if (ret >= 0) {
			m_replyType = member.m_object->memberId;
			m_requestType = member.m_object->memberId;
			m_notifyType = m_lobby.notifyType;
		}
	}
	return ret;
}

int Lobby::handleEnterReply(const void *data, SceSize size, const NpMatching2ServerData *key,
	SceNpMatching2ServerId serverId, void **roomData, void **lobbyData,
	ServerDataSet *serverData)
{
	SceNpMatching2LobbyMemberId memberId;
	SceNpMatching2LobbyDataInternal *lobby = NULL;
	struct NpMatching2LobbyMemberDataInternalElement member;
	NpMatching2ServerData sessionKey;
	NpMatching2ServerData targetData;
	SceNpMatching2LobbyId lobbyId;
	int ret;

	memberId = 0;
	sceClibMemset(&sessionKey, 0, sizeof(sessionKey));
	lobbyId = NP_MATCHING2_MAKE_LOBBY_ID(serverId, getWorldNumber(), getLobbyNumber());
	sceClibMemset(&m_lobby, 0, sizeof(m_lobby));
	ret = npMatching2DecodeReenterLobbyReply(data, size, &memberId, &sessionKey,
		serverData != NULL ? serverData->getTicket() : NULL, &targetData, &m_lobby, &member);
	if (ret >= 0) {
		ret = setSessionKey(key, &sessionKey);
		if (ret >= 0) {
			memberId = member.memberId;
			m_replyType = member.memberId;
			m_notifyType = m_lobby.notifyType;
			ret = _sce_np_matching2_alloc_lobby_data_internal(lobbyId, memberId, &m_lobby,
				&lobby);
			if (ret >= 0) {
				if (lobbyData != NULL) {
					*lobbyData = lobby;
					lobby = NULL;
					sceAtomicExchange32AcqRel(&m_active, 1);
				} else {
					ret = NP_MATCHING2_ERROR_NULL_POINTER;
				}
			}
		}
	}
	if (lobby != NULL)
		npMatching2FreeLobbyDataInternal(lobby, 1);
	npMatching2FreeLobbyMemberDataInternal(&member);
	return ret;
}

int Lobby::handleJoinedReply(const void *data, SceSize size)
{
	int ret = npMatching2DecodeLobbyJoinedReply();

	if (ret < 0)
		return ret;
	return 0;
}

/* the lobby connected to: its internal data, for the member the title is */
int Lobby::handleConnectReply(const void *data, SceSize size, SceNpMatching2ServerId serverId,
	void **roomData, void **lobbyData)
{
	SceNpMatching2LobbyDataInternal *lobby = NULL;
	int withAddress;
	struct NpMatching2AddressElement address;
	SceNpMatching2LobbyId lobbyId;
	SceNpMatching2LobbyMemberId me;
	int ret;

	sceClibMemset(&address, 0, sizeof(address));
	withAddress = 0;
	lobbyId = ((SceUInt64)serverId << 48) | ((SceUInt64)(getWorldNumber() & 0xFFFF) << 32) |
		((SceUInt64)getLobbyNumber() << 16);
	me = getReplyType();
	ret = npMatching2DecodeConnectLobbyReply(data, size, &address, &withAddress);
	if (ret >= 0) {
		ret = _sce_np_matching2_alloc_lobby_data_internal(lobbyId, me, &m_lobby, &lobby);
		if (ret >= 0) {
			if (lobbyData != NULL) {
				*lobbyData = lobby;
				lobby = NULL;
				sceAtomicExchange32AcqRel(&m_active, 1);
				return 0;
			}
			ret = NP_MATCHING2_ERROR_NULL_POINTER;
		}
	}
	if (lobby != NULL)
		npMatching2FreeLobbyDataInternal(lobby, 1);
	return ret;
}

int Lobby::handleLeaveReply(const void *data, SceSize size, ServerDataSet *serverData)
{
	Ticket *ticket = new Ticket;
	int ret;

	if (ticket == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;

	AutoPtr<ServerDataSet> leaveData(ticket);

	ret = _sceNpMatching2ParseLeaveLobby(data, size, ticket->getTicket());
	if (ret < 0)
		return ret;
	if (ticket->getTicket()->size != 0) {
		SessionUpdateVisitor visitor(NP_MATCHING2_COMMAND_LOBBY_CLOSED, leaveData);

		acceptParent(&visitor);
	}
	leave(SCE_NP_MATCHING2_ERROR_SESSION_DESTROYED);
	return 0;
}

/* the title's lobby callbacks, one for all contexts */
SceNpMatching2LobbyEventCallback Lobby::s_eventCallback = NULL;
void *Lobby::s_eventCallbackArg = NULL;
SceNpMatching2LobbyMessageCallback Lobby::s_messageCallback = NULL;
void *Lobby::s_messageCallbackArg = NULL;

void Lobby::registerEventCallback(SceNpMatching2LobbyEventCallback cbFunc, void *cbFuncArg)
{
	s_eventCallback = cbFunc;
	s_eventCallbackArg = cbFuncArg;
}

void Lobby::registerMessageCallback(SceNpMatching2LobbyMessageCallback cbFunc, void *cbFuncArg)
{
	s_messageCallback = cbFunc;
	s_messageCallbackArg = cbFuncArg;
}

int Lobby::notifyDestroyed(SceUChar8 cause, int errorCode)
{
	int ret;

	if (m_active != 1)
		return 0;

	LobbyUpdateEvent event(getWorldNumber(), getLobbyNumber());

	ret = event.init(cause, errorCode);
	if (ret >= 0 && s_eventCallback != NULL) {
		LobbyEventVisitor visitor(SCE_NP_MATCHING2_LOBBY_EVENT_LOBBY_DESTROYED, &event,
			s_eventCallback, s_eventCallbackArg);

		acceptParent(&visitor);
	}
	return ret;
}

int _sce_np_matching2_alloc_lobby_data_internal(SceNpMatching2LobbyId lobbyId,
	SceNpMatching2LobbyMemberId me, const struct NpMatching2LobbyDataInternalElement *lobby,
	SceNpMatching2LobbyDataInternal **data)
{
	SceNpMatching2LobbyDataInternal *internal;
	SceUShort16 slot;
	SceUInt32 num;
	int ret;

	if (data == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	internal = (SceNpMatching2LobbyDataInternal *)npMatching2Malloc(sizeof(*internal));
	if (internal == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(internal, 0, sizeof(*internal));
	internal->lobbyId = lobbyId;
	internal->flagAttr = lobby->flagAttr;
	internal->maxSlot = lobby->maxSlot;
	internal->worldId = (SceNpMatching2WorldId)(lobbyId >> 32);
	internal->serverId = (SceNpMatching2ServerId)(lobbyId >> 48);
	for (slot = 0; slot < lobby->maxSlot; slot++) {
		SceUInt32 used;

		ret = npMatching2GetSlotBits(lobby->memberSlot, sizeof(lobby->memberSlot), 2, slot + 1,
			&used);
		if (ret < 0)
			goto error;
		if (used != 0)
			internal->memberIdList.memberIdNum++;
	}
	if (internal->memberIdList.memberIdNum != 0) {
		internal->memberIdList.memberId = (SceNpMatching2LobbyMemberId *)npMatching2Malloc(
			sizeof(SceNpMatching2LobbyMemberId) * internal->memberIdList.memberIdNum);
		num = 0;
		for (slot = 0; slot < lobby->maxSlot; slot++) {
			SceUInt32 value;

			ret = npMatching2GetSlotBits(lobby->memberSlot, sizeof(lobby->memberSlot), 2,
				slot + 1, &value);
			if (ret < 0)
				goto error;
			if (value != 0)
				internal->memberIdList.memberId[num++] = value | ((slot + 1) << 4);
		}
	}
	internal->memberIdList.me = me;
	*data = internal;
	return 0;

error:
	if (internal != NULL)
		npMatching2FreeLobbyDataInternal(internal, 1);
	return ret;
}

int npMatching2SetLobbyMemberSlot(SceNpMatching2LobbyMemberId memberId, SceUChar8 *memberSlotMask)
{
	return npMatching2SetSlotBits(memberId & 0xF, 2, memberId >> 4, memberSlotMask, 64);
}

int _sce_np_matching2_get_lobbyslotmask(SceNpMatching2CastType castType,
	const SceNpMatching2LobbyMessageDestination *dst, SceUChar8 *memberSlotMask)
{
	int ret = 0;
	SceUInt32 i;

	sceClibMemset(memberSlotMask, 0, 64);
	switch (castType) {
	case SCE_NP_MATCHING2_CASTTYPE_BROADCAST:
		return ret;
	case SCE_NP_MATCHING2_CASTTYPE_UNICAST:
		return npMatching2SetLobbyMemberSlot(dst->unicastTarget, memberSlotMask);
	case SCE_NP_MATCHING2_CASTTYPE_MULTICAST:
		for (i = 0; i < dst->multicastTarget.memberIdNum; i++) {
			ret = npMatching2SetLobbyMemberSlot(dst->multicastTarget.memberId[i],
				memberSlotMask);
			if (ret < 0)
				break;
		}
		return ret;
	default:
		return SCE_NP_MATCHING2_ERROR_INVALID_CASTTYPE;
	}
}
