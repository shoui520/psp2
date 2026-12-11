/*
 * SceNpMatching2: the request messages. A message knows the context, server and lobby or room
 * a request is sent through, answers what its reply handler asks about them, and queues the
 * request's transaction on the server or the session (file name ours).
 */

#include "np_matching2_internal.h"

AbstractMessage::~AbstractMessage()
{
}

Message::Message(void)
{
	m_natInfoValid = false;
	m_ctx = NULL;
	m_server = NULL;
	m_target = NULL;
	sceClibMemset(&m_natInfo, 0, sizeof(m_natInfo));
}

Message::~Message()
{
}

SceNpMatching2ServerId Message::getServerId(void)
{
	if (m_server == NULL)
		return 0;
	return m_server->getServerId();
}

SceUInt32 Message::getUserId(void)
{
	if (m_server == NULL)
		return 0;
	return m_server->getUserId();
}

NpMatching2ServerData *Message::getServerSessionKey(void)
{
	if (m_server == NULL)
		return NULL;
	return m_server->getSessionKey();
}

NpMatching2ServerData *Message::getSessionData(void)
{
	if (m_server == NULL)
		return NULL;
	return m_server->getSessionData();
}

NpMatching2ServerData *Message::getKeepAliveData(void)
{
	if (m_server == NULL)
		return NULL;
	return m_server->getKeepAliveData();
}

SceUShort16 Message::getNotifyType(void)
{
	if (m_target == NULL)
		return 0;
	return m_target->getNotifyType();
}

SceUShort16 Message::getReplyType(void)
{
	if (m_target == NULL)
		return 0;
	return m_target->getReplyType();
}

NpMatching2ServerData *Message::getSessionKey(void)
{
	if (m_target == NULL)
		return NULL;
	return m_target->getSessionKey();
}

SceUChar8 Message::getNatType(void)
{
	if (!m_natInfoValid && updateNatInfo() < 0)
		return MESSAGE_NAT_TYPE_UNKNOWN;
	return m_natInfo.nat_type;
}

SceNetInAddr *Message::getMappedAddr(void)
{
	if (!m_natInfoValid && updateNatInfo() < 0)
		return NULL;
	return &m_natInfo.mapped_addr;
}

SceUShort16 Message::getSignalingPort(void)
{
	SceUShort16 port = 0;

	npMatching2SignalingGetPort(&port);
	return port;
}

const SceNpId *Message::getNpId(void)
{
	if (m_ctx == NULL)
		return NULL;
	return m_ctx->getNpId();
}

const SceNpCommunicationId *Message::getCommunicationId(void)
{
	if (m_ctx == NULL)
		return NULL;
	return m_ctx->getCommunicationId();
}

const SceNpCommunicationPassphrase *Message::getPassphrase(void)
{
	if (m_ctx == NULL)
		return NULL;
	return m_ctx->getPassphrase();
}

int Message::sendToServer(AutoPtr<Transaction> &transaction)
{
	if (m_server == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return m_server->send(transaction);
}

int Message::sendToSession(AutoPtr<Transaction> &transaction)
{
	if (m_target == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return m_target->send(transaction);
}

int Message::updateNatInfo(void)
{
	int ret;

	sceClibMemset(&m_natInfo, 0, sizeof(m_natInfo));
	m_natInfo.size = sizeof(m_natInfo);
	ret = sceNetCtlGetNatInfo(&m_natInfo);
	if (ret < 0)
		return ret;
	m_natInfoValid = true;
	return 0;
}

RequestMessage::RequestMessage(void)
{
}

RequestMessage::~RequestMessage()
{
}

SessionMessage::SessionMessage(void)
{
}

SessionMessage::~SessionMessage()
{
}

int SessionMessage::handleLeaveReply(const void *data, SceSize size)
{
	return m_target->handleLeaveReply(data, size, m_data.get());
}

void SessionMessage::leaveFailed(int errorCode)
{
	m_target->leaveFailed(errorCode);
}

int SessionMessage::handleSetDataInternalReply(const void *data, SceSize size, void *param,
	SceUInt32 paramNum)
{
	return m_target->handleSetDataInternalReply(data, size, param, paramNum, m_data.get());
}
