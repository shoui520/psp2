/*
 * DTCPIP-SW sink AKE session state machine, sink authentication thread,
 * and periodic Content Key Confirmation (CKC) verification thread.
 */

#include "../engine/sw_engine.h"

#include <string.h>
#include <new>

extern "C" int swClearB0FieldsCopy(void *self);
extern "C" int swClearDcDdCopy(void *self);
extern "C" int swSinkClearMoveStateCopy(void *self);
extern "C" int swByteSet110Copy(void *self);

static SwAkeConfig s_swSinkDefaultConfig(4, 8, 1);

extern "C" uint32_t g_swDescriptorTable[170];
extern "C" uint32_t swDescriptorTableInit(void);

static inline __attribute__((always_inline)) uint64_t swDescriptorMask(uint32_t index)
{
	return *reinterpret_cast<const uint64_t *>(&g_swDescriptorTable[index]);
}

static const uint16_t s_swAkeMaskIndex[41] = {
	78, 100, 102, 104, 106, 108, 110, 112, 114, 120, 122, 124, 126,
	144, 146, 148, 150, 152, 156, 158, 160,
	116, 118, 128, 130, 132, 134, 136, 138, 140, 142,
	80, 96, 98, 84, 86, 88, 90, 92, 94, 154
};

SwAkeStateMask *swAkeMaskCreate(void *owner, SwAkeStateMask **slot,
			       uint64_t mask)
{
	(void)owner;
	if (slot == NULL)
		return reinterpret_cast<SwAkeStateMask *>(slot);
	if (*slot != NULL) {
		delete *slot;
		*slot = NULL;
	}
	SwAkeStateMask *created = new (std::nothrow) SwAkeStateMask(mask);
	*slot = created;
	return created;
}

/* second copy of the state-mask creator (0x8101ED70) */
SwAkeStateMask *swAkeMaskCreateCopy(void *owner, SwAkeStateMask **slot,
				    uint64_t mask)
{
	(void)owner;
	if (slot == NULL)
		return reinterpret_cast<SwAkeStateMask *>(slot);
	if (*slot != NULL) {
		delete *slot;
		*slot = NULL;
	}
	SwAkeStateMask *created = new (std::nothrow) SwAkeStateMask(mask);
	*slot = created;
	return created;
}

static void swAkeMaskDestroy(void *owner, SwAkeStateMask **slot)
{
	(void)owner;
	if (slot != NULL && *slot != NULL) {
		delete *slot;
		*slot = NULL;
	}
}


/* ---- SwSinkAkeSession ---- */

SwSinkAkeSession::SwSinkAkeSession(uint8_t isMoveSubOp, uint8_t isMoveFinalize,
				   uint32_t sessionId, const SwAkeConfig &config,
				   SwAkeTcpChannel *channel, SwContent *content,
				   uint8_t isMoveAuth)
	: SwAkeSessionBase(sessionId, config, channel, isMoveAuth)
{
	m_ownerContext = NULL;
	m_sinkMasks[0] = NULL;
	m_sinkMasks[1] = NULL;
	m_sinkMasks[2] = NULL;
	m_sinkMasks[3] = NULL;
	m_sinkMasks[4] = NULL;
	m_sinkMasks[5] = NULL;
	m_sinkMasks[6] = NULL;
	m_sinkMasks[7] = NULL;
	m_sinkMasks[8] = NULL;
	m_sinkMasks[9] = NULL;
	m_sinkMasks[10] = NULL;
	m_sinkMasks[11] = NULL;
	m_sinkMasks[12] = NULL;
	m_sinkMasks[13] = NULL;
	m_sinkMasks[14] = NULL;
	m_sinkMasks[15] = NULL;
	m_sinkMasks[16] = NULL;
	m_sinkMasks[17] = NULL;
	m_sinkMasks[18] = NULL;
	m_sinkMasks[19] = NULL;
	m_content = content;
	m_authenticated = 0;
	m_isMoveFinalize = isMoveFinalize;
	m_hasMoveMsg = 0;
	SwMwMoveMessageInit(&m_moveMsg);
	memset(m_reservedMove, 0, sizeof(m_reservedMove));
	swSinkClearMoveStateCopy(this);
	if (isMoveSubOp != 0)
		swByteSet110Copy(this);
}

SwSinkAkeSession::SwSinkAkeSession(uint8_t isMoveSubOp, uint8_t isMoveFinalize,
				   uint32_t sessionId, const SwAkeConfig &config,
				   SwAkeTcpChannel *channel, SwContent *content,
				   uint8_t moveLabelValid, uint8_t isMoveAuth)
	: SwAkeSessionBase(sessionId, config, channel, isMoveAuth)
{
	m_ownerContext = NULL;
	m_sinkMasks[0] = NULL;
	m_sinkMasks[1] = NULL;
	m_sinkMasks[2] = NULL;
	m_sinkMasks[3] = NULL;
	m_sinkMasks[4] = NULL;
	m_sinkMasks[5] = NULL;
	m_sinkMasks[6] = NULL;
	m_sinkMasks[7] = NULL;
	m_sinkMasks[8] = NULL;
	m_sinkMasks[9] = NULL;
	m_sinkMasks[10] = NULL;
	m_sinkMasks[11] = NULL;
	m_sinkMasks[12] = NULL;
	m_sinkMasks[13] = NULL;
	m_sinkMasks[14] = NULL;
	m_sinkMasks[15] = NULL;
	m_sinkMasks[16] = NULL;
	m_sinkMasks[17] = NULL;
	m_sinkMasks[18] = NULL;
	m_sinkMasks[19] = NULL;
	m_content = content;
	m_authenticated = 0;
	m_isMoveFinalize = isMoveFinalize;
	m_hasMoveMsg = 0;
	SwMwMoveMessageInit(&m_moveMsg);
	memset(m_reservedMove, 0, sizeof(m_reservedMove));
	swSinkClearMoveStateCopy(this);
	beginMove(sessionId, moveLabelValid);
	(void)isMoveSubOp;
}

SwSinkAkeSession::~SwSinkAkeSession()
{
	cleanupAkeObjects();
}

void SwSinkAkeSession::cleanupAkeObjects()
{
	cleanupAll();
}

void SwSinkAkeSession::cleanupAll()
{
	cleanupMasks();
	cleanupCrypto();
	cleanupObjects();
}

int SwSinkAkeSession::initMasks()
{
	if (g_swDescriptorTable[2] == 0)
		swDescriptorTableInit();
	swAkeMaskCreate(this, &m_stateMasks[0], swDescriptorMask(s_swAkeMaskIndex[0]));
	swAkeMaskCreate(this, &m_stateMasks[3], swDescriptorMask(s_swAkeMaskIndex[1]));
	swAkeMaskCreate(this, &m_stateMasks[4], swDescriptorMask(s_swAkeMaskIndex[2]));
	swAkeMaskCreate(this, &m_stateMasks[1], swDescriptorMask(s_swAkeMaskIndex[3]));
	swAkeMaskCreate(this, &m_stateMasks[2], swDescriptorMask(s_swAkeMaskIndex[4]));
	swAkeMaskCreate(this, &m_stateMasks[7], swDescriptorMask(s_swAkeMaskIndex[5]));
	swAkeMaskCreate(this, &m_stateMasks[8], swDescriptorMask(s_swAkeMaskIndex[6]));
	swAkeMaskCreate(this, &m_stateMasks[5], swDescriptorMask(s_swAkeMaskIndex[7]));
	swAkeMaskCreate(this, &m_stateMasks[6], swDescriptorMask(s_swAkeMaskIndex[8]));
	swAkeMaskCreate(this, &m_stateMasks[11], swDescriptorMask(s_swAkeMaskIndex[9]));
	swAkeMaskCreate(this, &m_stateMasks[12], swDescriptorMask(s_swAkeMaskIndex[10]));
	swAkeMaskCreate(this, &m_stateMasks[9], swDescriptorMask(s_swAkeMaskIndex[11]));
	swAkeMaskCreate(this, &m_stateMasks[10], swDescriptorMask(s_swAkeMaskIndex[12]));
	swAkeMaskCreate(this, &m_stateMasks[15], swDescriptorMask(s_swAkeMaskIndex[13]));
	swAkeMaskCreate(this, &m_stateMasks[16], swDescriptorMask(s_swAkeMaskIndex[14]));
	swAkeMaskCreate(this, &m_stateMasks[13], swDescriptorMask(s_swAkeMaskIndex[15]));
	swAkeMaskCreate(this, &m_stateMasks[14], swDescriptorMask(s_swAkeMaskIndex[16]));
	swAkeMaskCreate(this, &m_stateMasks[17], swDescriptorMask(s_swAkeMaskIndex[17]));
	swAkeMaskCreate(this, &m_stateMasks[19], swDescriptorMask(s_swAkeMaskIndex[18]));
	swAkeMaskCreate(this, &m_stateMasks[18], swDescriptorMask(s_swAkeMaskIndex[19]));
	swAkeMaskCreate(this, &m_stateMasks[20], swDescriptorMask(s_swAkeMaskIndex[20]));
	swAkeMaskCreate(this, &m_sinkMasks[0], swDescriptorMask(s_swAkeMaskIndex[21]));
	swAkeMaskCreate(this, &m_sinkMasks[1], swDescriptorMask(s_swAkeMaskIndex[22]));
	swAkeMaskCreate(this, &m_sinkMasks[2], swDescriptorMask(s_swAkeMaskIndex[23]));
	swAkeMaskCreate(this, &m_sinkMasks[3], swDescriptorMask(s_swAkeMaskIndex[24]));
	swAkeMaskCreate(this, &m_sinkMasks[4], swDescriptorMask(s_swAkeMaskIndex[25]));
	swAkeMaskCreate(this, &m_sinkMasks[5], swDescriptorMask(s_swAkeMaskIndex[26]));
	swAkeMaskCreate(this, &m_sinkMasks[6], swDescriptorMask(s_swAkeMaskIndex[27]));
	swAkeMaskCreate(this, &m_sinkMasks[7], swDescriptorMask(s_swAkeMaskIndex[28]));
	swAkeMaskCreate(this, &m_sinkMasks[8], swDescriptorMask(s_swAkeMaskIndex[29]));
	swAkeMaskCreate(this, &m_sinkMasks[9], swDescriptorMask(s_swAkeMaskIndex[30]));
	swAkeMaskCreate(this, &m_sinkMasks[10], swDescriptorMask(s_swAkeMaskIndex[31]));
	swAkeMaskCreate(this, &m_sinkMasks[11], swDescriptorMask(s_swAkeMaskIndex[32]));
	swAkeMaskCreate(this, &m_sinkMasks[12], swDescriptorMask(s_swAkeMaskIndex[33]));
	swAkeMaskCreate(this, &m_sinkMasks[13], swDescriptorMask(s_swAkeMaskIndex[34]));
	swAkeMaskCreate(this, &m_sinkMasks[14], swDescriptorMask(s_swAkeMaskIndex[35]));
	swAkeMaskCreate(this, &m_sinkMasks[15], swDescriptorMask(s_swAkeMaskIndex[36]));
	swAkeMaskCreate(this, &m_sinkMasks[16], swDescriptorMask(s_swAkeMaskIndex[37]));
	swAkeMaskCreate(this, &m_sinkMasks[17], swDescriptorMask(s_swAkeMaskIndex[38]));
	swAkeMaskCreate(this, &m_sinkMasks[18], swDescriptorMask(s_swAkeMaskIndex[39]));
	swAkeMaskCreate(this, &m_sinkMasks[19], swDescriptorMask(s_swAkeMaskIndex[40]));
	if (m_stateMasks[0] != NULL
	    && m_stateMasks[3] != NULL
	    && m_stateMasks[4] != NULL
	    && m_stateMasks[1] != NULL
	    && m_stateMasks[2] != NULL
	    && m_stateMasks[7] != NULL
	    && m_stateMasks[8] != NULL
	    && m_stateMasks[5] != NULL
	    && m_stateMasks[6] != NULL
	    && m_stateMasks[11] != NULL
	    && m_stateMasks[12] != NULL
	    && m_stateMasks[9] != NULL
	    && m_stateMasks[10] != NULL
	    && m_stateMasks[15] != NULL
	    && m_stateMasks[16] != NULL
	    && m_stateMasks[13] != NULL
	    && m_stateMasks[14] != NULL
	    && m_stateMasks[17] != NULL
	    && m_stateMasks[19] != NULL
	    && m_stateMasks[18] != NULL
	    && m_stateMasks[20] != NULL
	    && m_sinkMasks[0] != NULL
	    && m_sinkMasks[1] != NULL
	    && m_sinkMasks[2] != NULL
	    && m_sinkMasks[3] != NULL
	    && m_sinkMasks[4] != NULL
	    && m_sinkMasks[5] != NULL
	    && m_sinkMasks[6] != NULL
	    && m_sinkMasks[7] != NULL
	    && m_sinkMasks[8] != NULL
	    && m_sinkMasks[9] != NULL
	    && m_sinkMasks[10] != NULL
	    && m_sinkMasks[11] != NULL
	    && m_sinkMasks[12] != NULL
	    && m_sinkMasks[13] != NULL
	    && m_sinkMasks[14] != NULL
	    && m_sinkMasks[15] != NULL
	    && m_sinkMasks[16] != NULL
	    && m_sinkMasks[17] != NULL
	    && m_sinkMasks[18] != NULL
	    && m_sinkMasks[19] != NULL
	    )
		return 0;
	return 2;
}

void SwAkeSessionBase::cleanupStateMasks()
{
	swAkeMaskDestroy(this, &m_stateMasks[20]);
	swAkeMaskDestroy(this, &m_stateMasks[19]);
	swAkeMaskDestroy(this, &m_stateMasks[18]);
	swAkeMaskDestroy(this, &m_stateMasks[17]);
	swAkeMaskDestroy(this, &m_stateMasks[16]);
	swAkeMaskDestroy(this, &m_stateMasks[15]);
	swAkeMaskDestroy(this, &m_stateMasks[14]);
	swAkeMaskDestroy(this, &m_stateMasks[13]);
	swAkeMaskDestroy(this, &m_stateMasks[12]);
	swAkeMaskDestroy(this, &m_stateMasks[11]);
	swAkeMaskDestroy(this, &m_stateMasks[10]);
	swAkeMaskDestroy(this, &m_stateMasks[9]);
	swAkeMaskDestroy(this, &m_stateMasks[8]);
	swAkeMaskDestroy(this, &m_stateMasks[7]);
	swAkeMaskDestroy(this, &m_stateMasks[6]);
	swAkeMaskDestroy(this, &m_stateMasks[5]);
	swAkeMaskDestroy(this, &m_stateMasks[4]);
	swAkeMaskDestroy(this, &m_stateMasks[3]);
	swAkeMaskDestroy(this, &m_stateMasks[2]);
	swAkeMaskDestroy(this, &m_stateMasks[1]);
	swAkeMaskDestroy(this, &m_stateMasks[0]);
}

void SwSinkAkeSession::cleanupMasks()
{
	swAkeMaskDestroy(this, &m_sinkMasks[19]);
	swAkeMaskDestroy(this, &m_sinkMasks[18]);
	swAkeMaskDestroy(this, &m_sinkMasks[17]);
	swAkeMaskDestroy(this, &m_sinkMasks[16]);
	swAkeMaskDestroy(this, &m_sinkMasks[15]);
	swAkeMaskDestroy(this, &m_sinkMasks[14]);
	swAkeMaskDestroy(this, &m_sinkMasks[13]);
	swAkeMaskDestroy(this, &m_sinkMasks[12]);
	swAkeMaskDestroy(this, &m_sinkMasks[11]);
	swAkeMaskDestroy(this, &m_sinkMasks[10]);
	swAkeMaskDestroy(this, &m_sinkMasks[9]);
	swAkeMaskDestroy(this, &m_sinkMasks[8]);
	swAkeMaskDestroy(this, &m_sinkMasks[7]);
	swAkeMaskDestroy(this, &m_sinkMasks[6]);
	swAkeMaskDestroy(this, &m_sinkMasks[5]);
	swAkeMaskDestroy(this, &m_sinkMasks[4]);
	swAkeMaskDestroy(this, &m_sinkMasks[3]);
	swAkeMaskDestroy(this, &m_sinkMasks[2]);
	swAkeMaskDestroy(this, &m_sinkMasks[1]);
	swAkeMaskDestroy(this, &m_sinkMasks[0]);
	cleanupStateMasks();
}

void SwSinkAkeSession::cleanupCrypto()
{
	cleanupCryptoObjects();
}

int SwSinkAkeSession::attachThread(SwSinkAuthThread *thread)
{
	m_thread = thread;
	int err = initSession();
	if (err != 0)
		return err;
	return initMasks();
}

bool SwSinkAkeSession::getActiveMoveLabel(uint8_t *outLabel) const
{
	if (outLabel == NULL)
		return false;
	if (m_hasMoveMsg) {
		*outLabel = m_moveMsg.label;
		return true;
	}
	*outLabel = 0;
	return false;
}

int SwSinkAkeSession::notifySrmUpdated()
{
	if (m_content == NULL || m_content->observer() == NULL)
		return 1;
	void *rawPtr = NULL;
	size_t rawLen = 0;
	int err = m_peerSrm->getRaw(&rawPtr, &rawLen);
	if (err == 0)
		m_content->observer()->onSrmUpdated(m_peerAddr, rawPtr, rawLen);
	return err;
}

void SwSinkAkeSession::onKeyCommitted(int error, uint8_t sendStatus)
{
	if (m_content == NULL)
		return;
	int err = 0;
	if (m_isMove) {
		err = m_content->registerAuthenticatedMove(m_peerAddr, m_sessionId,
							   m_moveLabel, m_thread);
		if (err == 0) {
			m_authenticated = 1;
			if (m_content->observer() != NULL)
				m_content->observer()->onMoveAuthSucceeded(m_peerAddr,
									   m_sessionId);
		}
	} else {
		err = m_content->registerAuthenticatedSink(m_peerAddr, m_sessionId, m_thread);
		if (err == 0) {
			m_authenticated = 1;
			if (m_content->observer() != NULL) {
				m_content->observer()->onLegacySinkAuthSuccess(m_peerAddr);
				m_content->observer()->onSinkAuthSuccess(m_peerAddr, m_sessionId);
			}
		}
	}
}

void SwSinkAkeSession::onAuthComplete()
{
	if (m_peerSrm->length() > 0)
		notifySrmUpdated();
	m_state->transition(SW_AKE_PHASE_DONE, 0);
}

void SwSinkAkeSession::onAuthError(int err, uint8_t sendStatus)
{
	m_lastError = err;
	if (sendStatus && m_channel != NULL) {
		SwAkePacketData *st = new (std::nothrow) SwAkePacketData(
			SW_AKE_PKT_AKE_STATUS_CMD, 8, 0x01, 0x01,
			SW_AKE_SUBFN_STATUS, m_procInfo->akeLabel(), 0xFF,
			0xFF, 0x0F, 0x0F, m_procInfo->akeProcedure(), 0x0F,
			0, 1);
		if (st != NULL) {
			sendPacket(st);
			delete st;
		}
	}
	if (m_content != NULL && m_content->observer() != NULL) {
		if (m_isMove) {
			m_content->observer()->onMoveAuthFailed(m_peerAddr, m_sessionId, err);
		} else {
			m_content->observer()->onLegacySinkAuthFailed(m_peerAddr, err);
			m_content->observer()->onSinkAuthFailed(m_peerAddr, m_sessionId, err);
		}
	}
	m_state->transition(SW_AKE_PHASE_ERROR, 0);
	stopChannel();
}

void SwSinkAkeSession::onSrmError(int err, uint8_t sendStatus)
{
	(void)sendStatus;
	m_lastError = err;
	m_state->transition(SW_AKE_PHASE_ERROR, 0);
	if (m_content != NULL && m_content->observer() != NULL)
		m_content->observer()->onSinkSrmTxFailed(m_peerAddr, err);
	stopChannel();
}

void SwSinkAkeSession::notifyMoveFinalizeError(int err, uint8_t label)
{
	m_lastError = err;
	m_state->transition(SW_AKE_PHASE_ERROR, 0);
	if (m_content != NULL && m_content->observer() != NULL)
		m_content->observer()->onMoveFinalizeFailed(m_peerAddr, label, err);
	stopChannel();
}

void SwSinkAkeSession::notifyMoveCompleteError(int err, uint8_t label)
{
	m_lastError = err;
	m_state->transition(SW_AKE_PHASE_ERROR, 0);
	if (m_content != NULL && m_content->observer() != NULL)
		m_content->observer()->onMoveCompleteFailed(m_peerAddr, label, err);
	stopChannel();
}

void SwSinkAkeSession::onMoveError(int err, uint8_t sendStatus)
{
	(void)sendStatus;
	if (m_state->m_phase == SW_AKE_PHASE_WAIT_MV_FINALIZE_RSP)
		notifyMoveFinalizeError(err, m_moveMsg.label);
	else if (m_state->m_phase == SW_AKE_PHASE_WAIT_MV_COMPLETE_RSP)
		notifyMoveCompleteError(err, m_moveMsg.label);
	else
		onAuthError(err, 0);
}

int SwSinkAkeSession::sendChallengeCommand()
{
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
		return 1;
	int err = dev->getRandom(m_crypto->localNonce, sizeof(m_crypto->localNonce));
	if (err != 0)
		return err;
	const void *certData = NULL;
	uint32_t certLen = 0;
	err = m_localCert->getRaw(&certData, &certLen);
	if (err != 0)
		return err;
	uint8_t akeLabel = m_procInfo->akeLabel();
	uint8_t akeProcedure = m_procInfo->akeProcedure();
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		SW_AKE_PKT_CHALLENGE_CMD, (uint16_t)(8u + 8u + certLen), 0x01,
		0x00, SW_AKE_SUBFN_CHALLENGE, akeLabel, 0xFF, 0xFF, 0x0F, 0x0F,
		akeProcedure, 0x0F, 0, 1);
	if (pkt == NULL)
		return 2;
	if (m_crypto->localNonce != NULL && certData != NULL && certLen > 0) {
		SwScopedArray<uint8_t> body(8u + certLen);

		if (body.get() == NULL) {
			delete pkt;
			return 2;
		}
		memcpy(body.get(), m_crypto->localNonce, 8);
		memcpy(body.get() + 8, certData, certLen);
		pkt->setPayload(body.get(), 8u + certLen);
	}
	err = sendPacket(pkt);
	delete pkt;
	return err != 0 ? 1508 : 0;
}

int SwSinkAkeSession::runAuth(uint8_t akeProc, uint8_t exchKeyType)
{
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL) {
		onAuthError(4, 1);
		return 4;
	}
	int err = 0;
	for (unsigned int attempt = 0; attempt < 10; ++attempt) {
		err = dev->getExchangeKeyLabel(&m_keyType, (uint8_t)m_sessionId);
		if (err == 1507) {
			swSleepMs(1000);
			continue;
		}
		break;
	}
	if (err == 0) {
		m_keyPending = 1;
		uint8_t label = (uint8_t)(m_isMove ? m_moveSessionId : m_keyType);
		err = m_procInfo->set(akeProc, exchKeyType, label);
		if (err == 0) {
			if (m_isMove) {
				SwAkePacket *mvInit = SwAkePacket::createMovePacket(
					SW_AKE_SUBFN_MV_INIT, false,
					m_procInfo->akeLabel(), 0,
					m_procInfo->akeProcedure(), 0x0F, NULL, 0);
				if (mvInit == NULL) {
					err = 2;
				} else {
					err = sendPacket(mvInit);
					delete mvInit;
					if (err != 0)
						err = 1517;
				}
			} else {
				err = sendChallengeCommand();
			}
		}
	}
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	if (m_isMove) {
		m_state->transition(SW_AKE_PHASE_WAIT_MV_INIT_RSP, SW_AKE_PKT_MV_INIT_CMD |
				   SW_AKE_PKT_REJECT_RSP | SW_AKE_PKT_AKE_STATUS_RSP);
	} else {
		m_state->transition(SW_AKE_PHASE_WAIT_CHALLENGE_RSP, SW_AKE_PKT_CHALLENGE_RSP |
				   SW_AKE_PKT_REJECT_RSP | SW_AKE_PKT_AKE_STATUS_RSP);
	}
	if (m_cmdTimer != NULL)
		m_cmdTimer->startTimer(30000);
	err = runReceiveLoop();
	cleanupObjects();
	return err;
}

int SwSinkAkeSession::runMoveFinalize(const struct SwMwMoveMessage *msg, uint8_t akeProc,
				      uint8_t exchKeyType)
{
	if (msg == NULL) {
		notifyMoveFinalizeError(4, 0);
		return 4;
	}
	int err = m_procInfo->set(akeProc, exchKeyType, 0xFF);
	if (err == 0) {
		uint8_t body[18];
		memcpy(body, msg->key, 8);
		memcpy(body + 8, msg->first, 10);
		SwAkePacket *pkt = SwAkePacket::createMovePacket(
			SW_AKE_SUBFN_MV_FINALIZE, false, 0xFF, msg->label,
			m_procInfo->akeProcedure(), 0x0F, body, sizeof(body));
		if (pkt == NULL) {
			err = 2;
		} else {
			err = sendPacket(pkt);
			delete pkt;
			if (err != 0)
				err = 1017;
		}
	}
	if (err != 0) {
		notifyMoveFinalizeError(err, msg->label);
		return err;
	}
	m_moveMsg = *msg;
	m_hasMoveMsg = 1;
	m_state->transition(SW_AKE_PHASE_WAIT_MV_FINALIZE_RSP,
			   SW_AKE_PKT_MV_FINALIZE_CMD | SW_AKE_PKT_REJECT_RSP);
	if (m_cmdTimer != NULL)
		m_cmdTimer->startTimer(30000);
	err = runReceiveLoop();
	cleanupObjects();
	return err;
}

int SwSinkAkeSession::runMoveComplete(uint8_t label, uint8_t akeProc, uint8_t exchKeyType)
{
	int err = m_procInfo->set(akeProc, exchKeyType, 0xFF);
	if (err == 0) {
		SwAkePacket *pkt = SwAkePacket::createMovePacket(
			SW_AKE_SUBFN_MV_COMPLETE, false, 0xFF, label,
			m_procInfo->akeProcedure(), 0x0F, NULL, 0);
		if (pkt == NULL) {
			err = 2;
		} else {
			err = sendPacket(pkt);
			delete pkt;
			if (err != 0)
				err = 1017;
		}
	}
	if (err != 0) {
		notifyMoveCompleteError(err, label);
		return err;
	}
	m_moveMsg.label = label;
	m_hasMoveMsg = 1;
	m_state->transition(SW_AKE_PHASE_WAIT_MV_COMPLETE_RSP, SW_AKE_PKT_REJECT_RSP);
	if (m_cmdTimer != NULL)
		m_cmdTimer->startTimer(30000);
	err = runReceiveLoop();
	cleanupObjects();
	return err;
}

int SwSinkAkeSession::sendMoveFinalizeOnActive(const struct SwMwMoveMessage *msg)
{
	if (msg == NULL || m_channel == NULL) {
		notifyMoveFinalizeError(4, msg ? msg->label : 0);
		return 4;
	}
	uint8_t body[18];
	memcpy(body, msg->key, 8);
	memcpy(body + 8, msg->first, 10);
	SwAkePacket *pkt = SwAkePacket::createMovePacket(
		SW_AKE_SUBFN_MV_FINALIZE, false, 0xFF, msg->label,
		m_procInfo->akeProcedure(), 0x0F, body, sizeof(body));
	if (pkt == NULL) {
		notifyMoveFinalizeError(2, msg->label);
		return 2;
	}
	m_moveMsg = *msg;
	m_hasMoveMsg = 1;
	m_state->transition(SW_AKE_PHASE_WAIT_MV_FINALIZE_RSP,
			   SW_AKE_PKT_MV_FINALIZE_CMD | SW_AKE_PKT_REJECT_RSP);
	int err = sendPacket(pkt);
	delete pkt;
	if (err != 0) {
		notifyMoveFinalizeError(1017, msg->label);
		return 1017;
	}
	return 0;
}

int SwSinkAkeSession::sendMoveCompleteOnActive(uint8_t label)
{
	if (m_channel == NULL) {
		notifyMoveCompleteError(4, label);
		return 4;
	}
	SwAkePacket *pkt = SwAkePacket::createMovePacket(
		SW_AKE_SUBFN_MV_COMPLETE, false, 0xFF, label,
		m_procInfo->akeProcedure(), 0x0F, NULL, 0);
	if (pkt == NULL) {
		notifyMoveCompleteError(2, label);
		return 2;
	}
	m_moveMsg.label = label;
	m_hasMoveMsg = 1;
	m_state->transition(SW_AKE_PHASE_WAIT_MV_COMPLETE_RSP, SW_AKE_PKT_REJECT_RSP);
	int err = sendPacket(pkt);
	delete pkt;
	if (err != 0) {
		notifyMoveCompleteError(1017, label);
		return 1017;
	}
	return 0;
}

int SwSinkAkeSession::sendMoveCancel(uint8_t label)
{
	SwAkePacket *pkt = SwAkePacket::createMovePacket(
		SW_AKE_SUBFN_MV_CANCEL, false, 0xFF, label,
		m_procInfo->akeProcedure(), 0x0F, NULL, 0);
	if (pkt == NULL)
		return 2;
	int err = sendPacket(pkt);
	delete pkt;
	return err != 0 ? 1017 : 0;
}

int SwSinkAkeSession::runReceiveLoop()
{
	int err = 0;
	while (m_active && !m_state->isDone() && !m_state->isError()) {
		SwAkePacket *pkt = NULL;
		uint8_t frame[1036];
		unsigned int frameLen = 0;

		err = m_channel->recvRaw(frame, &frameLen, 5000);
		if (err == 9 || err == 1010 || err == 1011 || err == 1035)
			continue;
		if (err != 0) {
			if (err != 1012 && !m_state->isDone() && !m_state->isError())
				onAkeTimeout(err);
			break;
		}
		err = SwAkePacket::parseFrame(&pkt, frame, frameLen);
		if (err != 0) {
			if (err != 1012 && !m_state->isDone() && !m_state->isError())
				onAkeTimeout(err);
			break;
		}
		if (pkt == NULL) {
			onAkeTimeout(1);
			break;
		}
		err = handleReceivedPacket(pkt);
		delete pkt;
		if (err != 0)
			break;
	}
	return m_lastError;
}

int SwSinkAkeSession::handleChallengeResponse(SwAkePacket *pkt)
{
	(void)pkt;
	m_state->transition(SW_AKE_PHASE_WAIT_CHALLENGE_CMD, SW_AKE_PKT_CHALLENGE_CMD);
	return 0;
}

int SwSinkAkeSession::handleChallengeCommand(SwAkePacket *pkt)
{
	int err = sendAckResponse(pkt, 0x0F);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	if (pkt->body() == NULL || pkt->bodySize() <= 16) {
		onAuthError(1, 1);
		return 1;
	}
	memcpy(m_crypto->peerNonce, pkt->body(), 16);
	err = m_peerCert->setRaw(pkt->body() + 16, pkt->bodySize() - 16);
	if (err == 0) {
		const void *certData = NULL;
		uint32_t certLen = 0;
		const void *sig = NULL;
		err = m_peerCert->getRaw(&certData, &certLen, &sig, NULL);
		if (err == 0) {
			SdiDevice *dev = NULL;
			if (SdiDevice::getInstance(&dev) == 0 && dev != NULL) {
				err = dev->verifySignature(certData, 48, sig, NULL);
				if (err == 0)
					err = m_peerCert->validateFormat();
				if (err == 0) {
					SwDeviceId *devId = NULL;
					err = m_peerCert->getDeviceIdObj(&devId);
					if (err == 0 && devId != NULL) {
						uint8_t revoked = 0;
						err = dev->checkCertRevoked(&revoked, devId);
						if (err == 0 && revoked != 0)
							err = 1559;
					}
				}
			} else {
				err = 1;
			}
		}
	}
	if (err != 0) {
		if (err == 10001)
			err = 1558;
		onAuthError(err, 1);
		return err;
	}
	m_state->transition(SW_AKE_PHASE_WAIT_RESPONSE_CMD, SW_AKE_PKT_RESPONSE_CMD);
	return 0;
}

/* response sender: 40-byte public key + 16-bit SRM version + generation
 * nibble + 40-byte signature in a 91-byte payload, kept at m_responsePacket
 * (0x81019938) */
extern "C" void *swAkeChallengeCreatorCopy13(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *publicKey,
	unsigned short srmVersion, unsigned char srmGeneration,
	unsigned char moveFlag, const unsigned char *deviceId,
	const unsigned char *signature, unsigned char akeInfoLen,
	unsigned short payloadLen, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionLo, unsigned char labelHigh,
	unsigned char labelLow, unsigned char versionHi,
	unsigned char reservedNibble, unsigned int moveFlags);
extern "C" unsigned char swByteGet06Copy(void *self);
extern "C" int swPacketBuildComplex92Copy(void *self);
extern "C" int swAkePacketDestroy15(void *self);

extern "C" void *swAkeRttVerifyReadyRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *source,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKey,
	unsigned char exchKeyType, unsigned char subfnParam);

__attribute__((used)) int SwSinkAkeSession::createRttSetupPacket(
	uint8_t subfunction, uint8_t akeLabel, uint8_t akeInfoFlag,
	const void *source)
{
	if (source == NULL)
		return 5;
	if (m_rttSetupPacket != NULL) {
		delete m_rttSetupPacket;
		m_rttSetupPacket = NULL;
	}
	void *mem = ::operator new(72, std::nothrow);
	void *pkt = NULL;
	if (mem != NULL)
		pkt = swAkeRttVerifyReadyRspConstruct(
			mem, subfunction, akeLabel, akeInfoFlag,
			static_cast<const uint8_t *>(source),
			1, 18, 0xFE, 9, 0x0E, 0x0E, 18, 0xFF, 0x7B, 0x7C);
	m_rttSetupPacket = static_cast<SwAkePacket *>(pkt);
	if (pkt == NULL)
		return 2;
	return 0;
}

int SwSinkAkeSession::sendMoveInitResponse(
	const uint8_t *publicKey, uint8_t srmGeneration, uint8_t moveFlag,
	const uint8_t *deviceId, const uint8_t *signature)
{
	if (publicKey == NULL || deviceId == NULL || signature == NULL)
		return 1;
	if (m_procInfo == NULL || m_localSrm == NULL || m_protocol == NULL)
		return 1;

	uint32_t pkt[20];
	swAkeChallengeCreatorCopy13(
		pkt, m_procInfo->akeProcedure(), m_procInfo->exchangeKeyType(),
		swByteGet06Copy(m_procInfo), publicKey, m_localSrm->version(),
		srmGeneration, moveFlag, deviceId, signature, 1, 100, 0xFE, 0xCA,
		0x0E, 0x0E, 5, 0x00, 1, 0x08, 15, 0x2F, 0x0008C9E0u);

	int err = swPacketBuildComplex92Copy(pkt);
	if (err == 0) {
		err = m_protocol->ownerRun(pkt);
		if (err != 0)
			err = 1511;
	}
	swAkePacketDestroy15(pkt);
	return err;
}

int SwSinkAkeSession::sendResponsePacket40(const uint8_t *publicKey,
					   uint8_t srmGeneration,
					   const uint8_t *signature)
{
	if (publicKey == NULL || signature == NULL)
		return 1;
	if (m_procInfo == NULL || m_localSrm == NULL || m_channel == NULL)
		return 1;
	delete m_responsePacket;
	m_responsePacket = NULL;
	uint8_t body[83];
	uint16_t srmVersion = swSwap16(m_localSrm->version());

	memcpy(body, publicKey, 40);
	memcpy(body + 40, &srmVersion, 2);
	body[42] = (uint8_t)(0xF0u | (srmGeneration & 0x0Fu));
	memcpy(body + 43, signature, 40);
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		SW_AKE_PKT_RESPONSE_CMD, (uint16_t)(8u + sizeof(body)), 0x02,
		m_procInfo->akeProcedure(), m_procInfo->exchangeKeyType(),
		0xFF, m_procInfo->akeLabel(), 1, 0xFF, 0xFF, 0xFF, 0xFF,
		0xFF, 0x0F);
	int err;

	if (pkt == NULL)
		return 2;
	err = pkt->setPayload(body, sizeof(body));
	m_responsePacket = pkt;
	if (err != 0)
		return err;
	err = pkt->build();
	if (err == 0) {
		err = sendPacket(pkt);
		if (err != 0)
			return 1510;
	}
	return err;
}

int SwSinkAkeSession::handleResponseCommand(SwAkePacket *pkt)
{
	int err = sendAckResponse(pkt, 0x0F);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL) {
		onAuthError(1, 1);
		return 1;
	}
	if (pkt->body() != NULL && pkt->bodySize() >= 83) {
		setPeerSrmVersion((uint16_t)(((uint16_t)pkt->body()[40] << 8) |
					     pkt->body()[41]));
		setPeerSrmGen(pkt->body()[42] & 0x0Fu);
		err = dev->setRemoteKey((uint8_t)m_sessionId, (uint8_t)m_keyType,
					pkt->body(), pkt->body() + 43);
	}
	if (err == 0) {
		uint8_t pub40[40];
		uint8_t sig40[40];
		uint8_t signBuf[68];
		memset(pub40, 0, sizeof(pub40));
		memset(sig40, 0, sizeof(sig40));
		memset(signBuf, 0, sizeof(signBuf));
		err = dev->genKeyPair(pub40, m_crypto->ephemeralPriv);
		if (err == 0) {
			memcpy(signBuf, m_crypto->peerNonce, 16);
			memcpy(signBuf + 16, pub40, 40);
			uint16_t srmVer = swSwap16(m_localSrm->version());
			memcpy(signBuf + 56, &srmVer, 2);
			signBuf[58] = m_localSrm->generation() & 0x0Fu;
			err = dev->signData(sig40, signBuf, 59);
		}
		if (err == 0)
			err = sendResponsePacket40(pub40, signBuf[58], sig40);
	}
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	m_state->transition(SW_AKE_PHASE_WAIT_RESPONSE_RSP,
			   SW_AKE_PKT_RESPONSE_RSP | SW_AKE_PKT_EXCHANGE_KEY_CMD);
	return 0;
}

int SwSinkAkeSession::handleResponseResponse(SwAkePacket *pkt)
{
	(void)pkt;
	m_state->transition(SW_AKE_PHASE_WAIT_EXCHANGE_KEY_CMD,
			   SW_AKE_PKT_EXCHANGE_KEY_CMD | SW_AKE_PKT_RTT_READY_CMD |
			   SW_AKE_PKT_RTT_SETUP_CMD | SW_AKE_PKT_RTT_TEST_CMD);
	return 0;
}

int SwSinkAkeSession::handleExchangeKeyCommand(SwAkePacket *pkt)
{
	int err = sendAckResponse(pkt, 0x0F);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL) {
		onAuthError(1, 1);
		return 1;
	}
	if (pkt->body() == NULL || pkt->bodySize() < 14) {
		onAuthError(1, 1);
		return 1;
	}
	uint8_t kxLabel = pkt->body()[0];
	uint8_t kxFlags = pkt->body()[1];
	err = dev->setExchangeKey((uint8_t)m_sessionId, (uint8_t)m_keyType, 0,
				  pkt->body() + 2, kxLabel, kxFlags);
	if (err == 0)
		err = dev->commitSourceKey((uint8_t)m_sessionId, (uint8_t)m_keyType);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	m_moveLabel = kxLabel;
	m_moveLabelValid = 1;
	m_keyPending = 0;
	onKeyCommitted(0, 1);

	int srmAction = 1;
	void *sendPtr = NULL;
	uint32_t sendLen = 0;
	uint8_t reqGen = 0;
	uint8_t peerCat = 0;
	uint8_t localCat = 0;
	m_peerCert->getCategory(&peerCat);
	m_localCert->getCategory(&localCat);
	err = m_localSrm->compareForExchange(&srmAction, &sendPtr, &sendLen, &reqGen,
					    peerSrmVersion(), peerCat, peerSrmGen(),
					    localCat);
	if (err != 0) {
		onSrmError(err, 1);
		return err;
	}
	if (srmAction == 0 && sendPtr != NULL && sendLen > 0) {
		m_state->transition(SW_AKE_PHASE_WAIT_SRM_RSP, SW_AKE_PKT_SRM_RSP);
		err = sendSrmPacket(sendPtr, sendLen);
		if (err != 0) {
			onSrmError(err, 1);
			return err;
		}
	} else if (srmAction == 2) {
		m_state->transition(SW_AKE_PHASE_WAIT_SRM_CMD, SW_AKE_PKT_SRM_CMD);
	} else {
		m_state->transition(SW_AKE_PHASE_DONE, 0);
		onAuthComplete();
		stopChannel();
	}
	return 0;
}

int SwSinkAkeSession::handleRttReadyCommand(SwAkePacket *pkt)
{
	if (m_protocol == NULL || m_channel == NULL || m_state == NULL ||
	    m_procInfo == NULL || m_stateMasks[12] == NULL ||
	    m_stateMasks[9] == NULL || m_stateMasks[10] == NULL) {
		onAuthError(1, 1);
		return 1;
	}
	m_state->setStateMask(m_stateMasks[12]);
	int err = sendAckResponse(pkt, 0x0F);
	if (err == 0) {
		m_state->setStateMask(m_stateMasks[9]);
		err = sendChallengeCommand();
		if (err != 0)
			err = 1516;
	}
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	m_state->setStateMask(m_stateMasks[10]);
	return 0;
}

int SwSinkAkeSession::handleRttSetupCommand(SwAkePacket *pkt)
{
	if (m_protocol == NULL || m_channel == NULL || m_state == NULL ||
	    m_procInfo == NULL || m_sinkMasks[3] == NULL ||
	    m_sinkMasks[4] == NULL) {
		onAuthError(1, 1);
		return 1;
	}
	m_state->setStateMask(m_sinkMasks[3]);
	if (pkt == NULL || pkt->body() == NULL || pkt->bodySize() < 2) {
		onAuthError(1, 1);
		return 1;
	}
	uint16_t value = (uint16_t)(((uint16_t)pkt->body()[0] << 8) |
				    pkt->body()[1]);
	int err = 0;
	if ((uint16_t)(m_rttN + 1) != value)
		err = 1504;
	if (err == 0)
		err = computeRttMacPair(m_rttMacA, 0);
	if (err == 0)
		err = sendAckResponse(pkt, 0x0F);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	m_state->setStateMask(m_sinkMasks[4]);
	return 0;
}

int SwSinkAkeSession::handleRttTestCommand(SwAkePacket *pkt)
{
	if (m_protocol == NULL || m_channel == NULL || m_state == NULL ||
	    m_sinkMasks[5] == NULL || m_sinkMasks[6] == NULL) {
		onAuthError(1, 1);
		return 1;
	}
	m_state->setStateMask(m_sinkMasks[5]);
	int err = sendAckResponse(pkt, 0x0F);
	if (err == 0 && pkt != NULL && pkt->body() != NULL &&
	    pkt->bodySize() >= 10)
		memcpy(m_rttMacB, pkt->body(), 10);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	m_state->setStateMask(m_sinkMasks[6]);
	return 0;
}

int SwSinkAkeSession::handleRttVerifyCommand(SwAkePacket *pkt)
{
	if (m_protocol == NULL || m_channel == NULL || m_state == NULL ||
	    m_sinkMasks[7] == NULL || m_sinkMasks[8] == NULL ||
	    m_sinkMasks[11] == NULL) {
		onAuthError(1, 1);
		return 1;
	}
	m_state->setStateMask(m_sinkMasks[7]);
	if (memcmp(m_rttMacB, m_rttMacA, 10) != 0) {
		sendAckResponse(pkt, 0x07);
		onAuthError(1505, 1);
		return 1505;
	}
	int err = sendAckResponse(pkt, 0x0F);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	m_state->setStateMask(m_isMove ? m_sinkMasks[11] : m_sinkMasks[8]);
	return 0;
}

int SwSinkAkeSession::handleRttCommand(SwAkePacket *pkt)
{
	int err = sendAckResponse(pkt, 0x0F);
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	uint8_t subfn = pkt->subfunction();
	if (subfn == SW_AKE_SUBFN_RTT_SETUP) {
		if (pkt->body() != NULL && pkt->bodySize() >= 2)
			m_rttN = (uint16_t)(((uint16_t)pkt->body()[0] << 8) |
					    pkt->body()[1]);
		uint8_t mac10[10];
		err = computeRttMacPair(mac10, 0);
		if (err != 0) {
			onAuthError(err, 1);
			return err;
		}
	} else if (subfn == SW_AKE_SUBFN_RTT_TEST) {
		SwAkePacketData *rsp = new (std::nothrow) SwAkePacketData(
			SW_AKE_PKT_RTT_TEST_RSP, 18, 0x01, 0x09,
			SW_AKE_SUBFN_RTT_TEST, m_procInfo->akeLabel(), 0xFF,
			0xFF, 0x0F, 0x0F, m_procInfo->akeProcedure(), 0x0F,
			0, 1);
		if (rsp != NULL) {
			rsp->setPayload(m_rttMacB, 10);
			err = sendPacket(rsp);
			delete rsp;
		}
	} else if (subfn == SW_AKE_SUBFN_RTT_VERIFY) {
		uint8_t mac10[10];
		err = computeRttMacPair(mac10, 1);
		if (err == 0) {
			SwAkePacketData *rsp = new (std::nothrow) SwAkePacketData(
				SW_AKE_PKT_RTT_VERIFY_RSP, 18, 0x01, 0x09,
				SW_AKE_SUBFN_RTT_VERIFY, m_procInfo->akeLabel(),
				0xFF, 0xFF, 0x0F, 0x0F,
				m_procInfo->akeProcedure(), 0x0F, 0, 1);
			if (rsp != NULL) {
				rsp->setPayload(mac10, 10);
				err = sendPacket(rsp);
				delete rsp;
			}
		}
	}
	return err;
}

int SwSinkAkeSession::handleMoveInitResponse(SwAkePacket *pkt)
{
	(void)pkt;
	int err = sendChallengeCommand();
	if (err != 0) {
		onAuthError(err, 1);
		return err;
	}
	m_state->transition(SW_AKE_PHASE_WAIT_CHALLENGE_RSP, SW_AKE_PKT_CHALLENGE_RSP);
	return 0;
}

int SwSinkAkeSession::handleMoveFinalizeResponse(SwAkePacket *pkt)
{
	uint8_t label = m_moveMsg.label;
	int err = 0;
	if (pkt->body() == NULL || pkt->bodySize() < 18) {
		err = 1;
	} else {
		uint8_t rxLabel = pkt->exchKeyType();
		if (rxLabel != m_moveMsg.label)
			err = 1018;
		else if (memcmp(pkt->body() + 8, m_moveMsg.second, 10) != 0)
			err = 1019;
	}
	if (err != 0) {
		notifyMoveFinalizeError(err, label);
		return err;
	}
	if (m_content != NULL && m_content->observer() != NULL)
		m_content->observer()->onMoveFinalizeAccepted(m_peerAddr, label);
	m_state->transition(SW_AKE_PHASE_DONE, 0);
	return 0;
}

int SwSinkAkeSession::handleMoveCompleteResponse(SwAkePacket *pkt)
{
	uint8_t label = m_moveMsg.label;
	if (pkt->exchKeyType() != m_moveMsg.label) {
		notifyMoveCompleteError(1018, label);
		return 1018;
	}
	if (m_content != NULL && m_content->observer() != NULL)
		m_content->observer()->onMoveCompleteAccepted(m_peerAddr, label);
	m_state->transition(SW_AKE_PHASE_DONE, 0);
	onAuthComplete();
	stopChannel();
	return 0;
}

int SwSinkAkeSession::handleMoveCancelCommand(SwAkePacket *pkt)
{
	uint8_t label = pkt->exchKeyType();
	uint8_t found = 0;
	if (m_content != NULL)
		m_content->sessionTable().hasMoveSession(&found, m_peerAddr, label);
	int err = sendAckResponse(pkt, found ? 0x0F : 0x07);
	if (err == 0 && found && m_content != NULL && m_content->observer() != NULL)
		m_content->observer()->onMoveCancelReceived(m_peerAddr, label);
	return err;
}

int SwSinkAkeSession::handleRejectOrStatusResponse(SwAkePacket *pkt)
{
	uint8_t subfn = pkt->subfunction();
	uint8_t st = pkt->statusCode();
	int err = 1542;
	switch (subfn) {
	case SW_AKE_SUBFN_CHALLENGE:
		err = (st == 1) ? 1523 : ((st == 7) ? 1524 : 1542);
		break;
	case SW_AKE_SUBFN_RESPONSE:
		err = (st == 2) ? 1525 : ((st == 7) ? 1526 : 1542);
		break;
	case SW_AKE_SUBFN_SRM:
		err = (st == 7) ? 1527 : 1542;
		onSrmError(err, 1);
		return err;
	case SW_AKE_SUBFN_RTT_READY:
		err = (st == 7) ? 1528 : 1542;
		break;
	case SW_AKE_SUBFN_RTT_SETUP:
		err = (st == 7) ? 1531 : 1542;
		break;
	case SW_AKE_SUBFN_RTT_TEST:
		err = (st == 1) ? 1532 : ((st == 7) ? 1533 : 1542);
		break;
	case SW_AKE_SUBFN_MV_INIT:
		err = (st == 1) ? 1534 : ((st == 7) ? 1535 : 1542);
		break;
	case SW_AKE_SUBFN_MV_FINALIZE:
		err = (st == 1) ? 1537 : ((st == 7) ? 1538 : 1542);
		break;
	case SW_AKE_SUBFN_MV_COMPLETE:
		err = (st == 1) ? 1539 : ((st == 7) ? 1540 : 1542);
		break;
	default:
		err = 1;
		break;
	}
	onAkeTimeout(err);
	return err;
}

int SwSinkAkeSession::handleReceivedPacket(SwAkePacket *pkt)
{
	if (pkt == NULL)
		return 1;
	if (pkt->isRejectResponse())
		return handleRejectOrStatusResponse(pkt);
	if (pkt->isStatusCommand())
		return handleStatusCommand(pkt);

	switch (pkt->subfunction()) {
	case SW_AKE_SUBFN_CHALLENGE:
		return pkt->isResponse() ? handleChallengeResponse(pkt)
					 : handleChallengeCommand(pkt);
	case SW_AKE_SUBFN_RESPONSE:
		return pkt->isResponse() ? handleResponseResponse(pkt)
					 : handleResponseCommand(pkt);
	case SW_AKE_SUBFN_EXCHANGE_KEY:
		return handleExchangeKeyCommand(pkt);
	case SW_AKE_SUBFN_SRM:
		return pkt->isResponse() ? handleSrmResponse(pkt) : handleSrmCommand(pkt);
	case SW_AKE_SUBFN_RTT_READY:
		return handleRttReadyCommand(pkt);
	case SW_AKE_SUBFN_RTT_SETUP:
		return handleRttSetupCommand(pkt);
	case SW_AKE_SUBFN_RTT_TEST:
		return handleRttTestCommand(pkt);
	case SW_AKE_SUBFN_RTT_VERIFY:
		return handleRttVerifyCommand(pkt);
	case SW_AKE_SUBFN_RTT_VERIFY_READY:
		return handleRttCommand(pkt);
	case SW_AKE_SUBFN_MV_INIT:
		return handleMoveInitResponse(pkt);
	case SW_AKE_SUBFN_MV_FINALIZE:
		return handleMoveFinalizeResponse(pkt);
	case SW_AKE_SUBFN_MV_COMPLETE:
		return handleMoveCompleteResponse(pkt);
	case SW_AKE_SUBFN_MV_CANCEL:
		return handleMoveCancelCommand(pkt);
	default:
		return 0;
	}
}

/* protocol host constructor (0x8101FC76): four words, five zero dwords, two
 * mutexes, state/mode/kind and three zero words */
SwAkeProtocolHost::SwAkeProtocolHost(uint32_t a, uint32_t b, uint32_t c,
				     uint32_t d, uint8_t mode, uint8_t kind)
	: m_a(a), m_b(b), m_c(c), m_d(d), m_flags(0), m_r0(0), m_r1(0),
	  m_r2(0), m_r3(0), m_r4(0), m_mutex1(), m_mutex2(), m_cond(NULL),
	  m_mode(mode), m_kind(kind),
	  m_tracker(0), m_channel(0), m_unit(0)
{
}

extern "C" void swSessionReleaseObjectsCopy(void *self);
extern "C" void swSessionReleaseFieldsCopy(void *self);

SwAkeProtocolHost::~SwAkeProtocolHost()
{
	swSessionReleaseObjectsCopy(this);
	swSessionReleaseFieldsCopy(this);
}

extern "C" void swSessionLockedReleaseCopy(void *self);
extern "C" void *_ZN17SwAkeProtocolUnitC1Ejjjj(void *self, uint32_t value,
					      uint32_t a, uint32_t b,
					      uint32_t c);

/* host entry: (re)create the TCP channel and connect it to the host's
 * peer address (0x8101F6E2) */
__attribute__((used)) int SwAkeProtocolHost::process()
{
	if (m_channel != 0) {
		delete m_channel;
		m_channel = 0;
	}
	SwAkeTcpChannel *channel = new (std::nothrow) SwAkeTcpChannel();

	m_channel = channel;
	if (channel == NULL)
		return 2;
	return channel->connectTo(*(const SwNetAddress *)(uintptr_t)m_c);
}

__attribute__((used)) int SwAkeProtocolHost::stopUnit()
{
	int result = 0;
	SwMwContentSupport *support = NULL;
	int err = SwMwContentSupportCreate(&support);

	if (support != NULL) {
		SwContent *content = NULL;

		if (err == 0)
			content = ((SwContentSupport *)support)->content();
		if (content != NULL) {
			int sock = 0;

			if (m_channel != 0)
				err = m_channel
					      ->getSocketFd(&sock);
			else
				err = 1;
			if (err != 0) {
				result = 1;
			} else {
				SwSinkObserver *observer = content->observer();

				if (!observer->isValidConnection(sock))
					result = 1026;
			}
		} else {
			result = 1;
		}
	} else {
		result = 1;
	}
	return result;
}

/* RTT-setup request handling: reject when the tracker/unit are missing,
 * choose the response subfunction from the ake label and state mask, then
 * send the RTT-setup response (0x8101F452) */
extern "C" int _ZNK18SwAkeProcedureInfo8akeLabelEv(const void *self);
extern "C" int _ZN17SwAkeProtocolBase20sendRttSetupResponseEP11SwAkePacketh(
	void *self, SwAkePacket *pkt, unsigned char param);
extern "C" int swSessionClearAndNotifyCopy(void *self, int error);
extern "C" unsigned char g_swAkeSubfnParamNone;
extern "C" unsigned char g_swAkeSubfnParamOne;

__attribute__((used)) int SwAkeProtocolHost::sendRttSetup(SwAkePacket *pkt)
{
	if (m_tracker == 0 || m_unit == 0)
		return swSessionClearAndNotifyCopy(this, 1);
	unsigned char param = g_swAkeSubfnParamNone;

	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(
		    (const void *)(uintptr_t)m_b) != 0)
		param = g_swAkeSubfnParamOne;
	else if (m_tracker->stateMaskBit0() != 0)
		param = g_swAkeSubfnParamNone;
	else
		param = g_swAkeSubfnParamOne;
	int result = _ZN17SwAkeProtocolBase20sendRttSetupResponseEP11SwAkePacketh(
		(void *)m_unit, pkt, param);
	if (result != 0)
		return swSessionClearAndNotifyCopy(this, result);
	return result;
}

/* release the packet holder after dispatch; the original's type switch only
 * chooses between the virtual deleting destructor's value and zero, and every
 * caller ignores the result (0x8102010A) */
extern "C" int swSessionReleasePacketCopy(void *self, void *pkt);
extern "C" int swSessionPhaseBeginCopy(void *self);
extern "C" int swTrackerSetPhaseCopy(void *self, SwAkeStateMask *mask);

extern "C" int swSessionReleasePacketCopy(void *self, void *pkt)
{
	(void)self;
	if (pkt != NULL)
		delete (SwAkePacket *)pkt;
	return 0;
}

/* status-command arm: type mask 0x40 goes through the RTT-setup sender, every
 * other packet through the release helper and the error notifier (0x8102005E) */
__attribute__((used)) int SwAkeProtocolHost::dispatchStatusPacket(SwAkePacket *pkt)
{
	if (pkt->rawTypeMask() == 0x40ull) {
		sendRttSetup(pkt);
		if (pkt != NULL)
			delete pkt;
		return (int)(uintptr_t)pkt;
	}
	swSessionReleasePacketCopy(this, pkt);
	return swSessionClearAndNotifyCopy(this, 1);
}

/* begin the tracked phase when both the tracker and the phase word exist,
 * then release the packet (0x810200B8) */
__attribute__((used)) int SwAkeProtocolHost::dispatchPacketWithPhase(
	SwAkePacket *pkt)
{
	int result;

	if (m_tracker != 0 && m_r3 != 0)
		result = swSessionPhaseBeginCopy(this);
	else
		result = 1;
	if (result != 0) {
		swTrackerSetPhaseCopy((void *)m_tracker, m_r3);
		swSessionClearAndNotifyCopy(this, result);
	}
	return swSessionReleasePacketCopy(this, pkt);
}

/* move-packet handler: find the content/observer, test the session table by
 * address+label, then route through the unit dispatcher or a status response
 * (0x8101F4F4) */
extern "C" int SwMwContentSupportCreate(SwMwContentSupport **out);
extern "C" int swPtr3CEmitCopy1(void *self, unsigned char *out);
extern "C" int _ZN17SwAkeProtocolBase18sendStatusResponseEP11SwAkePacketh(
	void *self, SwAkePacket *pkt, unsigned char procedureFlags);

__attribute__((used)) int SwAkeProtocolHost::handleMovePacket(SwAkePacket *pkt)
{
	if (m_unit == 0) {
		swSessionClearAndNotifyCopy(this, 1);
		return 0;
	}
	SwMwContentSupport *support = NULL;
	int err = SwMwContentSupportCreate(&support);

	if (support == NULL || err != 0) {
		swSessionClearAndNotifyCopy(this, 1);
		return 0;
	}
	SwContent *content = ((SwContentSupport *)support)->content();
	if (content == NULL) {
		swSessionClearAndNotifyCopy(this, 1);
		return 0;
	}
	SwSinkObserver *observer = content->observer();
	if (observer == NULL) {
		swSessionClearAndNotifyCopy(this, 1);
		return 0;
	}
	int isMove = 0;
	uint8_t label = 0;

	if (swPtr3CEmitCopy1(pkt, &label) == 0) {
		uint8_t found = 0;

		if (content->sessionTable().hasMoveSession(
			    &found,
			    *(const SwNetAddress *)(uintptr_t)m_c,
			    label) == 0)
			isMove = found != 0;
	}
	int result;

	if (isMove)
		result = static_cast<SwAkeProtocolUnit *>(m_unit)
				 ->handlePacket(pkt, 1, 0);
	else
		result = _ZN17SwAkeProtocolBase18sendStatusResponseEP11SwAkePacketh(
			(void *)m_unit, pkt, 7);
	if (result != 0) {
		swSessionClearAndNotifyCopy(this, 1);
	} else if (isMove) {
		observer->onMoveCancelReceived(
			*(const SwNetAddress *)(uintptr_t)m_c, label);
	}
	return 0;
}

/* move-type arm of the unit dispatcher: type mask 0x800000000 goes through
 * handleMovePacket, everything else through the release helper (0x8101FFC0) */
__attribute__((used)) int SwAkeProtocolHost::dispatchMovePacket(
	SwAkePacket *pkt)
{
	if (pkt->rawTypeMask() == 0x800000000ull) {
		handleMovePacket(pkt);
		if (pkt != NULL)
			delete pkt;
		return (int)(uintptr_t)pkt;
	}
	swSessionReleasePacketCopy(this, pkt);
	return swSessionClearAndNotifyCopy(this, 1);
}

__attribute__((used)) int SwAkeProtocolHost::startUnit()
{
	if (m_channel == 0 || m_tracker == 0)
		return 1;
	swSessionLockedReleaseCopy(this);
	void *mem = ::operator new(32, std::nothrow);
	SwAkeProtocolUnit *unit = NULL;

	if (mem != NULL)
		unit = (SwAkeProtocolUnit *)_ZN17SwAkeProtocolUnitC1Ejjjj(
			mem, (uint32_t)(uintptr_t)this,
			(uint32_t)(uintptr_t)m_channel, m_b,
			(uint32_t)(uintptr_t)m_tracker);
	m_unit = unit;
	if (m_unit == 0)
		return 2;
	return static_cast<SwAkeProtocolUnit *>(m_unit)->process();
}

/* ---- SwSinkAuthThread ---- */

SwSinkAuthThread::SwSinkAuthThread()
	: SwWorkerThreadBase(TYPE_SINK_AUTH), m_content(NULL), m_peerAddr(), m_mode(0),
	  m_config(s_swSinkDefaultConfig), m_channel(NULL), m_session(NULL), m_keepRunning(1),
	  m_isMoveAuth(0), m_isMoveSubOp(0), m_isMoveFinalize(0), m_hasMoveMsg(0),
	  m_hasMoveCompleteLabel(0), m_moveCompleteLabel(0),
	  m_sessionId(0xFFFFFFFFu), m_lock()
{
	SwMwMoveMessageInit(&m_moveMsg);
	swClearB0FieldsCopy(this);
	swClearDcDdCopy(this);
}

SwSinkAuthThread::SwSinkAuthThread(uint8_t isMoveAuth, uint8_t isMoveSubOp,
				   uint8_t isMoveFinalize)
	: SwWorkerThreadBase(TYPE_SINK_AUTH), m_content(NULL), m_peerAddr(), m_mode(0),
	  m_config(s_swSinkDefaultConfig), m_channel(NULL), m_session(NULL), m_keepRunning(1),
	  m_isMoveAuth(isMoveAuth), m_isMoveSubOp(isMoveSubOp),
	  m_isMoveFinalize(isMoveFinalize), m_hasMoveMsg(0),
	  m_hasMoveCompleteLabel(0), m_moveCompleteLabel(0),
	  m_sessionId(0xFFFFFFFFu), m_lock()
{
	SwMwMoveMessageInit(&m_moveMsg);
	swClearB0FieldsCopy(this);
	swClearDcDdCopy(this);
}

SwSinkAuthThread::~SwSinkAuthThread()
{
	if (isRunning())
		cancel(0);
	join();
	cleanupChannelAndSession();
	SwMwMoveMessageDone(&m_moveMsg);
}

void SwSinkAuthThread::stop()
{
	cancel(0);
}

bool SwSinkAuthThread::isRunning()
{
	return !isStopped();
}

const SwNetAddress &SwSinkAuthThread::peerAddress() const
{
	return m_peerAddr;
}

bool SwSinkAuthThread::isMoveCapable() const
{
	return true;
}

SwSinkAkeSession *SwSinkAuthThread::session() const
{
	return m_session;
}

bool SwSinkAuthThread::matchesSessionId(const uint32_t *id) const
{
	return *id == m_sessionId;
}

void SwSinkAuthThread::cleanupChannelAndSession()
{
	SwScopedLock guard;
	guard.lock(m_lock);
	if (m_session != NULL) {
		m_session->cancelSession();
		delete m_session;
		m_session = NULL;
	}
	if (m_channel != NULL) {
		delete m_channel;
		m_channel = NULL;
	}
}

int SwSinkAuthThread::configure(SwContent *content, const SwNetAddress &addr,
				uint32_t mode, const SwAkeConfig &config)
{
	if (!addr.isValid())
		return 5;
	m_content = content;
	m_peerAddr.set(addr.host(), addr.port());
	m_mode = mode;
	m_config = config;
	if (m_channel != NULL) {
		delete m_channel;
		m_channel = NULL;
	}
	m_channel = new (std::nothrow) SwAkeTcpChannel();
	if (m_channel == NULL)
		return 2;
	if (m_isMoveSubOp) {
		m_sessionId = 0xFFFFFFFFu;
		return 0;
	}
	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
		return 1;
	return dev->openSinkSession(&m_sessionId, m_peerAddr, m_mode,
				    m_isMoveAuth ? 1 : 0);
}

int SwSinkAuthThread::configureWithId(uint32_t *outSessionId, SwContent *content,
				      const SwNetAddress &addr, uint32_t mode,
				      const SwAkeConfig &config)
{
	int err = configure(content, addr, mode, config);
	if (outSessionId != NULL)
		*outSessionId = (err == 0) ? m_sessionId : 0;
	return err;
}

int SwSinkAuthThread::configureMoveFinalize(SwContent *content, const SwNetAddress &addr,
					    uint32_t mode, const SwAkeConfig &config,
					    const struct SwMwMoveMessage *msg)
{
	if (msg != NULL) {
		m_moveMsg = *msg;
		m_hasMoveMsg = 1;
	}
	return configure(content, addr, mode, config);
}

int SwSinkAuthThread::configureMoveComplete(SwContent *content, const SwNetAddress &addr,
					    uint32_t mode, const SwAkeConfig &config,
					    uint8_t label)
{
	m_moveCompleteLabel = label;
	m_hasMoveCompleteLabel = 1;
	return configure(content, addr, mode, config);
}

void SwSinkAuthThread::cancel(int reason)
{
	SwScopedLock guard;
	guard.lock(m_lock);
	if (!isStopped()) {
		m_keepRunning = 0;
		if (m_result == 0 && reason != 0)
			m_result = reason;
		if (m_session != NULL)
			m_session->stopChannel();
		if (m_channel != NULL)
			m_channel->cancel();
	}
}

int SwSinkAuthThread::run()
{
	int err = 0;
	bool sessionStarted = false;

	if (m_content == NULL || !m_peerAddr.isValid())
		err = 4;
	if (m_session != NULL)
		err = 8;

	if (err == 0) {
		if (m_channel == NULL) {
			err = 2;
		} else {
			err = m_channel->connectTo(m_peerAddr, 5000);
			if (err == 0) {
				if (!m_keepRunning) {
					err = 1026;
				} else if (m_content->observer() != NULL) {
					SwNetAddress peer;
					m_channel->getPeerAddress(peer);
					if (!m_content->observer()->isValidConnection(0))
						err = 1026;
				}
			}
			if (err == 0 && !m_keepRunning)
				err = 8;
			if (err == 0) {
				if (m_isMoveAuth) {
					m_session = new (std::nothrow) SwSinkAkeSession(
						m_isMoveSubOp, m_isMoveFinalize,
						m_sessionId, m_config, m_channel,
						m_content,
						(uint8_t)m_sessionId, 0);
				} else {
					m_session = new (std::nothrow) SwSinkAkeSession(
						m_isMoveSubOp, m_isMoveFinalize,
						m_sessionId, m_config, m_channel,
						m_content, 0);
				}
				if (m_session == NULL) {
					err = 2;
				} else {
					err = m_session->attachThread(this);
					if (err == 0) {
						if (!m_keepRunning) {
							m_session->stopChannel();
							err = 8;
						} else {
							sessionStarted = true;
							if (m_isMoveSubOp) {
								if (m_isMoveFinalize) {
									if (m_hasMoveMsg) {
										err = m_session->runMoveFinalize(
											&m_moveMsg, 4, 8);
									} else {
										sessionStarted = false;
										err = 4;
									}
								} else if (m_hasMoveCompleteLabel) {
									err = m_session->runMoveComplete(
										m_moveCompleteLabel, 4, 8);
								} else {
									sessionStarted = false;
									err = 4;
								}
							} else {
								err = m_session->runAuth(4, 8);
							}
						}
					}
				}
			}
		}

		if (err != 0) {
			if (!m_isMoveSubOp &&
			    (m_session == NULL || !m_session->isAuthenticated())) {
				SdiDevice *dev = NULL;
				if (SdiDevice::getInstance(&dev) == 0 && dev != NULL)
					dev->closeSession(m_sessionId);
			}
			cleanupChannelAndSession();
		}
	}

	if (!sessionStarted && m_content != NULL && m_content->observer() != NULL) {
		if (m_isMoveSubOp) {
			if (m_isMoveFinalize && m_hasMoveMsg)
				m_content->observer()->onMoveFinalizeFailed(
					m_peerAddr, m_moveMsg.label, err);
			else if (!m_isMoveFinalize && m_hasMoveCompleteLabel)
				m_content->observer()->onMoveCompleteFailed(
					m_peerAddr, m_moveCompleteLabel, err);
		} else if (m_isMoveAuth) {
			m_content->observer()->onMoveAuthFailed(m_peerAddr, m_sessionId, err);
		} else {
			m_content->observer()->onLegacySinkAuthFailed(m_peerAddr, err);
			m_content->observer()->onSinkAuthFailed(m_peerAddr, m_sessionId, err);
		}
	}

	cleanupChannelAndSession();
	m_result = err;
	return err;
}

/* ---- SwAkeProtocolHost state machine entries (0x8101F074/0x8101F946/0x8101FF0C) ---- */

extern "C" int swSessionStateReinitCopy(void *self);
extern "C" void swSessionAbortBroadcastCopy(void *self);

extern "C" void *swAkeChallengeCreatorCopy4(
	void *self, uint32_t r1word, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned short stack8c, unsigned char stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8);

extern "C" void *swAkeChallengeCreatorCopy7(
	void *self, uint32_t r1word, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned char stack8c, unsigned short stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8, unsigned char stackbc, unsigned char stackc0);

extern "C" int swPacketBuildTriple26Copy01(void *self);
extern "C" int swPacketBuildTriple27Copy01(void *self);
extern "C" int swAkePacketDestroy06(void *self);
extern "C" int swAkePacketDestroy09(void *self);

__attribute__((used)) int SwAkeProtocolHost::startSession()
{
	if (m_tracker == 0 || m_r1 == 0 || m_r4 == 0)
		return 1;
	swSessionLockedReleaseCopy(this);
	if (m_channel != 0) {
		delete m_channel;
		m_channel = 0;
	}
	int err = process();
	if (err == 0)
		err = startUnit();
	if (err == 0)
		err = stopUnit();
	if (err == 0)
		err = sendMoveKey();
	if (err != 0)
		return err;
	if (m_unit == 0)
		return 1;
	if (m_mode != 0)
		swTrackerSetPhaseCopy((void *)m_tracker, m_r4);
	else
		swTrackerSetPhaseCopy((void *)m_tracker, m_r1);
	return m_unit->readerRun();
}

__attribute__((used)) int SwAkeProtocolHost::runStep()
{
	int err = startSession();

	if (err == 0 && m_flags != 0) {
		SwSinkCkcThread *outer = (SwSinkCkcThread *)(uintptr_t)m_d;

		if (m_mutex2.lock()) {
			if (m_cond != NULL && outer->isRunning())
				m_cond->wait(60000);
			m_mutex2.unlock();
		}
		if (outer->isBusy())
			return startSession();
	}
	return err;
}

__attribute__((used)) int SwAkeProtocolHost::sendMoveKey()
{
	if (m_unit == 0)
		return 1;
	SwSinkCkcThread *outer = (SwSinkCkcThread *)(uintptr_t)m_d;
	int sessionId = 0;
	uint8_t haveSession = (uint8_t)outer->getSessionData(&sessionId);

	if (haveSession == 0)
		return 0;
	outer->nextCounter();

	uint8_t mac10[10];
	uint8_t nonce8[8];
	memset(mac10, 0, sizeof(mac10));
	memset(nonce8, 0, sizeof(nonce8));

	SdiDevice *dev = NULL;
	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
		return 1;
	int err = dev->genMoveKey(mac10, nonce8, (uint8_t)sessionId,
				  outer->counter());
	if (err != 0)
		return err;

	SwAkeProtocolBase *unit = m_unit;
	uint32_t counterValue = (uint32_t)(uintptr_t)outer->counter();

	if (m_mode != 0) {
		uint32_t pkt[20];
		swAkeChallengeCreatorCopy7(
			pkt, (uint32_t)(uintptr_t)nonce8, counterValue,
			(uint32_t)(uintptr_t)mac10, m_kind, 1, 35,
			0xFE, 0xCA, 0x0E, 0x0E, 36, 0x00, 0x1A, 0x1B, 0x00,
			0x08, 15, haveSession);
		err = swPacketBuildTriple27Copy01(pkt);
		if (err == 0) {
			err = unit->ownerRun(pkt);
			if (err != 0)
				err = 1503;
		}
		swAkePacketDestroy09(pkt);
	} else {
		uint32_t pkt[18];
		swAkeChallengeCreatorCopy4(
			pkt, (uint32_t)(uintptr_t)nonce8, counterValue,
			(uint32_t)(uintptr_t)mac10, 1, 34,
			0xFE, 0xCA, 0x0E, 0x0E, 19, 0x00, 0x00, 0x00, 0x2F,
			0x08, 15);
		err = swPacketBuildTriple26Copy01(pkt);
		if (err == 0) {
			err = unit->ownerRun(pkt);
			if (err != 0)
				err = 1502;
		}
		swAkePacketDestroy06(pkt);
	}
	return err;
}

/* ---- SwSinkCkcThread ---- */

SwSinkCkcThread::SwSinkCkcThread(SwTransfer *owner, uint32_t addr,
				 uint32_t config, uint32_t iface,
				 SwFlagPair *flags, uint8_t isMove,
				 uint8_t moveLabel)
	: SwThread(TYPE_SINK_CKC), m_owner(owner), m_addr(addr),
	  m_config(config), m_iface(iface), m_flags(flags), m_host(NULL),
	  m_running(1), m_busy(0), m_isMove(isMove), m_moveLabel(moveLabel)
{
	memset(m_counter, 0, sizeof(m_counter));
}

SwSinkCkcThread::~SwSinkCkcThread()
{
	if (!isStopped())
		stopCkc();
	join();
	if (m_host != NULL) {
		delete m_host;
		m_host = NULL;
	}
}

int SwSinkCkcThread::configureStream()
{
	SdiDevice *dev = NULL;

	if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
		return 1;
	return dev->getRandom(m_counter, sizeof(m_counter));
}

int SwSinkCkcThread::init()
{
	if (m_host != NULL) {
		delete m_host;
		m_host = NULL;
	}
	m_host = new (std::nothrow) SwAkeProtocolHost(
		m_iface, m_config, m_addr, (uint32_t)(uintptr_t)this,
		m_isMove, m_moveLabel);
	if (m_host == NULL)
		return 2;
	return configureStream();
}

void SwSinkCkcThread::stopCkc()
{
	m_running = 0;
	if (m_host != NULL)
		swSessionAbortBroadcastCopy(m_host);
	if (m_condMutex.lock()) {
		if (m_cond != NULL)
			m_cond->signal();
		m_condMutex.unlock();
	}
}

int SwSinkCkcThread::nextCounter()
{
	for (int i = 7; i >= 0; --i) {
		if (m_counter[i] != 0xFF) {
			++m_counter[i];
			break;
		}
		m_counter[i] = 0;
	}
	return 0;
}

int SwSinkCkcThread::getSessionData(int *out)
{
	SwTransfer *owner = m_owner;

	if (owner == NULL) {
		if (out != NULL)
			*out = 0;
		return 0;
	}
	return owner->sessionIdForCkc(out);
}

int SwSinkCkcThread::step()
{
	int err;

	if (!m_running) {
		err = 8;
	} else {
		m_busy = 1;
		if (m_host == NULL) {
			err = 4;
		} else {
			err = swSessionStateReinitCopy(m_host);
			if (err == 0)
				err = m_host->runStep();
		}
	}
	if (err != 0 && m_host != NULL)
		swSessionAbortBroadcastCopy(m_host);
	return err;
}

int SwSinkCkcThread::run()
{
	uint8_t first = 0;
	uint8_t second = 0;
	int err = 0;

	while (m_running) {
		if (m_flags != NULL && m_flags->first()) {
			m_flags->clearFirst();
			first = 1;
		} else if (m_flags != NULL && m_flags->second()) {
			m_flags->clearSecond();
			second = 1;
		}
		if ((first | second) != 0) {
			first = 0;
			second = 0;
			err = step();
			if (err != 0) {
				if (m_running) {
					m_running = 0;
					if (m_owner != NULL)
						m_owner->startMove(1501);
				} else {
					err = 0;
				}
			}
		} else if (err == 0) {
			if (m_condMutex.lock()) {
				if (m_cond != NULL) {
					err = m_cond->wait(50);
					if (err == 9)
						err = 0;
				} else {
					err = 1;
				}
				if (!m_condMutex.unlock())
					err = 1;
			} else {
				err = 1;
			}
			if (err != 0)
				m_running = 0;
		}
	}
	m_result = err;
	return err;
}

/* move-session state block at +366/+372..+401 */
/* the move state block the sink keeps in its derived fields: a present flag,
 * the state byte and the three move-message blocks */
struct SwSinkMoveStateBlock {
	unsigned char m_object[366];	/* derived fields below the block */
	unsigned char present;		/* +366 */
	unsigned char m_blockPadding[5];/* +367 */
	unsigned char m_stateValue;	/* +372 */
	unsigned char moveBlockLow[8];	/* +373 */
	unsigned char moveBlockMid[10];	/* +381 */
	unsigned char moveBlockHigh[10];/* +391 */
};

extern "C" int swSinkClearMoveStateCopy(void *self)
{
	struct SwSinkMoveStateBlock *view = (struct SwSinkMoveStateBlock *)self;

	view->m_stateValue = 0;
	memset(view->moveBlockLow, 0, 8);
	memset(view->moveBlockMid, 0, 10);
	memset(view->moveBlockHigh, 0, 10);
	view->present = 0;
	return 0;
}

extern "C" extern "C" int swSinkLoadMoveStateCopy(void *self, const unsigned char *src)
{
	struct SwSinkMoveStateBlock *view = (struct SwSinkMoveStateBlock *)self;

	view->m_stateValue = src[4];
	memcpy(view->moveBlockLow, src + 5, 8);
	memcpy(view->moveBlockMid, src + 13, 10);
	memcpy(view->moveBlockHigh, src + 23, 10);
	view->present = 1;
	return 1;
}

extern "C" int swSinkSetMoveStateCopy(void *self, unsigned char value)
{
	struct SwSinkMoveStateBlock *view = (struct SwSinkMoveStateBlock *)self;

	swSinkClearMoveStateCopy(self);
	view->m_stateValue = value;
	view->present = 1;
	return 1;
}

/* the move-session fields the sink callbacks read */
struct SwMoveSessionFields {
	unsigned char m_sessionPrefix[4];
	unsigned int sessionId;		/* +0x04 */
	unsigned char isMove;		/* +0x08 */
	unsigned char m_sessionSpareA[0x24 - 0x09];
	unsigned int keyType;		/* +0x24 */
	unsigned char m_sessionSpareB[0x2c - 0x28];
	void *state;			/* +0x2c */
	unsigned char m_sessionSpareC[0x40 - 0x30];
	void *certA;			/* +0x40 */
	void *certB;			/* +0x44 */
	const unsigned char *nonce;	/* +0x48 */
	const void *pubkey;		/* +0x4c */
	unsigned char m_sessionSpareD[0x64 - 0x50];
	void *packet;			/* +0x64 */
	unsigned char m_sessionSpareE[0xa8 - 0x68];
	unsigned int phaseLegacy;	/* +0xa8 */
	unsigned char m_sessionSpareF[0x138 - 0xac];
	unsigned int phaseSrm;		/* +0x138 */
	unsigned char m_sessionSpareG[0x144 - 0x13c];
	unsigned int phaseMove;		/* +0x144 */
};

struct SwMoveSessionVtbl {
	void *offsetToTop;
	void *typeInfo;
	int (*onAuthError)(void *self, int err, int sendStatus);
};

struct SwMovePacketVtbl {
	void *slots[15];
	int (*getPayload)(void *self, void **ptr, unsigned int *len);
};

struct SwMovePayload {
	unsigned char first[43];
	unsigned char signature[1];
};

extern "C" int swTrackerSetPhaseCopy(void *self, SwAkeStateMask *mask);
extern "C" const uint32_t g_swNonceSize;

extern "C" int swMoveContinuationCopy(void *self)
{
	struct SwMoveSessionFields *view = (struct SwMoveSessionFields *)self;
	struct SwMoveSessionVtbl *vtbl =
		(struct SwMoveSessionVtbl *)*(void **)self;
	unsigned char flagA = 0;
	unsigned char flagB = 0;
	int err;

	if (view->certA == NULL || view->certB == NULL || view->state == NULL ||
	    view->phaseLegacy == 0 || view->phaseSrm == 0 || view->phaseMove == 0 ||
	    view->packet == NULL || view->nonce == NULL || view->pubkey == NULL) {
		vtbl->onAuthError(self, 1, 1);
		return 0;
	}
	err = ((SwCert *)view->certA)->getKpFlag(&flagA);
	if (err == 0)
		err = ((SwCert *)view->certB)->getKpFlag(&flagB);
	if (err == 0) {
		if (flagA != 0 && flagB != 0)
			swTrackerSetPhaseCopy(view->state, (SwAkeStateMask *)view->phaseLegacy);
		else if (view->isMove != 0)
			swTrackerSetPhaseCopy(view->state, (SwAkeStateMask *)view->phaseMove);
		else
			swTrackerSetPhaseCopy(view->state, (SwAkeStateMask *)view->phaseSrm);
	}
	if (err == 0) {
		SwPubKey *pubKey = NULL;
		void *payload = NULL;
		unsigned int payloadLen = 0;

		err = ((SwCert *)view->certB)->getPubKey(&pubKey);
		if (err == 0) {
			struct SwMovePacketVtbl *pktVtbl =
				(struct SwMovePacketVtbl *)*(void **)view->packet;
			err = pktVtbl->getPayload(view->packet, &payload,
						  &payloadLen);
		}
		if (err == 0) {
			unsigned char signBuf[59];

			memset(signBuf, 0, sizeof(signBuf));
			if (payload != NULL && pubKey != NULL) {
				SdiDevice *dev = NULL;

				memcpy(signBuf, view->nonce, g_swNonceSize);
				memcpy(signBuf + g_swNonceSize, payload, 43);
				if (SdiDevice::getInstance(&dev) != 0 || dev == NULL)
					err = 1;
				else
					err = dev->verifySignature(
						signBuf, 59,
						((struct SwMovePayload *)payload)->signature,
						pubKey);
				if (err == 0) {
					dev = NULL;
					if (SdiDevice::getInstance(&dev) != 0 ||
					    dev == NULL)
						err = 1;
					else
						err = dev->setRemoteKey(
							(unsigned char)view->sessionId,
							(unsigned char)view->keyType,
							view->pubkey, payload);
				}
			} else {
				err = 1;
			}
		}
	}
	if (err != 0) {
		if (err == 10001)
			err = 1560;
		vtbl->onAuthError(self, err, 1);
	}
	return 0;
}

struct SwMovePending {
	unsigned char m_sessionPrefix[0x68];
	void *pending;			/* +0x68 */
};

struct SwMovePendingVtbl {
	void *offsetToTop;
	void *typeInfo;
	void (*destroy)(void *self);
};

extern "C" int swMovePacketDispatchCopy(void *self, void *pkt)
{
	struct SwMovePending *view = (struct SwMovePending *)self;

	if (pkt == NULL) {
		struct SwMoveSessionVtbl *vtbl =
			(struct SwMoveSessionVtbl *)*(void **)self;

		return vtbl->onAuthError(self, 1, 1);
	}
	if (view->pending != NULL) {
		struct SwMovePendingVtbl *pendingVtbl =
			(struct SwMovePendingVtbl *)*(void **)view->pending;

		pendingVtbl->destroy(view->pending);
		view->pending = NULL;
	}
	view->pending = pkt;
	return swMoveContinuationCopy(self);
}

extern "C" int swMoveRspContinueCopy(void *self)
{
	return swMoveContinuationCopy(self);
}

struct SwMoveInitCheck {
	unsigned char m_sessionPrefix[0x2c];
	void *state;			/* +0x2c */
	unsigned char m_sessionSpare[0x120 - 0x30];
	unsigned int phaseCode;		/* +0x120 */
};

extern "C" int swMoveInitCheckCopy(void *self)
{
	struct SwMoveInitCheck *view = (struct SwMoveInitCheck *)self;

	if (view->state != NULL && view->phaseCode != 0)
		return swTrackerSetPhaseCopy(view->state, (SwAkeStateMask *)view->phaseCode);
	{
		struct SwMoveSessionVtbl *vtbl =
			(struct SwMoveSessionVtbl *)*(void **)self;

		return vtbl->onAuthError(self, 1, 1);
	}
}

struct SwMovePacketTypeVtbl {
	void *slots[17];
	unsigned long long (*getTypeMask)(void *self);
};

struct SwMovePacketDestroyVtbl {
	void *offsetToTop;
	void *typeInfo;
	int (*destroy)(void *self);
};

struct SwMoveSessionBaseVtbl {
	void *slots[16];
	int (*baseHandler)(void *self, void *pkt);
};

extern "C" int swMoveDispatcherCopy(void *self, void *pkt)
{
	struct SwMovePacketTypeVtbl *pktVtbl;
	struct SwMovePacketDestroyVtbl *destroyVtbl;
	unsigned long long type;

	if (pkt == NULL)
		return 0;
	pktVtbl = (struct SwMovePacketTypeVtbl *)*(void **)pkt;
	type = pktVtbl->getTypeMask(pkt);
	switch (type) {
	case 0x10000ULL:
		return ((SwSinkAkeSession *)self)->callChallengeResponse(
			(SwAkePacket *)pkt);
	case 0x20000ULL:
		return swMovePacketDispatchCopy(self, pkt);
	case 0x80000ULL:
		return ((SwSinkAkeSession *)self)->handleSrmResponse(
			(SwAkePacket *)pkt);
	case 0x100000ULL:
	case 0x200000ULL:
	case 0x400000ULL:
	case 0x20000000ULL:
	case 0x80000000ULL:
	case 0x20000000000ULL:
		destroyVtbl = (struct SwMovePacketDestroyVtbl *)*(void **)pkt;
		return destroyVtbl->destroy(pkt);
	case 0x2000000ULL:
		swMoveInitCheckCopy(self);
		destroyVtbl = (struct SwMovePacketDestroyVtbl *)*(void **)pkt;
		return destroyVtbl->destroy(pkt);
	case 0x8000ULL:
		swMoveRspContinueCopy(self);
		destroyVtbl = (struct SwMovePacketDestroyVtbl *)*(void **)pkt;
		return destroyVtbl->destroy(pkt);
	case 0x4000000000ULL:
		((SwSinkAkeSession *)self)->callMoveInitResponse(
			(SwAkePacket *)pkt);
		destroyVtbl = (struct SwMovePacketDestroyVtbl *)*(void **)pkt;
		return destroyVtbl->destroy(pkt);
	case 0x40000000000ULL:
		((SwSinkAkeSession *)self)->callMoveFinalizeResponse(
			(SwAkePacket *)pkt);
		destroyVtbl = (struct SwMovePacketDestroyVtbl *)*(void **)pkt;
		return destroyVtbl->destroy(pkt);
	case 0x80000000000ULL:
		((SwSinkAkeSession *)self)->callMoveCompleteResponse(
			(SwAkePacket *)pkt);
		destroyVtbl = (struct SwMovePacketDestroyVtbl *)*(void **)pkt;
		return destroyVtbl->destroy(pkt);
	default:
		break;
	}
	if (type != 0x80000000000ULL) {
		struct SwMoveSessionBaseVtbl *baseVtbl =
			(struct SwMoveSessionBaseVtbl *)*(void **)self;

		baseVtbl->baseHandler(self, pkt);
		return ((SwSinkAkeSession *)self)->callBaseErrorDispatch(1);
	}
	((SwSinkAkeSession *)self)->callMoveCompleteResponse((SwAkePacket *)pkt);
	destroyVtbl = (struct SwMovePacketDestroyVtbl *)*(void **)pkt;
	return destroyVtbl->destroy(pkt);
}

/* CKC label/request helpers (AKE session view) */
struct SwCkcLabel {
	unsigned char m_sessionPrefix[0xd0];
	unsigned short label;		/* +0xd0 */
};

struct SwCkcLabelVtbl {
	void *slots[5];
	int (*apply)(void *self, int one);
};

extern "C" int swCkcSetLabelCopy(void *self, unsigned int value)
{
	struct SwCkcLabel *view = (struct SwCkcLabel *)self;
	struct SwCkcLabelVtbl *vtbl =
		(struct SwCkcLabelVtbl *)*(void **)self;

	if (value > 0x3FF)
		return 5;
	view->label = (unsigned short)value;
	return vtbl->apply(self, 1);
}

struct SwCkcRequestVtbl {
	void *slots[6];
	int (*request)(void *self, void *arg, int one);
};

extern "C" int swCkcRequestCopy(void *self, void *arg)
{
	struct SwCkcRequestVtbl *vtbl =
		(struct SwCkcRequestVtbl *)*(void **)self;

	if (arg == NULL)
		return 5;
	return vtbl->request(self, arg, 1);
}

struct SwStatusPacketVtbl {
	void *slots[15];
	int (*getStatus)(void *self, unsigned char *out);
};

struct SwStatusSessionVtbl {
	void *offsetToTop;
	void *typeInfo;
	void *thirdSlot;
	int (*onAuthError)(void *self, int err, int sendStatus);
	void *slot4To15[12];
	void (*handleReceived)(void *self, void *pkt);
};

extern "C" int swSinkStatusDispatchCopy(void *self, void *pkt)
{
	struct SwStatusSessionVtbl *sessionVtbl =
		(struct SwStatusSessionVtbl *)*(void **)self;
	struct SwStatusPacketVtbl *pktVtbl =
		(struct SwStatusPacketVtbl *)*(void **)pkt;
	unsigned char status = 0;
	int got = pktVtbl->getStatus(pkt, &status);

	sessionVtbl->handleReceived(self, pkt);
	if (got != 0) {
		int err;
		int authError = 0;

		switch (status) {
		case 1: err = 1543; break;
		case 2: err = 1544; break;
		case 4: authError = 1; err = 1545; break;
		case 0x80: err = 1546; break;
		case 0xC0: err = 1547; break;
		case 0xFF: err = 1548; break;
		case 0x91: err = 1549; break;
		case 0x90: err = 1550; break;
		case 0xA0: err = 1553; break;
		case 0x28: err = 1554; break;
		case 0x22: err = 1555; break;
		case 0x23: err = 1556; break;
		default: err = 1; break;
		}
		if (authError != 0)
			sessionVtbl->onAuthError(self, err, 1);
		else
			((SwSinkAkeSession *)self)->callSendAckCode(
				(unsigned int)err);
	} else {
		((SwSinkAkeSession *)self)->callOnAuthCompleteDirect();
	}
	return 0;
}
