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

template <class SocketType> STUB_FUNC(int, Connection<SocketType>::update, (void))
template <class SocketType> STUB_FUNC(int, Connection<SocketType>::abort, (void))
template <class SocketType> STUB_FUNC(void, Connection<SocketType>::close, (int error))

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

#endif /* NP_MATCHING2_CONNECTION_H */
