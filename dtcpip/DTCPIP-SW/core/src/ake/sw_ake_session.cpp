/*
 * DTCPIP-SW AKE configuration, state tracking, session table, and base session.
 */

#include "../engine/sw_engine.h"
#include "sw_ake_transport.h"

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
	  m_versionFlag(versionFlag)
{
}

SwAkeConfig::SwAkeConfig(const SwAkeConfig &other)
	: SwAkeConfig(other.m_akeProcedure, other.m_exchKeyType,
		      other.m_versionFlag)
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

uint8_t SwAkeProcedureInfo::akeProcedure() const
{
	return m_akeProcedure;
}

uint8_t SwAkeProcedureInfo::exchangeKeyType() const
{
	return m_exchKeyType;
}

uint8_t SwAkeProcedureInfo::isMove() const
{
	return m_isMove;
}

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

/* dead debug dump: render the 64-bit mask as two 32-bit "1"/"0" strings with
 * a space every 8 bits (0x81026760) */
extern "C" void _ZN8SwStringD1Ev(void *self);

extern "C" void swAkeStateMaskDebugDump(SwAkeStateMask *mask, void *unused)
{
	(void)unused;
	SwString high;
	SwString low;
	uint64_t bit = 0x8000000000000000ull;
	unsigned char i;

	for (i = 0; i < 0x20; i++) {
		SwString::assignCStrCopy(
			&high, (bit & mask->rawMask()) != 0 ? "1" : "0");
		if (i + 1 == 8 * ((i + 1) >> 3))
			SwString::assignCStrCopy(&high, " ");
		bit >>= 1;
	}
	for (i = 0; i < 0x20; i++) {
		SwString::assignCStrCopy(
			&low, (bit & mask->rawMask()) != 0 ? "1" : "0");
		if (i + 1 == 8 * ((i + 1) >> 3))
			SwString::assignCStrCopy(&low, " ");
		bit >>= 1;
	}
	_ZN8SwStringD1Ev(&low);
	_ZN8SwStringD1Ev(&high);
}

uint64_t SwAkeStateMask::mask() const
{
	return m_mask;
}


bool SwAkeStateTracker::allowsTypeMaskForResponse(uint64_t typeMask,
						   const SwAkePacket *pkt,
						   uint8_t allow) const
{
	if (m_stateMask == NULL)
		return false;
	if ((typeMask & m_stateMask->mask()) == 0)
		return false;
	int flag = 0;

	/* type-mask 0x1 is the only per-type vtable whose slot-34
	 * getter is not a return-zero stub: it tests bit 0 of +0x25 */
	if (typeMask == 0x1ull)
		flag = (pkt->rawExchangeKey() & 1) != 0;
	return flag == 0 || allow == 0;
}

bool SwAkeStateTracker::allowsSerializedCtype(SwAkePacket *pkt) const
{
	if (m_stateMask == NULL)
		return false;
	uint8_t *wire = NULL;
	uint32_t len = 0;

	if (pkt->serialize(&wire, &len) != 0 || len < 6)
		return false;
	uint64_t bit;

	switch (wire[5]) {
	case 1: bit = 0x10000ull; break;
	case 2: bit = 0x20000ull; break;
	case 3: bit = 0x40000ull; break;
	case 4: bit = 0x80000ull; break;
	case 0xC0: bit = 0x100000ull; break;
	case 0x80: bit = 0x200000ull; break;
	case 0xFF: bit = 0x400000ull; break;
	case 0x91: bit = 0x2000000ull; break;
	case 0x11: bit = 0x4000000ull; break;
	case 0x12: bit = 0x8000000ull; break;
	case 0x92: bit = 0x10000000ull; break;
	case 0x90: bit = 0x20000000ull; break;
	case 0x13: bit = 0x40000000ull; break;
	case 5: bit = 0x8000ull; break;
	case 0x82: bit = 0x80000000ull; break;
	case 0xA0: bit = 0x4000000000ull; break;
	case 0x21: bit = 0x8000000000ull; break;
	case 0x24: bit = 0x10000000000ull; break;
	case 0x28: bit = 0x20000000000ull; break;
	case 0x22: bit = 0x40000000000ull; break;
	case 0x23: bit = 0x80000000000ull; break;
	default: bit = ~0ull; break;
	}
	return (bit & m_stateMask->mask()) != 0;
}

bool SwAkeStateTracker::allowsCtype(const SwAkePacket *pkt) const
{
	if (m_stateMask == NULL)
		return false;
	uint64_t bit;

	switch (pkt->rawCtype()) {
	case 1: bit = 0x10000ull; break;
	case 2: bit = 0x20000ull; break;
	case 3: bit = 0x40000ull; break;
	case 4: bit = 0x80000ull; break;
	case 0xC0: bit = 0x100000ull; break;
	case 0x80: bit = 0x200000ull; break;
	case 0xFF: bit = 0x400000ull; break;
	case 0x91: bit = 0x2000000ull; break;
	case 0x11: bit = 0x4000000ull; break;
	case 0x12: bit = 0x8000000ull; break;
	case 0x92: bit = 0x10000000ull; break;
	case 0x90: bit = 0x20000000ull; break;
	case 0x13: bit = 0x40000000ull; break;
	case 5: bit = 0x8000ull; break;
	case 0x82: bit = 0x80000000ull; break;
	case 0xA0: bit = 0x4000000000ull; break;
	case 0x21: bit = 0x8000000000ull; break;
	case 0x24: bit = 0x10000000000ull; break;
	case 0x28: bit = 0x20000000000ull; break;
	case 0x22: bit = 0x40000000000ull; break;
	case 0x23: bit = 0x80000000000ull; break;
	default: bit = ~0ull; break;
	}
	return (bit & m_stateMask->mask()) != 0;
}

bool SwAkeStateTracker::allowsTypeMask(uint64_t typeMask) const
{
	if (m_stateMask == NULL)
		return false;
	return (typeMask & m_stateMask->mask()) != 0;
}

bool SwAkeStateTracker::stateMaskBit0() const
{
	return m_stateMask != NULL && (m_stateMask->m_mask & 1) != 0;
}

void SwAkeStateTracker::transition(SwAkePhase nextPhase, uint64_t allowedMask)
{
	m_phase = nextPhase;
	m_mask.setMask(allowedMask);
	m_stateMask = &m_mask;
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
	  m_localCert(NULL), m_peerCert(NULL), m_buffer(NULL), m_ephemeralKey(NULL),
	  m_requestGeneration(0), m_crypto(NULL), m_thread(NULL), m_challengePacket(NULL),
	  m_responsePacket(NULL), m_responseCommandPacket(NULL), m_movePacket(NULL),
	  m_buildContext(NULL),
	  m_exchangeContext(NULL), m_sessionContext(NULL), m_moveContext(NULL),
	  m_rttN(0xFFFFu), m_rttGap(0), m_rttSetupPacket(NULL),
	  m_moveSubOp(0), m_tailByte1(0), m_tailByte2(0),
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

int SwAkeSessionBase::beginMove(uint32_t moveSessionId, uint8_t labelValid)
{
	uint8_t result = m_isMove;

	if (result == 0) {
		m_isMove = 1;
		m_moveSessionId = moveSessionId;
		m_moveLabelValid = labelValid;
		return labelValid;
	}
	return result;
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
	m_protocol = new (std::nothrow) SwAkeProtocol(m_sessionId, this, 0, 0, 0, (uint32_t)(uintptr_t)m_procInfo);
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

/* release the five mask slots at +0x18..+0x28, highest first */
extern "C" int swSessionReleaseFieldsCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;

	swSessionReleaseObjectCopy(self, reinterpret_cast<void **>(&host->m_r4));
	swSessionReleaseObjectCopy(self, reinterpret_cast<void **>(&host->m_r3));
	swSessionReleaseObjectCopy(self, reinterpret_cast<void **>(&host->m_r2));
	swSessionReleaseObjectCopy(self, reinterpret_cast<void **>(&host->m_r1));
	return swSessionReleaseObjectCopy(self,
					  reinterpret_cast<void **>(&host->m_r0));
}

extern "C" int swSessionObjectResetCopy(void *self);

/* release the +0xA0 protocol unit under the +0x30 mutex */
extern "C" void swSessionLockedReleaseCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	SwScopedLock lock;

	if (lock.lock(host->m_mutex1) != 0 && host->m_unit != NULL) {
		delete host->m_unit;
		host->m_unit = NULL;
	}
}

/* release the tracker, the channel and the condition */
extern "C" int swSessionReleaseObjectsCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	int result;

	swSessionLockedReleaseCopy(self);
	if (host->m_tracker != NULL) {
		delete host->m_tracker;
		host->m_tracker = NULL;
	}
	if (host->m_channel != NULL) {
		swSessionObjectResetCopy(self);
		if (host->m_channel != NULL) {
			delete host->m_channel;
			host->m_channel = NULL;
		}
	}
	result = (int)(uintptr_t)host->m_cond;
	if (result != 0) {
		delete host->m_cond;
		host->m_cond = NULL;
		return 0;
	}
	return result;
}

/* reset the channel at +0x9C through slots 10, 11 and 12 */
extern "C" int swSessionObjectResetCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	int result;

	if (host->m_channel == NULL)
		return 4;
	host->m_channel->abort();
	result = host->m_channel->disconnectSocket();
	if (result == 0)
		return host->m_channel->close();
	return result;
}

/* create the session object's five state masks (0x8101EDD6) */
extern "C" unsigned long long g_swMaskEfd0;
extern "C" unsigned long long g_swMaskEfd8;
extern "C" unsigned long long g_swMaskEfe0;
extern "C" unsigned long long g_swMaskEfe8;
extern "C" unsigned long long g_swMaskEe90;

extern "C" int swByteClearCopy01(void *self);
SwAkeStateMask *swAkeMaskCreateCopy(void *owner, SwAkeStateMask **slot,
				     uint64_t mask);

extern "C" int swAkeSessionMaskSetCreateCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;

	swAkeMaskCreateCopy(self, &host->m_r0, g_swMaskEfd0);
	swAkeMaskCreateCopy(self, &host->m_r1, g_swMaskEfd8);
	swAkeMaskCreateCopy(self, &host->m_r2, g_swMaskEfe0);
	swAkeMaskCreateCopy(self, &host->m_r3, g_swMaskEfe8);
	swAkeMaskCreateCopy(self, &host->m_r4, g_swMaskEe90);
	if (host->m_r0 == NULL || host->m_r1 == NULL || host->m_r2 == NULL ||
	    host->m_r3 == NULL || host->m_r4 == NULL)
		return 2;
	return 0;
}

/* re-initialize the session state: release, masks, condition, tracker
 * (0x8101FDFE) */
extern "C" int swSessionStateReinitCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	int result;

	swSessionReleaseObjectsCopy(self);
	swSessionReleaseFieldsCopy(self);
	result = swAkeSessionMaskSetCreateCopy(self);
	if (result == 0) {
		result = host->m_mutex2.createCondition(&host->m_cond);
		if (result == 0)
			result = (host->m_cond == NULL);
	}
	if (result == 0) {
		if (host->m_r0 != NULL) {
			if (host->m_tracker != NULL) {
				delete host->m_tracker;
				host->m_tracker = NULL;
			}
			SwAkeStateTracker *tracker = new (std::nothrow)
				SwAkeStateTracker(
					(SwAkePhase)(uintptr_t)host->m_r0);

			host->m_tracker = tracker;
			if (host->m_tracker == NULL)
				result = 2;
		} else {
			result = 1;
		}
	}
	if (result != 0) {
		swSessionReleaseObjectsCopy(self);
		swSessionReleaseFieldsCopy(self);
	}
	return result;
}

/* clear the session flag, notify the +0x9C object and signal the waiters
 * (0x810209A0) */
extern "C" void swSessionAbortBroadcastCopy(void *self)
{
	SwAkeProtocolHost *host = (SwAkeProtocolHost *)self;
	SwScopedLock lock;

	if (lock.lock(host->m_mutex1)) {
		swByteClearCopy01((void *)(uintptr_t)host->m_d);
		if (host->m_channel != NULL)
			host->m_channel->cancel();
		char locked = host->m_mutex2.lock();

		if (host->m_cond != NULL)
			host->m_cond->signal();
		if (locked != 0)
			host->m_mutex2.unlock();
	}
}

/* session object view for the channel slot at +0x9C (0x8101F6E2) */

/* replace the +0x9C channel and connect it (0x8101F6E2) */

/* the session's notification interface: its vtable slots 0/1 are the
 * destructors and slots 2..4 the three masked callbacks */
class SwAkeMaskedNotifier {
public:
	virtual void destroy() = 0;			/* slot 0 */
	virtual void deleteSelf() = 0;			/* slot 1 */
	virtual int notifyAuth(int value, uint8_t label) = 0;	/* slot 2 */
	virtual int notifySrm(int value, uint8_t label) = 0;	/* slot 3 */
	virtual int notifyMove(int value, uint8_t label) = 0;	/* slot 4 */
};

/* masked virtual dispatch on the +0x2C state tracker (0x810255FC) */
extern "C" int swAkeMaskDispatchCopy(void *self, int value, uint8_t label)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;
	SwAkeMaskedNotifier *notifier = (SwAkeMaskedNotifier *)self;
	int result;

	if (session->m_state == NULL)
		return 0;
	result = swTrackerMaskPredCopy09(session->m_state);
	if (result != 0)
		return result;
	result = swTrackerMaskPredCopy10(session->m_state);
	if (result != 0)
		return result;
	result = swTrackerMaskPredCopy11(session->m_state);
	if (result != 0)
		return result;
	if (swAkeMaskPredAuth(session->m_state) != 0)
		return notifier->notifyAuth(value, label);
	if (swAkeMaskPredSrm(session->m_state) != 0)
		return notifier->notifySrm(value, label);
	result = swAkeMaskPredMove(session->m_state);
	if (result != 0)
		return notifier->notifyMove(value, label);
	return result;
}

/* start the device stream: compute the 20-byte RTT MAC pair and store the two
 * 10-byte halves (0x81025246) */
extern "C" int swSessionStartDeviceStreamCopy(void *self, uint8_t gate)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;
	struct SwStreamKeyPair {
		unsigned char first[10];
		unsigned char second[10];
	} keys;
	SdiDevice *device = NULL;
	int result;

	if (session->m_rttN > 0x3FF)
		return 1;
	memset(&keys, 0, sizeof(keys));
	if (SdiDevice::getInstance(&device) != 0 || device == NULL)
		return 1;
	result = device->computeRttMac(
		keys.first,
		(uint8_t)(session->m_isMove ? session->m_moveSessionId
					    : session->m_sessionId),
		(uint8_t)session->m_keyType, session->m_rttN, gate);
	if (result != 0) {
		memset(session->m_rttMacA, 0, sizeof(session->m_rttMacA));
		memset(session->m_rttMacB, 0, sizeof(session->m_rttMacB));
	} else {
		memcpy(session->m_rttMacA, keys.first,
		       sizeof(session->m_rttMacA));
		memcpy(session->m_rttMacB, keys.second,
		       sizeof(session->m_rttMacB));
	}
	return result;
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

extern "C" int swTrackerSetPhaseCopy(void *self, SwAkeStateMask *mask);
extern "C" int swLockGuardReleaseCopy(void *self);

/* one received AKE packet's info block: the two 8-byte tokens and the AKE info */
struct SwAkeInfoBlock {
	unsigned char random[8];	/* +0x00 */
	unsigned char exchangeKey[8];	/* +0x08 */
	unsigned char akeInfo[10];	/* +0x10 */
};

struct SwAkePacketSourceVtable {
	void *dtor0;						/* +0x00 */
	void *dtor1;						/* +0x04 */
	int (*release)(void *self);				/* +0x08 */
	void *slots[12];					/* +0x0C..+0x38 */
	int (*readInfo)(void *self, void **data, int *size);	/* +0x3C */
};

struct SwAkePacketSource {
	struct SwAkePacketSourceVtable *vtable;	/* +0x00 */
};

extern "C" int swSessionClearAndNotifyCopy(void *self, int error);
extern "C" int swSessionStateClearForwardCopy(void *self);
extern "C" int swSessionPhaseBeginCopy(void *self);

extern "C" void swSessionProcessPacketCopy(void *selfPtr, void *sourcePtr)
{
	SwAkeProtocolHost *self = (SwAkeProtocolHost *)selfPtr;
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

	if (self->m_tracker == NULL || self->m_r3 == NULL) {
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
				result = device->verifyMoveMac(
					&verified, (uint8_t)self->m_a, random,
					exchangeKey, akeInfo);
			} else {
				result = 1;
			}
		} else {
			result = 1;
		}
		if (result == 0) {
			if (verified != 0) {
				swTrackerSetPhaseCopy(self->m_tracker,
						      self->m_r2);
				swSessionStateClearForwardCopy(self);
			} else {
				result = swSessionPhaseBeginCopy(self);
			}
		}
	}
	if (result != 0) {
		swTrackerSetPhaseCopy(self->m_tracker, self->m_r3);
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
	SwAkeProtocolHost *self = (SwAkeProtocolHost *)selfPtr;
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

	if (self->m_tracker == NULL || self->m_r3 == NULL) {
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
				result = device->verifyMoveMac(
					&verified, (uint8_t)self->m_a, random,
					exchangeKey, akeInfo);
			} else {
				result = 1;
			}
		} else {
			result = 1;
		}
		if (result == 0) {
			if (verified != 0) {
				swTrackerSetPhaseCopy(self->m_tracker,
						      self->m_r2);
				swSessionStateClearForwardCopy(self);
			} else {
				result = swSessionPhaseBeginCopy(self);
			}
		}
	}
	if (result != 0) {
		swTrackerSetPhaseCopy(self->m_tracker, self->m_r3);
		swSessionClearAndNotifyCopy(self, result);
	}
}

extern "C" int swSessionProcessPacketVariantAndReleaseCopy(void *self,
							   void *source)
{
	swSessionProcessPacketVariantCopy(self, source);
	if (source != NULL)
		return ((struct SwAkePacketSource *)source)->vtable->release(
			source);
	return (int)(uintptr_t)source;
}

extern "C" int swSessionProcessPacketAndReleaseCopy(void *self, void *source)
{
	swSessionProcessPacketCopy(self, source);
	if (source != NULL)
		return ((struct SwAkePacketSource *)source)->vtable->release(
			source);
	return (int)(uintptr_t)source;
}


/* reset the phase tracker, destroy the state object and release the lock */
__attribute__((always_inline)) static int swAkeSessionResetView(
	void *self, SwAkeStateMask **phaseSlot)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;
	int result = (int)(uintptr_t)session->m_state;

	if (result != 0) {
		result = (int)(uintptr_t)phaseSlot;
		if (result != 0) {
			swTrackerSetPhaseCopy(session->m_state,
					      (SwAkeStateMask *)phaseSlot);
			session->~SwAkeSessionBase();
			return swLockGuardReleaseCopy(
				(void *)session->m_stateMasks[20]);
		}
	}
	return result;
}

extern "C" int swAkeSessionResetAndStopCopy(void *self)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;

	return swAkeSessionResetView(self, &session->m_stateMasks[17]);
}

extern "C" int swAkeSessionResetAndStopAltCopy(void *self)
{
	SwAkeSessionBase *session = (SwAkeSessionBase *)self;

	return swAkeSessionResetView(self, &session->m_stateMasks[20]);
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
	if (err == 0 && m_peerSrm->version() >= peerSrmVersion()) {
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

/* Sony state-tracker primitives: the state mask at +4, its 64-bit value at +8 */
extern "C" int swTrackerMaskEqualsCopy(void *self, unsigned long long mask)
{
	return ((SwAkeStateMask *)self)->rawMask() == mask;
}

extern "C" uint32_t g_swDescriptorTable[170];
extern "C" uint32_t swDescriptorTableInit(void);

static inline __attribute__((always_inline)) uint64_t swDescriptorMask(uint32_t index)
{
	return *reinterpret_cast<const uint64_t *>(&g_swDescriptorTable[index]);
}

bool SwAkeStateTracker::isInAuth() const
{
	static const uint16_t indices[] = {
		24, 26, 28, 30, 32, 34, 36, 38, 40, 42,
		44, 46, 48, 50, 52, 54, 56, 58, 16, 18,
	};

	if (m_stateMask == NULL)
		return false;
	for (unsigned int i = 0; i < sizeof(indices) / sizeof(indices[0]); ++i) {
		if (swTrackerMaskEqualsCopy(m_stateMask,
					    swDescriptorMask(indices[i])) != 0)
			return true;
	}
	return false;
}

bool SwAkeStateTracker::isInSrm() const
{
	static const uint16_t indices[] = {
		102, 104, 106, 108, 110, 112, 114, 116, 118, 120,
		122, 124, 126, 128, 130, 132, 134, 136, 138, 140,
	};

	if (m_stateMask == NULL)
		return false;
	for (unsigned int i = 0; i < sizeof(indices) / sizeof(indices[0]); ++i) {
		if (swTrackerMaskEqualsCopy(m_stateMask,
					    swDescriptorMask(indices[i])) != 0)
			return true;
	}
	return false;
}



extern "C" int swAkeMaskPredAuth(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;

	if (tracker->stateMask() == NULL)
		return 0;
	return swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(10))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(20))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(22))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(24))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(26))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(28))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(30))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(32))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(34))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(36))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(38))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(40))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(42))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(44))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(46))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(48))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(50))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(52))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(54))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(56))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(58))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(16))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(18))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(78))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(80))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(100))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(102))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(104))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(106))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(108))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(110))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(112))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(114))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(116))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(118))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(120))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(122))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(124))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(126))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(128))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(130))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(132))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(134))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(136))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(138))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(140))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(142))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(96))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(98))
	       ;
}

extern "C" int swAkeMaskPredSrm(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;

	if (tracker->stateMask() == NULL)
		return 0;
	return swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(60))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(62))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(64))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(66))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(72))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(74))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(144))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(146))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(148))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(150))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(156))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(158))
	       ;
}

extern "C" int swAkeMaskPredMove(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;

	if (tracker->stateMask() == NULL)
		return 0;
	return swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(12))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(14))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(84))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(86))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(88))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(90))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(92))
	       || swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(94))
	       ;
}


extern "C" int swTrackerSetPhaseCopy(void *self, SwAkeStateMask *mask)
{
	((SwAkeStateTracker *)self)->setStateMask(mask);
	return (int)(uintptr_t)mask;
}



extern "C" int swTrackerMaskPredCopy01(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(164)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(166)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(168)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(92)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(84)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(90)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(88)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(94)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(8)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(70)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(68)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(152)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(76)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(160)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(84)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(86)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(88)) != 0)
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
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(90)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(92)) != 0)
			result = 1;
		else if (swTrackerMaskEqualsCopy(tracker->stateMask(), swDescriptorMask(94)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}
