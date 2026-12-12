/*
 * DTCPIP-SW content manager: the SwTransfer list behind SwMwContentManager.
 * Sony builds it as its own translation unit; the list lock is a file-scope
 * mutex (0x8109ED08) set up by this file's static initialiser.
 */

#include "sw_engine.h"

#include <new>

static SwMutex s_transferListMutex;

void SwContentManager::releaseAllOrOne(struct SwMwTransfer *target)
{
	bool keepGoing = true;
	bool single = target != NULL;
	SwScopedLock guard;
	if (guard.lock(s_transferListMutex)) {
		SwListIterator it = m_transfers.begin();
		while (keepGoing && it != m_transfers.end()) {
			SwTransfer *tr = reinterpret_cast<SwTransfer *>(*it);
			SwListIterator cur(it);
			it++;
			if (!single) {
				delete tr;
				*cur = 0;
			} else if (static_cast<struct SwMwTransfer *>(tr) == target) {
				{
					SwListIterator pos(cur);
					m_transfers.erase(pos);
				}
				delete tr;
				keepGoing = false;
			}
			tr = NULL;
		}
		if (!single)
			m_transfers.clear();
	}
}

SwContentManager::SwContentManager(SwContentSupport *support)
	: m_transfers(), m_support(support)
{
}

SwContentManager::~SwContentManager()
{
	releaseAllOrOne(NULL);
}

int SwContentManager::createTransfer(struct SwMwTransferSws **transfer, struct SwMwUri *uri,
				     int mode, SwMwStreamListener *listener,
				     int receiveSize, struct SwMwSinkWork *work,
				     int sendBase)
{
	if (transfer == NULL)
		return 5;
	SwTransfer *tr = new (std::nothrow) SwTransfer(
		reinterpret_cast<void *>((uintptr_t)sendBase), (uint32_t)receiveSize);
	if (tr == NULL)
		return 2;

	int err = 0;
	SwContent *content = (m_support != NULL) ? m_support->content() : NULL;
	if (content == NULL)
		err = 4;
	uint32_t sessionId = 0;
	if (err == 0) {
		const SwNetAddress *addr = reinterpret_cast<const SwNetAddress *>(uri);
		err = content->getSessionIdForUri(*addr, &sessionId);
		if (err != 0)
			err = 5;
		if (err == 0)
			err = tr->setup(sessionId, mode, listener, work, 0, 0);
	}
	if (err == 0) {
		SwScopedLock guard;
		guard.lock(s_transferListMutex);
		m_transfers.pushBack(reinterpret_cast<uintptr_t>(tr));
		*transfer = static_cast<struct SwMwTransferSws *>(tr);
	} else {
		delete tr;
	}
	return err;
}

int SwContentManager::releaseTransfer(struct SwMwTransfer *transfer)
{
	releaseAllOrOne(transfer);
	return 0;
}

int SwContentManager::createTransferOn(struct SwMwTransferSws **transfer, struct SwMwUri *uri,
				       int mode, SwMwStreamListener *listener,
				       unsigned char label, int receiveSize,
				       struct SwMwSinkWork *work, int sendBase)
{
	if (transfer == NULL)
		return 5;
	SwTransfer *tr = new (std::nothrow) SwTransfer(
		reinterpret_cast<void *>((uintptr_t)sendBase), (uint32_t)receiveSize);
	if (tr == NULL)
		return 2;

	int err = 0;
	SwContent *content = (m_support != NULL) ? m_support->content() : NULL;
	if (content == NULL)
		err = 4;
	uint32_t sessionId = 0;
	if (err == 0) {
		const SwNetAddress *addr = reinterpret_cast<const SwNetAddress *>(uri);
		err = content->getMoveSessionId(*addr, label, &sessionId);
		if (err != 0)
			err = 1018;
		if (err == 0)
			err = tr->setup(sessionId, mode, listener, work, 1, label);
	}
	if (err == 0) {
		SwScopedLock guard;
		guard.lock(s_transferListMutex);
		m_transfers.pushBack(reinterpret_cast<uintptr_t>(tr));
		*transfer = static_cast<struct SwMwTransferSws *>(tr);
	} else {
		delete tr;
	}
	return err;
}

bool SwContentManager::isSessionInUse(uint32_t sessionId)
{
	bool found = false;
	SwScopedLock guard;
	if (guard.lock(s_transferListMutex)) {
		SwListIterator it = m_transfers.begin();
		while (m_transfers.end() != it && !found) {
			SwTransfer *tr = reinterpret_cast<SwTransfer *>(*it);
			if (tr != NULL && sessionId == tr->sessionId())
				found = true;
			it++;
		}
		return found;
	}
	return false;
}
