/*
 * SceNpMatching2: the reply handlers, one for each request. A handler encodes its request
 * with what the message knows, decodes the reply into the structure the title's callback gets,
 * and hands that to its transaction (file name ours).
 */

#include "np_matching2_internal.h"

GetWorldInfoListHandler::GetWorldInfoListHandler(SceNpMatching2ServerId serverId,
	AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SCE_NP_MATCHING2_REQUEST_EVENT_GET_WORLD_INFO_LIST), m_serverId(serverId),
	m_message(message), m_context(context)
{
}

GetWorldInfoListHandler::~GetWorldInfoListHandler()
{
}

int GetWorldInfoListHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeGetWorldInfoListRequest(buf, size, getRequestId(),
		m_context->getUserId(), m_context->getServerSessionKey());
}

int GetWorldInfoListHandler::decode(const void *data, SceSize size)
{
	struct NpMatching2WorldInfo *info = NULL;
	SceNpMatching2GetWorldInfoListResponse response;
	SceUInt32 i;
	int ret;

	sceClibMemset(&response, 0, sizeof(response));
	ret = npMatching2DecodeGetWorldInfoListReply(data, size, &response.worldNum, &info,
		m_serverId);
	if (ret < 0)
		return ret;
	if (response.worldNum == 0 ||
		(ret = npMatching2AllocZero(response.worldNum * sizeof(SceNpMatching2World),
		(void **)&response.world)) >= 0) {
		struct NpMatching2WorldInfo *node = info;
		SceNpMatching2World *world;

		for (i = 0; i < response.worldNum; i++) {
			world = &response.world[i];
			world->curNumOfTotalLobbyMember = node->curNumOfTotalLobbyMember;
			world->curNumOfRoom = node->curNumOfRoom;
			world->curNumOfTotalRoomMember = node->curNumOfTotalRoomMember;
			world->entitlementId = node->entitlementId;
			world->numOfLobby = node->numOfLobby;
			world->maxNumOfTotalLobbyMember = node->maxNumOfTotalLobbyMember;
			world->withEntitlementId = node->withEntitlementId != 0;
			world->worldId = (m_serverId << 16) | node->worldNumber;
			node = node->next;
		}
		world = response.world;
		for (i = 1; i < response.worldNum; i++) {
			world->next = world + 1;
			world = world->next;
		}
		complete(&response);
	}
	npMatching2FreeWorldInfoListResponse(&response, 0);
	if (info != NULL)
		npMatching2Free(info);
	return ret;
}

TransactionListener::~TransactionListener()
{
}

ReplyHandler::~ReplyHandler()
{
}

RequestHandler::~RequestHandler()
{
}

RequestHandler::RequestHandler(SceUShort16 event)
{
	m_event = event;
	m_listener = NULL;
	m_requestId = 0;
}

void RequestHandler::complete(const void *data)
{
	if (m_listener != NULL)
		m_listener->complete(data);
}

MessageContext::~MessageContext()
{
}

void npMatching2FreeWorldInfoListResponse(SceNpMatching2GetWorldInfoListResponse *response,
	int freeSelf)
{
	if (response == NULL)
		return;
	if (response->world != NULL)
		npMatching2Free(response->world);
	if (freeSelf == 1)
		npMatching2Free(response);
}

KeepAliveHandler::KeepAliveHandler(AutoPtr<Message> &message, MessageContext *context)
	: RequestHandler(SERVER_EVENT_KEEP_ALIVE), m_worldNumber(NULL), m_worldNum(0), m_keepAliveData(NULL),
	m_message(message), m_context(context)
{
}

KeepAliveHandler::~KeepAliveHandler()
{
	if (m_worldNumber != NULL)
		npMatching2Free(m_worldNumber);
}

int KeepAliveHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return npMatching2EncodeKeepAliveRequest(buf, size, getRequestId(), m_context->getUserId(),
		m_context->getServerSessionKey(), m_worldNumber, m_worldNum);
}

/* the reply is the keep-alive data, kept for the server; the callback gets nothing */
int KeepAliveHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = npMatching2DecodeKeepAliveReply(data, size, m_keepAliveData);
	if (ret >= 0)
		complete(NULL);
	return ret;
}

void KeepAliveHandler::setKeepAliveData(NpMatching2ServerData *keepAliveData)
{
	m_keepAliveData = keepAliveData;
}

/* a copy; without memory the keep-alive goes without the worlds */
bool KeepAliveHandler::setWorldNumbers(const SceNpMatching2WorldNumber *worldNumber,
	SceUShort16 worldNum)
{
	SceSize size = worldNum * sizeof(*worldNumber);

	if (m_worldNumber != NULL)
		npMatching2Free(m_worldNumber);
	m_worldNumber = (SceNpMatching2WorldNumber *)npMatching2Malloc(size);
	if (m_worldNumber != NULL) {
		sceClibMemcpy_safe(m_worldNumber, worldNumber, size);
		m_worldNum = worldNum;
	}
	return true;
}

LoginHandler::LoginHandler(SceNpMatching2ServerId serverId, const char *environment,
	const SceNpCommunicationId *commId, const SceNpId *npId,
	const SceNpCommunicationPassphrase *passPhrase, const char *reserved, SceUInt32 *userId,
	NpMatching2ServerData *sessionKey, NpMatching2ServerData *sessionData,
	NpMatching2ServerData *keepAliveData, SceUShort16 *keepAliveInterval)
	: RequestHandler(SERVER_EVENT_LOGIN), m_serverId(serverId), m_environment(environment),
	m_commId(commId), m_npId(npId), m_passPhrase(passPhrase), m_reserved(reserved),
	m_userId(userId), m_sessionKey(sessionKey), m_sessionData(sessionData),
	m_keepAliveData(keepAliveData), m_keepAliveInterval(keepAliveInterval)
{
	sceClibMemset(m_ticket, 0, sizeof(m_ticket));
}

LoginHandler::~LoginHandler()
{
}

/* the request carries an NP ticket for the user */
int LoginHandler::encode(void *buf, SceSize size)
{
	SceSize ticketSize;
	int ret;

	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_commId == NULL || m_passPhrase == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	ticketSize = sizeof(m_ticket);
	ret = NpAdapter::create()->getTicket(m_npId->handle.data, m_ticket, &ticketSize);
	if (ret < 0)
		return ret;
	return npMatching2EncodeLoginRequest(buf, size, getRequestId(), m_environment, m_commId,
		m_serverId, m_npId, m_passPhrase, m_ticket, ticketSize, m_reserved);
}

int LoginHandler::decode(const void *data, SceSize size)
{
	int ret;

	ret = npMatching2DecodeLoginReply(data, size, m_userId, m_sessionData, m_sessionKey,
		m_keepAliveData, m_keepAliveInterval);
	if (ret >= 0)
		complete(NULL);
	return ret;
}

ConnectHandler::ConnectHandler(SceNpMatching2ServerId serverId,
	const SceNpCommunicationId *commId, const SceNpCommunicationPassphrase *passPhrase)
	: RequestHandler(SERVER_EVENT_CONNECT), m_serverId(serverId), m_commId(commId),
	m_passPhrase(passPhrase)
{
}

ConnectHandler::~ConnectHandler()
{
}

int ConnectHandler::encode(void *buf, SceSize size)
{
	if (buf == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	if (m_commId == NULL || m_passPhrase == NULL)
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	return npMatching2EncodeConnectRequest(buf, size, getRequestId(), m_passPhrase, m_commId,
		m_serverId);
}

int ConnectHandler::decode(const void *data, SceSize size)
{
	SceNpMatching2Server server;
	SceNpMatching2ServerId serverId;
	SceNpMatching2ServerStatus status;
	int ret;

	sceClibMemset(&server, 0, sizeof(server));
	ret = npMatching2DecodeConnectReply(data, size, &serverId, &status);
	if (ret >= 0) {
		server.serverId = m_serverId;
		server.status = status;
		complete(&server);
	}
	return ret;
}
