/*
 * SceNpMatching2: the visitor a context hands down to its servers, lobbies and rooms.
 */

#include "np_matching2_internal.h"

CtxVisitor::CtxVisitor(void)
{
}

CtxVisitor::~CtxVisitor()
{
}

DetachVisitor::DetachVisitor(Session *session)
{
	m_session = session;
}

DetachVisitor::~DetachVisitor()
{
}

int DetachVisitor::visitCtx(Ctx *ctx)
{
	return 0;
}

/* sends the server the update request for the session's lobby or room */
int DetachVisitor::visitServer(Server *server)
{
	UpdateSessionHandler *handler = new UpdateSessionHandler(server->getUserId(),
		server->getSessionKey(), m_session->getWorldNumber());
	AutoPtr<ReplyHandler> replyHandler(handler);

	if (handler == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	if (m_session->m_kind == SESSION_KIND_ROOM)
		handler->m_roomNumber = m_session->getRoomNumber();
	else
		handler->m_lobbyNumber = m_session->getLobbyNumber();

	AutoPtr<Transaction> transaction(new Transaction(AutoPtr<TransactionSender>(),
		AutoPtr<Transaction>(), replyHandler));

	if (transaction.get() == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	transaction->setCallback(NULL);
	transaction->setCallbackArg(NULL);
	transaction->setTimeout(0);
	transaction->setContextId(0);
	transaction->setRequestId(0);
	return server->send(transaction);
}

int DetachVisitor::visitLobby(Lobby *lobby)
{
	return 0;
}

int DetachVisitor::visitRoom(Room *room)
{
	return 0;
}
