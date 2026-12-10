/*
 * connection.h: the members of Connection, a connection to a matching server over a TCP or an
 * SSL socket. Sony's compiler made one copy of each for every kind of socket.
 */
#ifndef NP_MATCHING2_CONNECTION_H
#define NP_MATCHING2_CONNECTION_H

#include <skeleton.h>
#include "np_matching2_internal.h"

/* the interval of the one-byte pings, and how long a reply may take */
#define CONNECTION_PING_INTERVAL_DEFAULT	8000000
#define CONNECTION_RECV_TIMEOUT_DEFAULT		20000000

template <class SocketType> Connection<SocketType>::Connection(HandlerFactory *handlerFactory)
	: m_errorCause(0), m_aborted(0), m_handlerFactory(handlerFactory), m_sendBuffer(NULL),
	m_recvBuffer(NULL), m_recvLength(0), m_recvData(NULL), m_persistent(false),
	m_pinging(false), m_pingInterval(CONNECTION_PING_INTERVAL_DEFAULT),
	m_recvTimeout(CONNECTION_RECV_TIMEOUT_DEFAULT)
{
}

template <class SocketType> Connection<SocketType>::~Connection()
{
}

template <class SocketType> int Connection<SocketType>::init(const HostList *hostList)
{
	if (!m_socket.init("SceNpMatching2", npMatching2Malloc, npMatching2Realloc,
		npMatching2Free))
		return NP_MATCHING2_ERROR_FAILED;
	m_hostList.clear();
	return m_hostList.copy(hostList);
}

/* how long an idle connection stays open, and how long resolving and connecting may take */
#define CONNECTION_IDLE_TIMEOUT		60000000
#define CONNECTION_CONNECT_TIMEOUT	5000000

template <class SocketType> int Connection<SocketType>::update(void)
{
	void *sendData;
	void *recvData = NULL;
	const char *rest;
	SceSize restSize;
	SceSize size;
	bool writable;
	bool readable;
	int len;
	int ret;

	if (m_recvBuffer == NULL || m_sendBuffer == NULL) {
		ret = NP_MATCHING2_ERROR_NOT_HANDLED;
		m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_SYSTEM_ERROR;
		close(ret);
		return ret;
	}
	if (m_hostList.isEmpty())
		return 0;
	switch (m_socket.m_state) {
	case SOCKET_STATE_CLOSED:
		m_lock.lock();
		if (m_sendQueue.isEmpty()) {
			m_lock.unlock();
			return 0;
		}
		m_lock.unlock();
		while ((ret = m_socket.connectHost(m_hostList.getHostName(), m_hostList.getPort(),
			CONNECTION_CONNECT_TIMEOUT, 1)) < 0) {
			if (m_hostList.isLast()) {
				m_hostList.rewind();
				m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_CONNECTION_ERROR;
				close(ret);
				return ret;
			}
			m_hostList.next();
		}
		m_pingTimer.start(m_pingInterval);
		m_recvTimer.start(m_recvTimeout);
		break;
	case SOCKET_STATE_CONNECTING:
		return 0;
	case SOCKET_STATE_CONNECTED:
		m_socket.setNoDelay();
		break;
	default:
		return NP_MATCHING2_ERROR_NOT_HANDLED;
	}
	if (m_recvTimer.isExpired()) {
		ret = SCE_NP_MATCHING2_ERROR_KEEPALIVE_TIMEOUT;
		m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_CONNECTION_ERROR;
		close(ret);
		return ret;
	}
	expireTransactions();
	if (!m_persistent) {
		m_lock.lock();
		if (m_sendQueue.isEmpty() && m_replyQueue.isEmpty()) {
			if (m_idleTimer.m_interval == 0)
				m_idleTimer.start(CONNECTION_IDLE_TIMEOUT);
		} else if (m_idleTimer.m_interval != 0) {
			m_idleTimer.start(0);
		}
		m_lock.unlock();
		if (!m_persistent && m_idleTimer.isExpired()) {
			m_socket.term();
			return 0;
		}
	}
	ret = m_socket.poll(&writable, &readable);
	if (ret >= 0 && writable == true && m_pinging)
		ret = ping();
	if (ret < 0) {
		m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_CONNECTION_ERROR;
		close(ret);
		return ret;
	}
	/* the transactions queued, sent and moved to the reply queue */
	if (writable == true && m_sendBuffer->acquire(&sendData) == WORK_BUFFER_OK) {
		size = m_sendBuffer->getSize();
		for (;;) {
			m_lock.lock();
			if (m_sendQueue.isEmpty()) {
				m_lock.unlock();
				m_sendBuffer->release();
				break;
			}
			m_lock.unlock();
			AutoPtr<Transaction> &transaction = m_sendQueue.front();

			if (transaction->isExpired()) {
				transaction->fail(SCE_NP_MATCHING2_ERROR_TIMEDOUT);
			} else {
				len = transaction->encode(sendData, size);
				if (len < 0) {
					transaction->fail(len);
				} else {
					ret = m_socket.send(sendData, len);
					if (ret < 0) {
						m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_CONNECTION_ERROR;
						m_sendBuffer->release();
						close(ret);
						return ret;
					}
					if (!m_replyQueue.pushBack(transaction)) {
						ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
						m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_SYSTEM_ERROR;
						m_sendBuffer->release();
						close(ret);
						return ret;
					}
				}
			}
			m_lock.lock();
			m_sendQueue.popFront();
			m_lock.unlock();
		}
	}
	/* what came in, after what was left of a message the last time */
	if (readable != true)
		return 0;
	if (m_recvLength == 0) {
		if (m_recvBuffer->acquire(&recvData) != WORK_BUFFER_OK)
			return 0;
	} else {
		recvData = m_recvData;
	}
	size = m_recvBuffer->getSize();
	ret = m_socket.recv((char *)recvData + m_recvLength, size - m_recvLength);
	if (ret == 0)
		ret = SCE_NP_MATCHING2_ERROR_CONNECTION_CLOSED_BY_SERVER;
	if (ret < 0) {
		m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_CONNECTION_ERROR;
	} else {
		m_recvTimer.start(m_recvTimeout);
		rest = NULL;
		restSize = 0;
		ret = parse((const char *)recvData, ret + m_recvLength, &rest, &restSize);
		if (ret >= 0) {
			if (restSize != 0) {
				m_recvLength = restSize;
				if (rest != recvData)
					sceClibMemmove(recvData, rest, restSize);
				m_recvData = recvData;
			} else {
				m_recvBuffer->release();
				m_recvLength = 0;
				m_recvData = NULL;
			}
			return 0;
		}
		m_errorCause = SCE_NP_MATCHING2_EVENT_CAUSE_SYSTEM_ERROR;
	}
	if (recvData != NULL)
		m_recvBuffer->release();
	close(ret);
	return ret;
}

template <class SocketType> int Connection<SocketType>::abort(void)
{
	return m_socket.abort();
}

template <class SocketType> void Connection<SocketType>::close(int error)
{
	m_lock.lock();
	m_aborted = 1;
	m_lock.unlock();
	while (!m_sendQueue.isEmpty()) {
		m_sendQueue.front()->fail(error);
		m_sendQueue.popFront();
	}
	while (!m_replyQueue.isEmpty()) {
		m_replyQueue.front()->fail(error);
		m_replyQueue.popFront();
	}
	m_socket.term();
}

template <class SocketType> void Connection<SocketType>::setPort(SceUShort16 port)
{
	m_hostList.setPort(port);
}

template <class SocketType> void Connection<SocketType>::setPingInterval(SceUInt64 interval)
{
	m_pingInterval = interval;
	m_pingTimer.start(interval);
}

template <class SocketType>
int Connection<SocketType>::send(AutoPtr<Transaction> &transaction)
{
	int ret;

	if (transaction.get() == NULL)
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	ret = 0;
	m_lock.lock();
	if (m_aborted != 0)
		ret = SCE_NP_MATCHING2_ERROR_DESTINATION_DISAPPEARED;
	else if (!m_sendQueue.pushBack(transaction))
		ret = SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	m_lock.unlock();
	return ret;
}

template <class SocketType> int Connection<SocketType>::ping(void)
{
	char data;

	if (!m_pingTimer.isExpired())
		return 0;
	data = 0;
	m_pingTimer.start(m_pingInterval);
	return m_socket.send(&data, sizeof(data));
}

template <class SocketType> void Connection<SocketType>::expireTransactions(void)
{
	typename List<AutoPtr<Transaction> >::Node *node;
	typename List<AutoPtr<Transaction> >::Node *next;

	m_lock.lock();
	node = m_sendQueue.m_head;
	m_lock.unlock();
	while (node != NULL) {
		m_lock.lock();
		next = node->m_next;
		m_lock.unlock();
		if (node->m_value->isExpired()) {
			node->m_value->fail(SCE_NP_MATCHING2_ERROR_TIMEDOUT);
			m_lock.lock();
			m_sendQueue.erase(node);
			m_lock.unlock();
		}
		node = next;
	}
	for (node = m_replyQueue.m_head; node != NULL; node = next) {
		next = node->m_next;
		if (node->m_value->isExpired()) {
			node->m_value->fail(SCE_NP_MATCHING2_ERROR_TIMEDOUT);
			m_replyQueue.erase(node);
		}
	}
}

template <class SocketType> STUB_FUNC(int, Connection<SocketType>::parse, (const char *data,
	SceSize size, const char **rest, SceSize *restSize))

#endif /* NP_MATCHING2_CONNECTION_H */
