/*
 * DTCPIP-SW AKE transport, timer, and session list implementation.
 */

#include "sw_ake_transport.h"
#include "../engine/sw_engine.h"

#include <string.h>
#include <new>

extern "C" int swTimerStopCopy(SwTimer *timer);
extern "C" int swByteClearCopy02(void *self);
extern "C" int swByteClearCopy03(void *self);
extern "C" int swByteClearCopy04(void *self);
extern "C" int swByteClearCopy05(void *self);
extern "C" int swByteClearCopy06(void *self);
extern "C" int swByteClearCopy07(void *self);
extern "C" int swByteClearCopy08(void *self);
extern "C" int swByteClearCopy09(void *self);
extern "C" int swByteClearCopy10(void *self);
extern "C" int swByteClearCopy11(void *self);
extern "C" int swByteClearCopy12(void *self);
extern "C" int swByteClearCopy13(void *self);
extern "C" int swReturnLocalZeroCopy3(void *self);
extern "C" int swTimeoutInitCopy01(void *self);
extern "C" int swTimeoutInitCopy02(void *self);
extern "C" int swThreadClearActiveCopy(void *self);
int swSleepMs(int ms);

extern "C" int swTimerStopAt8CCopy(void *self)
{
	SwAkeCmdTimerThread *timer = (SwAkeCmdTimerThread *)self;

	return swTimerStopCopy(&timer->m_timer);
}

extern "C" int swTimerExpiredAt8CCopy(void *self)
{
	SwAkeCmdTimerThread *timer = (SwAkeCmdTimerThread *)self;

	if (timer->m_timer.isRunning() != 0) {
		timer->m_timer.stop();
		return 1;
	}
	return 0;
}

SwMwEventObserver::SwMwEventObserver()
{
}

SwAkeObserverBase::SwAkeObserverBase()
{
}

SwMwEventObserver::~SwMwEventObserver()
{
}

SwAkeObserverBase::~SwAkeObserverBase()
{
}

static int g_swAkeListenBacklog = 5;

/* ---- SwTimer ---- */

SwTimer::SwTimer()
	: m_running(0), m_startMs(0), m_durationMs(0)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
}

SwTimer::~SwTimer() {}

void SwTimer::start(uint32_t durationMs)
{
	m_startMs = swGetTickMs();
	m_durationMs = durationMs;
	m_running = 1;
}

void SwTimer::stop()
{
	m_running = 0;
}

bool SwTimer::isExpired() const
{
	if (!m_running)
		return false;
	uint32_t now = swGetTickMs();
	uint32_t elapsed = (now >= m_startMs) ? (now - m_startMs) : (0xFFFFFFFFu - m_startMs + now);
	return elapsed >= m_durationMs;
}

int SwTimer::isRunning() const
{
	return m_running;
}

/* ---- SwAkeCmdTimerThread ---- */

SwAkeCmdTimerThread::SwAkeCmdTimerThread(void *owner)
	: SwThread(TYPE_AKE_CMD_TIMER), m_active(1), m_owner(owner), m_timer()
{
}

SwAkeCmdTimerThread::~SwAkeCmdTimerThread()
{
	if (m_active)
		stopTimer();
	join();
}

int SwAkeCmdTimerThread::startTimer(uint32_t timeoutMs)
{
	if (m_timer.isRunning())
		return 0;
	m_timer.start(timeoutMs);
	return 1;
}

int SwAkeCmdTimerThread::stopTimer()
{
	m_active = 0;
	int locked = m_condMutex.lock();
	if (m_cond)
		m_cond->signal();
	if (locked)
		return m_condMutex.unlock();
	return locked;
}

int SwAkeCmdTimerThread::run()
{
	m_result = 0;
	int err = 0;
	while (m_active) {
		if (m_timer.isExpired()) {
			err = 1033;
			m_timer.stop();
			m_active = 0;
			if (m_owner)
				swAkeTimerNotify(m_owner, 1033);
		} else {
			if (m_condMutex.lock()) {
				if (m_cond) {
					if (m_active) {
						err = m_cond->wait(50);
						if (err == 9)
							err = 0;
					}
				} else {
					err = 1;
				}
				if (!m_condMutex.unlock())
					err = 1;
			} else {
				err = 1;
			}
			if (err != 0)
				m_active = 0;
		}
	}
	m_result = err;
	return err;
}

/* ---- SwActiveThreadBase ---- */

SwActiveThreadBase::SwActiveThreadBase(uint32_t arg, int threadType)
	: SwThread(threadType), m_active(1), m_value(1), m_arg(arg)
{
}

SwActiveThreadBase::~SwActiveThreadBase()
{
	if (m_active)
		swThreadClearActiveCopy(this);
	join();
}

SwTimeoutThread::SwTimeoutThread(uint32_t arg)
	: SwActiveThreadBase(arg, 4)
{
	m_timeoutWords[0] = 0;
	m_timeoutWords[1] = 0;
	m_timeoutWords[2] = 0;
	m_timeoutWords[3] = 0;
	m_timeoutWords[4] = 0;
	m_timeoutWords[5] = 0;
	m_timeoutWords[6] = 0;
	m_timeoutWords[7] = 0;
	m_timeoutWords[8] = 0;
	m_timeoutWords[9] = 0;
	m_timeoutWords[10] = 0;
	m_timeoutWords[11] = 0;
	m_timeoutWords[12] = 0;
	m_timeoutWords[13] = 0;
	m_timeoutWords[14] = 0;
	m_timeoutWords[15] = 0;
	m_timeoutWords[16] = 0;
	m_timeoutWords[17] = 0;
	m_timeoutFlags[0] = 0;
	m_timeoutFlags[1] = 0;
	m_timeoutFlags[2] = 0;
	m_timeoutFlags[3] = 0;
	m_timeoutFlags[4] = 0;
	m_timeoutFlags[5] = 0;
	m_timeoutFlags[6] = 0;
	m_timeoutFlags[7] = 0;
	m_timeoutFlags[8] = 0;
	m_timeoutExtra[0].start = 0;
	m_timeoutExtra[0].end = 0;
	m_timeoutExtra[0].flag = 0;
	m_timeoutExtra[1].start = 0;
	m_timeoutExtra[1].end = 0;
	m_timeoutExtra[1].flag = 0;
	m_timeoutExtra[2].start = 0;
	m_timeoutExtra[2].end = 0;
	m_timeoutExtra[2].flag = 0;
}

extern "C" int swByteClearCopy11(void *self);
extern "C" int swByteClearCopy12(void *self);
extern "C" int swTimeoutInitCopy12(void *self);
extern "C" int swByteClearCopy04(void *self);
extern "C" int swByteClearCopy05(void *self);
extern "C" int swByteClearCopy09(void *self);
extern "C" int swTimeoutInitCopy09(void *self);
extern "C" int g_swTimeoutPollMs;
extern "C" int swTimeoutOutsideWindowCopy01(void *self);
extern "C" int swTimeoutOutsideWindowCopy02(void *self);
extern "C" int swTimeoutOutsideWindowCopy03(void *self);
extern "C" int swTimeoutOutsideWindowCopy04(void *self);
extern "C" int swTimeoutOutsideWindowCopy05(void *self);
extern "C" int swTimeoutOutsideWindowCopy06(void *self);
extern "C" int swTimeoutOutsideWindowCopy07(void *self);
extern "C" int swTimeoutOutsideWindowCopy08(void *self);
extern "C" int swTimeoutOutsideWindowCopy09(void *self);
extern "C" int swTimeoutOutsideWindowCopy10(void *self);
extern "C" int swTimeoutOutsideWindowCopy11(void *self);
extern "C" int swTimeoutOutsideWindowCopy12(void *self);

int SwTimeoutThread::run()
{
	m_result = 0;
	while (m_active) {
		if (swTimeoutOutsideWindowCopy01(this) != 0 ||
		    swTimeoutOutsideWindowCopy02(this) != 0 ||
		    swTimeoutOutsideWindowCopy03(this) != 0 ||
		    swTimeoutOutsideWindowCopy04(this) != 0 ||
		    swTimeoutOutsideWindowCopy05(this) != 0 ||
		    swTimeoutOutsideWindowCopy06(this) != 0 ||
		    swTimeoutOutsideWindowCopy07(this) != 0 ||
		    swTimeoutOutsideWindowCopy08(this) != 0 ||
		    swTimeoutOutsideWindowCopy10(this) != 0 ||
		    swTimeoutOutsideWindowCopy11(this) != 0)
			((SwTimeoutStateOps *)this)->handleTimeoutStateA();
		if (swTimeoutOutsideWindowCopy09(this) != 0 ||
		    swTimeoutOutsideWindowCopy12(this) != 0)
			((SwTimeoutStateOps *)this)->handleTimeoutStateB();
		if (m_result == 0)
			swSleepMs(g_swTimeoutPollMs);
	}
	return m_active;
}

int SwTimeoutThread::resetTimeoutState()
{
	m_active = 0;
	clearTimeoutFlags();
	m_value = 1;
	return 1;
}

int SwTimeoutThread::handleTimeoutStateAlt(uint32_t *message)
{
	int result;

	if (m_value == 0x2000000 || (result = (int)m_value) == 0x1000000) {
		if (message[0] == 2) {
			swByteClearCopy11(this);
			swByteClearCopy04(this);
			swByteClearCopy12(this);
			swTimeoutInitCopy12(this);
			return (int)(m_value = 0x800000);
		}
		return ((SwTimeoutStateOps *)this)->resetTimeoutState();
	}
	return result;
}

int SwTimeoutThread::handleTimeoutState(uint32_t *message)
{
	int result;

	if (m_value == 0x400000 || (result = (int)m_value) == 0x40000) {
		if (message[0] == 2) {
			swByteClearCopy05(this);
			swByteClearCopy04(this);
			swByteClearCopy09(this);
			swTimeoutInitCopy09(this);
			return (int)(m_value = 0x800000);
		}
		return ((SwTimeoutStateOps *)this)->resetTimeoutState();
	}
	return result;
}

SwTimeoutThread::~SwTimeoutThread()
{
	if (m_active)
		swThreadClearActiveCopy(this);
	join();
}

/* ---- SwWorkerThreadBase ---- */

SwWorkerThreadBase::SwWorkerThreadBase(int threadType)
	: SwThread(threadType)
{
}

SwWorkerThreadBase::~SwWorkerThreadBase()
{
}

/* ---- SwAkeTcpChannel ---- */

extern const int g_swInvalidFd;

SwAkeTcpChannel::SwAkeTcpChannel()
	: m_sock(NULL), m_bufUsed(0), m_ttlEnabled(1),
	  m_ttlProbe(), m_lastErr(0), m_cancelFlag(0)
{
	memset(m_rxBuf, 0, sizeof(m_rxBuf));
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
}

SwAkeTcpChannel::~SwAkeTcpChannel()
{
	close();
}

int SwAkeTcpChannel::configureSocket(SwTcpSocket *sock)
{
	sock->setNoDelay(1);
	if (!sock->setIpTtl(3))
		return 212;
	return 0;
}

int SwAkeTcpChannel::connectTo(const SwNetAddress &addr, int timeoutMs)
{
	close();
	SwTcpClientSocket *cli = new (std::nothrow) SwTcpClientSocket();
	if (!cli)
		return 2;
	int err = cli->open();
	if (err == 0)
		err = configureSocket(cli);
	if (err == 0) {
		m_ttlProbe.openSink(cli->fd());
		err = cli->connect(addr, &m_cancelFlag, timeoutMs);
	}
	if (err != 0) {
		delete cli;
		return err;
	}
	m_sock = cli;
	return 0;
}

int SwAkeTcpChannel::attachAccepted(SwTcpSocket *clientSock, const SwSocket &serverSock)
{
	close();
	if (!clientSock)
		return 5;
	int err = configureSocket(clientSock);
	if (err != 0) {
		delete clientSock;
		return err;
	}
	if (!m_ttlProbe.openSourceFromSocket(clientSock->fd(), serverSock)) {
		delete clientSock;
		return 215;
	}
	m_sock = clientSock;
	return 0;
}

int SwAkeTcpChannel::listenOn(const SwNetAddress &addr)
{
	close();
	SwTcpServerSocket *srv = new (std::nothrow) SwTcpServerSocket();
	if (!srv)
		return 2;
	int err = srv->listen(addr, 1, g_swAkeListenBacklog);
	if (err != 0) {
		delete srv;
		return err;
	}
	m_ttlProbe.openSource(srv->fd());
	m_sock = srv;
	return 0;
}

int SwAkeTcpChannel::acceptChannel(SwAkeTcpChannel **outChannel)
{
	if (!outChannel)
		return 5;
	*outChannel = NULL;
	if (!m_sock)
		return 4;
	SwTcpServerSocket *srv = static_cast<SwTcpServerSocket *>(m_sock);
	SwTcpSocket *clientSock = NULL;
	int err = srv->accept(&clientSock);
	if (err != 0)
		return err;
	if (!clientSock)
		return 204;

	SwAkeTcpChannel *ch = new (std::nothrow) SwAkeTcpChannel();
	if (!ch) {
		delete clientSock;
		return 2;
	}
	err = ch->attachAccepted(clientSock, *srv);
	if (err != 0) {
		delete ch;
		return err;
	}
	*outChannel = ch;
	return 0;
}

int SwAkeTcpChannel::waitReadable(int timeoutMs)
{
	if (!m_sock)
		return 4;
	return m_sock->waitReadable(timeoutMs, &m_cancelFlag) ? 0 : 9;
}

int SwAkeTcpChannel::sendRaw(const void *buf, uint32_t len)
{
	if (m_sock == NULL)
		return 4;
	int err = 0;
	uint32_t sent = 0;
	const uint8_t *data = static_cast<const uint8_t *>(buf);
	while (err == 0 && sent != len) {
		int n = m_sock->send(data + sent, len - sent);
		if (n >= 0)
			sent += (uint32_t)n;
		else
			err = 207;
	}
	return err;
}

int SwAkeTcpChannel::fillBuffer(int timeoutMs)
{
	if (!m_sock)
		return 4;
	if (m_bufUsed >= sizeof(m_rxBuf))
		return 0;
	if (!m_sock->waitReadable(timeoutMs, &m_cancelFlag))
		return m_cancelFlag ? 1024 : 9;
	int n = m_sock->recv(m_rxBuf + m_bufUsed, sizeof(m_rxBuf) - m_bufUsed);
	if (n <= 0)
		return 208;
	m_bufUsed += (uint32_t)n;
	return 0;
}

int SwAkeTcpChannel::recvRaw(void *outBuf, unsigned int *outLen,
			     int timeoutMs)
{
	*outLen = 0;
	if (outBuf == NULL)
		return 5;
	if (!m_sock)
		return 4;

	int err = 0;
	bool hasHdr = hasHeader();

	if (!hasHdr && m_ttlEnabled != 0) {
		err = waitReadable(timeoutMs);
		if (err == 0) {
			int n = m_sock->recv(m_rxBuf + m_bufUsed,
					     1035 - m_bufUsed);
			if (n >= 0) {
				if (n != 0) {
					m_bufUsed += (uint32_t)n;
					hasHdr = hasHeader();
				} else {
					err = m_bufUsed == 1035 ? 1028 : 102;
					abort();
				}
			} else {
				err = 208;
			}
		}
	}

	if (err == 0 && hasHdr) {
		uint8_t frameType = m_rxBuf[0];
		uint16_t payloadLenBe = 0;
		memcpy(&payloadLenBe, m_rxBuf + 1, 2);
		uint16_t payloadLen = swSwap16(payloadLenBe);
		bool full = hasFullFrame(payloadLen);

		if (!full && m_ttlEnabled != 0) {
			err = waitReadable(timeoutMs);
			if (err == 0) {
				int n = m_sock->recv(m_rxBuf + m_bufUsed,
						     1035 - m_bufUsed);
				if (n >= 0) {
					if (n != 0) {
						m_bufUsed += (uint32_t)n;
						full = hasFullFrame(payloadLen);
					} else {
						err = m_bufUsed == 1035 ? 1028
									: 102;
						abort();
					}
				} else {
					err = 208;
				}
			}
		}

		if (err == 0 && full) {
			uint32_t frameLen = (uint32_t)payloadLen + 3u;
			uint8_t frameKind = (uint8_t)(m_rxBuf[3] & 0x0Fu);

			if (frameType != 1 || payloadLen == 0 ||
			    (m_rxBuf[3] >> 4) != 0) {
				err = 1010;
			} else if (frameKind != 0 && frameKind != 1 &&
				   frameKind != 8 && frameKind != 9 &&
				   frameKind != 10 && frameKind != 12) {
				err = 1010;
			} else {
				*outLen = frameLen;
				memcpy(outBuf, m_rxBuf, frameLen);
			}
			m_bufUsed -= frameLen;
			memmove(m_rxBuf, m_rxBuf + frameLen, m_bufUsed);
		}
	}

	if (err == 0 && m_ttlEnabled == 0)
		err = 1012;
	return err;
}

int SwAkeTcpChannel::getPeerTtl()
{
	if (!m_ttlEnabled)
		return 1;
	return m_ttlProbe.getPeerTtl();
}

int SwAkeTcpChannel::getLocalAddress(SwNetAddress &out)
{
	if (!m_sock)
		return 4;
	return m_sock->getLocalAddress(out);
}

int SwAkeTcpChannel::getSocketFd(int *outFd)
{
	int err = 8;

	if (m_sock != NULL) {
		int fd = m_sock->fd();
		*outFd = fd;
		if (fd != g_swInvalidFd)
			return 0;
	}
	return err;
}

int SwAkeTcpChannel::disconnectSocket()
{
	if (!m_sock)
		return 4;
	m_sock->close();
	return 0;
}

int SwAkeTcpChannel::getPeerAddress(SwNetAddress &out)
{
	if (!m_sock)
		return 4;
	return m_sock->getPeerAddress(out);
}

int SwAkeTcpChannel::cancel()
{
	m_lastErr = 1;
	return 1;
}

int SwAkeTcpChannel::abort()
{
	m_cancelFlag = 1;
	m_ttlEnabled = 0;
	return 0;
}

int SwAkeTcpChannel::close()
{
	if (m_sock == NULL)
		return 4;
	m_sock->close();
	delete m_sock;
	m_sock = NULL;
	m_ttlProbe.close();
	return 0;
}

/* ---- SwAkeSessionList: authenticated sink sessions grouped by id ---- */

void SwAkeSessionList::abortSessions() const
{
	SwListConstIterator it = m_groups.begin();

	while (m_groups.end() != it) {
		SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

		if (group != NULL)
			group->abortSessions();
		it++;
	}
}

int SwAkeSessionList::allStopped() const
{
	int stopped = 1;
	SwListConstIterator it = m_groups.begin();

	while (stopped != 0 && m_groups.end() != it) {
		SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

		if (group != NULL)
			stopped = group->allStopped();
		it++;
	}
	return stopped;
}

SwAkeSessionList::SwAkeSessionList()
	: m_groups(), m_mutex()
{
}

SwAkeSessionList::~SwAkeSessionList()
{
	bool retry;

	do {
		if (m_mutex.lock()) {
			abortSessions();
			retry = allStopped() == 0;
			if (!m_mutex.unlock())
				retry = false;
			if (retry)
				swSleepMs(10);
		} else {
			retry = false;
		}
	} while (retry);
	if (&m_groups != NULL) {
		SwListIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			if (*it != 0) {
				SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

				if (group != NULL)
					delete group;
			}
			it++;
		}
		m_groups.clear();
	}
}

SwObjectList *SwAkeSessionList::findGroup(uint32_t id, const SwListBase &groups)
{
	SwObjectList *found = NULL;
	SwListConstIterator it = groups.begin();

	while (groups.end() != it && found == NULL) {
		SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

		if (group != NULL && id == group->id())
			found = group;
		it++;
	}
	return found;
}

int SwAkeSessionList::add(uint32_t id, const SwNetAddress &addr, uint8_t label,
			  SwSinkAuthThread *session)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL) {
			result = group->add(addr, label, session);
		} else {
			SwObjectList *added = new (std::nothrow) SwObjectList(id);

			if (added != NULL) {
				result = added->add(addr, label, session);
				if (result != 0) {
					if (added != NULL)
						delete added;
				} else {
					m_groups.pushBack(reinterpret_cast<uintptr_t>(added));
				}
			} else {
				result = 2;
			}
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeSessionList::detachAndFind(uint32_t id, const SwNetAddress &addr,
				    uint8_t *outLabel, SwSinkAuthThread **outSession)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL) {
			group->detachAll();
			result = group->find(addr, outLabel, outSession);
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeSessionList::collectAddresses(uint32_t id, SwListBase &out)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL)
			result = group->collectAddresses(out);
	} else {
		result = 1;
	}
	return result;
}

int SwAkeSessionList::setLabel(uint32_t id, const SwNetAddress &addr, uint8_t label)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL)
			result = group->setLabel(addr, label);
		return result;
	}
	return 1;
}

int SwAkeSessionList::attach(uint32_t id, const SwNetAddress &addr,
			     SwSinkAuthThread *session)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL)
			result = group->attach(addr, session);
	} else {
		result = 1;
	}
	return result;
}

int SwAkeSessionList::collectIds(SwListBase &out) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 0;
		SwListConstIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL) {
				uint32_t *copy = new (std::nothrow) uint32_t(group->id());

				if (copy != NULL) {
					out.pushBack(reinterpret_cast<uintptr_t>(copy));
					it++;
				} else {
					result = 2;
					it = m_groups.end();
				}
			} else {
				it++;
			}
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeSessionList::remove(const SwNetAddress &addr)
{
	int result = 100;
	bool retry;

	do {
		if (!m_mutex.lock()) {
			result = 1;
			retry = false;
			continue;
		}
		retry = false;
		SwListIterator it = m_groups.begin();

		while ((result == 0 || result == 100) && m_groups.end() != it) {
			SwListIterator pos = m_groups.end();
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group == NULL) {
				pos = it;
			} else if (group->contains(addr) && !group->isActive()) {
				result = group->release(addr);
				if (result == 10)
					retry = true;
				else if (group->count() == 0)
					pos = it;
			}
			it++;
			if (m_groups.end() != pos) {
				if (group != NULL) {
					delete group;
					*pos = 0;
				}
				m_groups.erase(pos);
			}
		}
		if (!m_mutex.unlock()) {
			result = 1;
			retry = false;
		}
		if (retry)
			swSleepMs(10);
	} while (retry);
	return result;
}

int SwAkeSessionList::clearSessions() const
{
	SwScopedLock lock;
	int total;

	if (lock.lock(m_mutex)) {
		total = 0;
		SwListConstIterator it = m_groups.begin();

		while (total != -1 && m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL) {
				group->detachAll();
				int count = group->sum();

				if (count == -1)
					total = -1;
				else
					total += count;
			}
			it++;
		}
	} else {
		total = -1;
	}
	return total;
}

int SwAkeSessionList::releaseSession(SwSinkAuthThread *session) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwListConstIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL) {
				int released = group->releaseSession(session);

				if ((released == 0 || released == 100) && result == 100)
					result = released;
			}
			it++;
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeSessionList::isLoopback(uint32_t id, uint8_t *outLoopback)
{
	SwListBase addrs;
	int result = collectAddresses(id, addrs);

	if (result == 0) {
		*outLoopback = 0;
		SwListIterator it = addrs.begin();

		while (addrs.end() != it && *outLoopback == 0) {
			SwNetAddress *peer = reinterpret_cast<SwNetAddress *>(*it);

			if (peer != NULL)
				*outLoopback = peer->isLoopback();
			it++;
		}
	}
	if (&addrs != NULL) {
		SwListIterator it = addrs.begin();

		while (addrs.end() != it) {
			if (*it != 0) {
				SwNetAddress *peer = reinterpret_cast<SwNetAddress *>(*it);

				if (peer != NULL)
					delete peer;
			}
			it++;
		}
		addrs.clear();
	}
	return result;
}

int SwAkeSessionList::findIds(const SwNetAddress &addr, SwListBase &out) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwListConstIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL && group->contains(addr) && !group->isActive()) {
				uint32_t *copy = new (std::nothrow) uint32_t(group->id());

				out.pushBack(reinterpret_cast<uintptr_t>(copy));
				result = 0;
			}
			it++;
		}
	} else {
		result = 1;
	}
	return result;
}

/* ---- SwAkeMoveSessionList: authenticated move sessions grouped by id ---- */

void SwAkeMoveSessionList::abortSessions() const
{
	SwListConstIterator it = m_groups.begin();

	while (m_groups.end() != it) {
		SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

		if (group != NULL)
			group->abortSessions();
		it++;
	}
}

int SwAkeMoveSessionList::allStopped() const
{
	int stopped = 1;
	SwListConstIterator it = m_groups.begin();

	while (stopped != 0 && m_groups.end() != it) {
		SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

		if (group != NULL)
			stopped = group->allStopped();
		it++;
	}
	return stopped;
}

SwAkeMoveSessionList::SwAkeMoveSessionList()
	: m_groups(), m_mutex()
{
}

SwAkeMoveSessionList::~SwAkeMoveSessionList()
{
	bool retry;

	do {
		if (m_mutex.lock()) {
			abortSessions();
			retry = allStopped() == 0;
			if (!m_mutex.unlock())
				retry = false;
			if (retry)
				swSleepMs(50);
		} else {
			retry = false;
		}
	} while (retry);
	if (&m_groups != NULL) {
		SwListIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			if (*it != 0) {
				SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

				if (group != NULL)
					delete group;
			}
			it++;
		}
		m_groups.clear();
	}
}

SwObjectList *SwAkeMoveSessionList::findGroup(uint32_t id, const SwListBase &groups)
{
	SwObjectList *found = NULL;
	SwListConstIterator it = groups.begin();

	while (groups.end() != it && found == NULL) {
		SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

		if (group != NULL && id == group->id())
			found = group;
		it++;
	}
	return found;
}

int SwAkeMoveSessionList::add(uint32_t id, const SwNetAddress &addr, uint8_t label,
			      int keyExpire, uint8_t entryLabel,
			      SwSinkAuthThread *session)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		if (findGroup(id, m_groups) != NULL) {
			result = 101;
		} else {
			SwObjectList *added = new (std::nothrow)
				SwObjectList(id, label, keyExpire);

			if (added != NULL) {
				result = added->create(addr, entryLabel, session);
				if (result != 0) {
					if (added != NULL)
						delete added;
				} else {
					m_groups.pushBack(reinterpret_cast<uintptr_t>(added));
				}
			} else {
				result = 2;
			}
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::detachAndFind(uint32_t id, const SwNetAddress &addr,
					uint8_t label, uint8_t *outLabel,
					SwSinkAuthThread **outSession)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL) {
			group->detachAll();
			result = group->findIfLabel(addr, label, outLabel, outSession);
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::collectAddresses(uint32_t id, SwListBase &out)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL)
			result = group->collectAddresses(out);
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::setLabel(uint32_t id, const SwNetAddress &addr,
				   uint8_t label, uint8_t entryLabel)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL)
			result = group->setLabelIfLabel(addr, label, entryLabel);
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::attach(uint32_t id, const SwNetAddress &addr,
				 uint8_t label, SwSinkAuthThread *session)
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwObjectList *group = findGroup(id, m_groups);

		if (group != NULL)
			result = group->attachIfLabel(addr, label, session);
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::collectIds(SwListBase &out) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 0;
		SwListConstIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL) {
				uint32_t *copy = new (std::nothrow) uint32_t(group->id());

				if (copy != NULL) {
					out.pushBack(reinterpret_cast<uintptr_t>(copy));
					it++;
				} else {
					result = 2;
					it = m_groups.end();
				}
			} else {
				it++;
			}
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::removeIfKeyExpire(const SwNetAddress &addr,
					    const uint32_t &keyExpire)
{
	int result = 100;
	bool retry;

	do {
		if (!m_mutex.lock()) {
			result = 1;
			retry = false;
			continue;
		}
		retry = false;
		SwListIterator it = m_groups.begin();

		while ((result == 0 || result == 100) && m_groups.end() != it) {
			SwListIterator pos = m_groups.end();
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group == NULL) {
				pos = it;
			} else if (group->contains(addr) &&
				   group->keyExpireMatches(keyExpire)) {
				result = group->releaseIfKeyExpire(addr, keyExpire);
				if (result == 10)
					retry = true;
				else if (group->count() == 0)
					pos = it;
			}
			it++;
			if (m_groups.end() != pos) {
				if (group != NULL) {
					delete group;
					*pos = 0;
				}
				m_groups.erase(pos);
			}
		}
		if (!m_mutex.unlock()) {
			result = 1;
			retry = false;
		}
		if (retry)
			swSleepMs(50);
	} while (retry);
	return result;
}

int SwAkeMoveSessionList::remove(const SwNetAddress &addr)
{
	int result = 100;
	bool retry;

	do {
		if (!m_mutex.lock()) {
			result = 1;
			retry = false;
			continue;
		}
		retry = false;
		SwListIterator it = m_groups.begin();

		while ((result == 0 || result == 100) && m_groups.end() != it) {
			SwListIterator pos = m_groups.end();
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group == NULL) {
				pos = it;
			} else if (group->contains(addr) && group->isActive()) {
				result = group->releaseFirst(addr);
				if (result == 10)
					retry = true;
				else if (group->count() == 0)
					pos = it;
			}
			it++;
			if (m_groups.end() != pos) {
				if (group != NULL) {
					delete group;
					*pos = 0;
				}
				m_groups.erase(pos);
			}
		}
		if (!m_mutex.unlock()) {
			result = 1;
			retry = false;
		}
		if (retry)
			swSleepMs(50);
	} while (retry);
	return result;
}

int SwAkeMoveSessionList::removeIfLabel(const SwNetAddress &addr, uint8_t label)
{
	int result = 100;
	bool retry;

	do {
		if (!m_mutex.lock()) {
			result = 1;
			retry = false;
			continue;
		}
		retry = false;
		SwListIterator it = m_groups.begin();

		while ((result == 0 || result == 100) && m_groups.end() != it) {
			SwListIterator pos = m_groups.end();
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group == NULL) {
				pos = it;
			} else if (group->contains(addr) && group->isActive()) {
				result = group->releaseIfLabel(addr, label);
				if (result == 10)
					retry = true;
				else if (group->count() == 0)
					pos = it;
			}
			it++;
			if (m_groups.end() != pos) {
				if (group != NULL) {
					delete group;
					*pos = 0;
				}
				m_groups.erase(pos);
			}
		}
		if (!m_mutex.unlock()) {
			result = 1;
			retry = false;
		}
		if (retry)
			swSleepMs(50);
	} while (retry);
	return result;
}

int SwAkeMoveSessionList::clearSessions() const
{
	SwScopedLock lock;
	int total;

	if (lock.lock(m_mutex)) {
		total = 0;
		SwListConstIterator it = m_groups.begin();

		while (total != -1 && m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL) {
				group->detachAll();
				int count = group->sum();

				if (count == -1)
					total = -1;
				else
					total += count;
			}
			it++;
		}
	} else {
		total = -1;
	}
	return total;
}

int SwAkeMoveSessionList::isLoopback(uint32_t id, uint8_t *outLoopback)
{
	SwListBase addrs;
	int result = collectAddresses(id, addrs);

	if (result == 0) {
		*outLoopback = 0;
		SwListIterator it = addrs.begin();

		while (addrs.end() != it && *outLoopback == 0) {
			SwNetAddress *peer = reinterpret_cast<SwNetAddress *>(*it);

			if (peer != NULL)
				*outLoopback = peer->isLoopback();
			it++;
		}
	}
	if (&addrs != NULL) {
		SwListIterator it = addrs.begin();

		while (addrs.end() != it) {
			if (*it != 0) {
				SwNetAddress *peer = reinterpret_cast<SwNetAddress *>(*it);

				if (peer != NULL)
					delete peer;
			}
			it++;
		}
		addrs.clear();
	}
	return result;
}

int SwAkeMoveSessionList::findIds(const SwNetAddress &addr, SwListBase &out) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwListConstIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL && group->contains(addr) && group->isActive()) {
				uint32_t *copy = new (std::nothrow) uint32_t(group->id());

				out.pushBack(reinterpret_cast<uintptr_t>(copy));
				result = 0;
			}
			it++;
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::findIdsIfKeyExpire(const SwNetAddress &addr,
					     const uint32_t &keyExpire,
					     SwListBase &out) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		SwListConstIterator it = m_groups.begin();

		while (m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL && group->contains(addr) && group->isActive() &&
			    group->keyExpireMatches(keyExpire)) {
				uint32_t *copy = new (std::nothrow) uint32_t(group->id());

				out.pushBack(reinterpret_cast<uintptr_t>(copy));
				result = 0;
			}
			it++;
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::getId(uint32_t *outId, const SwNetAddress &addr,
				uint8_t label, uint32_t filter) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		bool found = false;
		SwListConstIterator it = m_groups.begin();

		while (!found && m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL && group->contains(addr) &&
			    group->labelMatches(label)) {
				*outId = group->id();
				if (filter == 0 || filter == *outId) {
					result = 0;
					found = true;
				}
			}
			it++;
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::getState(uint8_t *outState, const SwNetAddress &addr,
				   uint8_t label) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		bool found = false;
		SwListConstIterator it = m_groups.begin();

		while (!found && m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL && group->contains(addr) &&
			    group->labelMatches(label)) {
				*outState = group->state();
				result = 0;
				found = true;
			}
			it++;
		}
	} else {
		result = 1;
	}
	return result;
}

int SwAkeMoveSessionList::deactivate(const SwNetAddress &addr, uint8_t label) const
{
	SwScopedLock lock;
	int result;

	if (lock.lock(m_mutex)) {
		result = 100;
		bool found = false;
		SwListConstIterator it = m_groups.begin();

		while (!found && m_groups.end() != it) {
			SwObjectList *group = reinterpret_cast<SwObjectList *>(*it);

			if (group != NULL) {
				result = group->deactivate(addr, label);
				if (result == 0)
					found = true;
			}
			it++;
		}
	} else {
		result = 1;
	}
	return result;
}

/* ---- SwObjectList: the sessions authenticated under one id ---- */

SwObjectList::SwObjectList()
	: m_id(0), m_entries(), m_active(0), m_label(0), m_keyExpire(0), m_state(0)
{
}

SwObjectList::SwObjectList(int id)
	: m_id(id), m_entries(), m_active(0), m_label(0), m_keyExpire(0), m_state(0)
{
}

SwObjectList::SwObjectList(int id, uint8_t label)
	: m_id(id), m_entries(), m_active(1), m_label(label), m_keyExpire(0), m_state(1)
{
}

SwObjectList::SwObjectList(int id, uint8_t label, int keyExpire)
	: m_id(id), m_entries(), m_active(1), m_label(label), m_keyExpire(keyExpire),
	  m_state(1)
{
}

SwObjectList::~SwObjectList()
{
	if (&m_entries != NULL) {
		SwListIterator it = m_entries.begin();

		while (m_entries.end() != it) {
			if (*it != 0) {
				SwAkeSessionEntry *entry =
					reinterpret_cast<SwAkeSessionEntry *>(*it);

				if (entry != NULL)
					delete entry;
			}
			it++;
		}
		m_entries.clear();
	}
}

uint32_t SwObjectList::id() const
{
	return m_id;
}

int SwObjectList::add(const SwNetAddress &addr, uint8_t label,
		      SwSinkAuthThread *session)
{
	int result = 0;
	SwListIterator it = m_entries.begin();

	while (result == 0 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer)
				result = 101;
		}
		it++;
	}
	if (result == 0) {
		SwAkeSessionEntry *entry = new (std::nothrow) SwAkeSessionEntry(this);

		if (entry != NULL) {
			entry->setPeerAddr(addr);
			entry->setLabel(label);
			if (session != NULL)
				entry->attach(session);
			m_entries.pushBack(reinterpret_cast<uintptr_t>(entry));
		} else {
			result = 2;
		}
	}
	return result;
}

int SwObjectList::insert(const SwNetAddress &addr, uint8_t label,
			 SwSinkAuthThread *session)
{
	if (m_active == 0)
		return 4;
	int result = 0;
	SwAkeSessionEntry *entry = new (std::nothrow) SwAkeSessionEntry(this);

	if (entry != NULL) {
		entry->setPeerAddr(addr);
		entry->setLabel(label);
		if (session != NULL)
			entry->attach(session);
		m_entries.pushBack(reinterpret_cast<uintptr_t>(entry));
	} else {
		result = 2;
	}
	return result;
}

int SwObjectList::create(const SwNetAddress &addr, uint8_t label,
			 SwSinkAuthThread *session)
{
	if (m_active == 0)
		return 4;
	int result = 0;
	SwAkeSessionEntry *entry = new (std::nothrow) SwAkeSessionEntry(this);

	if (entry != NULL) {
		entry->setPeerAddr(addr);
		entry->setLabel(label);
		if (session != NULL)
			entry->attach(session);
		m_entries.pushBack(reinterpret_cast<uintptr_t>(entry));
	} else {
		result = 2;
	}
	return result;
}

int SwObjectList::release(const SwNetAddress &addr)
{
	int result = 100;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwListIterator pos = m_entries.end();
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer) {
				result = 0;
				pos = it;
				SwSinkAuthThread *session = NULL;

				if (entry->getSession(&session) != 100 &&
				    !session->isStopped()) {
					session->cancel(1024);
					result = 10;
				}
			}
		} else {
			pos = it;
		}
		it++;
		if (m_entries.end() != pos && result == 0) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			m_entries.erase(pos);
		}
	}
	return result;
}

int SwObjectList::releaseIfKeyExpire(const SwNetAddress &addr,
				     const uint32_t &keyExpire)
{
	int result = 100;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwListIterator pos = m_entries.end();
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer) {
				result = 0;
				pos = it;
				SwSinkAuthThread *session = NULL;

				if (entry->getSession(&session) != 100) {
					if (keyExpireMatches(keyExpire)) {
						if (!session->isStopped()) {
							session->cancel(1024);
							result = 10;
						}
					} else {
						result = 100;
					}
				}
			}
		} else {
			pos = it;
			result = 0;
		}
		it++;
		if (m_entries.end() != pos && result == 0) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			m_entries.erase(pos);
		}
	}
	return result;
}

int SwObjectList::releaseFirst(const SwNetAddress &addr)
{
	int result = 100;
	SwListIterator it = m_entries.begin();
	bool scan = true;

	it = m_entries.begin();
	while (scan && m_entries.end() != it) {
		SwListIterator pos = m_entries.end();
		bool erase = false;
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer) {
				result = 0;
				erase = true;
				pos = it;
				SwSinkAuthThread *session = NULL;

				if (entry->getSession(&session) != 100 &&
				    !session->isStopped()) {
					session->cancel(1024);
					result = 10;
					erase = false;
					scan = false;
				}
			}
		} else {
			pos = it;
			erase = true;
		}
		it++;
		if (m_entries.end() != pos && erase) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			m_entries.erase(pos);
		}
	}
	return result;
}

int SwObjectList::releaseIfLabel(const SwNetAddress &addr, const uint8_t &label)
{
	int result = 100;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwListIterator pos = m_entries.end();
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer) {
				result = 0;
				pos = it;
				SwSinkAuthThread *session = NULL;

				if (entry->getSession(&session) != 100) {
					if (labelMatches(label)) {
						if (!session->isStopped()) {
							session->cancel(1024);
							result = 10;
						}
					} else {
						result = 100;
					}
				}
			}
		} else {
			pos = it;
			result = 0;
		}
		it++;
		if (m_entries.end() != pos && result == 0) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			m_entries.erase(pos);
		}
	}
	return result;
}

int SwObjectList::find(const SwNetAddress &addr, uint8_t *outLabel,
		       SwSinkAuthThread **outSession) const
{
	int result = 100;
	SwListConstIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer) {
				result = 0;
				*outLabel = entry->label();
				entry->getSession(outSession);
			}
		}
		it++;
	}
	return result;
}

int SwObjectList::findIfLabel(const SwNetAddress &addr, uint8_t label,
			      uint8_t *outLabel, SwSinkAuthThread **outSession) const
{
	int result = 100;
	SwListConstIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer &&
			    labelMatches(label)) {
				result = 0;
				*outLabel = entry->label();
				entry->getSession(outSession);
			}
		}
		it++;
	}
	return result;
}

size_t SwObjectList::count() const
{
	return m_entries.size();
}

int SwObjectList::collectAddresses(SwListBase &out) const
{
	SwListConstIterator it = m_entries.begin();

	while (m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress *peer = new (std::nothrow) SwNetAddress();

			if (peer != NULL) {
				if (entry->getPeerAddr(peer) != 0) {
					if (peer != NULL)
						delete peer;
				} else {
					out.pushBack(reinterpret_cast<uintptr_t>(peer));
				}
			}
		}
		it++;
	}
	return 0;
}

int SwObjectList::setLabel(const SwNetAddress &addr, uint8_t label)
{
	int result = 100;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer) {
				entry->setLabel(label);
				result = 0;
			}
		}
		it++;
	}
	return result;
}

int SwObjectList::setLabelIfLabel(const SwNetAddress &addr, uint8_t label,
				  uint8_t entryLabel)
{
	int result = 100;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer &&
			    labelMatches(label)) {
				entry->setLabel(entryLabel);
				result = 0;
			}
		}
		it++;
	}
	return result;
}

int SwObjectList::attach(const SwNetAddress &addr, SwSinkAuthThread *session)
{
	int result = 100;
	int attached = 0;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer) {
				attached = entry->attach(session);
				result = 0;
			}
		}
		it++;
	}
	if (result == 0 && attached != 0)
		result = attached;
	return result;
}

int SwObjectList::attachIfLabel(const SwNetAddress &addr, uint8_t label,
				SwSinkAuthThread *session)
{
	int result = 100;
	int attached = 0;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer &&
			    labelMatches(label)) {
				attached = entry->attach(session);
				result = 0;
			}
		}
		it++;
	}
	if (result == 0 && attached != 0)
		result = attached;
	return result;
}

int SwObjectList::deactivate(const SwNetAddress &addr, uint8_t label)
{
	int result = 100;
	SwListIterator it = m_entries.begin();

	while (result == 100 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 && addr == peer &&
			    labelMatches(label)) {
				m_state = 0;
				result = 0;
			}
		}
		it++;
	}
	return result;
}

int SwObjectList::detachAll()
{
	SwListIterator it = m_entries.begin();

	while (m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL)
			entry->detach();
		it++;
	}
	return 0;
}

bool SwObjectList::contains(const SwNetAddress &addr) const
{
	bool found = false;
	SwListBase addrs;

	if (collectAddresses(addrs) == 0 && addrs.size() != 0) {
		SwListIterator it = addrs.begin();

		while (!found && addrs.end() != it) {
			SwNetAddress *peer = reinterpret_cast<SwNetAddress *>(*it);

			if (peer != NULL && addr == *peer)
				found = true;
			it++;
		}
	}
	if (&addrs != NULL) {
		SwListIterator it = addrs.begin();

		while (addrs.end() != it) {
			if (*it != 0) {
				SwNetAddress *peer = reinterpret_cast<SwNetAddress *>(*it);

				if (peer != NULL)
					delete peer;
			}
			it++;
		}
		addrs.clear();
	}
	return found;
}

int SwObjectList::sum() const
{
	int total = 0;
	SwListConstIterator it = m_entries.begin();

	while (total != -1 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			int count = entry->state();

			if (count == -1) {
				SwNetAddress peer;

				entry->getPeerAddr(&peer);
				total = -1;
			} else {
				total += count;
			}
		}
		it++;
	}
	return total;
}

int SwObjectList::releaseSession(SwSinkAuthThread *session) const
{
	int result = 100;
	SwListConstIterator it = m_entries.begin();

	while (m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwSinkAuthThread *attached = NULL;

			if (entry->getSession(&attached) == 0 && session == attached) {
				entry->takeSession();
				result = 0;
			}
		}
		it++;
	}
	return result;
}

void SwObjectList::abortSessions() const
{
	SwListConstIterator it = m_entries.begin();

	while (m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwSinkAuthThread *session = NULL;

			if (entry->getSession(&session) == 0 && session != NULL &&
			    !session->isStopped())
				session->cancel(1025);
		}
		it++;
	}
}

int SwObjectList::allStopped() const
{
	int stopped = 1;
	SwListConstIterator it = m_entries.begin();

	while (stopped != 0 && m_entries.end() != it) {
		SwAkeSessionEntry *entry = reinterpret_cast<SwAkeSessionEntry *>(*it);

		if (entry != NULL) {
			SwSinkAuthThread *session = NULL;

			if (entry->getSession(&session) == 0 && session != NULL)
				stopped = session->isStopped();
		}
		it++;
	}
	return stopped;
}

uint8_t SwObjectList::isActive() const
{
	return m_active;
}

uint8_t SwObjectList::getLabel(uint8_t *outLabel) const
{
	if (m_active != 0)
		*outLabel = m_label;
	else
		*outLabel = 0;
	return m_active;
}

bool SwObjectList::labelMatches(const uint8_t &label) const
{
	uint8_t result = 0;

	if (m_active != 0) {
		if (label == m_label)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

bool SwObjectList::keyExpireMatches(const uint32_t &keyExpire) const
{
	uint8_t result = 0;

	if (m_active != 0) {
		if (keyExpire == (uint32_t)m_keyExpire)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

uint8_t SwObjectList::state() const
{
	return m_state;
}

/* ---- SwAkeSessionEntry: one authenticated peer of a session group ---- */

SwAkeSessionEntry::SwAkeSessionEntry(SwObjectList *owner)
	: m_peerAddr(), m_label(1), m_session(NULL), m_owner(owner)
{
}

SwAkeSessionEntry::~SwAkeSessionEntry()
{
	if (m_session != NULL) {
		if (!m_session->isStopped())
			m_session->cancel(1024);
		m_session->join();
		delete m_session;
		m_session = NULL;
	}
	uint32_t id = m_owner->id();
	SdiDevice *device = NULL;

	if (SdiDevice::getInstance(&device) == 0 && device != NULL)
		device->closeSession(id);
}

int SwAkeSessionEntry::setPeerAddr(const SwNetAddress &addr)
{
	if (!addr.isValid())
		return 5;
	m_peerAddr = addr;
	return 0;
}

int SwAkeSessionEntry::getPeerAddr(SwNetAddress *out) const
{
	if (!m_peerAddr.isValid())
		return 4;
	*out = m_peerAddr;
	return 0;
}

int SwAkeSessionEntry::attach(SwSinkAuthThread *session)
{
	detach();
	if (m_session != NULL)
		return 101;
	m_session = session;
	return 0;
}

int SwAkeSessionEntry::getSession(SwSinkAuthThread **out) const
{
	int result = 0;

	if (m_session == NULL)
		return 100;
	*out = m_session;
	return result;
}

int SwAkeSessionEntry::detach()
{
	if (m_session == NULL)
		return 100;
	if (m_session->isStopped()) {
		m_session->join();
		delete m_session;
		m_session = NULL;
	}
	return 0;
}

void SwAkeSessionEntry::setLabel(uint8_t label)
{
	m_label = label;
}

uint8_t SwAkeSessionEntry::label() const
{
	return m_label;
}

int SwAkeSessionEntry::state()
{
	int result = 0;

	if (m_session != NULL)
		return m_session->isMoveCapable();
	return result;
}

SwSinkAuthThread *SwAkeSessionEntry::takeSession()
{
	SwSinkAuthThread *session = m_session;

	m_session = NULL;
	return session;
}

extern "C" int swTimerStopCopy(SwTimer *timer)
{
	timer->stop();
	return 0;
}

extern "C" const uint32_t g_swTimeoutDurations[12] = {
	1000, 10000, 9000, 9000, 1000, 1000,
	1000, 1000, 1000, 9000, 1000, 1000
};
extern "C" const uint32_t g_swTimeoutUnit = 1000;

extern "C" const uint32_t g_swNonceSize = 16;

extern "C" unsigned long long g_swMaskEfd8 = 0;
extern "C" unsigned long long g_swMaskEfe0 = 0;
extern "C" unsigned long long g_swMaskEfe8 = 0;
extern "C" unsigned long long g_swMaskEfd0 = 0;
extern "C" unsigned long long g_swMaskMoveExtension = 0x100000000000ull;
extern "C" unsigned long long g_swMaskMvFinalize = 0x4000ull;
extern "C" unsigned long long g_swMaskChallengeCmd = 0x1ull;
extern "C" unsigned long long g_swMaskRttSetup = 0x1000ull;
extern "C" unsigned long long g_swMaskMovePhase = 0x20ull;
extern "C" unsigned long long g_swMaskMoveB = 0x800000000ull;
extern "C" unsigned long long g_swMaskMoveC = 0x400000000ull;
extern "C" unsigned long long g_swMaskMoveD = 0x2000000000ull;
extern "C" unsigned long long g_swMaskMoveE = 0x200000000ull;
extern "C" unsigned long long g_swMaskMoveF = 0x1000000000ull;
extern "C" unsigned long long g_swMaskMoveA = 0x100000000ull;
extern "C" unsigned long long g_swMaskResponseCmd = 0x2ull;
extern "C" unsigned long long g_swMaskMvInit = 0x2000ull;
extern "C" unsigned long long g_swMaskRttReady = 0x80ull;
extern "C" unsigned long long g_swMaskRttSetupCmd = 0x100ull;
extern "C" unsigned long long g_swMaskRttTest = 0x200ull;
extern "C" unsigned long long g_swMaskRttVerify = 0x400ull;
extern "C" unsigned long long g_swMaskSrm = 0x8ull;
extern "C" unsigned long long g_swMaskBgSrmRsp = 0x20000000ull;
extern "C" unsigned long long g_swMaskContentKeyReqRsp = 0x100000ull;
extern "C" unsigned long long g_swMaskMoveExtensionRsp = 0x80000000ull;
extern "C" unsigned long long g_swMaskChallengeRsp = 0x10000ull;
extern "C" unsigned long long g_swMaskRejectRsp = 0x40000000ull;
extern "C" unsigned long long g_swMaskRttReadyRsp = 0x200000ull;
extern "C" unsigned long long g_swMaskExchangeKeyRsp = 0x40000ull;
extern "C" unsigned long long g_swMaskMoveExtensionB = 0x20000000000ull;
extern "C" unsigned long long g_swMaskMoveExtensionC = 0x10000000000ull;
extern "C" unsigned long long g_swMaskMoveExtensionD = 0x80000000000ull;
extern "C" unsigned long long g_swMaskMoveExtensionE = 0x8000000000ull;
extern "C" unsigned long long g_swMaskMoveExtensionF = 0x40000000000ull;
extern "C" unsigned long long g_swMaskCapabilityExch = 0x4000000000ull;
extern "C" unsigned long long g_swMaskRttSetupRsp = 0x400000ull;
extern "C" unsigned long long g_swMaskResponseRsp = 0x20000ull;
extern "C" unsigned long long g_swMaskCapabilityExchRsp = 0x8000ull;
extern "C" unsigned long long g_swMaskRttTestRsp = 0x2000000ull;
extern "C" unsigned long long g_swMaskRttVerifyRsp = 0x4000000ull;
extern "C" unsigned long long g_swMaskRttVerifyReadyRsp = 0x8000000ull;
extern "C" unsigned long long g_swMaskCapabilityExchResponse = 0x10000000ull;
extern "C" unsigned long long g_swMaskSrmRsp = 0x80000ull;
extern "C" unsigned long long g_swMaskStatusRsp = 0x1000000ull;
extern "C" unsigned long long g_swMaskStatusCmd = 0x40ull;
extern "C" const uint32_t g_swChallengeBaseLen = 8;
extern "C" unsigned long long g_swMaskEe90 = 0;
extern "C" unsigned long long g_swMaskEeb8 = 0;
extern "C" unsigned long long g_swMaskEe98 = 0;
extern "C" unsigned long long g_swMaskEeb0 = 0;
extern "C" unsigned long long g_swMaskEea8 = 0;
extern "C" unsigned long long g_swMaskEec0 = 0;
extern "C" unsigned long long g_swMaskEd68 = 0;
extern "C" unsigned long long g_swMaskEe60 = 0;
extern "C" unsigned long long g_swMaskEe58 = 0;
extern "C" unsigned long long g_swMaskEfa8 = 0;
extern "C" unsigned long long g_swMaskEe78 = 0;
extern "C" unsigned long long g_swMaskEfc8 = 0;
extern "C" unsigned long long g_swMaskEea0 = 0;

/* mask literals for the per-type macro constructors */
extern "C" unsigned long long g_swMaskCtor01 = 0x800ull;
extern "C" unsigned char g_swAkeSubfnParamNone = 0xFF;
extern "C" unsigned char g_swAkeStatusGateFlag = 0xFF;
extern "C" unsigned char g_swAkeSubfnParamOne = 1;
extern "C" const unsigned char g_swAkeBytePairProcedure = 1;
extern "C" const unsigned short g_swAkeBytePairPayloadLen = 27;
extern "C" const unsigned char g_swAkeBytePairStatus = 0xFF;
extern "C" const unsigned char g_swAkeBytePairFrameType = 9;
extern "C" const unsigned char g_swAkeBytePairVersionHi = 0xFF;
extern "C" const unsigned char g_swAkeBytePairVersionLo = 0xFF;
extern "C" const unsigned char g_swAkeBytePairCtype = 34;
extern "C" const unsigned char g_swAkeBytePairSubfunction = 0xFF;
extern "C" const unsigned char g_swAkeBytePairLabel = 0xFF;
extern "C" const unsigned char g_swAkeBytePairExchKey = 0xFF;
extern "C" const unsigned char g_swAkeBytePairInfoFlag = 0xFF;
extern "C" const unsigned char g_swAkeBytePairExchKeyType = 0xFF;
extern "C" const unsigned char g_swAkeBytePairSubfnParam = 0xFF;
extern "C" const unsigned short g_swAkeMoveTriplePayloadLen = 35;
extern "C" const unsigned char g_swAkeMoveTripleCtype = 36;
extern "C" const unsigned char g_swAkeUnitModeByte = 0xFF;
extern "C" const unsigned char g_swAkeByteValueR3 = 1;
extern "C" const unsigned short g_swAkeByteValuePayloadLen = 9;
extern "C" const unsigned char g_swAkeByteValueCtype = 40;
extern "C" unsigned long long g_swMaskCtor02 = 0x10ull;
extern "C" unsigned long long g_swMaskCtor03 = 0x100000000000ull;
extern "C" unsigned long long g_swMaskCtor04 = 0x4000ull;
extern "C" unsigned long long g_swMaskCtor05 = 0x1ull;
extern "C" unsigned long long g_swMaskCtor06 = 0x1000ull;
extern "C" unsigned long long g_swMaskCtor07 = 0x20ull;
extern "C" unsigned long long g_swMaskCtor08 = 0x4ull;
extern "C" unsigned long long g_swMaskCtor09 = 0x800000000ull;
extern "C" unsigned long long g_swMaskCtor10 = 0x400000000ull;
extern "C" unsigned long long g_swMaskCtor11 = 0x2000000000ull;
extern "C" unsigned long long g_swMaskCtor12 = 0x200000000ull;
extern "C" unsigned long long g_swMaskCtor13 = 0x1000000000ull;
extern "C" unsigned long long g_swMaskCtor14 = 0x100000000ull;
extern "C" unsigned long long g_swMaskCtor15 = 0x2ull;
extern "C" unsigned long long g_swMaskCtor16 = 0x2000ull;
extern "C" unsigned long long g_swMaskCtor17 = 0x80ull;
extern "C" unsigned long long g_swMaskCtor18 = 0x100ull;
extern "C" unsigned long long g_swMaskCtor19 = 0x200ull;
extern "C" unsigned long long g_swMaskCtor20 = 0x400ull;
extern "C" unsigned long long g_swMaskCtor21 = 0x8ull;
extern "C" unsigned long long g_swMaskCtor22 = 0x400000ull;
extern "C" unsigned long long g_swMaskCtor23 = 0x20000000ull;
extern "C" unsigned long long g_swMaskCtor24 = 0x100000ull;
extern "C" unsigned long long g_swMaskCtor25 = 0x80000000ull;
extern "C" unsigned long long g_swMaskCtor26 = 0x10000ull;
extern "C" unsigned long long g_swMaskCtor27 = 0x40000000ull;
extern "C" unsigned long long g_swMaskCtor28 = 0x200000ull;
extern "C" unsigned long long g_swMaskCtor29 = 0x40000ull;
extern "C" unsigned long long g_swMaskCtor30 = 0x20000000000ull;
extern "C" unsigned long long g_swMaskCtor31 = 0x10000000000ull;
extern "C" unsigned long long g_swMaskCtor32 = 0x80000000000ull;
extern "C" unsigned long long g_swMaskCtor33 = 0x8000000000ull;
extern "C" unsigned long long g_swMaskCtor34 = 0x40000000000ull;
extern "C" unsigned long long g_swMaskCtor36 = 0x1000000ull;
extern "C" unsigned long long g_swMaskCtor37 = 0x20000ull;
extern "C" unsigned long long g_swMaskCtor38 = 0x8000ull;
extern "C" unsigned long long g_swMaskCtor39 = 0x2000000ull;
extern "C" unsigned long long g_swMaskCtor40 = 0x4000000ull;
extern "C" unsigned long long g_swMaskCtor41 = 0x8000000ull;
extern "C" unsigned long long g_swMaskCtor42 = 0x10000000ull;
extern "C" unsigned long long g_swMaskCtor43 = 0x80000ull;
