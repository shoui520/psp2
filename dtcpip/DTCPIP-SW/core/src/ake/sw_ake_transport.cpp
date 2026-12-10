/*
 * DTCPIP-SW AKE transport, timer, and session list implementation.
 */

#include "sw_ake_transport.h"
#include "../engine/sw_engine.h"

#include <string.h>
#include <new>

static SwMutex s_swAkeSessionListMutex __attribute__((used));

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
extern "C" int swWord1CTake2Copy(void *self, void **out);
extern "C" int swByte18StoreCopy(void *self, unsigned char value);
extern "C" int swNetAddressEqualCopy(void *self, void *other);
extern "C" unsigned char swByteGet18Copy2(void *self);
extern "C" unsigned char swByteGet18Copy1(void *self);
extern "C" int swByteGateCompareCopy(void *self, unsigned char *other);
extern "C" int swWordGateCompareCopy(void *self, unsigned int *other);
extern "C" void *swCursorAssignCopy1(void *self, void *other);
extern "C" int swAkeSessionDetachListCopy(void *selfPtr);
extern "C" int swAkeSessionHasAddressCopy(void *selfPtr,
					  const SwNetAddress *addr);
extern "C" size_t SwListBaseSizeAt8(void *object);
extern "C" unsigned char swByteAt10Copy2(void *arg);
int swSleepMs(int ms);
extern "C" void *swWord1CTakeCopy(void *self);
extern "C" uint32_t swWordAt04Copy3(void *arg);
extern "C" void *swListIteratorPrevCopy1(void *self, void *other, int postOpTag);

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

/* destructor thunks */
struct SwTimerDtorThunk {
	SwTimer timer;
	~SwTimerDtorThunk();
};
SwTimerDtorThunk::~SwTimerDtorThunk() {}

struct SwNetAddressDtorThunk {
	SwNetAddress address;
	~SwNetAddressDtorThunk();
};
SwNetAddressDtorThunk::~SwNetAddressDtorThunk() {}

struct SwAkeSessionEntryDtorThunk {
	SwAkeSessionEntry entry;
	~SwAkeSessionEntryDtorThunk();
};
SwAkeSessionEntryDtorThunk::~SwAkeSessionEntryDtorThunk() {}

/* base-object construction thunks */
struct SwAkeTcpChannelThunk {
	SwAkeTcpChannel channel;
	SwAkeTcpChannelThunk();
};
SwAkeTcpChannelThunk::SwAkeTcpChannelThunk() {}

struct SwTimerThunk {
	SwTimer timer;
	SwTimerThunk();
};
SwTimerThunk::SwTimerThunk() {}

struct SwNetAddressThunk {
	SwNetAddress address;
	SwNetAddressThunk();
};
SwNetAddressThunk::SwNetAddressThunk() {}


/* base-object construction/destruction thunks */
struct SwAkeSessionEntryThunk {
	SwAkeSessionEntry entry;
	SwAkeSessionEntryThunk();
};

SwAkeSessionEntryThunk::SwAkeSessionEntryThunk()
{
}

struct SwPtrListSessionThunk {
	SwPtrList<SwAkeSessionEntry> list;
	SwPtrListSessionThunk();
};

SwPtrListSessionThunk::SwPtrListSessionThunk()
{
}

struct SwPtrListSessionArgThunk {
	SwPtrList<SwAkeSessionEntry> list;
	explicit SwPtrListSessionArgThunk(void *parent);
};

SwPtrListSessionArgThunk::SwPtrListSessionArgThunk(void *parent)
{
	(void)parent;
}

struct SwPtrListSessionArg2Thunk {
	SwPtrList<SwAkeSessionEntry> list;
	explicit SwPtrListSessionArg2Thunk(void *parent);
};

SwPtrListSessionArg2Thunk::SwPtrListSessionArg2Thunk(void *parent)
{
	(void)parent;
}

SwAkeSessionEntry::SwAkeSessionEntry(void *ownerPtr)
	: peerAddr(), label(1), reserved(), session(NULL), owner(ownerPtr)
{
}

SwAkeSessionEntry::~SwAkeSessionEntry()
{
	if (session != NULL) {
		if (!session->isStopped())
			session->cancel(1024);
		session->join();
		delete session;
		session = NULL;
	}
}

int SwAkeSessionEntry::state()
{
	return session != NULL ? session->isMoveCapable() : 0;
}


SwMwEventObserver::SwMwEventObserver()
{
}

SwAkeObserverBase::SwAkeObserverBase()
{
}

SwAkeObserverB::~SwAkeObserverB()
{
}

SwAkeObserverC::SwAkeObserverC() {}

SwAkeObserverC::~SwAkeObserverC()
{
}

SwMwEventObserver::~SwMwEventObserver()
{
}

/* protocol worker container (vtable 0x8109AF78): list then mutex, the same
 * member order the original constructor initializes */
static void *g_swProtocolWorkerVtable[14];

extern "C" void swWorkerAbortItemsCopy(void *self);
extern "C" int swWorkerProcessItemsCopy(void *self);

struct SwProtocolWorkerLayout {
	void *vptr;		/* +0x00 */
	SwListBase list;	/* +0x04 */
	SwMutex mutex;		/* +0x10 */
	SwProtocolWorkerLayout();
	~SwProtocolWorkerLayout();
};

SwProtocolWorkerLayout::SwProtocolWorkerLayout()
	: vptr(g_swProtocolWorkerVtable), list(), mutex()
{
}

/* abort every item's unfinished work across the worker list (0x8102E958) */
extern "C" void swWorkerAbortAllItemsCopy(void *self)
{
	struct SwProtocolWorkerLayout *view =
		(struct SwProtocolWorkerLayout *)self;
	SwListIterator it = view->list.begin();
	SwListIterator scratch;

	while (it != view->list.end()) {
		void *entry = (void *)*it;

		if (entry != NULL)
			swWorkerAbortItemsCopy(entry);
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
}

/* process every item until one reports a non-zero state (0x8102E9E2) */
extern "C" int swWorkerProcessAllItemsCopy(void *self)
{
	struct SwProtocolWorkerLayout *view =
		(struct SwProtocolWorkerLayout *)self;
	unsigned char state = 1;
	SwListIterator it = view->list.begin();
	SwListIterator scratch;

	while (state != 0 && it != view->list.end()) {
		void *entry = (void *)*it;

		if (entry != NULL)
			state = (unsigned char)swWorkerProcessItemsCopy(entry);
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return state;
}

/* drain the worker: abort and process until quiet, then delete the items
 * and tear the container down (0x8102EAE0) */
SwProtocolWorkerLayout::~SwProtocolWorkerLayout()
{
	vptr = g_swProtocolWorkerVtable;
	unsigned char cont = 1;

	do {
		unsigned char locked = mutex.lock();

		if (locked != 0) {
			swWorkerAbortAllItemsCopy(this);
			int done = 0;

			if (swWorkerProcessAllItemsCopy(this) == 0)
				done = 1;
			cont = (unsigned char)done;
			if (mutex.unlock() == 0)
				cont = 0;
			if (cont != 0)
				swSleepMs(50);
		} else {
			cont = 0;
		}
	} while (cont != 0);
	if (&list != NULL) { /* the original's sweep guard, always true */
		SwListIterator it = list.begin();
		SwListIterator scratch;

		while (it != list.end()) {
			void *entry = (void *)*it;

			if (entry != NULL)
				delete entry;
			swListIteratorPrevCopy1(&scratch, &it, 0);
		}
		list.clear();
	}
}

/* deleting destructor: destroy then free the worker container (0x8102EC36) */
extern "C" void swProtocolWorkerDeleteCopy(void *self)
{
	((SwProtocolWorkerLayout *)self)->~SwProtocolWorkerLayout();
	::operator delete(self);
}

/* abort every entry's unfinished work (0x8102C15C) */
extern "C" void swAkeSessionListAbortEntriesCopy(void *self)
{
	SwAkeSessionList *list = (SwAkeSessionList *)self;
	SwListIterator it = list->m_entries.begin();
	SwListIterator scratch;

	while (it != list->m_entries.end()) {
		void *entry = (void *)*it;

		if (entry != NULL)
			swWorkerAbortItemsCopy(entry);
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
}

/* process every entry until one reports a non-zero state (0x8102C1E6) */
extern "C" int swAkeSessionListProcessEntriesCopy(void *self)
{
	SwAkeSessionList *list = (SwAkeSessionList *)self;
	unsigned char state = 1;
	SwListIterator it = list->m_entries.begin();
	SwListIterator scratch;

	while (state != 0 && it != list->m_entries.end()) {
		void *entry = (void *)*it;

		if (entry != NULL)
			state = (unsigned char)swWorkerProcessItemsCopy(entry);
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return state;
}

extern "C" void *swWorkerFindItemByWordCopy(uint32_t key, SwListBase *list)
{
	void *found = NULL;
	SwListIterator it = list->begin();
	SwListIterator scratch;

	while (it != list->end() && found == NULL) {
		void *entry = (void *)*it;

		if (entry != NULL && swWordAt04Copy3(entry) == key)
			found = entry;
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return found;
}

extern "C" int swWorkerReleaseItemByIdCopy(void *self, void *id)
{
	SwObjectList *objectList = (SwObjectList *)self;
	int result = 100;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (it != objectList->m_list.end()) {
		void *entry = (void *)*it;

		if (entry != NULL) {
			void *taken = NULL;

			if (swWord1CTake2Copy(entry, &taken) == 0 && id == taken) {
				swWord1CTakeCopy(entry);
				result = 0;
			}
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

extern "C" int swWorkerProcessItemsCopy(void *self)
{
	SwObjectList *objectList = (SwObjectList *)self;
	int state = 1;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (state != 0 && it != objectList->m_list.end()) {
		void *entry = (void *)*it;

		if (entry != NULL) {
			void *item = NULL;

			if (swWord1CTake2Copy(entry, &item) == 0 && item != NULL)
				state = ((SwSinkAuthThread *)item)
						->isStopped();
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return state;
}

/* manager-gated sum: detach every item's sessions and add the per-item
 * results, stopping at the first -1 (0x8102CB72) — currently covered by the
 * pre-existing clearAll pairing, see agent/DEFERRED.md */
/* manager-gated id collection: push every item's +4 word onto the output
 * list (0x8102C848) */
extern "C" int swAkeManagerCollectIdsCopy(void *self, SwListBase *outList)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)self;
	SwScopedLock lock;
	int result;

	if (lock.lock(worker->mutex)) {
		result = 0;
		SwListIterator it = worker->list.begin();
		SwListIterator scratch;

		while (it != worker->list.end()) {
			void *entry = (void *)*it;

			if (entry != NULL) {
				uint32_t *word = new (std::nothrow) uint32_t(
					swWordAt04Copy3(entry));

				if (word != NULL) {
					outList->pushBack(
						reinterpret_cast<uintptr_t>(
							word));
					swListIteratorPrevCopy1(&scratch, &it,
								0);
				} else {
					result = 2;
					SwListIterator endPos =
						worker->list.end();

					swCursorAssignCopy1(&it, &endPos);
				}
			} else {
				swListIteratorPrevCopy1(&scratch, &it, 0);
			}
		}
	} else {
		result = 1;
	}
	return result;
}

/* abort every unfinished item in the worker list (0x810466E2) */
extern "C" void swWorkerAbortItemsCopy(void *self)
{
	SwObjectList *objectList = (SwObjectList *)self;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (it != objectList->m_list.end()) {
		void *entry = (void *)*it;

		if (entry != NULL) {
			void *item = NULL;

			if (swWord1CTake2Copy(entry, &item) == 0 &&
			    item != NULL &&
			    !((SwSinkAuthThread *)item)->isStopped())
				((SwSinkAuthThread *)item)->cancel(1025);
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
}

SwAkeObserverBase::~SwAkeObserverBase()
{
}

extern "C" int swAkeSessionEntryDetachCopy(void *self)
{
	SwAkeSessionEntry *entry = (SwAkeSessionEntry *)self;

	if (entry->session == NULL)
		return 100;
	if (entry->session->isStopped()) {
		entry->session->join();
		delete entry->session;
		entry->session = NULL;
	}
	return 0;
}

extern "C" int swAkeSessionEntryAttachCopy(void *self, void *session)
{
	SwAkeSessionEntry *entry = (SwAkeSessionEntry *)self;

	swAkeSessionEntryDetachCopy(self);
	if (entry->session != NULL)
		return 101;
	entry->session = (SwSinkAuthThread *)session;
	return 0;
}

int SwAkeSessionEntry::setPeerAddr(const SwNetAddress &addr)
{
	if (SwMwUriIsSet((const struct SwMwUri *)&addr) == 0)
		return 5;
	peerAddr = addr;
	return 0;
}

int SwAkeSessionEntry::getPeerAddr(SwNetAddress *out) const
{
	if (SwMwUriIsSet((const struct SwMwUri *)&peerAddr) == 0)
		return 4;
	*out = peerAddr;
	return 0;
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

/* ---- SwAkeSessionList ---- */

SwAkeSessionList::SwAkeSessionList()
	: m_entries(), m_mutex()
{
}

int SwAkeSessionList::add(SwAkeSessionEntry *entry)
{
	if (!entry)
		return 5;
	SwScopedLock lock;
	lock.lock(m_mutex);
	return m_entries.pushBackPtr(entry);
}

extern "C" int swAkeSessionEntryCreateCopy(void *selfPtr,
					   const SwNetAddress *addr,
					   uint8_t label, void *session)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	SwAkeSessionEntry *entry;

	if (objectList->m_flagA == 0)
		return 4;
	entry = new (std::nothrow) SwAkeSessionEntry(selfPtr);
	if (entry == NULL)
		return 2;
	entry->setPeerAddr(*addr);
	swByte18StoreCopy(entry, label);
	if (session != NULL)
		swAkeSessionEntryAttachCopy(entry, session);
	objectList->m_list.pushBack(reinterpret_cast<uintptr_t>(entry));
	return 0;
}

extern "C" int swAkeSessionEntryAddCopy(void *selfPtr,
					const SwNetAddress *addr,
					uint8_t label, void *session)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 0;

	for (SwListIterator it = objectList->m_list.begin();
	     it != objectList->m_list.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0)
				result = 101;
		}
	}
	if (result == 0) {
		SwAkeSessionEntry *entry =
			new (std::nothrow) SwAkeSessionEntry(selfPtr);

		if (entry == NULL) {
			result = 2;
		} else {
			entry->setPeerAddr(*addr);
			swByte18StoreCopy(entry, label);
			if (session != NULL)
				swAkeSessionEntryAttachCopy(entry, session);
			objectList->m_list.pushBack(
				reinterpret_cast<uintptr_t>(entry));
		}
	}
	return result;
}

/* second copy of the session entry creator (0x810452D6) */
extern "C" int swAkeSessionEntryCreateCopy2(void *selfPtr,
					    const SwNetAddress *addr,
					    uint8_t label, void *session)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	SwAkeSessionEntry *entry;

	if (objectList->m_flagA == 0)
		return 4;
	entry = new (std::nothrow) SwAkeSessionEntry(selfPtr);
	if (entry == NULL)
		return 2;
	entry->setPeerAddr(*addr);
	swByte18StoreCopy(entry, label);
	if (session != NULL)
		swAkeSessionEntryAttachCopy(entry, session);
	objectList->m_list.pushBack(reinterpret_cast<uintptr_t>(entry));
	return 0;
}

/* detach every session entry in the +8 list (0x81046342) */
extern "C" int swAkeSessionDetachListCopy(void *selfPtr)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;

	for (SwListIterator it = objectList->m_list.begin();
	     it != objectList->m_list.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL)
			swAkeSessionEntryDetachCopy(entry);
	}
	return 0;
}

/* find a session by peer address and take its label/session (0x81045B1C/0x81045C1A) */
extern "C" int swAkeSessionFindByAddrCopy(void *selfPtr,
					  const SwNetAddress *addr,
					  unsigned char *outLabel,
					  void **outSession)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (result == 100 && it != objectList->m_list.end()) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				result = 0;
				*outLabel = swByteGet18Copy2(entry);
				swWord1CTake2Copy(entry, outSession);
			}
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

extern "C" int swAkeSessionFindByAddrGateCopy(void *selfPtr,
					      const SwNetAddress *addr,
					      unsigned char gate,
					      unsigned char *outLabel,
					      void **outSession)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (result == 100 && it != objectList->m_list.end()) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0 &&
			    swByteGateCompareCopy(selfPtr, &gate) != 0) {
				result = 0;
				*outLabel = swByteGet18Copy2(entry);
				swWord1CTake2Copy(entry, outSession);
			}
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

/* collect the peer address of every session entry (0x81045D44) */
extern "C" int swAkeSessionCollectAddrsCopy(void *selfPtr, SwListBase *outList)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (it != objectList->m_list.end()) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress *peer = new (std::nothrow) SwNetAddress();

			if (peer != NULL) {
				if (entry->getPeerAddr(peer) != 0) {
					delete peer;
				} else {
					outList->pushBack(
						reinterpret_cast<uintptr_t>(peer));
				}
			}
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return 0;
}

/* sum the per-entry result, stopping when an entry reports -1 (0x8104653A) */
int SwObjectList::sum()
{
	int total = 0;
	SwListIterator it = m_list.begin();
	SwListIterator scratch;

	while (total != -1 && it != m_list.end()) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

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
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return total;
}

/* scan for the entry matching the peer address and release its session;
 * erase the entry when its session could not be released (0x8104538A) */
extern "C" int swAkeSessionReleaseByAddrCopy(void *selfPtr,
					     const SwNetAddress *addr)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (result == 100 && it != objectList->m_list.end()) {
		SwListIterator pos = objectList->m_list.end();
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				result = 0;
				pos = it;
				void *session = NULL;

				if (swWord1CTake2Copy(entry, &session) != 100) {
					SwSinkAuthThread *thread =
						(SwSinkAuthThread *)session;

					if (!thread->isStopped()) {
						thread->cancel(1024);
						result = 10;
					}
				}
			}
		} else {
			pos = it;
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
		if (pos != objectList->m_list.end() && result == 0) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			objectList->m_list.erase(pos);
		}
	}
	return result;
}

/* word-gated variant: keep scanning when the item gate is unset
 * (0x8104554C) */
extern "C" int swAkeSessionReleaseByAddrWordGateCopy(void *selfPtr,
						    const SwNetAddress *addr,
						    uint32_t gate)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (result == 100 && it != objectList->m_list.end()) {
		SwListIterator pos = objectList->m_list.end();
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				result = 0;
				pos = it;
				void *session = NULL;

				if (swWord1CTake2Copy(entry, &session) != 100) {
					if (swWordGateCompareCopy(selfPtr,
								  &gate) != 0) {
						if (!((SwSinkAuthThread *)session)
							    ->isStopped()) {
							((SwSinkAuthThread *)session)
								->cancel(1024);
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
		swListIteratorPrevCopy1(&scratch, &it, 0);
		if (pos != objectList->m_list.end() && result == 0) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			objectList->m_list.erase(pos);
		}
	}
	return result;
}

/* flag variant: erase every null or unmatched-release entry and stop
 * after a successful release (0x8104572A) */
extern "C" int swAkeSessionReleaseByAddrContCopy(void *selfPtr,
					       const SwNetAddress *addr)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	SwListIterator it = objectList->m_list.begin();
	unsigned char cont = 1;
	SwListIterator scratch;

	{
		SwListIterator beginAgain = objectList->m_list.begin();

		it = beginAgain;
	}
	while (cont != 0 && it != objectList->m_list.end()) {
		SwListIterator pos = objectList->m_list.end();
		unsigned char erase = 0;
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				result = 0;
				erase = 1;
				pos = it;
				void *session = NULL;

				if (swWord1CTake2Copy(entry, &session) != 100 &&
				    !((SwSinkAuthThread *)session)->isStopped()) {
					((SwSinkAuthThread *)session)
						->cancel(1024);
					result = 10;
					erase = 0;
					cont = 0;
				}
			}
		} else {
			pos = it;
			erase = 1;
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
		if (pos != objectList->m_list.end() && erase != 0) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			objectList->m_list.erase(pos);
		}
	}
	return result;
}

/* byte-gated variant of the word-gated release scan (0x8104593E) */
extern "C" int swAkeSessionReleaseByAddrByteGateCopy(void *selfPtr,
						    const SwNetAddress *addr,
						    uint8_t *gate)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	SwListIterator it = objectList->m_list.begin();
	SwListIterator scratch;

	while (result == 100 && it != objectList->m_list.end()) {
		SwListIterator pos = objectList->m_list.end();
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				result = 0;
				pos = it;
				void *session = NULL;

				if (swWord1CTake2Copy(entry, &session) != 100) {
					if (swByteGateCompareCopy(selfPtr,
								  gate) != 0) {
						if (!((SwSinkAuthThread *)session)
							    ->isStopped()) {
							((SwSinkAuthThread *)session)
								->cancel(1024);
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
		swListIteratorPrevCopy1(&scratch, &it, 0);
		if (pos != objectList->m_list.end() && result == 0) {
			if (entry != NULL) {
				delete entry;
				*pos = 0;
			}
			objectList->m_list.erase(pos);
		}
	}
	return result;
}

/* manager-gated sum: detach every item's sessions and add the per-item
 * results, stopping at the first -1 (0x8102F7BC, duplicate of the copy
 * behind the clearAll pairing at 0x8102CB72) */
extern "C" int swAkeManagerSumDetachCopy(void *self)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)self;
	SwScopedLock lock;
	int result;

	if (lock.lock(worker->mutex)) {
		int total = 0;
		SwListIterator it = worker->list.begin();
		SwListIterator scratch;

		while (total != -1 && it != worker->list.end()) {
			void *entry = (void *)*it;

			if (entry != NULL) {
				swAkeSessionDetachListCopy(entry);
				int count =
					((SwObjectList *)entry)->sum();

				if (count == -1)
					total = -1;
				else
					total += count;
			}
			swListIteratorPrevCopy1(&scratch, &it, 0);
		}
		result = total;
	} else {
		result = -1;
	}
	return result;
}

/* manager-gated id collection: push every item's +4 word onto the output
 * list (0x8102F080, second copy of 0x8102C848) */
extern "C" int swAkeManagerCollectIdsForwardCopy(void *self, SwListBase *outList)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)self;
	SwScopedLock lock;
	int result;

	if (lock.lock(worker->mutex)) {
		result = 0;
		SwListIterator it = worker->list.begin();
		SwListIterator scratch;

		while (it != worker->list.end()) {
			void *entry = (void *)*it;

			if (entry != NULL) {
				uint32_t *word = new (std::nothrow) uint32_t(
					swWordAt04Copy3(entry));

				if (word != NULL) {
					outList->pushBack(
						reinterpret_cast<uintptr_t>(
							word));
					swListIteratorPrevCopy1(&scratch, &it,
								0);
				} else {
					result = 2;
					SwListIterator endPos =
						worker->list.end();

					swCursorAssignCopy1(&it, &endPos);
				}
			} else {
				swListIteratorPrevCopy1(&scratch, &it, 0);
			}
		}
	} else {
		result = 1;
	}
	return result;
}

/* word-gated release retry loop over the manager items (0x8102F1B2): scan,
 * release matching sessions, erase the emptied items and retry while a
 * release reports 10 */
extern "C" int swAkeTableReleaseWordGateLoopCopy(void *selfPtr,
						 const SwNetAddress *addr,
						 uint32_t gate)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)selfPtr;
	int result = 100;
	unsigned char again;

	do {
		if (worker->mutex.lock() == 0) {
			result = 1;
			again = 0;
			continue;
		}
		again = 0;
		SwListIterator it = worker->list.begin();
		SwListIterator scratch;

		while (result == 0 || result == 100) {
			SwListIterator pos = worker->list.end();
			void *entry = (void *)*it;

			if (entry == NULL) {
				pos = it;
			} else if (swAkeSessionHasAddressCopy(entry,
							     addr) != 0 &&
				   swWordGateCompareCopy(entry, &gate) != 0) {
				result = swAkeSessionReleaseByAddrWordGateCopy(
					entry, addr, gate);
				if (result == 10) {
					again = 1;
				} else if (SwListBaseSizeAt8(entry) == 0) {
					pos = it;
				}
			}
			swListIteratorPrevCopy1(&scratch, &it, 0);
			if (pos != worker->list.end()) {
				if (entry != NULL) {
					delete (SwObjectList *)entry;
					*pos = 0;
				}
				worker->list.erase(pos);
			}
		}
		if (worker->mutex.unlock() == 0) {
			result = 1;
			again = 0;
		}
		if (again != 0)
			swSleepMs(50);
	} while (again != 0);
	return result;
}

/* cont-variant release retry loop over the manager items (0x8102F3B6) */
extern "C" int swAkeTableReleaseContLoopCopy(void *selfPtr,
					     const SwNetAddress *addr)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)selfPtr;
	int result = 100;
	unsigned char again;

	do {
		if (worker->mutex.lock() == 0) {
			result = 1;
			again = 0;
			continue;
		}
		again = 0;
		SwListIterator it = worker->list.begin();
		SwListIterator scratch;

		while (result == 0 || result == 100) {
			SwListIterator pos = worker->list.end();
			void *entry = (void *)*it;

			if (entry == NULL) {
				pos = it;
			} else if (swAkeSessionHasAddressCopy(entry,
							     addr) != 0 &&
				   swByteAt10Copy2(entry) != 0) {
				result = swAkeSessionReleaseByAddrContCopy(
					entry, addr);
				if (result == 10) {
					again = 1;
				} else if (SwListBaseSizeAt8(entry) == 0) {
					pos = it;
				}
			}
			swListIteratorPrevCopy1(&scratch, &it, 0);
			if (pos != worker->list.end()) {
				if (entry != NULL) {
					delete (SwObjectList *)entry;
					*pos = 0;
				}
				worker->list.erase(pos);
			}
		}
		if (worker->mutex.unlock() == 0) {
			result = 1;
			again = 0;
		}
		if (again != 0)
			swSleepMs(50);
	} while (again != 0);
	return result;
}

/* byte-gated release retry loop over the manager items (0x8102F5B4) */
extern "C" int swAkeTableReleaseByteGateLoopCopy(void *selfPtr,
						 const SwNetAddress *addr,
						 uint8_t gate)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)selfPtr;
	uint8_t gateCopy = gate;
	int result = 100;
	unsigned char again;

	do {
		if (worker->mutex.lock() == 0) {
			result = 1;
			again = 0;
			continue;
		}
		again = 0;
		SwListIterator it = worker->list.begin();
		SwListIterator scratch;

		while (result == 0 || result == 100) {
			SwListIterator pos = worker->list.end();
			void *entry = (void *)*it;

			if (entry == NULL) {
				pos = it;
			} else if (swAkeSessionHasAddressCopy(entry,
							     addr) != 0 &&
				   swByteAt10Copy2(entry) != 0) {
				result = swAkeSessionReleaseByAddrByteGateCopy(
					entry, addr, &gateCopy);
				if (result == 10) {
					again = 1;
				} else if (SwListBaseSizeAt8(entry) == 0) {
					pos = it;
				}
			}
			swListIteratorPrevCopy1(&scratch, &it, 0);
			if (pos != worker->list.end()) {
				if (entry != NULL) {
					delete (SwObjectList *)entry;
					*pos = 0;
				}
				worker->list.erase(pos);
			}
		}
		if (worker->mutex.unlock() == 0) {
			result = 1;
			again = 0;
		}
		if (again != 0)
			swSleepMs(50);
	} while (again != 0);
	return result;
}

/* store the label of the entry that matches the peer address (0x81045E2C) */
extern "C" int swAkeSessionSetLabelByAddrCopy(void *selfPtr,
					      const SwNetAddress *addr,
					      uint8_t label)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;

	for (SwListIterator it = objectList->m_list.begin();
	     result == 100 && it != objectList->m_list.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				swByte18StoreCopy(entry, label);
				result = 0;
			}
		}
	}
	return result;
}

/* collect the peer addresses and report whether one matches (0x810463D6) */
extern "C" int swAkeSessionHasAddressCopy(void *selfPtr,
					  const SwNetAddress *addr)
{
	SwListBase addrs;
	int found = 0;

	if (swAkeSessionCollectAddrsCopy(selfPtr, &addrs) == 0 &&
	    addrs.size() != 0) {
		for (SwListIterator it = addrs.begin(); it != addrs.end(); ++it) {
			SwNetAddress *peer = (SwNetAddress *)*it;

			if (peer != NULL &&
			    swNetAddressEqualCopy((void *)addr, peer) != 0)
				found = 1;
		}
		for (SwListIterator it = addrs.begin(); it != addrs.end(); ++it) {
			SwNetAddress *peer = (SwNetAddress *)*it;

			if (peer != NULL)
				delete peer;
		}
		addrs.clear();
	}
	return found;
}

extern "C" int swAkeSessionSetLabelByAddrGateCopy(void *selfPtr,
						  const SwNetAddress *addr,
						  uint8_t gate, uint8_t label)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;

	for (SwListIterator it = objectList->m_list.begin();
	     result == 100 && it != objectList->m_list.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0 &&
			    swByteGateCompareCopy(selfPtr, &gate) != 0) {
				swByte18StoreCopy(entry, label);
				result = 0;
			}
		}
	}
	return result;
}

/* find the first item whose +4 word matches, scanning backwards (0x8102C460) */
extern "C" void *swWorkerFindItemByWordReverseCopy(uint32_t key,
						   SwListBase *list)
{
	void *found = NULL;
	SwListIterator it = list->begin();

	while (it != list->end() && found == NULL) {
		void *entry = (void *)*it;

		if (entry != NULL && swWordAt04Copy3(entry) == key)
			found = entry;
		SwListIterator scratch;

		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return found;
}

/* release the keyed id across the manager's item list (0x8102CC80) */
extern "C" int swWorkerReleaseItemByIdGateCopy(void *selfPtr, void *id)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)selfPtr;
	SwScopedLock lock;
	int result;

	if (lock.lock(worker->mutex)) {
		result = 100;
		SwListIterator it = worker->list.begin();

		while (it != worker->list.end()) {
			void *entry = (void *)*it;

			if (entry != NULL) {
				int release =
					swWorkerReleaseItemByIdCopy(entry, id);

				if ((release == 0 || release == 100) &&
				    result == 100)
					result = release;
			}
			SwListIterator scratch;

			swListIteratorPrevCopy1(&scratch, &it, 0);
		}
	} else {
		result = 1;
	}
	return result;
}

/* detach the sessions of the keyed item and find a peer address (0x8102EE1E) */
extern "C" int swWorkerSessionDetachFindCopy(void *selfPtr, uint32_t key,
					    const SwNetAddress *addr,
					    uint8_t gate,
					    unsigned char *outLabel,
					    void **outSession)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)selfPtr;
	SwScopedLock lock;
	int result;

	if (lock.lock(worker->mutex)) {
		result = 100;
		SwObjectList *item =
			(SwObjectList *)swWorkerFindItemByWordCopy(
				key, &worker->list);

		if (item != NULL) {
			swAkeSessionDetachListCopy(item);
			result = swAkeSessionFindByAddrGateCopy(item, addr,
				gate, outLabel, outSession);
		}
	} else {
		result = 1;
	}
	return result;
}

/* set the label of the keyed item's peer address (0x8102EF48) */
extern "C" int swWorkerSessionSetLabelCopy(void *selfPtr, uint32_t key,
					  const SwNetAddress *addr,
					  uint8_t gate, uint8_t label)
{
	SwProtocolWorkerLayout *worker =
		(SwProtocolWorkerLayout *)selfPtr;
	SwScopedLock lock;
	int result;

	if (lock.lock(worker->mutex)) {
		result = 100;
		SwObjectList *item =
			(SwObjectList *)swWorkerFindItemByWordCopy(
				key, &worker->list);

		if (item != NULL)
			result = swAkeSessionSetLabelByAddrGateCopy(item,
				addr, gate, label);
	} else {
		result = 1;
	}
	return result;
}

/* attach a session to the address-matching entry (0x8104602C) */
extern "C" int swAkeSessionAttachByAddrCopy(void *selfPtr,
					    const SwNetAddress *addr,
					    void *session)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	int attachResult = 0;

	for (SwListIterator it = objectList->m_list.begin();
	     result == 100 && it != objectList->m_list.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				attachResult = swAkeSessionEntryAttachCopy(
					entry, session);
				result = 0;
			}
		}
	}
	if (result == 0 && attachResult != 0)
		result = attachResult;
	return result;
}

extern "C" int swAkeSessionAttachByAddrGateCopy(void *selfPtr,
						const SwNetAddress *addr,
						uint8_t gate, void *session)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;
	int attachResult = 0;

	for (SwListIterator it = objectList->m_list.begin();
	     result == 100 && it != objectList->m_list.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0 &&
			    swByteGateCompareCopy(selfPtr, &gate) != 0) {
				attachResult = swAkeSessionEntryAttachCopy(
					entry, session);
				result = 0;
			}
		}
	}
	if (result == 0 && attachResult != 0)
		result = attachResult;
	return result;
}

/* clear the container active flag on the address-matching entry (0x81046244) */
extern "C" int swAkeSessionDeactivateByAddrCopy(void *selfPtr,
						const SwNetAddress *addr,
						uint8_t gate)
{
	SwObjectList *objectList = (SwObjectList *)selfPtr;
	int result = 100;

	for (SwListIterator it = objectList->m_list.begin();
	     result == 100 && it != objectList->m_list.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0 &&
			    swByteGateCompareCopy(selfPtr, &gate) != 0) {
				objectList->m_flagC = 0;
				result = 0;
			}
		}
	}
	return result;
}

int SwAkeSessionList::removeById(uint32_t sessionId)
{
	SwScopedLock lock;
	lock.lock(m_mutex);
	for (SwListIterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		SwAkeSessionEntry *e = SwPtrList<SwAkeSessionEntry>::deref(it);
		if (e && e->session != NULL && e->session->sessionId() == sessionId) {
			delete e;
			m_entries.erase(it);
			return 0;
		}
	}
	return 100;
}

/* collect the ids of every address-matching authenticated unit (0x8102FA08) */
int SwAkeSessionList::findIdsByAddr(const SwNetAddress &addr,
				    SwPtrList<uint32_t> &outIds)
{
	SwScopedLock lock;

	if (lock.lock(m_mutex) == 0)
		return 1;
	int result = 100;
	SwListIterator it = m_entries.begin();
	SwListIterator scratch;

	while (it != m_entries.end()) {
		void *unit = (void *)SwPtrList<SwAkeSessionEntry>::deref(it);

		if (unit != NULL && swAkeSessionHasAddressCopy(unit, &addr) &&
		    swByteAt10Copy2(unit) != 0) {
			uint32_t *copy = new (std::nothrow)
				uint32_t(swWordAt04Copy3(unit));

			outIds.pushBackPtr(copy);
			result = 0;
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

/* collect the ids of address- and word-label-matching units (0x8102FB1E) */
int SwAkeSessionList::findIdsByAddrLabel(const SwNetAddress &addr,
					 uint32_t label,
					 SwPtrList<uint32_t> &outIds)
{
	SwScopedLock lock;

	if (lock.lock(m_mutex) == 0)
		return 1;
	int result = 100;
	SwListIterator it = m_entries.begin();
	SwListIterator scratch;

	while (it != m_entries.end()) {
		void *unit = (void *)SwPtrList<SwAkeSessionEntry>::deref(it);

		if (unit != NULL && swAkeSessionHasAddressCopy(unit, &addr) &&
		    swByteAt10Copy2(unit) != 0 &&
		    swWordGateCompareCopy(unit, &label) != 0) {
			uint32_t *copy = new (std::nothrow)
				uint32_t(swWordAt04Copy3(unit));

			outIds.pushBackPtr(copy);
			result = 0;
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

/* first id of an address- and byte-label-matching unit, optionally filtered
 * by session id (0x8102FC46) */
int SwAkeSessionList::getIdByAddrLabel(uint32_t *outId,
				       const SwNetAddress &addr, uint8_t label,
				       uint32_t filter)
{
	SwScopedLock lock;

	if (lock.lock(m_mutex) == 0)
		return 1;
	int result = 100;
	SwListIterator it = m_entries.begin();
	SwListIterator scratch;

	while (it != m_entries.end()) {
		void *unit = (void *)SwPtrList<SwAkeSessionEntry>::deref(it);

		if (unit != NULL && swAkeSessionHasAddressCopy(unit, &addr) &&
		    swByteGateCompareCopy(unit, &label) != 0) {
			uint32_t id = swWordAt04Copy3(unit);

			*outId = id;
			if (filter == 0 || filter == id) {
				result = 0;
				break;
			}
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

/* first +0x18 label of an address- and byte-label-matching unit (0x8102FD8C) */
int SwAkeSessionList::getLabelByAddrLabel(uint8_t *outLabel,
					  const SwNetAddress &addr,
					  uint8_t label)
{
	SwScopedLock lock;

	if (lock.lock(m_mutex) == 0)
		return 1;
	int result = 100;
	SwListIterator it = m_entries.begin();
	SwListIterator scratch;

	while (it != m_entries.end()) {
		void *unit = (void *)SwPtrList<SwAkeSessionEntry>::deref(it);

		if (unit != NULL && swAkeSessionHasAddressCopy(unit, &addr) &&
		    swByteGateCompareCopy(unit, &label) != 0) {
			*outLabel = swByteGet18Copy1(unit);
			result = 0;
			break;
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

/* clear the active flag on the first address- and gate-matching unit
 * (0x8102FEB4) */
int SwAkeSessionList::deactivateByAddr(const SwNetAddress &addr, uint8_t gate)
{
	SwScopedLock lock;

	if (lock.lock(m_mutex) == 0)
		return 1;
	int result = 100;
	SwListIterator it = m_entries.begin();
	SwListIterator scratch;

	while (it != m_entries.end()) {
		void *unit = (void *)SwPtrList<SwAkeSessionEntry>::deref(it);

		if (unit != NULL) {
			result = swAkeSessionDeactivateByAddrCopy(unit, &addr,
								  gate);
			if (result == 0)
				break;
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return result;
}

SwAkeSessionEntry *SwAkeSessionList::findByAddr(const SwNetAddress &addr)
{
	SwScopedLock lock;
	lock.lock(m_mutex);
	SwString target;
	addr.toString(target);
	for (SwListIterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		SwAkeSessionEntry *e = SwPtrList<SwAkeSessionEntry>::deref(it);
		if (e) {
			SwString cur;
			e->peerAddr.toString(cur);
			if (cur.compare(target) == 0)
				return e;
		}
	}
	return NULL;
}

SwAkeSessionEntry *SwAkeSessionList::findById(uint32_t sessionId)
{
	SwScopedLock lock;
	lock.lock(m_mutex);
	for (SwListIterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		SwAkeSessionEntry *e = SwPtrList<SwAkeSessionEntry>::deref(it);
		if (e && e->session != NULL && e->session->sessionId() == sessionId)
			return e;
	}
	return NULL;
}

SwAkeSessionEntry *SwAkeSessionList::findByLabel(uint8_t label)
{
	SwScopedLock lock;
	lock.lock(m_mutex);
	for (SwListIterator it = m_entries.begin(); it != m_entries.end(); ++it) {
		SwAkeSessionEntry *e = SwPtrList<SwAkeSessionEntry>::deref(it);
		if (e && e->label == label)
			return e;
	}
	return NULL;
}

void SwAkeSessionList::clearAll()
{
	SwScopedLock lock;
	lock.lock(m_mutex);
	for (SwListIterator it = m_entries.begin(); it != m_entries.end(); ++it)
		delete SwPtrList<SwAkeSessionEntry>::deref(it);
	m_entries.clear();
}

/* the out-of-line copy of the session-list clear */
extern "C" void SwAkeSessionListClearAllEntry(SwAkeSessionList *list)
{
	list->clearAll();
}

extern "C" int swTimerStopCopy(SwTimer *timer)
{
	timer->stop();
	return 0;
}

extern "C" void swAkeSessionListDeleteCopy(SwAkeSessionList *list)
{
	list->clearAll();
	::operator delete(list);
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
