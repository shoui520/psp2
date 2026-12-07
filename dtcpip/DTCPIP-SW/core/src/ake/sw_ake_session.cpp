/*
 * DTCPIP-SW AKE configuration, state tracking, session table, and base session.
 */

#include "../engine/sw_engine.h"

#include <string.h>
#include <new>

static SwAkeConfig s_swAkeDefaultConfig(4, 8, 1) __attribute__((used));

/* base-object construction thunk for SwAkeStateMask */
struct SwAkeStateMaskThunk {
	SwAkeStateMask mask;
	explicit SwAkeStateMaskThunk(uint64_t value);
};

SwAkeStateMaskThunk::SwAkeStateMaskThunk(uint64_t value) : mask(value)
{
}

/* destructor thunks */
struct SwAkeProcedureInfoDtorThunk {
	SwAkeProcedureInfo info;
	~SwAkeProcedureInfoDtorThunk();
};
SwAkeProcedureInfoDtorThunk::~SwAkeProcedureInfoDtorThunk() {}

struct SwAkeStateMaskDtorThunk {
	SwAkeStateMask mask;
	~SwAkeStateMaskDtorThunk();
};
SwAkeStateMaskDtorThunk::~SwAkeStateMaskDtorThunk() {}

struct SwPtrListSessionDtorThunk {
	SwPtrList<SwAkeSessionEntry> list;
	~SwPtrListSessionDtorThunk();
};
SwPtrListSessionDtorThunk::~SwPtrListSessionDtorThunk() {}

struct SwPtrListSinkThreadDtorThunk {
	SwPtrList<SwSinkAuthThread> list;
	~SwPtrListSinkThreadDtorThunk();
};
SwPtrListSinkThreadDtorThunk::~SwPtrListSinkThreadDtorThunk() {}

/* base-object construction thunks */
struct SwAkeProcedureInfoThunk {
	SwAkeProcedureInfo info;
	SwAkeProcedureInfoThunk();
};
SwAkeProcedureInfoThunk::SwAkeProcedureInfoThunk() {}

struct SwPtrListUintThunk {
	SwPtrList<uint32_t> list;
	SwPtrListUintThunk();
};
SwPtrListUintThunk::SwPtrListUintThunk() {}

struct SwPtrListSinkThreadThunk {
	SwPtrList<SwSinkAuthThread> list;
	SwPtrListSinkThreadThunk();
};
SwPtrListSinkThreadThunk::SwPtrListSinkThreadThunk() {}

/* base-object construction thunk for SwAkeStateTracker */
struct SwAkeStateTrackerThunk {
	SwAkeStateTracker tracker;
	explicit SwAkeStateTrackerThunk(SwAkePhase phase);
};

SwAkeStateTrackerThunk::SwAkeStateTrackerThunk(SwAkePhase phase)
	: tracker(phase)
{
}


/* ---- SwAkeConfig ---- */

SwAkeConfig::SwAkeConfig(uint8_t akeProc, uint8_t exchKeyType, uint8_t versionFlag)
	: m_akeProcedure(akeProc), m_exchKeyType(exchKeyType),
	  m_versionFlag(versionFlag), m_reserved(0)
{
}

SwAkeConfig::~SwAkeConfig() {}

SwAkeConfig &SwAkeConfig::operator=(const SwAkeConfig &other)
{
	if (this != &other) {
		m_akeProcedure = other.m_akeProcedure;
		m_exchKeyType = other.m_exchKeyType;
		m_versionFlag = other.m_versionFlag;
	}
	return *this;
}

/* ---- SwAkeProcedureInfo ---- */

SwAkeProcedureInfo::SwAkeProcedureInfo()
	: m_akeProcedure(0), m_exchKeyType(0), m_akeLabel(0), m_isMove(0)
{
}

SwAkeProcedureInfo::~SwAkeProcedureInfo() {}

int SwAkeProcedureInfo::set(uint8_t akeProc, uint8_t exchKeyType, uint8_t akeLabel)
{
	if ((akeProc != 0 && akeProc != 1 && akeProc != 2 && akeProc != 4 && akeProc != 8) ||
	    (exchKeyType & 0x0Fu) != exchKeyType) {
		m_akeProcedure = 0;
		m_exchKeyType = 0;
		m_akeLabel = 0;
		return 5;
	}
	m_akeProcedure = akeProc;
	m_exchKeyType = exchKeyType;
	m_akeLabel = akeLabel;
	m_isMove = 0;
	return 0;
}

void SwAkeProcedureInfo::setMove(uint8_t akeLabel)
{
	m_akeProcedure = 0;
	m_exchKeyType = 0;
	m_akeLabel = akeLabel;
	m_isMove = 1;
}

/* ---- SwAkeStateTracker ---- */

SwAkeStateTracker::SwAkeStateTracker(SwAkePhase initial)
	: m_stateMask(&m_mask), m_phase(initial), m_mask(0)
{
}

SwAkeStateTracker::~SwAkeStateTracker() {}

void SwAkeStateTracker::transition(SwAkePhase nextPhase, uint64_t allowedMask)
{
	m_phase = nextPhase;
	m_mask.setMask(allowedMask);
	m_stateMask = &m_mask;
}

bool SwAkeStateTracker::isInAuth() const
{
	return m_phase >= SW_AKE_PHASE_AUTH_START &&
	       m_phase <= SW_AKE_PHASE_WAIT_RTT_VERIFY;
}

bool SwAkeStateTracker::isInMove() const
{
	return m_phase >= SW_AKE_PHASE_WAIT_MV_INIT_RSP &&
	       m_phase <= SW_AKE_PHASE_WAIT_MV_COMPLETE_RSP;
}

/* ---- SwAkeSessionTable ---- */

SwAkeSessionTable::SwAkeSessionTable()
	: m_sinkSessions(), m_moveSessions()
{
}

SwAkeSessionTable::~SwAkeSessionTable()
{
	m_moveSessions.clearAll();
	m_sinkSessions.clearAll();
}

void SwAkeSessionTable::clearSinkSessions()
{
	m_sinkSessions.clearAll();
}

SwAkeSessionList &SwAkeSessionTable::sinkList()
{
	return m_sinkSessions;
}

SwAkeSessionList &SwAkeSessionTable::moveList()
{
	return m_moveSessions;
}

int SwAkeSessionTable::list(void *out)
{
	(void)out;
	return closeAllSessions();
}

int SwAkeSessionTable::addSinkSession(const SwNetAddress &addr, uint32_t sessionId,
				      uint8_t flags)
{
	SwAkeSessionEntry *existing = m_sinkSessions.findByAddr(addr);
	if (existing != NULL) {
		existing->sessionId = sessionId;
		existing->akeLabel = flags;
		existing->authenticated = 1;
		existing->active = 1;
		return 0;
	}
	SwAkeSessionEntry *entry = new (std::nothrow) SwAkeSessionEntry();
	if (entry == NULL)
		return 2;
	entry->sessionId = sessionId;
	entry->peerAddr.set(addr.host(), addr.port());
	entry->akeLabel = flags;
	entry->kxmLabel = 0;
	entry->isMove = 0;
	entry->authenticated = 1;
	entry->keyExpireSec = 0;
	entry->active = 1;
	int err = m_sinkSessions.add(entry);
	if (err != 0)
		delete entry;
	return err;
}

int SwAkeSessionTable::removeSinkSession(const SwNetAddress &addr)
{
	SwAkeSessionEntry *entry = m_sinkSessions.findByAddr(addr);
	if (entry == NULL)
		return 100;
	uint32_t sid = entry->sessionId;
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) == 0 && dev != NULL)
		dev->closeSession(sid);
	return m_sinkSessions.removeById(sid);
}

int SwAkeSessionTable::getSinkSessionId(const SwNetAddress &addr, uint32_t *outSessionId)
{
	if (outSessionId == NULL || !addr.isValid())
		return 5;
	SwAkeSessionEntry *entry = m_sinkSessions.findByAddr(addr);
	if (entry == NULL)
		return 100;
	*outSessionId = entry->sessionId;
	return 0;
}

int SwAkeSessionTable::findSinkSessionIds(const SwNetAddress &addr,
					  SwPtrList<uint32_t> &outIds)
{
	SwAkeSessionEntry *entry = m_sinkSessions.findByAddr(addr);
	if (entry == NULL)
		return 0;
	uint32_t *copy = new (std::nothrow) uint32_t(entry->sessionId);
	if (copy == NULL)
		return 2;
	return outIds.pushBackPtr(copy);
}

int SwAkeSessionTable::checkSinkSessionCkc(uint32_t sessionId, SwNetAddress *outAddr,
					   uint8_t *outNeedCkc)
{
	if (outNeedCkc != NULL)
		*outNeedCkc = 0;
	SwAkeSessionEntry *entry = m_sinkSessions.findById(sessionId);
	if (entry == NULL)
		return 100;
	if (outAddr != NULL)
		outAddr->set(entry->peerAddr.host(), entry->peerAddr.port());
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) == 0 && dev != NULL && outNeedCkc != NULL) {
		uint8_t ok = 0;
		if (dev->checkCkc(&ok, (uint8_t)sessionId, 0) == 0)
			*outNeedCkc = (ok != 0) ? 1 : 0;
	}
	return 0;
}

int SwAkeSessionTable::addMoveSession(const SwNetAddress &addr, uint32_t sessionId,
				      uint8_t label, uint32_t keyExpireSec, uint8_t flags)
{
	SwAkeSessionEntry *existing = m_moveSessions.findByLabel(label);
	if (existing != NULL) {
		existing->sessionId = sessionId;
		existing->peerAddr.set(addr.host(), addr.port());
		existing->akeLabel = flags;
		existing->keyExpireSec = keyExpireSec;
		existing->authenticated = 1;
		existing->active = 1;
		return 0;
	}
	SwAkeSessionEntry *entry = new (std::nothrow) SwAkeSessionEntry();
	if (entry == NULL)
		return 2;
	entry->sessionId = sessionId;
	entry->peerAddr.set(addr.host(), addr.port());
	entry->akeLabel = flags;
	entry->kxmLabel = label;
	entry->isMove = 1;
	entry->authenticated = 1;
	entry->keyExpireSec = keyExpireSec;
	entry->active = 1;
	int err = m_moveSessions.add(entry);
	if (err != 0)
		delete entry;
	return err;
}

int SwAkeSessionTable::removeMoveSession(const SwNetAddress &addr, uint8_t label)
{
	(void)addr;
	SwAkeSessionEntry *entry = m_moveSessions.findByLabel(label);
	if (entry == NULL)
		return 100;
	uint32_t sid = entry->sessionId;
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) == 0 && dev != NULL)
		dev->closeSession(sid);
	return m_moveSessions.removeById(sid);
}

int SwAkeSessionTable::getMoveSessionId(const SwNetAddress &addr, uint8_t label,
					uint32_t *outSessionId)
{
	if (outSessionId == NULL || !addr.isValid())
		return 5;
	SwAkeSessionEntry *entry = m_moveSessions.findByLabel(label);
	if (entry == NULL)
		return 100;
	*outSessionId = entry->sessionId;
	return 0;
}

int SwAkeSessionTable::findMoveSessionIds(const SwNetAddress &addr, uint8_t label,
					  SwPtrList<uint32_t> &outIds)
{
	(void)addr;
	SwAkeSessionEntry *entry = m_moveSessions.findByLabel(label);
	if (entry == NULL)
		return 0;
	uint32_t *copy = new (std::nothrow) uint32_t(entry->sessionId);
	if (copy == NULL)
		return 2;
	return outIds.pushBackPtr(copy);
}

int SwAkeSessionTable::hasMoveSession(uint8_t *outFound, const SwNetAddress &addr,
				      uint8_t label)
{
	if (outFound == NULL)
		return 5;
	*outFound = 0;
	if (!addr.isValid())
		return 5;
	SwAkeSessionEntry *entry = m_moveSessions.findByLabel(label);
	if (entry != NULL)
		*outFound = 1;
	return 0;
}

int SwAkeSessionTable::checkMoveSessionCkc(uint32_t sessionId, uint8_t label,
					   SwNetAddress *outAddr, uint8_t *outNeedCkc)
{
	if (outNeedCkc != NULL)
		*outNeedCkc = 0;
	SwAkeSessionEntry *entry = m_moveSessions.findById(sessionId);
	if (entry == NULL)
		entry = m_moveSessions.findByLabel(label);
	if (entry == NULL)
		return 100;
	if (outAddr != NULL)
		outAddr->set(entry->peerAddr.host(), entry->peerAddr.port());
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) == 0 && dev != NULL && outNeedCkc != NULL) {
		uint8_t ok = 0;
		if (dev->checkCkc(&ok, (uint8_t)entry->sessionId, 1) == 0)
			*outNeedCkc = (ok != 0) ? 1 : 0;
	}
	return 0;
}

int SwAkeSessionTable::closeAllSessions()
{
	m_sinkSessions.clearAll();
	m_moveSessions.clearAll();
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
		return 1;
	return dev->closeSession(255);
}

/* ---- SwAkeSessionBase ---- */

SwAkeSessionBase::SwAkeSessionBase(uint32_t sessionId, const SwAkeConfig &config,
				   SwAkeTcpChannel *channel, uint8_t isMoveAuth)
	: m_sessionId(sessionId), m_isMove(0), m_moveSessionId(sessionId),
	  m_moveLabelValid(0), m_moveLabel(0), m_active(1), m_config(&config),
	  m_channel(channel), m_isMoveAuth(isMoveAuth), m_procInfo(NULL),
	  m_keyType(0), m_keyPending(0), m_srmUpdateNeeded(0), m_state(NULL),
	  m_protocol(NULL), m_cmdTimer(NULL), m_localSrm(NULL), m_peerSrm(NULL),
	  m_localCert(NULL), m_peerCert(NULL), m_buffer(NULL), m_packet4C(NULL),
	  m_packet50(NULL), m_crypto(NULL), m_thread(NULL), m_packet5C(NULL),
	  m_packet60(NULL), m_worker(NULL), m_packet68(NULL), m_buildContext(NULL),
	  m_exchangeContext(NULL), m_sessionContext(NULL), m_moveContext(NULL),
	  m_rttN(0xFFFFu), m_rttGap(0), m_peerSrmVersion(0), m_peerSrmGen(0),
	  m_srmGap(0), m_moveSubOp(0), m_tailByte1(0), m_tailByte2(0),
	  m_peerAddr(), m_localHost(), m_lastError(0)
{
	memset(m_stateMasks, 0, sizeof(m_stateMasks));
	memset(m_keyGap, 0, sizeof(m_keyGap));
	memset(m_alignment, 0, sizeof(m_alignment));
	m_procInfo = new (std::nothrow) SwAkeProcedureInfo();
	m_state = new (std::nothrow) SwAkeStateTracker(SW_AKE_PHASE_IDLE);
	m_crypto = new (std::nothrow) SwAkeCryptoBlock();
	if (m_crypto != NULL)
		memset(m_crypto, 0, sizeof(*m_crypto));
	memset(m_rttMacA, 0, sizeof(m_rttMacA));
	memset(m_rttMacB, 0, sizeof(m_rttMacB));
}

SwAkeSessionBase::~SwAkeSessionBase()
{
	cleanupObjects();
	for (int i = 0; i < 21; ++i) {
		delete m_stateMasks[i];
		m_stateMasks[i] = NULL;
	}
	delete m_procInfo;
	m_procInfo = NULL;
	delete m_state;
	m_state = NULL;
	delete m_crypto;
	m_crypto = NULL;
	delete m_protocol;
	m_protocol = NULL;
}

void SwAkeSessionBase::cleanupObjects()
{
	cleanupCryptoObjects();
	delete m_cmdTimer;
	m_cmdTimer = NULL;
	delete[] m_buffer;
	m_buffer = NULL;
	delete m_protocol;
	m_protocol = NULL;
}

void SwAkeSessionBase::cleanupCryptoObjects()
{
	delete m_localSrm;
	m_localSrm = NULL;
	delete m_peerSrm;
	m_peerSrm = NULL;
	delete m_localCert;
	m_localCert = NULL;
	delete m_peerCert;
	m_peerCert = NULL;
}

void SwAkeSessionBase::cancelSession()
{
	m_active = 0;
	if (m_channel != NULL)
		m_channel->cancel();
	if (m_cmdTimer != NULL)
		m_cmdTimer->stopTimer();
}

void SwAkeSessionBase::stopChannel()
{
	m_active = 0;
	if (m_channel != NULL)
		m_channel->cancel();
}

int SwAkeSessionBase::initSession()
{
	cleanupObjects();
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
		return 1;
	m_localCert = new (std::nothrow) SwCert();
	m_localSrm = new (std::nothrow) SwSrm();
	if (m_localCert == NULL || m_localSrm == NULL)
		return 2;
	int err = dev->getDeviceCert(m_localCert);
	if (err != 0)
		return err;
	err = dev->getSrm(m_localSrm);
	if (err != 0)
		return err;
	if (m_channel != NULL)
		m_channel->getPeerAddress(m_peerAddr);
	m_cmdTimer = new (std::nothrow) SwAkeCmdTimerThread(NULL);
	if (m_cmdTimer == NULL)
		return 2;
	m_protocol = new (std::nothrow) SwAkeProtocol(m_sessionId, this, 0, 0, 0, 0);
	if (m_protocol == NULL)
		return 2;
	int protocolErr = m_protocol->process();
	if (protocolErr != 0)
		return protocolErr;
	return 0;
}

extern "C" int swTrackerMaskPredCopy09(void *self);
extern "C" int swTrackerMaskPredCopy10(void *self);
extern "C" int swTrackerMaskPredCopy11(void *self);
extern "C" int swAkeMaskPredAuth(void *self);
extern "C" int swAkeMaskPredSrm(void *self);
extern "C" int swAkeMaskPredMove(void *self);

int SwAkeSessionBase::notifyState(int error)
{
	if (m_state == NULL)
		return 0;
	int result = swTrackerMaskPredCopy09(m_state);
	if (result != 0)
		return result;
	result = swTrackerMaskPredCopy10(m_state);
	if (result != 0)
		return result;
	result = swTrackerMaskPredCopy11(m_state);
	if (result != 0)
		return result;
	if (swAkeMaskPredAuth(m_state) != 0) {
		onKeyCommitted(error, 1);
		return 0;
	}
	if (swAkeMaskPredSrm(m_state) != 0) {
		onAuthError(error, 1);
		return 0;
	}
	if (swAkeMaskPredMove(m_state) != 0) {
		onSrmError(error, 1);
		return 0;
	}
	return 0;
}

int SwAkeProtocol::run(void *arg)
{
	if (m_session == NULL)
		return 1;
	return m_session->handleReceivedPacket(static_cast<SwAkePacket *>(arg));
}

int SwAkeProtocol::onTimeout(int error)
{
	return m_session->notifyState(error);
}

int SwAkeSessionBase::checkPeerTtl()
{
	if (m_channel == NULL)
		return 1023;
	int ttl = m_channel->getPeerTtl();
	if (ttl <= 0 || ttl > 3)
		return 1023;
	return 0;
}

int SwAkeSessionBase::computeRttMacPair(uint8_t outMac10[10], uint8_t mode)
{
	if (outMac10 == NULL)
		return 5;
	if (m_rttN > 0x03FFu)
		return 1;
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
		return 1;
	uint8_t mac20[20];
	memset(mac20, 0, sizeof(mac20));
	uint8_t sid = (uint8_t)(m_isMove ? m_moveSessionId : m_sessionId);
	int err = dev->computeRttMac(mac20, sid, (uint8_t)m_keyType,
				     (uint16_t)(m_rttN + 1u), mode);
	if (err == 0) {
		memcpy(m_rttMacA, mac20, 10);
		memcpy(m_rttMacB, mac20 + 10, 10);
		memcpy(outMac10, mac20, 10);
	}
	return err;
}

extern "C" int swSessionReleaseObjectCopy(void *self, void **slot);

/* release the five session object slots at +0x18..+0x28, highest first */
struct SwSessionReleaseView {
	unsigned char gap18[0x18];
	void *slotOne;
	void *slotTwo;
	void *slotThree;
	void *slotFour;
	void *slotFive;
};

extern "C" int swSessionReleaseFieldsCopy(void *self)
{
	struct SwSessionReleaseView *view = (struct SwSessionReleaseView *)self;

	swSessionReleaseObjectCopy(self, &view->slotFive);
	swSessionReleaseObjectCopy(self, &view->slotFour);
	swSessionReleaseObjectCopy(self, &view->slotThree);
	swSessionReleaseObjectCopy(self, &view->slotTwo);
	return swSessionReleaseObjectCopy(self, &view->slotOne);
}

extern "C" int swSessionObjectResetCopy(void *self);

/* release the +0xA0 object under the +0x30 mutex */
struct SwSessionLockView {
	unsigned char gap30[0x30];
	SwMutex mutex;			/* +0x30 */
	unsigned char gap60[0x40];
	void *object;			/* +0xA0 */
};

extern "C" void swSessionLockedReleaseCopy(void *self)
{
	struct SwSessionLockView *view = (struct SwSessionLockView *)self;
	SwScopedLock lock;

	if (lock.lock(view->mutex) != 0 && view->object != NULL) {
		((void (*)(void *))(*(void ***)view->object)[1])(view->object);
		view->object = NULL;
	}
}

/* release the +0x98/+0x9C/+0x90 objects */
struct SwSessionObjectsView {
	unsigned char gap90[0x90];
	void *object90;			/* +0x90 */
	unsigned char gap94[4];
	void *object98;			/* +0x98 */
	void *object9c;			/* +0x9C */
};

extern "C" int swSessionReleaseObjectsCopy(void *self)
{
	struct SwSessionObjectsView *view = (struct SwSessionObjectsView *)self;
	int result;

	swSessionLockedReleaseCopy(self);
	if (view->object98 != NULL) {
		((void (*)(void *))(*(void ***)view->object98)[1])(
			view->object98);
		view->object98 = NULL;
	}
	if (view->object9c != NULL) {
		swSessionObjectResetCopy(self);
		if (view->object9c != NULL)
			((void (*)(void *))(*(void ***)view->object9c)[1])(
				view->object9c);
		view->object9c = NULL;
	}
	result = (int)(uintptr_t)view->object90;
	if (result != 0) {
		((void (*)(void *))(*(void ***)view->object90)[1])(
			view->object90);
		view->object90 = NULL;
		return 0;
	}
	return result;
}

/* reset the object at +0x9C through slots 10, 11 and 12 */
struct SwSessionResetView {
	unsigned char gap9c[0x9C];
	void *object;
};

extern "C" int swSessionObjectResetCopy(void *self)
{
	struct SwSessionResetView *view = (struct SwSessionResetView *)self;
	int result;

	if (view->object == NULL)
		return 4;
	((void (*)(void *))(*(void ***)view->object)[10])(view->object);
	result = ((int (*)(void *))(*(void ***)view->object)[11])(view->object);
	if (result == 0)
		return ((int (*)(void *))(*(void ***)view->object)[12])(
			view->object);
	return result;
}

/* full session object teardown: release objects, then the two mutexes */
static void *g_swSessionObjectVtable[12];

struct SwSessionDestroyView {
	void *vptr;
	unsigned char gap04[0x2C];
	SwMutex mutex30;		/* +0x30 */
	SwMutex mutex60;		/* +0x60 */
};

extern "C" void *swSessionObjectDestroyCopy(void *self)
{
	struct SwSessionDestroyView *view = (struct SwSessionDestroyView *)self;

	*(void **)self = g_swSessionObjectVtable;
	swSessionReleaseObjectsCopy(self);
	swSessionReleaseFieldsCopy(self);
	view->mutex60.~SwMutex();
	view->mutex30.~SwMutex();
	return self;
}

extern "C" void swSessionObjectDeleteCopy(void *self)
{
	swSessionObjectDestroyCopy(self);
	operator delete(self);
}

extern "C" void *swSessionObjectDestroyForwardCopy(void *self)
{
	return swSessionObjectDestroyCopy(self);
}

int SwAkeSessionBase::sendAckResponse(const SwAkePacket *req, uint8_t statusCode)
{
	if (m_channel == NULL || req == NULL)
		return 4;
	SwAkePacketData rsp(SW_AKE_PKT_AKE_STATUS_RSP, 7, req->frameType(), 0x09,
			req->subfunction(), req->akeLabel(), req->exchangeKeyByte(),
			0, req->exchKeyType(), req->subfnParam(),
			req->akeProcedure(), statusCode,
			req->versionHi(), req->versionLo());
	return m_channel->sendPacket(&rsp);
}

/* stream parameter block the session hands to the SdiDevice slot 7 */
struct SwAkeStreamParamsView {
	unsigned char gap[0xA0];
	unsigned char data[8];
};

int swAkeSessionConfigureStreamCopy(void *self)
{
	struct SwAkeStreamParamsView *view = (struct SwAkeStreamParamsView *)self;
	SdiDevice *device = NULL;

	if (SdiDevice::getInstance(&device) != 0 || device == NULL)
		return 1;
	return ((int (*)(SdiDevice *, void *, int))(*(void ***)device)[7])(
		device, view->data, 8);
}

extern "C" int swTrackerSetPhaseCopy(void *self, void *mask);
extern "C" int swLockGuardReleaseCopy(void *self);

/* one received AKE packet's info block: the two 8-byte tokens and the AKE info */
struct SwAkeInfoBlock {
	unsigned char random[8];	/* +0x00 */
	unsigned char exchangeKey[8];	/* +0x08 */
	unsigned char akeInfo[10];	/* +0x10 */
};

struct SwAkePacketSourceVtable {
	void *slots[15];
	int (*readInfo)(void *self, void **data, int *size);	/* +0x3C */
};

struct SwAkePacketSource {
	struct SwAkePacketSourceVtable *vtable;	/* +0x00 */
};

struct SwAkeSessionProcessView {
	void *vptr;			/* +0x00 */
	unsigned int akeLabel;		/* +0x04 */
	unsigned char gap08[0x18];
	void *phaseOk;			/* +0x20 */
	void *phaseFail;		/* +0x24 */
	unsigned char gap28[0x70];
	void *tracker;			/* +0x98 */
};

extern "C" int swSessionClearAndNotifyCopy(void *self, int error);
extern "C" int swSessionStateClearForwardCopy(void *self);
extern "C" int swSessionPhaseBeginCopy(void *self);

extern "C" void swSessionProcessPacketCopy(void *selfPtr, void *sourcePtr)
{
	struct SwAkeSessionProcessView *self =
		(struct SwAkeSessionProcessView *)selfPtr;
	struct SwAkePacketSource *source = (struct SwAkePacketSource *)sourcePtr;
	struct SwAkeInfoBlock *info;
	SdiDevice *device = NULL;
	void *data = NULL;
	int size = 0;
	int result;
	unsigned char random[8];
	unsigned char exchangeKey[8];
	unsigned char akeInfo[0xA];
	unsigned char verified;

	if (self->tracker == NULL || self->phaseFail == NULL) {
		swSessionClearAndNotifyCopy(self, 1);
		return;
	}
	result = source->vtable->readInfo(source, &data, &size);
	if (result == 0) {
		memset(random, 0, 8);
		memset(exchangeKey, 0, 8);
		memset(akeInfo, 0, 0xA);
		verified = 0;
		if (data != NULL) {
			info = (struct SwAkeInfoBlock *)data;
			memcpy(random, info->random, 8);
			memcpy(exchangeKey, info->exchangeKey, 8);
			memcpy(akeInfo, info->akeInfo, 0xA);
			SdiDevice::getInstance(&device);
			if (device != NULL) {
				result = ((int (*)(SdiDevice *, unsigned char *, unsigned int, void *, void *, void *))(*(void ***)device)[35])(
					device, &verified, self->akeLabel,
					random, exchangeKey, akeInfo);
			} else {
				result = 1;
			}
		} else {
			result = 1;
		}
		if (result == 0) {
			if (verified != 0) {
				swTrackerSetPhaseCopy(self->tracker, self->phaseOk);
				swSessionStateClearForwardCopy(self);
			} else {
				result = swSessionPhaseBeginCopy(self);
			}
		}
	}
	if (result != 0) {
		swTrackerSetPhaseCopy(self->tracker, self->phaseFail);
		swSessionClearAndNotifyCopy(self, result);
	}
}

/* the variant info block carries a trailing version byte after the AKE info */
struct SwAkeInfoBlockVariant {
	unsigned char random[8];	/* +0x00 */
	unsigned char exchangeKey[8];	/* +0x08 */
	unsigned char akeInfo[10];	/* +0x10 */
	unsigned char version;		/* +0x1A */
};

extern "C" void swSessionProcessPacketVariantCopy(void *selfPtr,
						 void *sourcePtr)
{
	struct SwAkeSessionProcessView *self =
		(struct SwAkeSessionProcessView *)selfPtr;
	struct SwAkePacketSource *source = (struct SwAkePacketSource *)sourcePtr;
	struct SwAkeInfoBlockVariant *info;
	SdiDevice *device = NULL;
	void *data = NULL;
	int size = 0;
	int result;
	unsigned char random[8];
	unsigned char exchangeKey[8];
	unsigned char akeInfo[0xA];
	unsigned char verified;
	unsigned char version;

	if (self->tracker == NULL || self->phaseFail == NULL) {
		swSessionClearAndNotifyCopy(self, 1);
		return;
	}
	result = source->vtable->readInfo(source, &data, &size);
	if (result == 0) {
		memset(random, 0, 8);
		memset(exchangeKey, 0, 8);
		memset(akeInfo, 0, 0xA);
		verified = 0;
		if (data != NULL) {
			info = (struct SwAkeInfoBlockVariant *)data;
			memcpy(random, info->random, 8);
			memcpy(exchangeKey, info->exchangeKey, 8);
			memcpy(akeInfo, info->akeInfo, 0xA);
			version = info->version;
			(void)version;
			SdiDevice::getInstance(&device);
			if (device != NULL) {
				result = ((int (*)(SdiDevice *, unsigned char *, unsigned int, void *, void *, void *))(*(void ***)device)[35])(
					device, &verified, self->akeLabel,
					random, exchangeKey, akeInfo);
			} else {
				result = 1;
			}
		} else {
			result = 1;
		}
		if (result == 0) {
			if (verified != 0) {
				swTrackerSetPhaseCopy(self->tracker, self->phaseOk);
				swSessionStateClearForwardCopy(self);
			} else {
				result = swSessionPhaseBeginCopy(self);
			}
		}
	}
	if (result != 0) {
		swTrackerSetPhaseCopy(self->tracker, self->phaseFail);
		swSessionClearAndNotifyCopy(self, result);
	}
}

extern "C" int swSessionProcessPacketVariantAndReleaseCopy(void *self,
							   void *source)
{
	swSessionProcessPacketVariantCopy(self, source);
	if (source != NULL)
		return ((int (*)(void *))(*(void ***)source)[2])(source);
	return (int)(uintptr_t)source;
}

extern "C" int swSessionProcessPacketAndReleaseCopy(void *self, void *source)
{
	swSessionProcessPacketCopy(self, source);
	if (source != NULL)
		return ((int (*)(void *))(*(void ***)source)[2])(source);
	return (int)(uintptr_t)source;
}


/* reset the phase tracker, destroy the state object and release the lock */
struct SwAkeSessionResetView {
	void *vptr;			/* +0x00 */
	unsigned char gap4[0x28];
	void *state;			/* +0x2C */
	unsigned char gap30[0x90];
	void *phase;			/* +0xC0 */
	unsigned char gapc4[8];
	void *lock;			/* +0xCC */
};

__attribute__((always_inline)) static int swAkeSessionResetView(void *self, unsigned int phaseOffset)
{
	struct SwAkeSessionResetView *view = (struct SwAkeSessionResetView *)self;
	int result = (int)(uintptr_t)view->state;

	if (result != 0) {
		void *phase = (void *)((uintptr_t)view + phaseOffset);

		result = (int)(uintptr_t)phase;
		if (result != 0) {
			swTrackerSetPhaseCopy(view->state, phase);
			((void (*)(void *))(*(void ***)self)[0])(self);
			return swLockGuardReleaseCopy(view->lock);
		}
	}
	return result;
}

extern "C" int swAkeSessionResetAndStopCopy(void *self)
{
	return swAkeSessionResetView(self, 0xC0);
}

extern "C" int swAkeSessionResetAndStopAltCopy(void *self)
{
	return swAkeSessionResetView(self, 0xCC);
}

int SwAkeSessionBase::sendSrmPacket(const void *srmData, uint32_t srmLen)
{
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		SW_AKE_PKT_SRM_CMD, (uint16_t)(8u + srmLen), 0x01, 0x00,
		SW_AKE_SUBFN_SRM, m_procInfo->akeLabel(), 0xFF, 0xFF, 0x0F, 0x0F,
		m_procInfo->akeProcedure(), 0x0F, 0, 1);
	if (pkt == NULL)
		return 2;
	if (srmData != NULL && srmLen != 0)
		pkt->setPayload(srmData, srmLen);
	int err = sendPacket(pkt);
	delete pkt;
	return err != 0 ? 1512 : 0;
}

int SwAkeSessionBase::handleSrmCommand(SwAkePacket *pkt)
{
	if (pkt == NULL) {
		onSrmError(1, 1);
		return 1;
	}
	int err = sendAckResponse(pkt, 0x0F);
	if (err != 0) {
		onSrmError(err, 1);
		return err;
	}
	err = m_peerSrm->setRaw(pkt->body(), pkt->bodySize(), m_peerCert);
	if (err == 0 && m_peerSrm->version() >= m_peerSrmVersion) {
		SdiDevice *dev = NULL;
		if (SdiDevice::getInstance(&dev) == 0 && dev != NULL) {
			err = dev->setSrm(m_peerSrm);
			if (err == 1015)
				err = 0;
		} else {
			err = 1;
		}
	}
	if (err != 0) {
		onSrmError(err, 1);
		return err;
	}
	m_state->transition(SW_AKE_PHASE_DONE, 0);
	onAuthComplete();
	stopChannel();
	return 0;
}

int SwAkeSessionBase::handleSrmResponse(SwAkePacket *pkt)
{
	if (pkt == NULL) {
		onSrmError(1, 1);
		return 1;
	}
	m_state->transition(SW_AKE_PHASE_DONE, 0);
	onAuthComplete();
	stopChannel();
	return 0;
}

int SwAkeSessionBase::handleStatusCommand(SwAkePacket *pkt)
{
	if (pkt == NULL)
		return 1;
	return sendAckResponse(pkt, 0x0F);
}

void SwAkeSessionBase::onAuthComplete() {}

void SwAkeSessionBase::onAuthError(int err, uint8_t sendStatus)
{
	(void)sendStatus;
	m_lastError = err;
	m_state->transition(SW_AKE_PHASE_ERROR, 0);
	stopChannel();
}

void SwAkeSessionBase::onSrmError(int err, uint8_t sendStatus)
{
	(void)sendStatus;
	m_lastError = err;
	m_state->transition(SW_AKE_PHASE_ERROR, 0);
	stopChannel();
}

void SwAkeSessionBase::onMoveError(int err, uint8_t sendStatus)
{
	(void)sendStatus;
	m_lastError = err;
	m_state->transition(SW_AKE_PHASE_ERROR, 0);
	stopChannel();
}

int SwAkeSessionBase::handleReceivedPacket(SwAkePacket *pkt)
{
	if (pkt == NULL)
		return 1;
	if (pkt->isStatusCommand())
		return handleStatusCommand(pkt);
	return 1;
}

void SwAkeSessionBase::onAkeTimeout(int errorCode)
{
	if (m_state->isDone() || m_state->isError())
		return;
	if (m_state->isInAuth())
		onAuthError(errorCode, 1);
	else if (m_state->isInSrm())
		onSrmError(errorCode, 1);
	else if (m_state->isInMove())
		onMoveError(errorCode, 1);
}

/* Sony state-tracker primitives: phase at +4, allowed mask at +8 */
struct SwTrackerMaskView {
	unsigned int phase;
	unsigned int pad;
	unsigned long long mask;
};

extern "C" int swTrackerMaskEqualsCopy(void *self, unsigned long long mask)
{
	return ((struct SwTrackerMaskView *)self)->mask == mask;
}

struct SwTrackerMaskPtrView {
	void *vptr;
	void *mask;
};

extern "C" uint32_t g_swDescriptorTable[170];
extern "C" uint32_t swDescriptorTableInit(void);

static inline __attribute__((always_inline)) uint64_t swDescriptorMask(uint32_t index)
{
	return *reinterpret_cast<const uint64_t *>(&g_swDescriptorTable[index]);
}


extern "C" int swAkeMaskPredAuth(void *self)
{
	struct SwTrackerMaskPtrView *view = (struct SwTrackerMaskPtrView *)self;
	if (view->mask == NULL)
		return 0;
	return swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(10))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(20))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(22))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(24))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(26))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(28))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(30))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(32))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(34))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(36))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(38))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(40))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(42))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(44))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(46))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(48))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(50))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(52))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(54))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(56))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(58))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(16))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(18))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(78))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(80))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(100))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(102))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(104))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(106))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(108))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(110))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(112))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(114))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(116))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(118))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(120))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(122))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(124))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(126))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(128))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(130))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(132))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(134))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(136))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(138))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(140))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(142))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(96))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(98))
	       ;
}

extern "C" int swAkeMaskPredSrm(void *self)
{
	struct SwTrackerMaskPtrView *view = (struct SwTrackerMaskPtrView *)self;
	if (view->mask == NULL)
		return 0;
	return swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(60))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(62))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(64))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(66))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(72))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(74))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(144))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(146))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(148))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(150))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(156))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(158))
	       ;
}

extern "C" int swAkeMaskPredMove(void *self)
{
	struct SwTrackerMaskPtrView *view = (struct SwTrackerMaskPtrView *)self;
	if (view->mask == NULL)
		return 0;
	return swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(12))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(14))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(84))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(86))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(88))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(90))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(92))
	       || swTrackerMaskEqualsCopy(view->mask, swDescriptorMask(94))
	       ;
}


extern "C" int swTrackerSetPhaseCopy(void *self, void *mask)
{
	((struct SwTrackerMaskPtrView *)self)->mask = mask;
	return (int)mask;
}


struct SwTrackerHolderView {
	unsigned char gap[4];
	void *tracker;
};


extern "C" int swTrackerMaskPredCopy01(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(164)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy02(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(166)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy03(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(168)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy04(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(92)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy05(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(84)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy06(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(90)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy07(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(88)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy08(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(94)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy09(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(8)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(70)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy10(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(68)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(152)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy11(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(76)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(160)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy12(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(84)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(86)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(88)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy13(void *self)
{
	struct SwTrackerHolderView *view = (struct SwTrackerHolderView *)self;
	unsigned char result = 0;

	if (view->tracker != NULL) {
		if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(90)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(92)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(view->tracker, swDescriptorMask(94)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}
