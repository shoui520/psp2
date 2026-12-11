/*
 * SceNpMatching2: the transactions, a request in flight with what it was sent for, and the
 * message headers a connection reads (file name ours: the binary does not name it).
 */

#include "np_matching2_internal.h"

int npMatching2ReadPacketHeader(const void *data, SceSize size,
	struct NpMatching2PacketHeader *header, SceUShort16 *bodySize)
{
	int ret;

	ret = npMatching2DecodePacketHeader(data, size, header);
	if (ret >= 0 && bodySize != NULL)
		*bodySize = header->length - sizeof(*header);
	return ret;
}

int npMatching2ReadReplyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header, SceUShort16 *bodySize)
{
	int ret;

	ret = npMatching2DecodeReplyHeader(data, size, header);
	if (ret >= 0 && bodySize != NULL)
		*bodySize = size - sizeof(*header);
	return ret;
}

int npMatching2ReadNotifyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header, SceUShort16 *bodySize)
{
	int ret;

	ret = npMatching2DecodeNotifyHeader(data, size, header);
	if (ret >= 0 && bodySize != NULL)
		*bodySize = size - sizeof(*header);
	return ret;
}

/* the two commands that check the title's passphrase (names ours) */
#define NP_MATCHING2_COMMAND_LOGIN		0x1001
#define NP_MATCHING2_COMMAND_LOGIN_SSL		0x1007

bool npMatching2IsUnexpectedError(SceUShort16 command, SceUChar8 errorCode)
{
	if (errorCode == NP_MATCHING2_SERVER_ERROR_CODE(SCE_NP_MATCHING2_SERVER_ERROR_NO_SUCH_CONTEXT))
		return false;
	if ((command == NP_MATCHING2_COMMAND_LOGIN || command == NP_MATCHING2_COMMAND_LOGIN_SSL) &&
		errorCode == NP_MATCHING2_SERVER_ERROR_CODE(
		SCE_NP_MATCHING2_SERVER_ERROR_TITLE_PASSPHRASE_MISMATCH))
		return false;
	return true;
}

ServerTransactionSender::ServerTransactionSender(MessageSender *sender)
{
	m_sender = sender;
}

ServerTransactionSender::~ServerTransactionSender()
{
}

int ServerTransactionSender::send(AutoPtr<Transaction> &transaction)
{
	return m_sender->sendToServer(transaction);
}

TransactionSender::~TransactionSender()
{
}

MessageSender::~MessageSender()
{
}

SessionTransactionSender::SessionTransactionSender(MessageSender *sender)
{
	m_sender = sender;
}

SessionTransactionSender::~SessionTransactionSender()
{
}

int SessionTransactionSender::send(AutoPtr<Transaction> &transaction)
{
	return m_sender->sendToSession(transaction);
}

AbstractTransaction::~AbstractTransaction()
{
}

Transaction::Transaction(const AutoPtr<TransactionSender> &sender, const AutoPtr<Transaction> &parent,
	AutoPtr<ReplyHandler> &handler)
	: m_ctxId(0), m_callback(NULL), m_callbackArg(NULL),
	m_deadline(CTX_REQUEST_TIMEOUT_DEFAULT), m_sender(sender), m_parent(parent),
	m_handler(handler)
{
	m_deadline += sceKernelGetProcessTimeWide();
	if (m_handler.get() != NULL)
		m_handler->setListener(this);
	if (m_parent.get() != NULL) {
		m_ctxId = m_parent->getContextId();
		m_handler->setRequestId(m_parent->getRequestId());
		m_callback = m_parent->getCallback();
		m_callbackArg = m_parent->getCallbackArg();
		m_deadline = m_parent->getDeadline();
	}
}

Transaction::~Transaction()
{
}

SceNpMatching2RequestId Transaction::getRequestId(void)
{
	if (m_handler.get() == NULL)
		return 0;
	return m_handler->getRequestId();
}

void Transaction::setRequestId(SceNpMatching2RequestId requestId)
{
	if (m_handler.get() != NULL)
		m_handler->setRequestId(requestId);
}

void Transaction::setTimeout(SceUInt32 timeout)
{
	if (timeout == 0)
		m_deadline = sceKernelGetProcessTimeWide() + CTX_REQUEST_TIMEOUT_DEFAULT;
	else if (timeout < TRANSACTION_TIMEOUT_MIN)
		m_deadline = sceKernelGetProcessTimeWide() + TRANSACTION_TIMEOUT_MIN;
	else
		m_deadline = timeout + sceKernelGetProcessTimeWide();
}

int Transaction::encode(void *buf, SceSize size)
{
	if (m_handler.get() == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	return m_handler->encode(buf, size);
}

int Transaction::decode(const void *data, SceSize size)
{
	int ret;

	if (m_handler.get() == NULL)
		return NP_MATCHING2_ERROR_NULL_POINTER;
	ret = m_handler->decode(data, size);
	if (ret < 0)
		return ret;
	if (m_parent.get() != NULL && m_sender.get() != NULL)
		return m_sender->send(m_parent);
	return 0;
}

/* a leave request does not fail: the title has left all the same */
void Transaction::fail(int errorCode)
{
	SceNpMatching2RequestId requestId;

	m_handler->fail(errorCode);
	requestId = NP_MATCHING2_REQUEST_ID_SWAP(m_handler->getRequestId());
	npMatching2TraceRequest(m_ctxId, requestId, m_handler->getEvent(), errorCode, NULL);
	if (m_handler->getEvent() == SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_ROOM ||
		m_handler->getEvent() == SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_LOBBY)
		errorCode = 0;
	if (m_callback != NULL)
		m_callback(m_ctxId, requestId, m_handler->getEvent(), errorCode, NULL, m_callbackArg);
}

bool Transaction::isExpired(void)
{
	return sceKernelGetProcessTimeWide() > m_deadline;
}

/* a leave request's reply carries nothing for the title */
void Transaction::complete(const void *data)
{
	SceNpMatching2RequestId requestId;

	requestId = NP_MATCHING2_REQUEST_ID_SWAP(m_handler->getRequestId());
	npMatching2TraceRequest(m_ctxId, requestId, m_handler->getEvent(), 0, data);
	if (m_handler->getEvent() == SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_ROOM ||
		m_handler->getEvent() == SCE_NP_MATCHING2_REQUEST_EVENT_LEAVE_LOBBY)
		data = NULL;
	if (m_callback != NULL)
		m_callback(m_ctxId, requestId, m_handler->getEvent(), 0, data, m_callbackArg);
}
