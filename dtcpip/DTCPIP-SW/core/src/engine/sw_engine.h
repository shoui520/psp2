/*
 * DTCPIP-SW core protocol engine:
 *   - SwSinkObserver (ABI-compatible with SwMwManagerSinkSlots vtable)
 *   - SwAkeConfig, SwAkeProcedureInfo, SwAkeStateMask, SwAkeStateTracker
 *   - SwAkeSessionTable (normal sink + move sink authenticated session registries)
 *   - SwAkeSessionBase, SwSinkAkeSession, SwSinkAuthThread, SwSinkCkcThread
 *   - SwContent, SwTransfer, SwContentManager, SwContentSupport
 */

#ifndef SW_ENGINE_H
#define SW_ENGINE_H

#include "../osal/sw_osal_cpp.h"
#include "../sdi/sw_sdi.h"
#include "../common/sw_cert_srm.h"
#include "../ake/sw_ake_packet.h"
#include "../ake/sw_ake_transport.h"
#include "../ake/sw_ake_protocol.h"

#include "../../../../DTCPIP-MW/Src/Mw/SwMwContent.h"
#include "../../../../DTCPIP-MW/Src/Mw/SwMwManager.h"

/* ---- SwSinkObserver (16-slot callback interface matching SwMwManagerSinkSlots) ---- */
class SwSinkObserver {
public:
	virtual void destroy() = 0;							/* 0x00 */
	virtual void dispose() = 0;							/* 0x04 */
	virtual void onLegacySinkAuthSuccess(const SwNetAddress &addr) = 0;		/* 0x08 */
	virtual void onLegacySinkAuthFailed(const SwNetAddress &addr, int err) = 0;	/* 0x0C */
	virtual void onSinkSrmTxFailed(const SwNetAddress &addr, int err) = 0;		/* 0x10 */
	virtual bool isValidConnection(int sock) = 0;					/* 0x14 */
	virtual void onSrmUpdated(const SwNetAddress &addr, const void *data,
				  size_t len) = 0;					/* 0x18 */
	virtual void onMoveAuthSucceeded(const SwNetAddress &addr,
					 uint32_t sessionId) = 0;			/* 0x1C */
	virtual void onMoveAuthFailed(const SwNetAddress &addr, uint32_t sessionId,
				      int err) = 0;					/* 0x20 */
	virtual void onMoveFinalizeAccepted(const SwNetAddress &addr,
					    uint8_t label) = 0;				/* 0x24 */
	virtual void onMoveFinalizeFailed(const SwNetAddress &addr, uint8_t label,
					  int err) = 0;					/* 0x28 */
	virtual void onMoveCompleteAccepted(const SwNetAddress &addr,
					    uint8_t label) = 0;				/* 0x2C */
	virtual void onMoveCompleteFailed(const SwNetAddress &addr, uint8_t label,
					  int err) = 0;					/* 0x30 */
	virtual void onMoveCancelReceived(const SwNetAddress &addr,
					  uint8_t label) = 0;				/* 0x34 */
	virtual void onSinkAuthSuccess(const SwNetAddress &addr,
				       uint32_t sessionId) = 0;				/* 0x38 */
	virtual void onSinkAuthFailed(const SwNetAddress &addr, uint32_t sessionId,
				      int err) = 0;					/* 0x3C */
};

/* ---- SwAkeConfig (AKE procedure/key-exchange configuration) ---- */
class SwAkeConfig {
public:
	SwAkeConfig(uint8_t akeProc = 4, uint8_t exchKeyType = 8, uint8_t versionFlag = 1);
	SwAkeConfig(const SwAkeConfig &other);
	virtual ~SwAkeConfig();

	SwAkeConfig &operator=(const SwAkeConfig &other);

	uint8_t akeProcedure() const { return m_akeProcedure; }
	__attribute__((always_inline)) uint8_t exchangeKeyType() const
	{
		return m_exchKeyType;
	}
	uint8_t versionFlag() const { return m_versionFlag; }

private:
	uint8_t m_akeProcedure;
	uint8_t m_exchKeyType;
	uint8_t m_versionFlag;
};

/* ---- SwAkeProcedureInfo (negotiated AKE procedure + label state) ---- */
class SwAkeProcedureInfo {
public:
	SwAkeProcedureInfo();
	virtual ~SwAkeProcedureInfo();

	int set(uint8_t akeProc, uint8_t exchKeyType, uint8_t akeLabel);
	void setMove(uint8_t akeLabel);

	uint8_t akeProcedure() const;
	uint8_t exchangeKeyType() const;
	uint8_t akeLabel() const { return m_akeLabel; }
	uint8_t isMove() const;

public:
	uint8_t m_akeProcedure;
	uint8_t m_exchKeyType;
	uint8_t m_akeLabel;
	uint8_t m_isMove;
};

/* ---- SwAkeStateMask / SwAkeStateTracker ---- */
enum SwAkePhase {
	SW_AKE_PHASE_IDLE = 0,
	SW_AKE_PHASE_AUTH_START,
	SW_AKE_PHASE_WAIT_CHALLENGE_RSP,
	SW_AKE_PHASE_WAIT_CHALLENGE_CMD,
	SW_AKE_PHASE_WAIT_RESPONSE_CMD,
	SW_AKE_PHASE_WAIT_RESPONSE_RSP,
	SW_AKE_PHASE_WAIT_EXCHANGE_KEY_CMD,
	SW_AKE_PHASE_WAIT_RTT_READY,
	SW_AKE_PHASE_WAIT_RTT_SETUP,
	SW_AKE_PHASE_WAIT_RTT_TEST,
	SW_AKE_PHASE_WAIT_RTT_VERIFY,
	SW_AKE_PHASE_WAIT_SRM_CMD,
	SW_AKE_PHASE_WAIT_SRM_RSP,
	SW_AKE_PHASE_WAIT_MV_INIT_RSP,
	SW_AKE_PHASE_WAIT_MV_FINALIZE_RSP,
	SW_AKE_PHASE_WAIT_MV_COMPLETE_RSP,
	SW_AKE_PHASE_DONE,
	SW_AKE_PHASE_ERROR
};

class SwAkePacket;

class SwAkeStateMask {
public:
	friend class SwAkeStateTracker;

	explicit SwAkeStateMask(uint64_t mask = 0) : m_mask(mask) {}
	virtual ~SwAkeStateMask() {}

	uint64_t mask() const;
	__attribute__((always_inline)) uint64_t rawMask() const { return m_mask; }
	__attribute__((always_inline)) void setMask(uint64_t m) { m_mask = m; }
	bool allows(uint64_t pktBit) const { return (m_mask & pktBit) != 0; }
	bool equals(const SwAkeStateMask &other) const { return m_mask == other.m_mask; }

private:
	uint64_t m_mask;
};

class SwAkeStateTracker {
public:
	explicit SwAkeStateTracker(SwAkePhase initial = SW_AKE_PHASE_IDLE);
	virtual ~SwAkeStateTracker();

	void transition(SwAkePhase nextPhase, uint64_t allowedMask = 0);
	__attribute__((always_inline)) void setStateMask(SwAkeStateMask *mask) { m_stateMask = mask; }
	SwAkePhase phase() const { return m_phase; }
	__attribute__((always_inline)) SwAkeStateMask *stateMask() const { return m_stateMask; }
	const SwAkeStateMask &allowedMask() const { return m_mask; }

	bool isDone() const { return m_phase == SW_AKE_PHASE_DONE; }
	__attribute__((always_inline)) bool isError() const
	{
		return m_phase == SW_AKE_PHASE_ERROR;
	}
	bool isInAuth() const;
	bool allowsTypeMask(uint64_t typeMask) const;
	bool allowsCtype(const SwAkePacket *pkt) const;
	bool allowsSerializedCtype(SwAkePacket *pkt) const;
	bool allowsTypeMaskForResponse(uint64_t typeMask,
				       const SwAkePacket *pkt,
				       uint8_t allow) const;
	bool isInSrm() const;
	__attribute__((always_inline)) bool isInMove() const
	{
		return m_phase >= SW_AKE_PHASE_WAIT_MV_INIT_RSP &&
		       m_phase <= SW_AKE_PHASE_WAIT_MV_COMPLETE_RSP;
	}
	bool isMoveFinalize() const { return m_phase == SW_AKE_PHASE_WAIT_MV_FINALIZE_RSP; }
	bool isMoveComplete() const { return m_phase == SW_AKE_PHASE_WAIT_MV_COMPLETE_RSP; }
	bool stateMaskBit0() const;

private:
	SwAkeStateMask *m_stateMask;
public:
	SwAkePhase m_phase;
private:
	SwAkeStateMask m_mask;
};

/* ---- SwAkeSessionTable (normal + move authenticated sink sessions) ---- */
class SwAkeSessionTable {
public:
	SwAkeSessionTable();
	virtual void clearSinkSessions();
	virtual ~SwAkeSessionTable();

	int addSinkSession(const SwNetAddress &addr, uint32_t sessionId, uint8_t flags);
	int removeSinkSession(const SwNetAddress &addr);
	int getSinkSessionId(const SwNetAddress &addr, uint32_t *outSessionId);
	int findSinkSessionIds(const SwNetAddress &addr, SwPtrList<uint32_t> &outIds);
	int checkSinkSessionCkc(uint32_t sessionId, SwNetAddress *outAddr, uint8_t *outNeedCkc);

	int addMoveSession(const SwNetAddress &addr, uint32_t sessionId, uint8_t label,
			   uint32_t keyExpireSec, uint8_t flags);
	int removeMoveSession(const SwNetAddress &addr, uint8_t label);
	int getMoveSessionId(const SwNetAddress &addr, uint8_t label, uint32_t *outSessionId);
	int findMoveSessionIds(const SwNetAddress &addr, uint8_t label,
			       SwPtrList<uint32_t> &outIds);
	int hasMoveSession(uint8_t *outFound, const SwNetAddress &addr, uint8_t label);
	int checkMoveSessionCkc(uint32_t sessionId, uint8_t label, SwNetAddress *outAddr,
				uint8_t *outNeedCkc);
	int closeAllSessions();

	virtual SwAkeSessionList &sinkList();
	virtual SwAkeSessionList &moveList();
	virtual int list(void *out);

private:
	SwAkeSessionList m_sinkSessions;
	SwAkeSessionList m_moveSessions;
};

class SwContent;
class SwSinkAuthThread;

/* nonce/key material kept out of the ABI-visible session layout */
struct SwAkeCryptoBlock {
	uint8_t localNonce[16];
	uint8_t peerNonce[16];
	uint8_t ephemeralPriv[20];
};

/* ---- SwAkeSessionBase (base AKE protocol session) ---- */
class SwAkeSessionBase : public SwAkeCmdTimerCallback {
public:
	SwAkeSessionBase(uint32_t sessionId, const SwAkeConfig &config,
			 SwAkeTcpChannel *channel, uint8_t isMoveSession);
	virtual ~SwAkeSessionBase();

	virtual void onAuthComplete();
	virtual void onKeyCommitted(int error, uint8_t sendStatus) = 0;
	virtual void onAuthError(int err, uint8_t sendStatus);
	virtual void onSrmError(int err, uint8_t sendStatus);
	virtual void onMoveError(int err, uint8_t sendStatus) = 0;
	virtual int initSession();
	virtual int computeRttMacPair(uint8_t outMac10[10], uint8_t mode);
	virtual int handleReceivedPacket(SwAkePacket *pkt);
	virtual void onAkeTimeout(int errorCode);

	void cancelSession();
	bool isActive() const { return m_active != 0; }
	SwAkeStateTracker *stateTracker() { return m_state; }
	__attribute__((always_inline)) SwAkeTcpChannel *channel() const { return m_channel; }
	int beginMove(uint32_t moveSessionId, uint8_t labelValid);
	int notifyState(int error);
	void stopChannel();
	int checkPeerTtl();
	int sendSrmPacket(const void *srmData, uint32_t srmLen);
	int handleSrmCommand(SwAkePacket *pkt);
	int handleSrmResponse(SwAkePacket *pkt);
	int handleStatusCommand(SwAkePacket *pkt);

protected:
	void cleanupObjects();
	void cleanupCryptoObjects();
	void cleanupStateMasks();
public:
	SwAkeStateMask **stateMasks() { return m_stateMasks; }
protected:
	__attribute__((always_inline)) int sendPacket(SwAkePacket *pkt)
	{
		if (m_channel == NULL || pkt == NULL)
			return 4;
		return m_channel->sendPacket(pkt);
	}
	int sendAckResponse(const SwAkePacket *req, uint8_t statusCode = 0x0F);

	__attribute__((always_inline)) uint16_t peerSrmVersion() const
	{
		return (uint16_t)((m_alignment[0] << 8) | m_alignment[1]);
	}
	__attribute__((always_inline)) void setPeerSrmVersion(uint16_t version)
	{
		m_alignment[0] = (uint8_t)(version >> 8);
		m_alignment[1] = (uint8_t)version;
	}
	__attribute__((always_inline)) uint8_t peerSrmGen() const { return (uint8_t)(m_alignment[2] & 0x0F); }
	__attribute__((always_inline)) void setPeerSrmGen(uint8_t generation)
	{
		m_alignment[2] = (uint8_t)(generation & 0x0F);
	}

public:
	uint32_t m_sessionId;			/* +0x04 */
	uint8_t m_isMove;			/* +0x08 */
	uint8_t m_isMoveGap[3];
	uint32_t m_moveSessionId;		/* +0x0C */
	uint8_t m_moveLabelValid;		/* +0x10 */
	uint8_t m_moveLabel;			/* +0x11 */
	uint8_t m_active;			/* +0x12 */
	uint8_t m_labelGap;
	const SwAkeConfig *m_config;		/* +0x14 */
	SwAkeTcpChannel *m_channel;		/* +0x18 */
	uint8_t m_isMoveAuth;			/* +0x1C */
	uint8_t m_authGap[3];
	SwAkeProcedureInfo *m_procInfo;		/* +0x20 */
	uint32_t m_keyType;			/* +0x24 */
	uint8_t m_keyPending;			/* +0x28 */
	uint8_t m_srmUpdateNeeded;		/* +0x29 */
	uint8_t m_keyGap[2];
	SwAkeStateTracker *m_state;		/* +0x2C */
	SwAkeProtocol *m_protocol;		/* +0x30 */
	SwAkeCmdTimerThread *m_cmdTimer;	/* +0x34 */
	SwSrm *m_localSrm;			/* +0x38 */
	SwSrm *m_peerSrm;			/* +0x3C */
	SwCert *m_localCert;			/* +0x40 */
	SwCert *m_peerCert;			/* +0x44 */
	uint8_t *m_buffer;			/* +0x48 */
	uint8_t *m_ephemeralKey;		/* +0x4C: 20-byte EC private key (genKeyPair out) */
	uint8_t m_requestGeneration;		/* +0x50: compareForExchange outRequestGen */
	SwAkeCryptoBlock *m_crypto;		/* +0x54 */
	SwSinkAuthThread *m_thread;		/* +0x58 */
	SwAkePacket *m_challengePacket;		/* +0x5C: packet being handled */
	SwAkePacket *m_responsePacket;		/* +0x60: response packet being sent */
	SwAkePacket *m_responseCommandPacket;	/* +0x64: packet being handled */
	SwAkePacket *m_movePacket;		/* +0x68: packet being handled */
	void *m_buildContext;			/* +0x6C */
	void *m_exchangeContext;		/* +0x70 */
	void *m_sessionContext;			/* +0x74 */
	void *m_moveContext;			/* +0x78 */
	SwAkeStateMask *m_stateMasks[21];	/* +0x7C..+0xCF */
	uint16_t m_rttN;			/* +0xD0 */
	uint16_t m_rttGap;
	SwAkePacket *m_rttSetupPacket;		/* +0xD4 */
	uint8_t m_rttMacA[10];			/* +0xD8 */
	uint8_t m_rttMacB[10];			/* +0xE2 */
	SwNetAddress m_peerAddr;		/* +0xEC */
	SwString m_localHost;			/* +0x100..+0x10B */
	uint16_t m_lastError;			/* +0x10C */
	uint8_t m_moveSubOp;			/* +0x10E */
	uint8_t m_tailByte1;			/* +0x10F */
	uint8_t m_tailByte2;			/* +0x110 */
	uint8_t m_alignment[3];			/* +0x111..+0x113: SRM version/gen */
};

/* ---- SwSinkAkeSession (sink-side DTCP-IP AKE + Move state machine) ---- */
class SwSinkAkeSession : public SwAkeSessionBase {
public:
	SwSinkAkeSession(uint8_t isMoveSubOp, uint8_t isMoveFinalize,
			 uint32_t sessionId, const SwAkeConfig &config,
			 SwAkeTcpChannel *channel, SwContent *content,
			 uint8_t isMoveAuth);
	SwSinkAkeSession(uint8_t isMoveSubOp, uint8_t isMoveFinalize,
			 uint32_t sessionId, const SwAkeConfig &config,
			 SwAkeTcpChannel *channel, SwContent *content,
			 uint8_t moveLabelValid, uint8_t isMoveAuth);
	virtual ~SwSinkAkeSession();

	int attachThread(SwSinkAuthThread *thread);
	int runAuth(uint8_t akeProc, uint8_t exchKeyType);
	int runMoveFinalize(const struct SwMwMoveMessage *msg, uint8_t akeProc,
			    uint8_t exchKeyType);
	int runMoveComplete(uint8_t label, uint8_t akeProc, uint8_t exchKeyType);
	int sendMoveCancel(uint8_t label);
	int sendResponsePacket40(const uint8_t *publicKey, uint8_t srmGeneration,
				 const uint8_t *signature);
	int sendMoveInitResponse(const uint8_t *publicKey, uint8_t srmGeneration,
				 uint8_t moveFlag, const uint8_t *deviceId,
				 const uint8_t *signature);
	int createRttSetupPacket(uint8_t subfunction, uint8_t akeLabel,
				 uint8_t akeInfoFlag, const void *source);
	int sendMoveFinalizeOnActive(const struct SwMwMoveMessage *msg);
	int sendMoveCompleteOnActive(uint8_t label);

	bool isAuthenticated() const { return m_authenticated != 0; }
	bool getActiveMoveLabel(uint8_t *outLabel) const;

	__attribute__((always_inline)) int callChallengeResponse(SwAkePacket *pkt)
	{
		return handleChallengeResponse(pkt);
	}
	__attribute__((always_inline)) int callMoveInitResponse(SwAkePacket *pkt)
	{
		return handleMoveInitResponse(pkt);
	}
	__attribute__((always_inline)) int callMoveFinalizeResponse(SwAkePacket *pkt)
	{
		return handleMoveFinalizeResponse(pkt);
	}
	__attribute__((always_inline)) int callMoveCompleteResponse(SwAkePacket *pkt)
	{
		return handleMoveCompleteResponse(pkt);
	}
	__attribute__((always_inline)) int callBaseErrorDispatch(unsigned int arg)
	{
		return sendAckResponse(reinterpret_cast<const SwAkePacket *>(
			static_cast<uintptr_t>(arg)));
	}
	__attribute__((always_inline)) int callSendAckCode(unsigned int code)
	{
		return sendAckResponse(reinterpret_cast<const SwAkePacket *>(
			static_cast<uintptr_t>(code)));
	}
	__attribute__((always_inline)) void callOnAuthCompleteDirect()
	{
		SwAkeSessionBase::onAuthComplete();
	}

	virtual void onAuthComplete();
	virtual void onKeyCommitted(int error, uint8_t sendStatus);
	virtual void onAuthError(int err, uint8_t sendStatus);
	virtual void onSrmError(int err, uint8_t sendStatus);
	virtual void onMoveError(int err, uint8_t sendStatus);
	virtual int handleReceivedPacket(SwAkePacket *pkt);

private:
	void cleanupAkeObjects();
	void cleanupAll();
	int initMasks();
	void cleanupMasks();
	void cleanupCrypto();
	__attribute__((always_inline)) int runReceiveLoop();
	int sendChallengeCommand();
	int handleChallengeResponse(SwAkePacket *pkt);
	int handleChallengeCommand(SwAkePacket *pkt);
	int handleResponseCommand(SwAkePacket *pkt);
	int handleResponseResponse(SwAkePacket *pkt);
	int handleExchangeKeyCommand(SwAkePacket *pkt);
	int handleRttReadyCommand(SwAkePacket *pkt);
	int handleRttSetupCommand(SwAkePacket *pkt);
	int handleRttTestCommand(SwAkePacket *pkt);
	int handleRttVerifyCommand(SwAkePacket *pkt);
	int handleRttCommand(SwAkePacket *pkt);
	int handleMoveInitResponse(SwAkePacket *pkt);
	int handleMoveFinalizeResponse(SwAkePacket *pkt);
	int handleMoveCompleteResponse(SwAkePacket *pkt);
	int handleMoveCancelCommand(SwAkePacket *pkt);
	int handleRejectOrStatusResponse(SwAkePacket *pkt);
	int notifySrmUpdated();
	void notifyMoveFinalizeError(int err, uint8_t label);
	void notifyMoveCompleteError(int err, uint8_t label);

	void *m_ownerContext;			/* +0x114 */
	SwAkeStateMask *m_sinkMasks[20];	/* +0x118..+0x167 */
	SwContent *m_content;			/* +0x168 */
	uint8_t m_authenticated;		/* +0x16C */
	uint8_t m_isMoveFinalize;		/* +0x16D */
	uint8_t m_hasMoveMsg;			/* +0x16E */
	uint8_t m_reservedC;			/* +0x16F */
	struct SwMwMoveMessage m_moveMsg;	/* +0x170 */
	uint8_t m_reservedMove[10];		/* +0x194 */
};

/* ---- SwSinkAuthThread (background AKE / Move worker thread) ---- */
class SwSinkAuthThread : public SwWorkerThreadBase {
public:
	SwSinkAuthThread();
	SwSinkAuthThread(uint8_t isMoveAuth, uint8_t isMoveSubOp,
			 uint8_t isMoveFinalize);
	virtual ~SwSinkAuthThread();

	int configure(SwContent *content, const SwNetAddress &addr, uint32_t mode,
		      const SwAkeConfig &config);
	int configureWithId(uint32_t *outSessionId, SwContent *content,
			    const SwNetAddress &addr, uint32_t mode,
			    const SwAkeConfig &config);
	int configureMoveFinalize(SwContent *content, const SwNetAddress &addr,
				  uint32_t mode, const SwAkeConfig &config,
				  const struct SwMwMoveMessage *msg);
	int configureMoveComplete(SwContent *content, const SwNetAddress &addr,
				  uint32_t mode, const SwAkeConfig &config,
				  uint8_t label);

	virtual int run();

	virtual void stop();
	virtual bool isRunning();
	virtual void cancel(int reason);
	virtual const SwNetAddress &peerAddress() const;
	virtual bool isMoveCapable() const;
	virtual SwSinkAkeSession *session() const;
	virtual bool matchesSessionId(const uint32_t *id) const;

	bool isCanceled() const { return m_keepRunning == 0; }
	__attribute__((always_inline)) bool isMoveAuth() const { return m_isMoveAuth != 0; }
	__attribute__((always_inline)) uint32_t sessionId() const { return m_sessionId; }

public:
	void cleanupChannelAndSession();

	SwContent *m_content;
	SwNetAddress m_peerAddr;
	uint32_t m_mode;
	SwAkeConfig m_config;
	SwAkeTcpChannel *m_channel;
	SwSinkAkeSession *m_session;
	uint8_t m_keepRunning;
	uint8_t m_isMoveAuth;
	uint8_t m_isMoveSubOp;
	uint8_t m_isMoveFinalize;
	uint8_t m_hasMoveMsg;
	uint8_t m_reservedMove[3];
	struct SwMwMoveMessage m_moveMsg;
	uint8_t m_hasMoveCompleteLabel;
	uint8_t m_moveCompleteLabel;
	uint8_t m_reservedD[2];
	uint32_t m_sessionId;
	SwMutex m_lock;
};

class SwTransfer;

/* two independent flag bytes the CKC worker polls */
class SwFlagPair {
public:
	SwFlagPair();
	virtual ~SwFlagPair();

	virtual int setFirst();
	virtual int setSecond();

	int clearFirst();
	int clearSecond();
	unsigned char first() const;
	unsigned char second() const;

private:
	uint8_t m_first;
	uint8_t m_second;
};

/* ---- SwSinkCkcThread (periodic Content Key Confirmation worker thread) ---- */
class SwSinkCkcThread : public SwThread {
public:
	SwSinkCkcThread(SwTransfer *owner, uint32_t addr, uint32_t config,
			uint32_t iface, SwFlagPair *flags, uint8_t isMove,
			uint8_t moveLabel);
	virtual ~SwSinkCkcThread();

	int init();
	void stopCkc();
	virtual int run();
	virtual int getSessionData(int *out);

	int step();
	int nextCounter();
	__attribute__((always_inline)) bool isRunning() const { return m_running != 0; }
	__attribute__((always_inline)) bool isBusy() const { return m_busy != 0; }
	__attribute__((always_inline)) uint8_t *counter() { return m_counter; }

public:
	int configureStream();

	SwTransfer *m_owner;		/* +0x84 */
	uint32_t m_addr;		/* +0x88 */
	uint32_t m_config;		/* +0x8C */
	uint32_t m_iface;		/* +0x90 */
	SwFlagPair *m_flags;		/* +0x94 */
	SwAkeProtocolHost *m_host;	/* +0x98 */
	volatile uint8_t m_running;	/* +0x9C */
	uint8_t m_busy;			/* +0x9D */
	uint8_t m_isMove;		/* +0x9E */
	uint8_t m_moveLabel;		/* +0x9F */
	uint8_t m_counter[8];		/* +0xA0 */
};

/* ---- SwContent (implements SwMwContent 14-slot interface) ---- */
class SwContent : public SwMwContentBase, public SwAkeSessionTable {
public:
	SwContent();
	virtual ~SwContent();

	virtual int begin(void *uri, int value, int mode);
	virtual int start(int *uriSet, struct SwMwUri *uri, int mode);
	virtual int close(struct SwMwUri *uri);
	virtual int list(void *out);
	virtual int setUri(int *uriSet, struct SwMwUri *uri, int mode);
	virtual int operation(struct SwMwUri *uri, int *result);
	virtual int request(struct SwMwUri *uri, unsigned char label,
			    struct SwMwMoveMessage *message, int value);
	virtual int finalize(struct SwMwUri *uri, struct SwMwMoveMessage *message);
	virtual int complete(struct SwMwUri *uri, unsigned char state);
	virtual int abort(struct SwMwUri *uri, unsigned char state);
	virtual int getState();
	virtual int getStateResult(struct SwMwUri *uri, int mode);

	void setObserver(SwSinkObserver *obs) { m_observer = obs; }
	SwSinkObserver *observer() const { return m_observer; }
	SwAkeSessionTable &sessionTable() { return *this; }

	int getSessionIdForUri(const SwNetAddress &addr, uint32_t *outSessionId);
	int registerAuthenticatedSink(const SwNetAddress &addr, uint32_t sessionId,
				      SwSinkAuthThread *thread);
	int registerAuthenticatedMove(const SwNetAddress &addr, uint32_t sessionId,
				      uint8_t label, SwSinkAuthThread *thread);
	int checkSinkCkc(uint32_t sessionId, SwNetAddress *outAddr, uint8_t *outNeedCkc);
	int checkMoveCkc(uint32_t sessionId, uint8_t label, SwNetAddress *outAddr,
			 uint8_t *outNeedCkc);
	bool isSinkSessionInUse(const SwNetAddress &addr);
	bool isMoveSessionInUse(const SwNetAddress &addr, uint8_t label);

private:
	int findActiveMoveSession(SwSinkAkeSession **outSession, const SwNetAddress &addr,
				  uint8_t label);
	void reapStoppedThreads();
	void eraseThread(SwSinkAuthThread *thread);

	SwSinkObserver *m_observer;
	SwListBase m_threads;
	SwMutex m_threadsMutex;
};

/* Sony's transfer control view at +0x3C: the event/parameter handoff and the
 * move flags. Its vtable implements only setEvent/getState/setParameter; the
 * remaining control slots stay pure and are overridden by SwTransfer. */
/* Sony's transfer session view at +0x4C: the SDI stream binding, the event
 * and parameter words read by the control view, and the list hooks. */
class SwTransferLinkControl : public virtual SwMwTransferBase {
public:
	SwTransferLinkControl();
	virtual ~SwTransferLinkControl();

	virtual int setEvent(struct SwMwStreamEvent *event);
	virtual int getState();
	virtual int setParameter(int parameter);
	virtual void *linkSetIfClear(void *value);
	virtual int linkInit(void *source, void *value);

	void *m_linkPrev;
	uint32_t m_streamId;
	uint32_t m_sessionId;
	uint8_t m_rxStarted;
	uint8_t m_rxReserved[3];
	SdiStreamParams *m_streamParams;
	uint32_t m_mediaFmt;
	int m_timeoutMs;
	int m_lastError;
};


class SwTransferMoveControl : public virtual SwTransferLinkControl {
public:
	SwTransferMoveControl();
	virtual ~SwTransferMoveControl();

	struct SwMwStreamEvent *m_event;
	uint32_t m_parameter;
	uint8_t m_aborted;
	uint8_t m_isMove;
	uint8_t m_moveLabel;
	uint8_t m_moveReserved;
};

/* second offset-0 transfer interface: the SWS-facing view over the two
 * transfer bases (Sony's construction helper 0x8107BE94). */
/* removed unused */
/* derived MW event observer (0x8107B690/B714 ctor-variant cluster) */
class SwMwObserverImpl2 : public virtual SwMwEventObserver {
public:
	SwMwObserverImpl2();
	void *m_context;		/* +0x04 */
	void *m_handler;		/* +0x08 */
	void *m_argument;		/* +0x0C */
	uint8_t m_eemi;			/* +0x10: 0xFF until the reader reports a type */
};

class SwMwObserverImpl : public virtual SwMwEventObserver {
public:
	SwMwObserverImpl();
	virtual ~SwMwObserverImpl();
	void *m_context;		/* +0x04 */
	void *m_handler;		/* +0x08 */
	void *m_argument;		/* +0x0C */
	uint8_t m_eemi;			/* +0x10: 0xFF until the reader reports a type */
};

/* ---- SwTransfer (implements SwMwTransfer via virtual inheritance) ---- */
class SwTransfer : public virtual SwMwTransferSws,
		   public virtual SwTransferMoveControl {
	friend class SwSinkCkcThread;
public:
	SwTransfer(void *extMem, uint32_t bufferSize);
	virtual ~SwTransfer();

	int setup(uint32_t sessionId, int mediaFmt, struct SwMwStreamEvent *event,
		  void *workOrParams, uint8_t isMove, uint8_t moveLabel);
	uint32_t sessionId() const;

	virtual int setEvent(struct SwMwStreamEvent *event);
	virtual int start();
	virtual int reset();
	virtual int isReady();
	virtual int getState();
	virtual int setParameter(int parameter);
	virtual int attach(int value);
	virtual int transfer(int value);
	virtual int write(int offset, int size);
	virtual int getChunkList(void **chunks, int *count);
	virtual int release(int size);
	virtual int setSessionData(const void *data);
	virtual int getSessionData(int *out);
	virtual int isKeyExpiring();
	virtual int startMove(int value);

private:
	__attribute__((always_inline)) int sessionIdForCkc(int *out)
	{
		if (m_rxStarted) {
			if (out != NULL)
				*out = (int)m_sessionId;
			return 1;
		}
		if (out != NULL)
			*out = 0;
		return 0;
	}

	int startRxWithCkc(int *outLifetimeSec);
	int prepareCkc(uint8_t *outNeedCkc, uint8_t *outSessionNeedCkc);
	int propagateBufferError();

	SdiBufferCXD3705 *m_buffer;	/* +0x04 */
	void *m_extMem;			/* +0x08 */
	uint32_t m_bufferSize;		/* +0x0C */
	SwSinkCkcThread *m_ckcThread;	/* +0x10 */
	uint8_t m_hasIv;		/* +0x14 */
	uint8_t m_iv[8];		/* +0x15 */
	SwNetAddress m_peerAddr;	/* +0x20 */
	SwFlagPair m_flags;		/* +0x34 */
};

class SwContentSupport;

/* ---- SwContentManager (implements SwMwContentManager via virtual inheritance) ---- */
class SwContentManager : public virtual SwMwContentManager {
public:
	explicit SwContentManager(SwContentSupport *support);
	~SwContentManager();

	virtual void destroy();
	virtual void dispose();
	virtual int createTransfer(struct SwMwTransferSws **transfer, struct SwMwUri *uri,
				   int mode, struct SwMwStreamEvent *event,
				   int receiveSize, struct SwMwSinkWork *work,
				   int sendBase);
	virtual int releaseTransfer(struct SwMwTransfer *transfer);
	virtual int createTransferOn(struct SwMwTransferSws **transfer, struct SwMwUri *uri,
				     int mode, struct SwMwStreamEvent *event,
				     unsigned char label, int receiveSize,
				     struct SwMwSinkWork *work, int sendBase);

	bool isSessionInUse(uint32_t sessionId);

private:
	void releaseAllOrOne(struct SwMwTransfer *target);

	SwPtrList<SwTransfer> m_transfers;
	SwContentSupport *m_support;
	SwMutex m_mutex;
};

/* second SwContentSupport base: virtual destructor plus two mutexes */
class SwDualMutexBase {
public:
	SwDualMutexBase();
	virtual ~SwDualMutexBase();

protected:
	SwMutex m_contentMutex;
	SwMutex m_managerMutex;
};

/* ---- SwContentSupport (process singleton behind SwMwContentSupportCreate) ---- */
class SwContentSupport : public SwMwContentSupport, public SwDualMutexBase {
public:
	SwContentSupport();
	~SwContentSupport();

	virtual int createContent(void **content, void *observer);
	virtual int releaseContent();
	virtual int createManager(void **manager);
	virtual int releaseManager();
	virtual int setSrm(const void *data, size_t size);

	SwContent *content();
	SwContentManager *manager();
	bool isSessionInUse(uint32_t sessionId);

private:
	int releaseContentLocked();
	int releaseManagerLocked();

	SwContent *m_content;
	SwContentManager *m_manager;
};

#endif /* SW_ENGINE_H */
