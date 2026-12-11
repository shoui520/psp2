/*
 * SceNpMatching2: the request that reports a lobby or room session joined, left, closed or
 * updated back to the server, with the server data of the session (file name ours).
 */

#include "np_matching2_internal.h"

SessionUpdateRequest::SessionUpdateRequest(SceUShort16 command, AutoPtr<ServerDataSet> &data)
	: m_command(command), m_data(data)
{
}

SessionUpdateRequest::~SessionUpdateRequest()
{
}

int SessionUpdateRequest::run(void)
{
	LinkedPtr<SessionMessage> message(new SessionMessage);

	if (message.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->setCtx(m_ctx);
	message->setServer(m_server);
	message->setTarget(static_cast<AbstractSession *>(m_target));

	AutoPtr<ReplyHandler> handler;

	/* sent with the session key of the lobby or room, else with its ticket */
	if (m_data->getTargetSessionKey() != NULL)
		handler.reset(new SessionUpdateHandler(m_command, message, message.get()));
	else if (m_data->getTicket() != NULL)
		handler.reset(new SessionUpdateHandler(m_command, message, message.get()));
	else
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	if (handler.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	message->m_data = m_data;

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), handler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	return m_server->send(transaction);
}
