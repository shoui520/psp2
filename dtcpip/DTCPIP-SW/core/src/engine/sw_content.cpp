/*
 * DTCPIP-SW content controllers:
 *   - SwContentSupport (content + content manager lifecycle, SRM update)
 *   - SwContent (sink & move-sink authentication and move command controller)
 */

#include "sw_engine.h"

#include <string.h>

SwAkeConfig g_swDefaultAkeConfig(4, 8, 1);

/* ---- SwContentSupport ---- */

SwDualMutexBase::SwDualMutexBase()
{
}

SwDualMutexBase::~SwDualMutexBase()
{
}

/* brings the SDI device up; 2 when there is none */
int SwDualMutexBase::initDevice()
{
	int err = 0;
	SdiDevice *device = SdiDevice::instance();
	if (device == NULL)
		err = 2;
	else
		err = device->init();
	return err;
}

SwContentSupport::SwContentSupport()
	: m_content(NULL), m_manager(NULL)
{
	SdiDevice *dev = NULL;
	SdiDevice::getInstance(&dev);
}

SwContentSupport::~SwContentSupport()
{
	SwScopedLock guardContent;
	guardContent.lock(m_contentMutex);
	SwScopedLock guardManager;
	guardManager.lock(m_managerMutex);
	releaseManagerLocked();
	releaseContentLocked();
}

int SwContentSupport::releaseContentLocked()
{
	if (m_manager != NULL)
		return 8;
	if (m_content != NULL) {
		delete m_content;
		m_content = NULL;
	}
	return 0;
}

int SwContentSupport::releaseManagerLocked()
{
	if (m_manager != NULL) {
		delete m_manager;
		m_manager = NULL;
	}
	return 0;
}

int SwContentSupport::createContent(void **content, void *observer)
{
	if (content == NULL)
		return 5;
	SwScopedLock guard;
	if (!guard.lock(m_contentMutex))
		return 1;
	int err = initDevice();
	if (err == 0 && m_content == NULL) {
		m_content = new (std::nothrow) SwContent();
		if (m_content == NULL)
			err = 2;
	}
	if (err != 0) {
		releaseContentLocked();
	} else {
		*content = reinterpret_cast<struct SwMwContent *>(m_content);
		m_content->setObserver(static_cast<SwAkeObserverBase *>(observer));
	}
	return err;
}

int SwContentSupport::releaseContent()
{
	SwScopedLock guard;
	if (!guard.lock(m_contentMutex))
		return 1;
	return releaseContentLocked();
}

int SwContentSupport::createManager(void **manager)
{
	if (manager == NULL)
		return 5;
	if (m_content == NULL)
		return 4;
	SwScopedLock guard;
	if (!guard.lock(m_managerMutex))
		return 1;
	int err = initDevice();
	if (m_manager == NULL) {
		m_manager = new (std::nothrow) SwContentManager(this);
		if (m_manager == NULL)
			err = 2;
	}
	if (err == 0)
		*manager = static_cast<struct SwMwContentManager *>(m_manager);
	if (err != 0)
		releaseManagerLocked();
	return err;
}

int SwContentSupport::releaseManager()
{
	SwScopedLock guard;
	if (!guard.lock(m_managerMutex))
		return 1;
	return releaseManagerLocked();
}

int SwContentSupport::setSrm(const void *data, size_t size)
{
	SdiDevice *dev = SdiDevice::instance();
	if (dev == NULL)
		return 1;
	SwCert cert;
	int err = dev->getDeviceCert(&cert);
	if (err != 0)
		return err;
	SwSrm srm;
	err = srm.setRaw(data, size, &cert);
	if (err == 0)
		err = dev->setSrm(&srm);
	return err;
}

SwContent *SwContentSupport::content()
{
	SwScopedLock guard;
	if (!guard.lock(m_contentMutex))
		return NULL;
	return m_content;
}

SwContentManager *SwContentSupport::manager()
{
	SwScopedLock guard;
	if (!guard.lock(m_managerMutex))
		return NULL;
	return m_manager;
}

bool SwContentSupport::isSessionInUse(uint32_t sessionId)
{
	bool inUse = false;
	SwScopedLock guard;
	if (!guard.lock(m_managerMutex))
		return false;
	if (m_manager != NULL)
		inUse = m_manager->isSessionInUse(sessionId);
	return inUse;
}

/* ---- SwContent ---- */

SwContent::SwContent()
	: m_threads(), m_threadsMutex()
{
}

SwContent::~SwContent()
{
	for (;;) {
		m_threadsMutex.lock();
		bool allStopped = true;
		SwListIterator it = m_threads.begin();
		while (it != m_threads.end()) {
			SwSinkAuthThread *th = reinterpret_cast<SwSinkAuthThread *>(*it);
			SwListIterator cur = it;
			++it;
			if (th == NULL) {
				m_threads.erase(cur);
			} else if (th->isStopped()) {
				delete th;
				m_threads.erase(cur);
			} else {
				th->cancel(1025);
				allStopped = false;
			}
		}
		m_threadsMutex.unlock();
		if (allStopped)
			break;
		swYield();
	}
}

int SwContent::findActiveMoveSession(SwSinkAkeSession **outSession,
				     const SwNetAddress &addr, uint8_t label)
{
	if (outSession == NULL)
		return 5;
	*outSession = NULL;
	if (!addr.isValid())
		return 5;

	SwScopedLock lock;

	if (!lock.lock(m_threadsMutex))
		return 1;
	int result = 100;
	SwListIterator it = m_threads.begin();

	while (m_threads.end() != it) {
		SwSinkAuthThread *thread = reinterpret_cast<SwSinkAuthThread *>(*it);

		if (thread != NULL) {
			if (thread->isRunning()) {
				SwNetAddress peer(thread->peerAddress());

				if (addr == peer) {
					SwSinkAkeSession *session = thread->session();

					if (session != NULL && session->isActive()) {
						uint8_t activeLabel = 0;

						if (session->getActiveMoveLabel(&activeLabel)) {
							if (label == activeLabel) {
								it = m_threads.end();
								*outSession = session;
								result = 0;
							} else {
								it++;
							}
						} else {
							it++;
						}
					} else {
						it++;
					}
				} else {
					it++;
				}
			} else {
				SwListIterator cur(it);

				it++;
				delete thread;
				*cur = 0;
				m_threads.erase(cur);
			}
		} else {
			SwListIterator cur(it);

			it++;
			m_threads.erase(cur);
		}
	}
	if (result != 0)
		*outSession = NULL;
	return result;
}

bool SwContent::isSinkSessionInUse(const SwNetAddress &addr)
{
	bool inUse = false;
	SwListBase ids;

	if (m_sinkSessions.findIds(addr, ids) == 0) {
		SwListIterator it = ids.begin();

		while (ids.end() != it && !inUse) {
			uint32_t *id = reinterpret_cast<uint32_t *>(*it);

			if (id != NULL) {
				struct SwMwContentSupport *support = NULL;

				if (SwMwContentSupportCreate(&support) == 0 && support != NULL)
					inUse = static_cast<SwContentSupport *>(support)->isSessionInUse(*id);
			}
			it++;
		}
	}
	if (&ids != NULL) {
		SwListIterator it = ids.begin();

		while (ids.end() != it) {
			if (*it != 0)
				delete reinterpret_cast<uint32_t *>(*it);
			it++;
		}
		ids.clear();
	}
	return inUse;
}

bool SwContent::isMoveSessionInUse(const SwNetAddress &addr, const uint32_t &sessionId)
{
	bool inUse = false;
	SwListBase ids;

	if (m_moveSessions.findIdsIfKeyExpire(addr, sessionId, ids) == 0) {
		SwListIterator it = ids.begin();

		while (ids.end() != it && !inUse) {
			uint32_t *id = reinterpret_cast<uint32_t *>(*it);

			if (id != NULL) {
				struct SwMwContentSupport *support = NULL;

				if (SwMwContentSupportCreate(&support) == 0 && support != NULL)
					inUse = static_cast<SwContentSupport *>(support)->isSessionInUse(*id);
			}
			it++;
		}
	}
	if (&ids != NULL) {
		SwListIterator it = ids.begin();

		while (ids.end() != it) {
			if (*it != 0)
				delete reinterpret_cast<uint32_t *>(*it);
			it++;
		}
		ids.clear();
	}
	return inUse;
}

int SwContent::begin(void *uri, int value, int mode)
{
	(void)mode;
	uint32_t dummyId = 0;
	return start(&dummyId, static_cast<SwNetAddress *>(uri), value);
}

int SwContent::start(uint32_t *outSessionId, SwNetAddress *uri, int mode)
{
	SwString host;
	int result = uri->getHost(host);

	if (result == 0) {
		if ("0.0.0.0" == host) {
			uint32_t id = 0;
			SdiDevice *device = SdiDevice::instance();

			if (device != NULL) {
				result = device->openSinkSession(&id, *uri, 2, 0);
				if (result == 0)
					result = addSinkSession(*uri, id, 0);
			} else {
				result = 1;
			}
		} else {
			if (!uri->isValid())
				return 5;

			SwScopedLock lock;

			if (!lock.lock(m_threadsMutex))
				return 1;
			result = 100;
			SwListIterator it = m_threads.begin();

			while (m_threads.end() != it) {
				SwSinkAuthThread *thread = reinterpret_cast<SwSinkAuthThread *>(*it);

				if (thread != NULL) {
					if (thread->isRunning()) {
						SwNetAddress peer(thread->peerAddress());

						if (*uri == peer) {
							if (thread->isMoveAuth()) {
								it++;
							} else {
								result = 101;
								it = m_threads.end();
							}
						} else {
							it++;
						}
					} else {
						SwListIterator cur(it);

						it++;
						delete thread;
						*cur = 0;
						m_threads.erase(cur);
					}
				} else {
					SwListIterator cur(it);

					it++;
					m_threads.erase(cur);
				}
			}
			if (result != 101) {
				SwSinkAuthThread *thread = new (std::nothrow) SwSinkAuthThread();

				if (thread != NULL) {
					result = thread->configureWithId(outSessionId, this, *uri, mode,
									 g_swDefaultAkeConfig);
					if (result == 0) {
						result = thread->start();
						if (result == 0) {
							uintptr_t entry = reinterpret_cast<uintptr_t>(thread);

							m_threads.pushBack(entry);
						}
					}
					if (result != 0 && thread != NULL)
						delete thread;
				} else {
					result = 2;
				}
			}
		}
	}
	return result;
}

int SwContent::close(SwNetAddress *uri)
{
	if (isSinkSessionInUse(*uri))
		return 8;

	SwScopedLock lock;

	if (!lock.lock(m_threadsMutex))
		return 1;
	bool canceled = false;
	SwListIterator it = m_threads.begin();

	while (m_threads.end() != it) {
		SwSinkAuthThread *thread = reinterpret_cast<SwSinkAuthThread *>(*it);

		if (thread != NULL) {
			SwNetAddress peer(thread->peerAddress());

			if (peer == *uri) {
				thread->cancel(1027);
				canceled = true;
				SwListIterator cur(it);

				it++;
				delete thread;
				*cur = 0;
				m_threads.erase(cur);
			} else {
				it++;
			}
		} else {
			it++;
		}
	}
	int result = removeSinkSession(*uri);

	if (result == 100 && canceled)
		result = 0;
	return result;
}

int SwContent::list(void *out)
{
	return SwAkeSessionTable::list(out);
}

int SwContent::setUri(uint32_t *outSessionId, SwNetAddress *uri, int mode)
{
	if (!uri->isValid())
		return 5;

	SwScopedLock lock;

	if (!lock.lock(m_threadsMutex))
		return 1;
	int result;
	SwSinkAuthThread *thread = new (std::nothrow) SwSinkAuthThread(1, 0, 0);

	if (thread != NULL) {
		result = thread->configureWithId(outSessionId, this, *uri, mode,
						 g_swDefaultAkeConfig);
		if (result == 0) {
			result = thread->start();
			if (result == 0) {
				uintptr_t entry = reinterpret_cast<uintptr_t>(thread);

				m_threads.pushBack(entry);
			}
		}
		if (result != 0 && thread != NULL)
			delete thread;
	} else {
		result = 2;
	}
	return result;
}

int SwContent::operation(SwNetAddress *uri, const uint32_t *sessionId)
{
	if (isMoveSessionInUse(*uri, *sessionId))
		return 8;

	SwScopedLock lock;

	if (!lock.lock(m_threadsMutex))
		return 1;
	bool canceled = false;
	SwListIterator it = m_threads.begin();

	while (m_threads.end() != it) {
		SwSinkAuthThread *thread = reinterpret_cast<SwSinkAuthThread *>(*it);

		if (thread != NULL) {
			SwNetAddress peer(thread->peerAddress());

			if (peer == *uri && thread->matchesSessionId(sessionId)) {
				thread->cancel(1027);
				canceled = true;
				SwListIterator cur(it);

				it++;
				delete thread;
				*cur = 0;
				m_threads.erase(cur);
			} else {
				it++;
			}
		} else {
			it++;
		}
	}
	int result = removeMoveSession(*uri, *sessionId);

	if (result == 100 && canceled)
		result = 0;
	return result;
}

int SwContent::removeMoveSession(const SwNetAddress &addr, const uint32_t &sessionId)
{
	int result = m_moveSessions.removeIfKeyExpire(addr, sessionId);

	for (int retries = 20; result == 10 && retries != 0; retries--) {
		swSleepMs(10);
		result = m_moveSessions.removeIfKeyExpire(addr, sessionId);
	}
	return result;
}

int SwContent::request(SwNetAddress *uri, unsigned char label,
		       struct SwMwMoveMessage *message, int value)
{
	if (!uri->isValid())
		return 5;

	uint32_t sessionId = 0;
	int result = getMoveSessionId(&sessionId, *uri, label, value);
	if (result == 0) {
		SdiDevice *device = SdiDevice::instance();
		if (device == NULL)
			result = 1;
		else
			result = device->getRandom(message->key, sizeof(message->key));
		if (result == 0) {
			uint8_t auth[20];

			memset(auth, 0, sizeof(auth));
			device = SdiDevice::instance();
			if (device == NULL)
				result = 1;
			else
				result = device->computeMoveAuth(auth, sessionId, message->key);
			if (result == 0) {
				message->label = label;
				memcpy(message->first, auth, sizeof(message->first));
				memcpy(message->second, auth + 10, sizeof(message->second));
			} else {
				result = 1;
			}
		} else {
			result = 1;
		}
	} else {
		result = 1018;
	}
	if (result != 0) {
		message->label = 0;
		memset(message->key, 0, sizeof(message->key));
		memset(message->first, 0, sizeof(message->first));
		memset(message->second, 0, sizeof(message->second));
	}
	return result;
}

int SwContent::finalize(SwNetAddress *uri, struct SwMwMoveMessage *message)
{
	if (!uri->isValid())
		return 5;

	SwSinkAkeSession *active = NULL;
	int result = findActiveMoveSession(&active, *uri, message->label);
	if (result == 0) {
		if (active != NULL)
			result = active->sendMoveFinalize(message);
		else
			result = 1;
	} else if (result == 100) {
		SwSinkAuthThread *th = new (std::nothrow) SwSinkAuthThread(0, 1, 1);
		if (th == NULL) {
			result = 2;
		} else {
			result = th->configureMoveFinalize(this, *uri, 0, g_swDefaultAkeConfig, message);
			if (result == 0) {
				result = th->start();
				if (result == 0)
					m_threads.pushBack(reinterpret_cast<uintptr_t>(th));
			}
			if (result != 0) {
				delete th;
				th = NULL;
			}
		}
	} else {
		result = 1;
	}
	return result;
}

int SwContent::complete(SwNetAddress *uri, unsigned char state)
{
	if (uri == NULL)
		return 5;
	const SwNetAddress *addr = uri;
	if (!addr->isValid())
		return 5;

	SwSinkAkeSession *active = NULL;
	if (findActiveMoveSession(&active, *addr, state) == 0 && active != NULL)
		return active->sendMoveComplete(state);

	SwScopedLock guard;

	guard.lock(m_threadsMutex);
	SwSinkAuthThread *th = new (std::nothrow) SwSinkAuthThread(0, 1, 0);
	if (th == NULL)
		return 2;
	int err = th->configureMoveComplete(this, *addr, 0, g_swDefaultAkeConfig, state);
	if (err == 0) {
		err = th->start();
		if (err == 0)
			m_threads.pushBack(reinterpret_cast<uintptr_t>(th));
	}
	if (err != 0)
		delete th;
	return err;
}

int SwContent::abort(SwNetAddress *uri, unsigned char state)
{
	if (uri == NULL)
		return 5;
	const SwNetAddress *addr = uri;
	if (!addr->isValid())
		return 5;

	SwScopedLock guard;

	guard.lock(m_threadsMutex);
	SwListIterator it = m_threads.begin();
	while (it != m_threads.end()) {
		SwSinkAuthThread *th = reinterpret_cast<SwSinkAuthThread *>(*it);
		SwListIterator cur = it;
		++it;
		if (th == NULL) {
			m_threads.erase(cur);
			continue;
		}
		if (!th->isRunning()) {
			delete th;
			m_threads.erase(cur);
			continue;
		}
		if (*addr == SwNetAddress(th->peerAddress())) {
			SwSinkAkeSession *sess = th->session();
			uint8_t activeLabel = 0;
			if (sess != NULL && sess->getActiveMoveLabel(&activeLabel) &&
			    activeLabel == state) {
				delete th;
				m_threads.erase(cur);
				break;
			}
		}
	}
	return 0;
}

int SwContent::checkSinkCkc(uint32_t sessionId, SwNetAddress *outAddr, uint8_t *outLabel)
{
	SwListBase addrs;
	int result = m_sinkSessions.collectAddresses(sessionId, addrs);

	if (result == 0) {
		if (addrs.empty()) {
			result = 100;
		} else {
			SwListIterator it = addrs.begin();
			SwNetAddress *first = NULL;

			while (addrs.end() != it && first == NULL) {
				first = reinterpret_cast<SwNetAddress *>(*it);
				it++;
			}
			if (first != NULL) {
				*outAddr = *first;
				SwSinkAuthThread *session = NULL;

				result = m_sinkSessions.detachAndFind(sessionId, *outAddr, outLabel,
								      &session);
			} else {
				result = 100;
			}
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

int SwContent::checkMoveCkc(uint32_t sessionId, uint8_t label, SwNetAddress *outAddr,
			    uint8_t *outLabel)
{
	SwListBase addrs;
	int result = m_moveSessions.collectAddresses(sessionId, addrs);

	if (result == 0) {
		if (addrs.empty()) {
			result = 100;
		} else {
			SwListIterator it = addrs.begin();
			SwNetAddress *first = NULL;

			while (addrs.end() != it && first == NULL) {
				first = reinterpret_cast<SwNetAddress *>(*it);
				it++;
			}
			if (first != NULL) {
				*outAddr = *first;
				SwSinkAuthThread *session = NULL;

				result = m_moveSessions.detachAndFind(sessionId, *outAddr, label,
								      outLabel, &session);
			} else {
				result = 100;
			}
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

int SwContent::getSessionIdForUri(const SwNetAddress &addr, uint32_t *outSessionId)
{
	if (!addr.isValid())
		return 5;

	SwListBase ids;
	int result = m_sinkSessions.findIds(addr, ids);

	if (result == 0) {
		if (ids.empty()) {
			result = 100;
		} else {
			uint32_t *first = NULL;
			SwListIterator it = ids.begin();

			while (ids.end() != it && first == NULL) {
				first = reinterpret_cast<uint32_t *>(*it);
				it++;
			}
			if (first != NULL)
				*outSessionId = *first;
		}
	}
	if (&ids != NULL) {
		SwListIterator it = ids.begin();

		while (ids.end() != it) {
			if (*it != 0)
				delete reinterpret_cast<uint32_t *>(*it);
			it++;
		}
		ids.clear();
	}
	return result;
}

int SwContent::registerAuthenticatedSink(uint32_t sessionId, const SwNetAddress &addr,
					 SwSinkAuthThread *thread)
{
	SwScopedLock lock;

	if (!lock.lock(m_threadsMutex))
		return 1;
	if (thread->isCanceled())
		return 8;
	int result = m_sinkSessions.attach(sessionId, addr, thread);

	if (result == 0) {
		SwListIterator it = m_threads.begin();

		while (m_threads.end() != it) {
			SwSinkAuthThread *entry = reinterpret_cast<SwSinkAuthThread *>(*it);

			if (entry != NULL && thread == entry) {
				m_threads.erase(it);
				it = m_threads.end();
			}
			if (m_threads.end() != it)
				it++;
		}
	}
	return result;
}

int SwContent::registerAuthenticatedMove(uint32_t sessionId, const SwNetAddress &addr,
					 uint8_t label, SwSinkAuthThread *thread)
{
	SwScopedLock lock;

	if (!lock.lock(m_threadsMutex))
		return 1;
	if (thread->isCanceled())
		return 8;
	int result = m_moveSessions.attach(sessionId, addr, label, thread);

	if (result == 0) {
		SwListIterator it = m_threads.begin();

		while (m_threads.end() != it) {
			SwSinkAuthThread *entry = reinterpret_cast<SwSinkAuthThread *>(*it);

			if (entry != NULL && thread == entry) {
				m_threads.erase(it);
				it = m_threads.end();
			}
			if (m_threads.end() != it)
				it++;
		}
	}
	return result;
}

int SwContent::getSessionId(SwNetAddress *uri, uint32_t *outSessionId)
{
	return getSessionIdForUri(*uri, outSessionId);
}

int SwContent::getStateResult(SwNetAddress *uri, int mode)
{
	if (uri == NULL)
		return 5;
	const SwNetAddress *addr = uri;
	if (!addr->isValid())
		return 5;

	const unsigned char *labelPtr = reinterpret_cast<const unsigned char *>((uintptr_t)mode);
	uint8_t label = (labelPtr != NULL) ? *labelPtr : 0;

	SwSinkAkeSession *sess = NULL;
	int err = findActiveMoveSession(&sess, *addr, label);
	if (err == 100) {
		SwSinkAuthThread *th = new (std::nothrow) SwSinkAuthThread(0, 1, 0);
		if (th == NULL)
			return 2;
		err = th->configure(this, *addr, 0, g_swDefaultAkeConfig);
		if (err == 0) {
			err = th->start();
			if (err == 0) {
				SwScopedLock guard;
				guard.lock(m_threadsMutex);
				m_threads.pushBack(reinterpret_cast<uintptr_t>(th));
				sess = th->session();
			}
		}
		if (err != 0)
			delete th;
	}
	if (sess != NULL)
		return sess->sendMoveCancel(label);
	return err;
}
