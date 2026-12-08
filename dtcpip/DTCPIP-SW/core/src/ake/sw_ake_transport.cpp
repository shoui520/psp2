/*
 * DTCPIP-SW AKE transport, timer, and session list implementation.
 */

#include "sw_ake_transport.h"

#include <string.h>
#include <new>

static SwMutex s_swAkeSessionListMutex __attribute__((used));

extern "C" int swTimerStopCopy(SwTimer *timer);
extern "C" int swThreadClearActiveCopy(void *self);
extern "C" int swWord1CTake2Copy(void *self, void **out);
extern "C" int swByte18StoreCopy(void *self, unsigned char value);
extern "C" int swNetAddressEqualCopy(void *self, void *other);
extern "C" unsigned char swByteGet18Copy2(void *self);
extern "C" int swByteGateCompareCopy(void *self, unsigned char *other);
extern "C" int swWordGateCompareCopy(void *self, unsigned int *other);
extern "C" void *swWord1CTakeCopy(void *self);
extern "C" uint32_t swWordAt04Copy3(void *arg);
extern "C" void *swListIteratorPrevCopy1(void *self, void *other, int postOpTag);

struct SwTimerAt8CView {
	unsigned char gap[140];
	SwTimer timer;
};

extern "C" int swTimerStopAt8CCopy(void *self)
{
	struct SwTimerAt8CView *view = (struct SwTimerAt8CView *)self;

	return swTimerStopCopy(&view->timer);
}

extern "C" int swTimerExpiredAt8CCopy(void *self)
{
	struct SwTimerAt8CView *view = (struct SwTimerAt8CView *)self;

	if (view->timer.isRunning() != 0) {
		view->timer.stop();
		return 1;
	}
	return 0;
}

extern "C" int SwMwUriIsSet(const void *uri);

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

extern "C" void swAkeSessionEntryDelete(SwAkeSessionEntry *entry)
{
	entry->~SwAkeSessionEntry();
	::operator delete(entry);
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

SwAkeObserverC::~SwAkeObserverC()
{
}

SwMwEventObserver::~SwMwEventObserver()
{
}

/* protocol worker container (vtable 0x8109AF78): list then mutex, the same
 * member order the original constructor initializes */
static void *g_swProtocolWorkerVtable[14];

struct SwProtocolWorkerLayout {
	void *vptr;		/* +0x00 */
	SwListBase list;	/* +0x04 */
	SwMutex mutex;		/* +0x10 */
	SwProtocolWorkerLayout();
};

SwProtocolWorkerLayout::SwProtocolWorkerLayout()
	: vptr(g_swProtocolWorkerVtable), list(), mutex()
{
}

/* worker item list and its reverse-scan helpers (0x8102EC5C/0x81046628/0x8104679C) */
struct SwWorkerView {
	unsigned char gap8[8];
	SwListBase items;	/* +0x08 */
};

/* session-manager worker gate: item list at +4, mutex at +0x10 */
struct SwAkeSessionManagerView {
	unsigned char gap4[4];
	SwListBase items;	/* +0x04 */
	unsigned char gapC[4];
	SwMutex mutex;		/* +0x10 */
};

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
	struct SwWorkerView *view = (struct SwWorkerView *)self;
	int result = 100;
	SwListIterator it = view->items.begin();
	SwListIterator scratch;

	while (it != view->items.end()) {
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
	struct SwWorkerView *view = (struct SwWorkerView *)self;
	int state = 1;
	SwListIterator it = view->items.begin();
	SwListIterator scratch;

	while (state != 0 && it != view->items.end()) {
		void *entry = (void *)*it;

		if (entry != NULL) {
			void *item = NULL;

			if (swWord1CTake2Copy(entry, &item) == 0 && item != NULL)
				state = ((int (*)(void *))(*(void ***)item)[4])(item);
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
	return state;
}

/* abort every unfinished item in the worker list (0x810466E2) */
extern "C" void swWorkerAbortItemsCopy(void *self)
{
	struct SwWorkerView *view = (struct SwWorkerView *)self;
	SwListIterator it = view->items.begin();
	SwListIterator scratch;

	while (it != view->items.end()) {
		void *entry = (void *)*it;

		if (entry != NULL) {
			void *item = NULL;

			if (swWord1CTake2Copy(entry, &item) == 0 &&
			    item != NULL &&
			    ((int (*)(void *))(*(void ***)item)[4])(item) == 0)
				((void (*)(void *, int))(*(void ***)item)[9])(
					item, 1025);
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
	}
}

SwAkeObserverBase::~SwAkeObserverBase()
{
}

/* the AKE session pointer the entry keeps at +0x1C */
struct SwAkeSessionSlotView {
	unsigned char gap1c[0x1C];
	void *session;
};

extern "C" int swAkeSessionEntryDetachCopy(void *self)
{
	struct SwAkeSessionSlotView *view = (struct SwAkeSessionSlotView *)self;
	void *session = view->session;

	if (session == NULL)
		return 100;
	if (((int (*)(void *))(*(void ***)session)[4])(session) != 0) {
		((void (*)(void *))(*(void ***)session)[6])(session);
		if (view->session != NULL)
			((void (*)(void *))(*(void ***)view->session)[1])(
				view->session);
		view->session = NULL;
	}
	return 0;
}

extern "C" int swAkeSessionEntryAttachCopy(void *self, void *session)
{
	struct SwAkeSessionSlotView *view = (struct SwAkeSessionSlotView *)self;

	swAkeSessionEntryDetachCopy(self);
	if (view->session != NULL)
		return 101;
	view->session = session;
	return 0;
}

extern "C" int swAkeSessionEntryStateCopy(void *self)
{
	struct SwAkeSessionSlotView *view = (struct SwAkeSessionSlotView *)self;

	if (view->session == NULL)
		return 0;
	return ((int (*)(void *))(*(void ***)view->session)[11])(view->session);
}

int SwAkeSessionEntry::setPeerAddr(const SwNetAddress &addr)
{
	if (SwMwUriIsSet(&addr) == 0)
		return 5;
	peerAddr = addr;
	return 0;
}

int SwAkeSessionEntry::getPeerAddr(SwNetAddress *out) const
{
	if (SwMwUriIsSet(&peerAddr) == 0)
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
			((void (*)(SwTimeoutThread *))(*(void ***)this)[9])(this);
		if (swTimeoutOutsideWindowCopy09(this) != 0 ||
		    swTimeoutOutsideWindowCopy12(this) != 0)
			((void (*)(SwTimeoutThread *))(*(void ***)this)[10])(this);
		if (m_result == 0)
			swSleepMs(g_swTimeoutPollMs);
	}
	return m_active;
}

int SwTimeoutThread::resetTimeoutState()
{
	m_active = 0;
	((void (*)(SwTimeoutThread *))(*(void ***)this)[8])(this);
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
		return ((int (*)(SwTimeoutThread *))(*(void ***)this)[11])(this);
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
		return ((int (*)(SwTimeoutThread *))(*(void ***)this)[11])(this);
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

int SwAkeTcpChannel::recvPacket(SwAkePacket **outPkt, int timeoutMs)
{
	if (!outPkt)
		return 5;
	*outPkt = NULL;
	if (!m_sock)
		return 4;

	while (!hasHeader()) {
		int err = fillBuffer(timeoutMs);
		if (err != 0)
			return err;
	}

	uint16_t payloadLenBe = 0;
	memcpy(&payloadLenBe, m_rxBuf + 1, 2);
	uint16_t payloadLen = swSwap16(payloadLenBe);
	uint32_t frameLen = (uint32_t)payloadLen + 3u;
	if (frameLen > sizeof(m_rxBuf))
		return 1006;

	while (!hasFullFrame(payloadLen)) {
		int err = fillBuffer(timeoutMs);
		if (err != 0)
			return err;
	}

	int err = SwAkePacket::parseFrame(outPkt, m_rxBuf, frameLen);
	uint32_t remain = m_bufUsed - frameLen;
	if (remain > 0)
		memmove(m_rxBuf, m_rxBuf + frameLen, remain);
	m_bufUsed = remain;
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

/* session entry creation on the +8-list session container (0x81045222/0x810450C8) */
struct SwAkeSessionListAt8View {
	unsigned char gap[8];
	SwPtrList<SwAkeSessionEntry> entries;	/* +0x08 */
	uint8_t active;				/* +0x10 */
	unsigned char reserved[7];
	uint8_t haveSession;			/* +0x18 */
};

extern "C" int swAkeSessionEntryCreateCopy(void *selfPtr,
					   const SwNetAddress *addr,
					   uint8_t label, void *session)
{
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	SwAkeSessionEntry *entry;

	if (view->active == 0)
		return 4;
	entry = new (std::nothrow) SwAkeSessionEntry();
	if (entry == NULL)
		return 2;
	entry->setPeerAddr(*addr);
	swByte18StoreCopy(entry, label);
	if (session != NULL)
		swAkeSessionEntryAttachCopy(entry, session);
	view->entries.pushBack(reinterpret_cast<uintptr_t>(entry));
	return 0;
}

extern "C" int swAkeSessionEntryAddCopy(void *selfPtr,
					const SwNetAddress *addr,
					uint8_t label, void *session)
{
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 0;

	for (SwListIterator it = view->entries.begin();
	     it != view->entries.end(); ++it) {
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
			new (std::nothrow) SwAkeSessionEntry();

		if (entry == NULL) {
			result = 2;
		} else {
			entry->setPeerAddr(*addr);
			swByte18StoreCopy(entry, label);
			if (session != NULL)
				swAkeSessionEntryAttachCopy(entry, session);
			view->entries.pushBack(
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	SwAkeSessionEntry *entry;

	if (view->active == 0)
		return 4;
	entry = new (std::nothrow) SwAkeSessionEntry();
	if (entry == NULL)
		return 2;
	entry->setPeerAddr(*addr);
	swByte18StoreCopy(entry, label);
	if (session != NULL)
		swAkeSessionEntryAttachCopy(entry, session);
	view->entries.pushBack(reinterpret_cast<uintptr_t>(entry));
	return 0;
}

/* detach every session entry in the +8 list (0x81046342) */
extern "C" int swAkeSessionDetachListCopy(void *selfPtr)
{
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;

	for (SwListIterator it = view->entries.begin();
	     it != view->entries.end(); ++it) {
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	SwListIterator it = view->entries.begin();
	SwListIterator scratch;

	while (result == 100 && it != view->entries.end()) {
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	SwListIterator it = view->entries.begin();
	SwListIterator scratch;

	while (result == 100 && it != view->entries.end()) {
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	SwListIterator it = view->entries.begin();
	SwListIterator scratch;

	while (it != view->entries.end()) {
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
extern "C" int swAkeSessionSumResultsCopy(void *selfPtr)
{
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int total = 0;
	SwListIterator it = view->entries.begin();
	SwListIterator scratch;

	while (total != -1 && it != view->entries.end()) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			int count = ((int (*)(void *))(*(void ***)entry)[2])(
				entry);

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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	SwListIterator it = view->entries.begin();
	SwListIterator scratch;

	while (result == 100 && it != view->entries.end()) {
		SwListIterator pos = view->entries.end();
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0) {
				result = 0;
				pos = it;
				void *session = NULL;

				if (swWord1CTake2Copy(entry, &session) != 100 &&
				    ((int (*)(void *))(*(void ***)session)[4])(
						session) == 0) {
					((void (*)(void *, int))(
						*(void ***)session)[9])(
						session, 1024);
					result = 10;
				}
			}
		} else {
			pos = it;
		}
		swListIteratorPrevCopy1(&scratch, &it, 0);
		if (pos != view->entries.end() && result == 0) {
			if (entry != NULL) {
				((void (*)(void *))(*(void ***)entry)[1])(
					entry);
				*pos = 0;
			}
			view->entries.erase(pos);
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	SwListIterator it = view->entries.begin();
	SwListIterator scratch;

	while (result == 100 && it != view->entries.end()) {
		SwListIterator pos = view->entries.end();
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
						if (((int (*)(void *))(
								*(void ***)session)[4])(
								session) == 0) {
							((void (*)(void *, int))(
								*(void ***)session)[9])(
								session, 1024);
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
		if (pos != view->entries.end() && result == 0) {
			if (entry != NULL) {
				((void (*)(void *))(*(void ***)entry)[1])(
					entry);
				*pos = 0;
			}
			view->entries.erase(pos);
		}
	}
	return result;
}

/* flag variant: erase every null or unmatched-release entry and stop
 * after a successful release (0x8104572A) */
extern "C" int swAkeSessionReleaseByAddrContCopy(void *selfPtr,
					       const SwNetAddress *addr)
{
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	SwListIterator it = view->entries.begin();
	unsigned char cont = 1;
	SwListIterator scratch;

	{
		SwListIterator beginAgain = view->entries.begin();

		it = beginAgain;
	}
	while (cont != 0 && it != view->entries.end()) {
		SwListIterator pos = view->entries.end();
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
				    ((int (*)(void *))(*(void ***)session)[4])(
						session) == 0) {
					((void (*)(void *, int))(
						*(void ***)session)[9])(
						session, 1024);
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
		if (pos != view->entries.end() && erase != 0) {
			if (entry != NULL) {
				((void (*)(void *))(*(void ***)entry)[1])(
					entry);
				*pos = 0;
			}
			view->entries.erase(pos);
		}
	}
	return result;
}

/* byte-gated variant of the word-gated release scan (0x8104593E) */
extern "C" int swAkeSessionReleaseByAddrByteGateCopy(void *selfPtr,
						    const SwNetAddress *addr,
						    uint8_t gate)
{
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	SwListIterator it = view->entries.begin();
	SwListIterator scratch;

	while (result == 100 && it != view->entries.end()) {
		SwListIterator pos = view->entries.end();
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
								  &gate) != 0) {
						if (((int (*)(void *))(
								*(void ***)session)[4])(
								session) == 0) {
							((void (*)(void *, int))(
								*(void ***)session)[9])(
								session, 1024);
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
		if (pos != view->entries.end() && result == 0) {
			if (entry != NULL) {
				((void (*)(void *))(*(void ***)entry)[1])(
					entry);
				*pos = 0;
			}
			view->entries.erase(pos);
		}
	}
	return result;
}

/* store the label of the entry that matches the peer address (0x81045E2C) */
extern "C" int swAkeSessionSetLabelByAddrCopy(void *selfPtr,
					      const SwNetAddress *addr,
					      uint8_t label)
{
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;

	for (SwListIterator it = view->entries.begin();
	     result == 100 && it != view->entries.end(); ++it) {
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;

	for (SwListIterator it = view->entries.begin();
	     result == 100 && it != view->entries.end(); ++it) {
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
	struct SwAkeSessionManagerView *view =
		(struct SwAkeSessionManagerView *)selfPtr;
	SwScopedLock lock;
	int result;

	if (lock.lock(view->mutex)) {
		result = 100;
		SwListIterator it = view->items.begin();

		while (it != view->items.end()) {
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
	struct SwAkeSessionManagerView *view =
		(struct SwAkeSessionManagerView *)selfPtr;
	SwScopedLock lock;
	int result;

	if (lock.lock(view->mutex)) {
		result = 100;
		struct SwAkeSessionListAt8View *item =
			(struct SwAkeSessionListAt8View *)
			swWorkerFindItemByWordCopy(key, &view->items);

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
	struct SwAkeSessionManagerView *view =
		(struct SwAkeSessionManagerView *)selfPtr;
	SwScopedLock lock;
	int result;

	if (lock.lock(view->mutex)) {
		result = 100;
		struct SwAkeSessionListAt8View *item =
			(struct SwAkeSessionListAt8View *)
			swWorkerFindItemByWordCopy(key, &view->items);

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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	int attachResult = 0;

	for (SwListIterator it = view->entries.begin();
	     result == 100 && it != view->entries.end(); ++it) {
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;
	int attachResult = 0;

	for (SwListIterator it = view->entries.begin();
	     result == 100 && it != view->entries.end(); ++it) {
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
	struct SwAkeSessionListAt8View *view =
		(struct SwAkeSessionListAt8View *)selfPtr;
	int result = 100;

	for (SwListIterator it = view->entries.begin();
	     result == 100 && it != view->entries.end(); ++it) {
		SwAkeSessionEntry *entry =
			SwPtrList<SwAkeSessionEntry>::deref(it);

		if (entry != NULL) {
			SwNetAddress peer;

			if (entry->getPeerAddr(&peer) == 0 &&
			    swNetAddressEqualCopy((void *)addr, &peer) != 0 &&
			    swByteGateCompareCopy(selfPtr, &gate) != 0) {
				view->haveSession = 0;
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
		if (e && e->sessionId == sessionId) {
			delete e;
			m_entries.erase(it);
			return 0;
		}
	}
	return 100;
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
		if (e && e->sessionId == sessionId)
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
		if (e && e->akeLabel == label)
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
