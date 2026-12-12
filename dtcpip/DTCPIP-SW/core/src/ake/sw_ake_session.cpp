/*
 * DTCPIP-SW AKE configuration, state tracking, session table, and base session.
 */

#include "../engine/sw_engine.h"
#include "sw_ake_transport.h"

#include <string.h>
#include <new>

/* ---- SwActiveThreadBase ---- */

SwActiveThreadBase::SwActiveThreadBase(SwAkeSessionBase *session, int threadType)
	: SwThread(threadType), m_active(1), m_state(1), m_session(session)
{
}

uint32_t SwActiveThreadBase::startWindow(uint32_t *start, uint32_t *end,
					 const uint32_t *duration,
					 const uint32_t *margin)
{
	*start = swGetTickMs();
	*end = *start + *duration + *margin;
	return *end;
}

bool SwActiveThreadBase::isOutsideWindow(const uint32_t *start,
					 const uint32_t *end)
{
	bool outside = false;
	uint32_t now = swGetTickMs();

	if (*end >= *start) {
		if (*start > now || now >= *end)
			return true;
	} else if (now >= *end) {
		return *start > now;
	}
	return outside;
}

SwActiveThreadBase::~SwActiveThreadBase()
{
	if (m_active)
		deactivate();
	join();
}

int SwActiveThreadBase::init()
{
	int err = 0;

	return err;
}

void SwActiveThreadBase::deactivate()
{
	m_active = 0;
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

uint8_t SwAkeConfig::akeProcedure() const
{
	return m_akeProcedure;
}

uint8_t SwAkeConfig::exchangeKeyType() const
{
	return m_exchKeyType;
}

uint8_t SwAkeConfig::versionFlag() const
{
	return m_versionFlag;
}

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

uint8_t SwAkeProcedureInfo::akeLabel() const
{
	return m_akeLabel;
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

SwAkeStateTracker::SwAkeStateTracker(SwAkeStateMask *stateMask)
	: m_stateMask(stateMask)
{
}

SwAkeStateTracker::~SwAkeStateTracker()
{
}

void SwAkeStateTracker::setStateMask(SwAkeStateMask *stateMask)
{
	m_stateMask = stateMask;
}

/* dead debug dump: render the 64-bit mask as two 32-bit "1"/"0" strings with
 * a space every 8 bits (0x81026760) */
extern "C" void swAkeStateMaskDebugDump(SwAkeStateMask *mask, void *unused)
{
	(void)unused;
	SwString high;
	SwString low;
	uint64_t bit = 0x8000000000000000ull;
	unsigned char i;

	for (i = 0; i < 0x20; i++) {
		high.append((bit & mask->rawMask()) != 0 ? "1" : "0");
		if (i + 1 == 8 * ((i + 1) >> 3))
			high.append(" ");
		bit >>= 1;
	}
	for (i = 0; i < 0x20; i++) {
		low.append((bit & mask->rawMask()) != 0 ? "1" : "0");
		if (i + 1 == 8 * ((i + 1) >> 3))
			low.append(" ");
		bit >>= 1;
	}
}

SwAkeStateMask::SwAkeStateMask(uint64_t mask)
	: m_mask(mask)
{
}

SwAkeStateMask::~SwAkeStateMask()
{
}

uint64_t SwAkeStateMask::mask() const
{
	return m_mask;
}

bool SwAkeStateMask::operator==(const SwAkeStateMask &other) const
{
	return m_mask == other.mask();
}

bool SwAkeStateMask::operator==(uint64_t mask) const
{
	return m_mask == mask;
}


bool SwAkeStateTracker::allowsPacket(const SwAkePacket *packet) const
{
	bool expected = false;

	if (m_stateMask == NULL)
		expected = false;
	else if ((packet->typeMask() & m_stateMask->mask()) != 0)
		expected = true;
	else
		expected = false;
	return expected;
}

/* a command the current state expects; a challenge that asks for the
 * dependent capability is refused while the version flag is set */
bool SwAkeStateTracker::allowsCommand(const SwAkeCommand *command,
				      uint8_t versionFlag) const
{
	bool expected = false;

	if (m_stateMask == NULL) {
		expected = false;
	} else if ((command->typeMask() & m_stateMask->mask()) != 0) {
		if (command->dependentFlag()) {
			if (versionFlag)
				expected = false;
			else
				expected = true;
		} else {
			expected = true;
		}
	} else {
		expected = false;
	}
	return expected;
}

/* a REJECTED response is expected when the state waits for the accepted
 * response of the same subfunction */
bool SwAkeStateTracker::allowsRejected(const SwAkePacket *rejected) const
{
	bool expected = false;

	if (m_stateMask == NULL) {
		expected = false;
	} else {
		uint8_t subfunction = rejected->subfunction();
		uint64_t mask = SW_AKE_NO_PACKET;

		if (SwAkeChallengeRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_CHALLENGE_RSP;
		else if (SwAkeResponseRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_RESPONSE_RSP;
		else if (SwAkeExchangeKeyRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_EXCHANGE_KEY_RSP;
		else if (SwAkeSrmRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_SRM_RSP;
		else if (SwAkeCancelRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_AKE_CANCEL_RSP;
		else if (SwAkeContentKeyReqRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_CONTENT_KEY_REQ_RSP;
		else if (SwAkeStatusRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_STATUS_RSP;
		else if (SwAkeRttReadyRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_RTT_READY_RSP;
		else if (SwAkeRttSetupRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_RTT_SETUP_RSP;
		else if (SwAkeRttTestRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_RTT_TEST_RSP;
		else if (SwAkeRttVerifyRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_RTT_VERIFY_RSP;
		else if (SwAkeBgRttInitiateRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_BG_RTT_INITIATE_RSP;
		else if (SwAkeContKeyConfRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_CONT_KEY_CONF_RSP;
		else if (SwAkeResponse2Rsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_RESPONSE2_RSP;
		else if (SwAkeCapabilityReqRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_CAPABILITY_REQ_RSP;
		else if (SwAkeMvInitiateRspRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_MV_INITIATE_RSP_RSP;
		else if (SwAkeMvExchangeKeyRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_MV_EXCHANGE_KEY_RSP;
		else if (SwAkeMvContKeyConfRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_MV_CONT_KEY_CONF_RSP;
		else if (SwAkeMvCancelRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_MV_CANCEL_RSP;
		else if (SwAkeMvFinalizeRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_MV_FINALIZE_RSP;
		else if (SwAkeMvCompleteRsp::SUBFUNCTION == subfunction)
			mask = SW_AKE_MV_COMPLETE_RSP;
		else
			mask = SW_AKE_NO_PACKET;
		if ((mask & m_stateMask->mask()) != 0)
			expected = true;
		else
			expected = false;
	}
	return expected;
}

/* likewise for a NOT IMPLEMENTED control frame, read from its bytes */
bool SwAkeStateTracker::allowsControlFrame(const SwAkeFrameBase *frame) const
{
	bool expected = false;

	if (m_stateMask == NULL) {
		expected = false;
	} else {
		SwScopedArray<uint8_t> buffer(1035);
		uint32_t size = 0;
		int err = frame->serialize(buffer.get(), &size);

		if (err != 0) {
			expected = false;
		} else if (size < g_swAkeFrameHeaderSize + 2) {
			expected = false;
		} else {
			uint8_t subfunction = buffer.get()[5];
			uint64_t mask = SW_AKE_NO_PACKET;

			if (SwAkeChallengeRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_CHALLENGE_RSP;
			else if (SwAkeResponseRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_RESPONSE_RSP;
			else if (SwAkeExchangeKeyRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_EXCHANGE_KEY_RSP;
			else if (SwAkeSrmRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_SRM_RSP;
			else if (SwAkeCancelRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_AKE_CANCEL_RSP;
			else if (SwAkeContentKeyReqRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_CONTENT_KEY_REQ_RSP;
			else if (SwAkeStatusRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_STATUS_RSP;
			else if (SwAkeRttReadyRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_RTT_READY_RSP;
			else if (SwAkeRttSetupRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_RTT_SETUP_RSP;
			else if (SwAkeRttTestRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_RTT_TEST_RSP;
			else if (SwAkeRttVerifyRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_RTT_VERIFY_RSP;
			else if (SwAkeBgRttInitiateRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_BG_RTT_INITIATE_RSP;
			else if (SwAkeContKeyConfRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_CONT_KEY_CONF_RSP;
			else if (SwAkeResponse2Rsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_RESPONSE2_RSP;
			else if (SwAkeCapabilityReqRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_CAPABILITY_REQ_RSP;
			else if (SwAkeMvInitiateRspRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_MV_INITIATE_RSP_RSP;
			else if (SwAkeMvExchangeKeyRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_MV_EXCHANGE_KEY_RSP;
			else if (SwAkeMvContKeyConfRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_MV_CONT_KEY_CONF_RSP;
			else if (SwAkeMvCancelRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_MV_CANCEL_RSP;
			else if (SwAkeMvFinalizeRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_MV_FINALIZE_RSP;
			else if (SwAkeMvCompleteRsp::SUBFUNCTION == subfunction)
				mask = SW_AKE_MV_COMPLETE_RSP;
			else
				mask = SW_AKE_NO_PACKET;
			if ((mask & m_stateMask->mask()) != 0)
				expected = true;
			else
				expected = false;
		}
	}
	return expected;
}

bool SwAkeStateTracker::stateMaskBit0() const
{
	return m_stateMask != NULL && (m_stateMask->m_mask & 1) != 0;
}




/* ---- SwAkeSessionTable ---- */

int SwAkeSessionTable::removeSinkSession(const SwNetAddress &addr)
{
	int result = m_sinkSessions.remove(addr);

	for (int retries = 20; result == 10 && retries != 0; retries--) {
		swSleepMs(10);
		result = m_sinkSessions.remove(addr);
	}
	return result;
}

int SwAkeSessionTable::clearSinkSessions()
{
	return m_sinkSessions.clearSessions();
}

SwAkeSessionTable::SwAkeSessionTable()
	: m_sinkSessions(), m_moveSessions()
{
}

SwAkeSessionTable::~SwAkeSessionTable()
{
}

int SwAkeSessionTable::addSinkSession(const SwNetAddress &addr, const uint32_t &id,
				      uint8_t label)
{
	int result = m_sinkSessions.add(id, addr, label, NULL);

	if (result == 101)
		m_sinkSessions.setLabel(id, addr, label);
	return result;
}

int SwAkeSessionTable::addMoveSession(const SwNetAddress &addr, const uint32_t &id,
				      const uint8_t &label, const uint32_t &keyExpire,
				      uint8_t entryLabel)
{
	return m_moveSessions.add(id, addr, label, keyExpire, entryLabel, NULL);
}

SwAkeSessionList &SwAkeSessionTable::sinkList()
{
	return m_sinkSessions;
}

SwAkeMoveSessionList &SwAkeSessionTable::moveList()
{
	return m_moveSessions;
}

int SwAkeSessionTable::list(void *out)
{
	(void)out;
	SdiDevice *dev = SdiDevice::instance();
	if (dev == NULL)
		return 1;
	return dev->closeSession(255);
}

int SwAkeSessionTable::getMoveState(uint8_t *outState, const SwNetAddress &addr,
				    uint8_t label)
{
	*outState = 0;
	if (!addr.isValid())
		return 5;
	return m_moveSessions.getState(outState, addr, label);
}

int SwAkeSessionTable::deactivateMove(const SwNetAddress &addr, uint8_t label)
{
	if (!addr.isValid())
		return 5;
	return m_moveSessions.deactivate(addr, label);
}

int SwAkeSessionTable::getMoveSessionId(uint32_t *outId, const SwNetAddress &addr,
					uint8_t label, uint32_t filter)
{
	*outId = 0;
	if (!addr.isValid())
		return 5;
	return m_moveSessions.getId(outId, addr, label, filter);
}

extern "C" int swTrackerMaskPredCopy09(void *self);
extern "C" int swTrackerMaskPredCopy10(void *self);
extern "C" int swTrackerMaskPredCopy11(void *self);
extern "C" int swAkeMaskPredAuth(void *self);
extern "C" int swAkeMaskPredSrm(void *self);
extern "C" int swAkeMaskPredMove(void *self);
extern "C" int swLockGuardReleaseCopy(void *self);
extern "C" int swLockGuardReleaseForwardCopy(void *self);
extern "C" int swByte18GateCopy(void *self);

/* ---- SwAkeSessionBase ---- */

SwAkeSessionBase::SwAkeSessionBase(uint32_t sessionId, const SwAkeConfig &config,
				   SwAkeTcpChannel *channel, uint8_t isMoveAuth)
	: m_sessionId(sessionId), m_isMove(0), m_moveSessionId(0),
	  m_moveKeyLabel(0), m_moveLabel(0), m_moveLabelValid(0),
	  m_config(&config), m_channel(channel), m_isMoveAuth(isMoveAuth),
	  m_procInfo(NULL), m_sdiSessionId(0), m_sdiSessionOpen(0),
	  m_state(NULL), m_protocol(NULL), m_timeout(NULL), m_localSrm(NULL),
	  m_peerSrm(NULL), m_localCert(NULL), m_peerCert(NULL),
	  m_localNonce(NULL), m_privateKey(NULL), m_srmUpdateRequested(0),
	  m_challengeCmd(NULL), m_peerChallengeCmd(NULL), m_challengeRsp(NULL),
	  m_responseCmd(NULL), m_peerResponseCmd(NULL), m_responseRsp(NULL),
	  m_peerResponse2Cmd(NULL), m_srmCmd(NULL), m_peerSrmCmd(NULL),
	  m_srmRsp(NULL), m_stateMasks(), m_rttTrial(0xFFFF),
	  m_rttTestRsp(NULL), m_peerAddr(), m_localHost(), m_status(0),
	  m_pendingMoveLabel(0), m_pendingMoveLabelValid(0),
	  m_isMoveOperation(0)
{
	memset(m_rttMacA, 0, sizeof(m_rttMacA));
	memset(m_rttMacB, 0, sizeof(m_rttMacB));
}

void SwAkeSessionBase::createMask(SwAkeStateMask **slot, uint64_t value)
{
	if (slot != NULL) {
		if (*slot != NULL) {
			delete *slot;
			*slot = NULL;
		}
		*slot = new (std::nothrow) SwAkeStateMask(value);
	}
}

void SwAkeSessionBase::destroyMask(SwAkeStateMask **slot)
{
	if (slot != NULL && *slot != NULL) {
		delete *slot;
		*slot = NULL;
	}
}

void SwAkeSessionBase::cleanupStateMasks()
{
	destroyMask(&m_stateMasks[20]);
	destroyMask(&m_stateMasks[19]);
	destroyMask(&m_stateMasks[18]);
	destroyMask(&m_stateMasks[17]);
	destroyMask(&m_stateMasks[16]);
	destroyMask(&m_stateMasks[15]);
	destroyMask(&m_stateMasks[14]);
	destroyMask(&m_stateMasks[13]);
	destroyMask(&m_stateMasks[12]);
	destroyMask(&m_stateMasks[11]);
	destroyMask(&m_stateMasks[10]);
	destroyMask(&m_stateMasks[9]);
	destroyMask(&m_stateMasks[8]);
	destroyMask(&m_stateMasks[7]);
	destroyMask(&m_stateMasks[6]);
	destroyMask(&m_stateMasks[5]);
	destroyMask(&m_stateMasks[4]);
	destroyMask(&m_stateMasks[3]);
	destroyMask(&m_stateMasks[2]);
	destroyMask(&m_stateMasks[1]);
	destroyMask(&m_stateMasks[0]);
}

void SwAkeSessionBase::cleanupObjects()
{
	if (m_localNonce != NULL) {
		delete[] m_localNonce;
		m_localNonce = NULL;
	}
	if (m_privateKey != NULL) {
		delete[] m_privateKey;
		m_privateKey = NULL;
	}
	if (m_protocol != NULL) {
		delete m_protocol;
		m_protocol = NULL;
	}
	if (m_state != NULL) {
		delete m_state;
		m_state = NULL;
	}
	if (m_procInfo != NULL) {
		delete m_procInfo;
		m_procInfo = NULL;
	}
	if (m_peerCert != NULL) {
		delete m_peerCert;
		m_peerCert = NULL;
	}
	if (m_localCert != NULL) {
		delete m_localCert;
		m_localCert = NULL;
	}
	if (m_peerSrm != NULL) {
		delete m_peerSrm;
		m_peerSrm = NULL;
	}
	if (m_localSrm != NULL) {
		delete m_localSrm;
		m_localSrm = NULL;
	}
	if (m_timeout != NULL) {
		delete m_timeout;
		m_timeout = NULL;
	}
}

void SwAkeSessionBase::cleanupCryptoObjects()
{
	if (m_challengeCmd != NULL) {
		delete m_challengeCmd;
		m_challengeCmd = NULL;
	}
	if (m_peerChallengeCmd != NULL) {
		delete m_peerChallengeCmd;
		m_peerChallengeCmd = NULL;
	}
	if (m_challengeRsp != NULL) {
		delete m_challengeRsp;
		m_challengeRsp = NULL;
	}
	if (m_responseCmd != NULL) {
		delete m_responseCmd;
		m_responseCmd = NULL;
	}
	if (m_peerResponse2Cmd != NULL) {
		delete m_peerResponse2Cmd;
		m_peerResponse2Cmd = NULL;
	}
	if (m_peerResponseCmd != NULL) {
		delete m_peerResponseCmd;
		m_peerResponseCmd = NULL;
	}
	if (m_responseRsp != NULL) {
		delete m_responseRsp;
		m_responseRsp = NULL;
	}
	if (m_srmCmd != NULL) {
		delete m_srmCmd;
		m_srmCmd = NULL;
	}
	if (m_peerSrmCmd != NULL) {
		delete m_peerSrmCmd;
		m_peerSrmCmd = NULL;
	}
	if (m_srmRsp != NULL) {
		delete m_srmRsp;
		m_srmRsp = NULL;
	}
}

int SwAkeSessionBase::shutdownChannel()
{
	int err;

	m_channel->abort();
	err = m_channel->disconnectSocket();
	if (err == 0)
		err = m_channel->close();
	return err;
}

void SwAkeSessionBase::notifyError(int err)
{
	if (m_state != NULL && !swTrackerMaskPredCopy09(m_state) &&
	    !swTrackerMaskPredCopy10(m_state) &&
	    !swTrackerMaskPredCopy11(m_state)) {
		if (swAkeMaskPredAuth(m_state))
			onAuthError(err, 1);
		else if (swAkeMaskPredSrm(m_state))
			onSrmError(err, 1);
		else if (swAkeMaskPredMove(m_state))
			onMoveError(err, 1);
	}
}

void SwAkeSessionBase::resetAndStop()
{
	if (m_state != NULL && m_stateMasks[17] != NULL)
		m_state->setStateMask(m_stateMasks[17]);
	shutdownChannel();
	stopChannel();
}

void SwAkeSessionBase::reportStatus(int status)
{
}

void SwAkeSessionBase::handleSrmResponse(SwAkePacket *pkt)
{
	if (pkt == NULL) {
		onSrmError(1, 1);
		return;
	}
	if (m_srmRsp != NULL) {
		delete m_srmRsp;
		m_srmRsp = NULL;
	}
	m_srmRsp = pkt;
	resetAndStop();
}

/* a peer SRM accepted only when it is at least as new as the version the
 * peer reported in its RESPONSE (or RESPONSE2) command */
void SwAkeSessionBase::handleSrmCommand(SwAkePacket *pkt)
{
	uint8_t fromResponse;
	int err;

	if (pkt == NULL || m_timeout == NULL || m_protocol == NULL ||
	    m_peerSrm == NULL || m_peerCert == NULL || m_state == NULL ||
	    m_stateMasks[16] == NULL) {
		if (pkt != NULL)
			discardPacket(pkt);
		onSrmError(1, 1);
		return;
	}
	if (m_peerResponseCmd != NULL && m_peerResponse2Cmd == NULL) {
		fromResponse = 1;
	} else if (m_peerResponseCmd == NULL && m_peerResponse2Cmd != NULL) {
		fromResponse = 0;
	} else {
		discardPacket(pkt);
		onSrmError(1, 1);
		return;
	}
	m_timeout->onSrmReceived();
	m_state->setStateMask(m_stateMasks[16]);
	if (m_peerSrmCmd != NULL) {
		delete m_peerSrmCmd;
		m_peerSrmCmd = NULL;
	}
	m_peerSrmCmd = pkt;
	err = m_protocol->handlePacket(m_peerSrmCmd, m_config->versionFlag(), 0);
	if (err == 0) {
		const uint8_t *body = NULL;
		uint32_t size = 0;

		err = m_peerSrmCmd->getBody(&body, &size);
		if (err == 0) {
			err = m_peerSrm->setRaw(body, size, m_peerCert);
			if (err == 0) {
				uint16_t peerVersion = 0;

				if (fromResponse)
					err = static_cast<SwAkeResponseCmd *>(
						m_peerResponseCmd)->getSrmVersion(&peerVersion);
				else
					err = static_cast<SwAkeResponse2Cmd *>(
						m_peerResponse2Cmd)->getSrmVersion(&peerVersion);
				if (err == 0) {
					if (m_peerSrm->version() >= peerVersion) {
						SdiDevice *device = SdiDevice::instance();

						if (device != NULL)
							err = device->setSrm(m_peerSrm);
						else
							err = 1;
						if (err == 0) {
							notifySrmUpdated();
						} else if (err == 1015) {
							err = 0;
						} else {
							err = 1047;
						}
					} else {
						err = 1044;
					}
				}
			}
		}
	}
	if (err != 0)
		onSrmError(err, 1);
	else
		resetAndStop();
}

void SwAkeSessionBase::answerStatusCommand(SwAkePacket *pkt)
{
	int err = 0;
	uint8_t status;

	if (m_state == NULL || m_protocol == NULL) {
		notifyError(1);
		return;
	}
	status = SwAkeStatusRsp::STATUS_NONE;
	if (m_config->versionFlag())
		status = SwAkeStatusRsp::STATUS;
	else if (m_state->stateMaskBit0())
		status = SwAkeStatusRsp::STATUS_NONE;
	else
		status = SwAkeStatusRsp::STATUS;
	err = m_protocol->sendRttSetupResponse(pkt, status);
	if (err != 0)
		notifyError(err);
}

int SwAkeSessionBase::computeRttMacs(uint8_t role)
{
	int err;

	if (m_rttTrial <= 0x3FF) {
		uint8_t mac[20];
		SdiDevice *device;

		memset(mac, 0, sizeof(mac));
		device = SdiDevice::instance();
		if (device != NULL) {
			if (m_isMove)
				err = device->computeRttMac(mac, m_moveSessionId,
							    m_sdiSessionId,
							    m_rttTrial, role);
			else
				err = device->computeRttMac(mac, m_sessionId,
							    m_sdiSessionId,
							    m_rttTrial, role);
		} else {
			err = 1;
		}
		if (err != 0) {
			memset(m_rttMacA, 0, sizeof(m_rttMacA));
			memset(m_rttMacB, 0, sizeof(m_rttMacB));
		} else {
			memcpy(m_rttMacA, mac, sizeof(m_rttMacA));
			memcpy(m_rttMacB, &mac[10], sizeof(m_rttMacB));
		}
		return err;
	}
	return 1;
}

int SwAkeSessionBase::computeRttMac(uint8_t *outMac, uint8_t role)
{
	int err;

	if (outMac == NULL)
		return 5;
	if (m_rttTrial <= 0x3FF) {
		uint8_t mac[20];
		SdiDevice *device;

		memset(mac, 0, sizeof(mac));
		device = SdiDevice::instance();
		if (device != NULL) {
			if (m_isMove)
				err = device->computeRttMac(
					mac, m_moveSessionId, m_sdiSessionId,
					(uint16_t)(m_rttTrial + 1), role);
			else
				err = device->computeRttMac(
					mac, m_sessionId, m_sdiSessionId,
					(uint16_t)(m_rttTrial + 1), role);
		} else {
			err = 1;
		}
		if (err == 0)
			memcpy(outMac, mac, 10);
		return err;
	}
	return 1;
}

int SwAkeSessionBase::checkPeerTtl()
{
	uint8_t ttl = 0;
	int err = m_channel->getPeerTtl(&ttl);

	if (err != 0)
		err = 1023;
	else if (ttl > 3 || ttl == 0)
		err = 1023;
	return err;
}

void SwAkeSessionBase::setPendingMoveLabel(uint8_t label)
{
	if (!m_pendingMoveLabelValid) {
		m_pendingMoveLabel = label;
		m_pendingMoveLabelValid = 1;
	}
}

void SwAkeSessionBase::clearPendingMoveLabel()
{
	if (m_pendingMoveLabelValid)
		m_pendingMoveLabelValid = 0;
}

void SwAkeSessionBase::beginMove(uint32_t moveSessionId, uint8_t moveKeyLabel)
{
	if (!m_isMove) {
		m_isMove = 1;
		m_moveSessionId = moveSessionId;
		m_moveKeyLabel = moveKeyLabel;
	}
}

void SwAkeSessionBase::setMoveLabel(uint8_t label)
{
	if (m_isMove && !m_moveLabelValid) {
		m_moveLabel = label;
		m_moveLabelValid = 1;
	}
}

void SwAkeSessionBase::setMoveOperation()
{
	m_isMoveOperation = 1;
}

SwAkeSessionBase::~SwAkeSessionBase()
{
	cleanupObjects();
	if (m_rttTestRsp != NULL) {
		delete m_rttTestRsp;
		m_rttTestRsp = NULL;
	}
}

void SwAkeSessionBase::cancelSession()
{
	if (m_protocol != NULL)
		swLockGuardReleaseForwardCopy(m_protocol);
	if (m_timeout != NULL) {
		m_timeout->stop();
		m_timeout->join();
	}
}

void SwAkeSessionBase::dispatchError(int err, uint8_t keepChannel)
{
	if (m_state != NULL && !swTrackerMaskPredCopy09(m_state) &&
	    !swTrackerMaskPredCopy10(m_state) &&
	    !swTrackerMaskPredCopy11(m_state)) {
		if (swAkeMaskPredAuth(m_state))
			onAuthError(err, keepChannel);
		else if (swAkeMaskPredSrm(m_state))
			onSrmError(err, keepChannel);
		else if (swAkeMaskPredMove(m_state))
			onMoveError(err, keepChannel);
	}
}

void SwAkeSessionBase::notifyAuthTimeout(int err)
{
	onAuthError(err, 1);
}

void SwAkeSessionBase::notifySrmTimeout(int err)
{
	onSrmError(err, 1);
}

void SwAkeSessionBase::notifyState(int err)
{
	if (m_state != NULL && !swTrackerMaskPredCopy09(m_state) &&
	    !swTrackerMaskPredCopy10(m_state) &&
	    !swTrackerMaskPredCopy11(m_state)) {
		if (swAkeMaskPredAuth(m_state))
			onAuthError(err, 1);
		else if (swAkeMaskPredSrm(m_state))
			onSrmError(err, 1);
		else if (swAkeMaskPredMove(m_state))
			onMoveError(err, 1);
	}
}

void SwAkeSessionBase::handleStatusCommand(SwAkePacket *pkt)
{
	if (pkt->typeMask() == SW_AKE_STATUS_CMD) {
		answerStatusCommand(pkt);
		delete pkt;
	} else {
		discardPacket(pkt);
		notifyError(1);
	}
}

/* free a frame the session does not keep; unknown frames are also an
 * error */
void SwAkeSessionBase::discardPacket(SwAkeFrameBase *frame)
{
	if (frame->isAkeFrame()) {
		SwAkePacket *packet = static_cast<SwAkePacket *>(frame);
		uint64_t type = packet->typeMask();

		if (type == SW_AKE_CHALLENGE_CMD) {
			delete static_cast<SwAkeChallengeCmd *>(packet);
		} else if (type == SW_AKE_RESPONSE_CMD) {
			delete static_cast<SwAkeResponseCmd *>(packet);
		} else if (type == SW_AKE_EXCHANGE_KEY_CMD) {
			delete static_cast<SwAkeExchangeKeyCmd *>(packet);
		} else if (type == SW_AKE_SRM_CMD) {
			delete static_cast<SwAkeSrmCmd *>(packet);
		} else if (type == SW_AKE_AKE_CANCEL_CMD) {
			delete static_cast<SwAkeCancelCmd *>(packet);
		} else if (type == SW_AKE_CONTENT_KEY_REQ_CMD) {
			delete static_cast<SwAkeContentKeyReqCmd *>(packet);
		} else if (type == SW_AKE_STATUS_CMD) {
			delete static_cast<SwAkeStatusCmd *>(packet);
		} else if (type == SW_AKE_RTT_READY_CMD) {
			delete static_cast<SwAkeRttReadyCmd *>(packet);
		} else if (type == SW_AKE_RTT_SETUP_CMD) {
			delete static_cast<SwAkeRttSetupCmd *>(packet);
		} else if (type == SW_AKE_RTT_TEST_CMD) {
			delete static_cast<SwAkeRttTestCmd *>(packet);
		} else if (type == SW_AKE_RTT_VERIFY_CMD) {
			delete static_cast<SwAkeRttVerifyCmd *>(packet);
		} else if (type == SW_AKE_BG_RTT_INITIATE_CMD) {
			delete static_cast<SwAkeBgRttInitiateCmd *>(packet);
		} else if (type == SW_AKE_CONT_KEY_CONF_CMD) {
			delete static_cast<SwAkeContKeyConfCmd *>(packet);
		} else if (type == SW_AKE_RESPONSE2_CMD) {
			delete static_cast<SwAkeResponse2Cmd *>(packet);
		} else if (type == SW_AKE_CAPABILITY_REQ_CMD) {
			delete static_cast<SwAkeCapabilityReqCmd *>(packet);
		} else if (type == SW_AKE_MV_INITIATE_CMD) {
			delete static_cast<SwAkeMvInitiateCmd *>(packet);
		} else if (type == SW_AKE_MV_INITIATE_RSP_CMD) {
			delete static_cast<SwAkeMvInitiateRspCmd *>(packet);
		} else if (type == SW_AKE_MV_EXCHANGE_KEY_CMD) {
			delete static_cast<SwAkeMvExchangeKeyCmd *>(packet);
		} else if (type == SW_AKE_MV_CONT_KEY_CONF_CMD) {
			delete static_cast<SwAkeMvContKeyConfCmd *>(packet);
		} else if (type == SW_AKE_MV_CANCEL_CMD) {
			delete static_cast<SwAkeMvCancelCmd *>(packet);
		} else if (type == SW_AKE_MV_FINALIZE_CMD) {
			delete static_cast<SwAkeMvFinalizeCmd *>(packet);
		} else if (type == SW_AKE_MV_COMPLETE_CMD) {
			delete static_cast<SwAkeMvCompleteCmd *>(packet);
		} else if (type == SW_AKE_CHALLENGE_RSP) {
			delete static_cast<SwAkeChallengeRsp *>(packet);
		} else if (type == SW_AKE_RESPONSE_RSP) {
			delete static_cast<SwAkeResponseRsp *>(packet);
		} else if (type == SW_AKE_EXCHANGE_KEY_RSP) {
			delete static_cast<SwAkeExchangeKeyRsp *>(packet);
		} else if (type == SW_AKE_SRM_RSP) {
			delete static_cast<SwAkeSrmRsp *>(packet);
		} else if (type == SW_AKE_AKE_CANCEL_RSP) {
			delete static_cast<SwAkeCancelRsp *>(packet);
		} else if (type == SW_AKE_CONTENT_KEY_REQ_RSP) {
			delete static_cast<SwAkeContentKeyReqRsp *>(packet);
		} else if (type == SW_AKE_STATUS_RSP) {
			delete static_cast<SwAkeStatusRsp *>(packet);
		} else if (type == SW_AKE_REJECTED_RSP) {
			delete static_cast<SwAkeRejectedRsp *>(packet);
		} else if (type == SW_AKE_RTT_READY_RSP) {
			delete static_cast<SwAkeRttReadyRsp *>(packet);
		} else if (type == SW_AKE_RTT_SETUP_RSP) {
			delete static_cast<SwAkeRttSetupRsp *>(packet);
		} else if (type == SW_AKE_RTT_TEST_RSP) {
			delete static_cast<SwAkeRttTestRsp *>(packet);
		} else if (type == SW_AKE_RTT_VERIFY_RSP) {
			delete static_cast<SwAkeRttVerifyRsp *>(packet);
		} else if (type == SW_AKE_BG_RTT_INITIATE_RSP) {
			delete static_cast<SwAkeBgRttInitiateRsp *>(packet);
		} else if (type == SW_AKE_CONT_KEY_CONF_RSP) {
			delete static_cast<SwAkeContKeyConfRsp *>(packet);
		} else if (type == SW_AKE_RESPONSE2_RSP) {
			delete static_cast<SwAkeResponse2Rsp *>(packet);
		} else if (type == SW_AKE_CAPABILITY_REQ_RSP) {
			delete static_cast<SwAkeCapabilityReqRsp *>(packet);
		} else if (type == SW_AKE_MV_INITIATE_RSP_RSP) {
			delete static_cast<SwAkeMvInitiateRspRsp *>(packet);
		} else if (type == SW_AKE_MV_EXCHANGE_KEY_RSP) {
			delete static_cast<SwAkeMvExchangeKeyRsp *>(packet);
		} else if (type == SW_AKE_MV_CONT_KEY_CONF_RSP) {
			delete static_cast<SwAkeMvContKeyConfRsp *>(packet);
		} else if (type == SW_AKE_MV_CANCEL_RSP) {
			delete static_cast<SwAkeMvCancelRsp *>(packet);
		} else if (type == SW_AKE_MV_FINALIZE_RSP) {
			delete static_cast<SwAkeMvFinalizeRsp *>(packet);
		} else if (type == SW_AKE_MV_COMPLETE_RSP) {
			delete static_cast<SwAkeMvCompleteRsp *>(packet);
		} else {
			SwAkeFrameBase *unhandled = frame;

			if (unhandled != NULL) {
				delete unhandled;
				unhandled = NULL;
			}
			notifyError(1);
		}
	} else if (frame->isControlFrame()) {
		SwAkeControlFrame *control = static_cast<SwAkeControlFrame *>(frame);

		delete control;
	} else {
		SwAkeFrameBase *unhandled = frame;

		if (unhandled != NULL) {
			delete unhandled;
			unhandled = NULL;
		}
		notifyError(1);
	}
}

bool SwAkeSessionBase::isActive()
{
	bool active = false;

	if (m_protocol != NULL)
		return swByte18GateCopy(m_protocol);
	return active;
}

void SwAkeSessionBase::stopChannel()
{
	if (m_protocol != NULL)
		swLockGuardReleaseCopy(m_protocol);
}

uint8_t *SwAkeSessionBase::rttMacA()
{
	return m_rttMacA;
}

uint8_t *SwAkeSessionBase::rttMacB()
{
	return m_rttMacB;
}

int SwAkeSessionBase::createRttTestResponse(uint8_t akeProcedure,
					    uint8_t exchangeKey,
					    uint8_t akeLabel,
					    const uint8_t *mac)
{
	int err;

	if (mac == NULL)
		return 5;
	err = 0;
	if (m_rttTestRsp != NULL) {
		delete m_rttTestRsp;
		m_rttTestRsp = NULL;
	}
	m_rttTestRsp = new (std::nothrow) SwAkeRttTestRsp(akeProcedure,
							   exchangeKey,
							   akeLabel, mac);
	if (m_rttTestRsp == NULL)
		return 2;
	return err;
}

SwAkePacket *SwAkeSessionBase::rttTestResponse()
{
	return m_rttTestRsp;
}

bool SwAkeSessionBase::getPendingMoveLabel(uint8_t *outLabel)
{
	if (m_pendingMoveLabelValid)
		*outLabel = m_pendingMoveLabel;
	else
		*outLabel = 0;
	return m_pendingMoveLabelValid;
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
				SwAkeStateTracker(host->m_r0);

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
			device = SdiDevice::instance();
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
				self->m_tracker->setStateMask(self->m_r2);
				swSessionStateClearForwardCopy(self);
			} else {
				result = swSessionPhaseBeginCopy(self);
			}
		}
	}
	if (result != 0) {
		self->m_tracker->setStateMask(self->m_r3);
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
			device = SdiDevice::instance();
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
				self->m_tracker->setStateMask(self->m_r2);
				swSessionStateClearForwardCopy(self);
			} else {
				result = swSessionPhaseBeginCopy(self);
			}
		}
	}
	if (result != 0) {
		self->m_tracker->setStateMask(self->m_r3);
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



extern "C" uint32_t g_swDescriptorTable[170];
extern "C" uint32_t swDescriptorTableInit(void);

static inline __attribute__((always_inline)) uint64_t swDescriptorMask(uint32_t index)
{
	return *reinterpret_cast<const uint64_t *>(&g_swDescriptorTable[index]);
}

bool SwAkeStateTracker::isInAuth() const
{
	if (m_stateMask != NULL) {
		if (*m_stateMask == swDescriptorMask(24))
			return true;
		if (*m_stateMask == swDescriptorMask(26))
			return true;
		if (*m_stateMask == swDescriptorMask(28))
			return true;
		if (*m_stateMask == swDescriptorMask(30))
			return true;
		if (*m_stateMask == swDescriptorMask(32))
			return true;
		if (*m_stateMask == swDescriptorMask(34))
			return true;
		if (*m_stateMask == swDescriptorMask(36))
			return true;
		if (*m_stateMask == swDescriptorMask(38))
			return true;
		if (*m_stateMask == swDescriptorMask(40))
			return true;
		if (*m_stateMask == swDescriptorMask(42))
			return true;
		if (*m_stateMask == swDescriptorMask(44))
			return true;
		if (*m_stateMask == swDescriptorMask(46))
			return true;
		if (*m_stateMask == swDescriptorMask(48))
			return true;
		if (*m_stateMask == swDescriptorMask(50))
			return true;
		if (*m_stateMask == swDescriptorMask(52))
			return true;
		if (*m_stateMask == swDescriptorMask(54))
			return true;
		if (*m_stateMask == swDescriptorMask(56))
			return true;
		if (*m_stateMask == swDescriptorMask(58))
			return true;
		if (*m_stateMask == swDescriptorMask(16))
			return true;
		if (*m_stateMask == swDescriptorMask(18))
			return true;
	}
	return false;
}

bool SwAkeStateTracker::isInSrm() const
{
	if (m_stateMask != NULL) {
		if (*m_stateMask == swDescriptorMask(102))
			return true;
		if (*m_stateMask == swDescriptorMask(104))
			return true;
		if (*m_stateMask == swDescriptorMask(106))
			return true;
		if (*m_stateMask == swDescriptorMask(108))
			return true;
		if (*m_stateMask == swDescriptorMask(110))
			return true;
		if (*m_stateMask == swDescriptorMask(112))
			return true;
		if (*m_stateMask == swDescriptorMask(114))
			return true;
		if (*m_stateMask == swDescriptorMask(116))
			return true;
		if (*m_stateMask == swDescriptorMask(118))
			return true;
		if (*m_stateMask == swDescriptorMask(120))
			return true;
		if (*m_stateMask == swDescriptorMask(122))
			return true;
		if (*m_stateMask == swDescriptorMask(124))
			return true;
		if (*m_stateMask == swDescriptorMask(126))
			return true;
		if (*m_stateMask == swDescriptorMask(128))
			return true;
		if (*m_stateMask == swDescriptorMask(130))
			return true;
		if (*m_stateMask == swDescriptorMask(132))
			return true;
		if (*m_stateMask == swDescriptorMask(134))
			return true;
		if (*m_stateMask == swDescriptorMask(136))
			return true;
		if (*m_stateMask == swDescriptorMask(138))
			return true;
		if (*m_stateMask == swDescriptorMask(140))
			return true;
	}
	return false;
}



extern "C" int swAkeMaskPredAuth(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;

	if (tracker->stateMask() == NULL)
		return 0;
	return (*tracker->stateMask() == swDescriptorMask(10))
	       || (*tracker->stateMask() == swDescriptorMask(20))
	       || (*tracker->stateMask() == swDescriptorMask(22))
	       || (*tracker->stateMask() == swDescriptorMask(24))
	       || (*tracker->stateMask() == swDescriptorMask(26))
	       || (*tracker->stateMask() == swDescriptorMask(28))
	       || (*tracker->stateMask() == swDescriptorMask(30))
	       || (*tracker->stateMask() == swDescriptorMask(32))
	       || (*tracker->stateMask() == swDescriptorMask(34))
	       || (*tracker->stateMask() == swDescriptorMask(36))
	       || (*tracker->stateMask() == swDescriptorMask(38))
	       || (*tracker->stateMask() == swDescriptorMask(40))
	       || (*tracker->stateMask() == swDescriptorMask(42))
	       || (*tracker->stateMask() == swDescriptorMask(44))
	       || (*tracker->stateMask() == swDescriptorMask(46))
	       || (*tracker->stateMask() == swDescriptorMask(48))
	       || (*tracker->stateMask() == swDescriptorMask(50))
	       || (*tracker->stateMask() == swDescriptorMask(52))
	       || (*tracker->stateMask() == swDescriptorMask(54))
	       || (*tracker->stateMask() == swDescriptorMask(56))
	       || (*tracker->stateMask() == swDescriptorMask(58))
	       || (*tracker->stateMask() == swDescriptorMask(16))
	       || (*tracker->stateMask() == swDescriptorMask(18))
	       || (*tracker->stateMask() == swDescriptorMask(78))
	       || (*tracker->stateMask() == swDescriptorMask(80))
	       || (*tracker->stateMask() == swDescriptorMask(100))
	       || (*tracker->stateMask() == swDescriptorMask(102))
	       || (*tracker->stateMask() == swDescriptorMask(104))
	       || (*tracker->stateMask() == swDescriptorMask(106))
	       || (*tracker->stateMask() == swDescriptorMask(108))
	       || (*tracker->stateMask() == swDescriptorMask(110))
	       || (*tracker->stateMask() == swDescriptorMask(112))
	       || (*tracker->stateMask() == swDescriptorMask(114))
	       || (*tracker->stateMask() == swDescriptorMask(116))
	       || (*tracker->stateMask() == swDescriptorMask(118))
	       || (*tracker->stateMask() == swDescriptorMask(120))
	       || (*tracker->stateMask() == swDescriptorMask(122))
	       || (*tracker->stateMask() == swDescriptorMask(124))
	       || (*tracker->stateMask() == swDescriptorMask(126))
	       || (*tracker->stateMask() == swDescriptorMask(128))
	       || (*tracker->stateMask() == swDescriptorMask(130))
	       || (*tracker->stateMask() == swDescriptorMask(132))
	       || (*tracker->stateMask() == swDescriptorMask(134))
	       || (*tracker->stateMask() == swDescriptorMask(136))
	       || (*tracker->stateMask() == swDescriptorMask(138))
	       || (*tracker->stateMask() == swDescriptorMask(140))
	       || (*tracker->stateMask() == swDescriptorMask(142))
	       || (*tracker->stateMask() == swDescriptorMask(96))
	       || (*tracker->stateMask() == swDescriptorMask(98))
	       ;
}

extern "C" int swAkeMaskPredSrm(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;

	if (tracker->stateMask() == NULL)
		return 0;
	return (*tracker->stateMask() == swDescriptorMask(60))
	       || (*tracker->stateMask() == swDescriptorMask(62))
	       || (*tracker->stateMask() == swDescriptorMask(64))
	       || (*tracker->stateMask() == swDescriptorMask(66))
	       || (*tracker->stateMask() == swDescriptorMask(72))
	       || (*tracker->stateMask() == swDescriptorMask(74))
	       || (*tracker->stateMask() == swDescriptorMask(144))
	       || (*tracker->stateMask() == swDescriptorMask(146))
	       || (*tracker->stateMask() == swDescriptorMask(148))
	       || (*tracker->stateMask() == swDescriptorMask(150))
	       || (*tracker->stateMask() == swDescriptorMask(156))
	       || (*tracker->stateMask() == swDescriptorMask(158))
	       ;
}

extern "C" int swAkeMaskPredMove(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;

	if (tracker->stateMask() == NULL)
		return 0;
	return (*tracker->stateMask() == swDescriptorMask(12))
	       || (*tracker->stateMask() == swDescriptorMask(14))
	       || (*tracker->stateMask() == swDescriptorMask(84))
	       || (*tracker->stateMask() == swDescriptorMask(86))
	       || (*tracker->stateMask() == swDescriptorMask(88))
	       || (*tracker->stateMask() == swDescriptorMask(90))
	       || (*tracker->stateMask() == swDescriptorMask(92))
	       || (*tracker->stateMask() == swDescriptorMask(94))
	       ;
}





extern "C" int swTrackerMaskPredCopy01(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() != NULL) {
		if ((*tracker->stateMask() == swDescriptorMask(164)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(166)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(168)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(92)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(84)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(90)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(88)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(94)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(8)) != 0)
			result = 1;
		else if ((*tracker->stateMask() == swDescriptorMask(70)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(68)) != 0)
			result = 1;
		else if ((*tracker->stateMask() == swDescriptorMask(152)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(76)) != 0)
			result = 1;
		else if ((*tracker->stateMask() == swDescriptorMask(160)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(84)) != 0)
			result = 1;
		else if ((*tracker->stateMask() == swDescriptorMask(86)) != 0)
			result = 1;
		else if ((*tracker->stateMask() == swDescriptorMask(88)) != 0)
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
		if ((*tracker->stateMask() == swDescriptorMask(90)) != 0)
			result = 1;
		else if ((*tracker->stateMask() == swDescriptorMask(92)) != 0)
			result = 1;
		else if ((*tracker->stateMask() == swDescriptorMask(94)) != 0)
			result = 1;
		else
			result = 0;
	} else {
		result = 0;
	}
	return result;
}

extern "C" int swTrackerMaskPredCopy14(void *self)
{
	SwAkeStateTracker *tracker = (SwAkeStateTracker *)self;
	unsigned char result = 0;

	if (tracker->stateMask() == NULL)
		result = 0;
	else if ((*tracker->stateMask() == swDescriptorMask(86)) != 0)
		result = 1;
	else
		result = 0;
	return result;
}
