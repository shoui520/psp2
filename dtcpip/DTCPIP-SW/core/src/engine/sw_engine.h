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
	virtual void onLegacySinkAuthSuccess(const SwNetAddress &addr,
					     const SwString &host) = 0;			/* 0x08 */
	virtual void onLegacySinkAuthFailed(const SwNetAddress &addr, int err) = 0;	/* 0x0C */
	virtual void onSinkSrmTxFailed(const SwNetAddress &addr, int err) = 0;		/* 0x10 */
	virtual bool isValidConnection(int sock) = 0;					/* 0x14 */
	virtual void onSrmUpdated(const SwNetAddress &addr, const void *data,
				  size_t len) = 0;					/* 0x18 */
	virtual void onMoveAuthSucceeded(const SwNetAddress &addr,
					 const SwString &host, uint8_t label,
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
				       const SwString &host,
				       uint32_t sessionId) = 0;			/* 0x38 */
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

	uint8_t akeProcedure() const;
	uint8_t exchangeKeyType() const;
	uint8_t versionFlag() const;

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
	uint8_t akeLabel() const;
	uint8_t isMove() const;

public:
	uint8_t m_akeProcedure;
	uint8_t m_exchKeyType;
	uint8_t m_akeLabel;
	uint8_t m_isMove;
};

/* ---- SwAkeStateMask / SwAkeStateTracker ---- */
class SwAkePacket;

class SwAkeStateMask {
public:
	friend class SwAkeStateTracker;

	explicit SwAkeStateMask(uint64_t mask = 0);
	virtual ~SwAkeStateMask();

	uint64_t mask() const;
	bool operator==(const SwAkeStateMask &other) const;
	bool operator==(uint64_t mask) const;
	__attribute__((always_inline)) uint64_t rawMask() const { return m_mask; }
	__attribute__((always_inline)) void setMask(uint64_t m) { m_mask = m; }
	bool allows(uint64_t pktBit) const { return (m_mask & pktBit) != 0; }
	bool equals(const SwAkeStateMask &other) const { return m_mask == other.m_mask; }

private:
	uint64_t m_mask;
};

class SwAkeStateTracker {
public:
	explicit SwAkeStateTracker(SwAkeStateMask *stateMask);
	virtual ~SwAkeStateTracker();

	void setStateMask(SwAkeStateMask *stateMask);
	__attribute__((always_inline)) SwAkeStateMask *stateMask() const { return m_stateMask; }
	bool allowsPacket(const SwAkePacket *packet) const;
	bool allowsCommand(const SwAkeCommand *command,
			   uint8_t versionFlag) const;
	bool allowsRejected(const SwAkePacket *rejected) const;
	bool allowsControlFrame(const SwAkeFrameBase *frame) const;
	bool stateMaskBit0() const;
	bool isInAuth() const;
	bool isInSrm() const;

private:
	SwAkeStateMask *m_stateMask;
};

/* ---- SwAkeSessionTable (authenticated sink and move sessions) ---- */
class SwAkeSessionTable {
public:
	SwAkeSessionTable();
	virtual int clearSinkSessions();
	virtual ~SwAkeSessionTable();

	int removeSinkSession(const SwNetAddress &addr);
	int addSinkSession(const SwNetAddress &addr, const uint32_t &id, uint8_t label);
	int addMoveSession(const SwNetAddress &addr, const uint32_t &id,
			   const uint8_t &label, const uint32_t &keyExpire,
			   uint8_t entryLabel);
	virtual SwAkeSessionList &sinkList();
	virtual SwAkeMoveSessionList &moveList();
	virtual int list(void *out);
	int getMoveState(uint8_t *outState, const SwNetAddress &addr, uint8_t label);
	int deactivateMove(const SwNetAddress &addr, uint8_t label);
	int getMoveSessionId(uint32_t *outId, const SwNetAddress &addr, uint8_t label,
			     uint32_t filter);

protected:
	SwAkeSessionList m_sinkSessions;
	SwAkeMoveSessionList m_moveSessions;
};

class SwContent;
class SwSinkAuthThread;

/* ---- SwAkeSessionBase: one DTCP-IP AKE session over a TCP channel
 * (vtable 0x8109AD24); members are declared in Sony's emission order ---- */
class SwAkeSessionBase {
public:
	SwAkeSessionBase(uint32_t sessionId, const SwAkeConfig &config,
			 SwAkeTcpChannel *channel, uint8_t isMoveAuth);
protected:
	void createMask(SwAkeStateMask **slot, uint64_t value);
	void destroyMask(SwAkeStateMask **slot);
	void cleanupStateMasks();
	void cleanupObjects();
	void cleanupCryptoObjects();
public:
	virtual int shutdownChannel();
	virtual void onAuthComplete() = 0;
	virtual void onAuthError(int err, uint8_t keepChannel) = 0;
	virtual void onSrmError(int err, uint8_t keepChannel) = 0;
	virtual void onMoveError(int err, uint8_t keepChannel) = 0;
	void notifyError(int err);
protected:
	void resetAndStop();
public:
	void reportStatus(int status);
	void handleSrmResponse(SwAkePacket *pkt);
	void handleSrmCommand(SwAkePacket *pkt);
	void answerStatusCommand(SwAkePacket *pkt);
	virtual int computeRttMacs(uint8_t role);
	virtual int computeRttMac(uint8_t *outMac, uint8_t role);
	virtual int notifySrmUpdated() = 0;
	int checkPeerTtl();
	void setPendingMoveLabel(uint8_t label);
	void clearPendingMoveLabel();
	void beginMove(uint32_t moveSessionId, uint8_t moveKeyLabel);
	void setMoveLabel(uint8_t label);
	void setMoveOperation();
	virtual ~SwAkeSessionBase();
	void cancelSession();
	void dispatchError(int err, uint8_t keepChannel);
	void notifyAuthTimeout(int err);
	void notifySrmTimeout(int err);
	void notifyState(int err);
	virtual int initSession() = 0;
	virtual void handleCommand(SwAkePacket *pkt) = 0;
	virtual void handleStatusCommand(SwAkePacket *pkt);
	virtual void handleResponse(SwAkePacket *pkt) = 0;
	virtual void handleControlFrame(SwAkeControlFrame *frame) = 0;
	virtual void handleRejectedResponse(SwAkePacket *pkt) = 0;
	virtual void discardPacket(SwAkeFrameBase *frame);
	virtual int setRttTrial(uint16_t trial) = 0;
	virtual int getRttVerifyMac(uint8_t *outMac) = 0;
	bool isActive();
	void stopChannel();
	uint8_t *rttMacA();
	uint8_t *rttMacB();
	int createRttTestResponse(uint8_t akeProcedure, uint8_t exchangeKey,
				  uint8_t akeLabel, const uint8_t *mac);
	SwAkePacket *rttTestResponse();
	bool getPendingMoveLabel(uint8_t *outLabel);

	uint32_t m_sessionId;			/* +0x04 */
	uint8_t m_isMove;			/* +0x08 */
	uint32_t m_moveSessionId;		/* +0x0C */
	uint8_t m_moveKeyLabel;			/* +0x10 */
	uint8_t m_moveLabel;			/* +0x11 */
	uint8_t m_moveLabelValid;		/* +0x12 */
	const SwAkeConfig *m_config;		/* +0x14 */
	SwAkeTcpChannel *m_channel;		/* +0x18 */
	uint8_t m_isMoveAuth;			/* +0x1C */
	SwAkeProcedureInfo *m_procInfo;		/* +0x20 */
	uint32_t m_sdiSessionId;		/* +0x24 */
	uint8_t m_sdiSessionOpen;		/* +0x28 */
	SwAkeStateTracker *m_state;		/* +0x2C */
	SwAkeProtocol *m_protocol;		/* +0x30 */
	SwTimeoutThread *m_timeout;		/* +0x34 */
	SwSrm *m_localSrm;			/* +0x38 */
	SwSrm *m_peerSrm;			/* +0x3C */
	SwCert *m_localCert;			/* +0x40 */
	SwCert *m_peerCert;			/* +0x44 */
	uint8_t *m_localNonce;			/* +0x48 */
	uint8_t *m_privateKey;			/* +0x4C */
	uint8_t m_srmUpdateRequested;		/* +0x50 */
	SwAkePacket *m_challengeCmd;		/* +0x54 */
	SwAkePacket *m_peerChallengeCmd;	/* +0x58 */
	SwAkePacket *m_challengeRsp;		/* +0x5C */
	SwAkePacket *m_responseCmd;		/* +0x60 */
	SwAkePacket *m_peerResponseCmd;		/* +0x64 */
	SwAkePacket *m_responseRsp;		/* +0x68 */
	SwAkePacket *m_peerResponse2Cmd;	/* +0x6C */
	SwAkePacket *m_srmCmd;			/* +0x70 */
	SwAkePacket *m_peerSrmCmd;		/* +0x74 */
	SwAkePacket *m_srmRsp;			/* +0x78 */
	SwAkeStateMask *m_stateMasks[21];	/* +0x7C..+0xCF */
	uint16_t m_rttTrial;			/* +0xD0 */
	SwAkePacket *m_rttTestRsp;		/* +0xD4 */
	uint8_t m_rttMacA[10];			/* +0xD8 */
	uint8_t m_rttMacB[10];			/* +0xE2 */
	SwNetAddress m_peerAddr;		/* +0xEC */
	SwString m_localHost;			/* +0x100 */
	uint16_t m_status;			/* +0x10C */
	uint8_t m_pendingMoveLabel;		/* +0x10E */
	uint8_t m_pendingMoveLabelValid;	/* +0x10F */
	uint8_t m_isMoveOperation;		/* +0x110 */
};

/* ---- SwSinkAkeSession: the sink side of the AKE and of DTCP Move
 * (vtable 0x8109A8AC); members are declared in Sony's emission order ---- */
class SwSinkAkeSession : public SwAkeSessionBase {
public:
	virtual int notifySrmUpdated();
	int sendChallengeCommand();
	void loadMoveState(const struct SwMwMoveMessage *msg);
	void setMoveState(uint8_t label);
	void clearMoveState();
	int initMasks();
	void cleanupMasks();
	void cleanupAkeObjects();
	void cleanupCrypto();
	virtual void onAuthComplete();
	virtual void onAuthError(int err, uint8_t keepChannel);
	virtual void onSrmError(int err, uint8_t keepChannel);
	virtual void onMoveError(int err, uint8_t keepChannel);
	virtual void onMoveFinalizeError(int err, uint8_t label,
					 uint8_t keepChannel);
	virtual void onMoveCompleteError(int err, uint8_t label,
					 uint8_t keepChannel);
	void handleChallengeResponse(SwAkePacket *pkt);
	void handleChallengeCommand(SwAkePacket *pkt);
	void handleResponseCommand(SwAkePacket *pkt);
	int sendResponseCommand(const uint8_t *publicKey, uint8_t srmGeneration,
				const uint8_t *signature);
	int sendResponse2Command(const uint8_t *publicKey, uint8_t srmGeneration,
				 uint8_t capability, const uint8_t *deviceId,
				 const uint8_t *signature);
	void handleResponseResponse(SwAkePacket *pkt);
	void handleResponse2Response();
	void verifyResponse();
	void handleExchangeKeyCommand(SwAkePacket *pkt);
	void handleRttReadyCommand(SwAkePacket *pkt);
	void handleRttReadyResponse();
	void handleRttSetupCommand(SwAkePacket *pkt);
	void handleRttTestCommand(SwAkePacket *pkt);
	void handleRttVerifyCommand(SwAkePacket *pkt);
	void handleCancelCommand(SwAkePacket *pkt);
	void handleMvExchangeKeyCommand(SwAkePacket *pkt);
	void handleMvCancelCommand(SwAkePacket *pkt);
	void handleMvInitiateRspResponse();
	void handleMvFinalizeResponse(SwAkePacket *pkt);
	void handleMvCompleteResponse(SwAkePacket *pkt);
	SwSinkAkeSession(uint8_t isMoveOperation, uint8_t isMoveFinalize,
			 uint32_t sessionId, const SwAkeConfig &config,
			 SwAkeTcpChannel *channel, SwContent *content,
			 uint8_t isMoveAuth);
	SwSinkAkeSession(uint8_t isMoveOperation, uint8_t isMoveFinalize,
			 uint32_t sessionId, const SwAkeConfig &config,
			 SwAkeTcpChannel *channel, SwContent *content,
			 uint8_t moveKeyLabel, uint8_t isMoveAuth);
	virtual ~SwSinkAkeSession();
	virtual int initSession();
	int attachThread(SwSinkAuthThread *thread);
	int runAuth(uint8_t akeProcedure, uint8_t exchangeKey);
	int runMoveFinalize(const struct SwMwMoveMessage *msg,
			    uint8_t akeProcedure, uint8_t exchangeKey);
	int runMoveComplete(uint8_t label, uint8_t akeProcedure,
			    uint8_t exchangeKey);
	virtual void handleCommand(SwAkePacket *pkt);
	virtual void handleResponse(SwAkePacket *pkt);
	virtual void handleControlFrame(SwAkeControlFrame *frame);
	virtual void handleRejectedResponse(SwAkePacket *pkt);
	virtual int setRttTrial(uint16_t trial);
	virtual int getRttVerifyMac(uint8_t *outMac);
	bool isAuthenticated();
	bool getActiveMoveLabel(uint8_t *outLabel);
	int sendMoveFinalize(const struct SwMwMoveMessage *msg);
	int sendMoveComplete(uint8_t label);
	int sendMoveCancel(uint8_t label);
	void resetAndStopMove();

	SwSinkAuthThread *m_thread;		/* +0x114 */
	SwAkeStateMask *m_sinkMasks[20];	/* +0x118..+0x167 */
	SwContent *m_content;			/* +0x168 */
	uint8_t m_authenticated;		/* +0x16C */
	uint8_t m_isMoveFinalize;		/* +0x16D */
	uint8_t m_hasMoveState;			/* +0x16E */
	struct SwMwMoveMessage m_moveMsg;	/* +0x170 */
	uint8_t m_peerRttMac[10];		/* +0x194 */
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

	bool isCanceled() const;
	uint8_t isMoveAuth() const;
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
	SwSinkCkcThread(SwTransfer *owner, uint32_t addr,
			const SwAkeConfig *config, uint32_t iface, SwFlagPair *flags, uint8_t isMove,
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
	const SwAkeConfig *m_config;	/* +0x8C */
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
	virtual int start(uint32_t *outSessionId, SwNetAddress *uri, int mode);
	virtual int close(SwNetAddress *uri);
	virtual int list(void *out);
	virtual int setUri(uint32_t *outSessionId, SwNetAddress *uri, int mode);
	virtual int operation(SwNetAddress *uri, const uint32_t *sessionId);
	virtual int request(SwNetAddress *uri, unsigned char label,
			    struct SwMwMoveMessage *message, int value);
	virtual int finalize(SwNetAddress *uri, struct SwMwMoveMessage *message);
	virtual int complete(SwNetAddress *uri, unsigned char state);
	virtual int abort(SwNetAddress *uri, unsigned char state);
	virtual int getSessionId(SwNetAddress *uri, uint32_t *outSessionId);
	virtual int getStateResult(SwNetAddress *uri, int mode);

	void setObserver(SwSinkObserver *obs) { m_observer = obs; }
	SwSinkObserver *observer() const { return m_observer; }

	int getSessionIdForUri(const SwNetAddress &addr, uint32_t *outSessionId);
	int registerAuthenticatedSink(uint32_t sessionId, const SwNetAddress &addr,
				      SwSinkAuthThread *thread);
	int registerAuthenticatedMove(uint32_t sessionId, const SwNetAddress &addr,
				      uint8_t label, SwSinkAuthThread *thread);
	int checkSinkCkc(uint32_t sessionId, SwNetAddress *outAddr, uint8_t *outLabel);
	int checkMoveCkc(uint32_t sessionId, uint8_t label, SwNetAddress *outAddr,
			 uint8_t *outLabel);
	bool isSinkSessionInUse(const SwNetAddress &addr);
	bool isMoveSessionInUse(const SwNetAddress &addr, const uint32_t &sessionId);

private:
	int findActiveMoveSession(SwSinkAkeSession **outSession, const SwNetAddress &addr,
				  uint8_t label);
	int removeMoveSession(const SwNetAddress &addr, const uint32_t &sessionId);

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

	virtual int setMediaFormat(SceUInt32 format);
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

	virtual int getState();
	virtual int setMediaFormat(SceUInt32 format);
	virtual int setParameter(int parameter);

	SwMwStreamListener *m_event;
	uint32_t m_parameter;
	uint8_t m_aborted;
	uint8_t m_isMove;
	uint8_t m_moveLabel;
	uint8_t m_moveReserved;
};

/* ---- SwTransfer (implements SwMwTransfer via virtual inheritance) ---- */
class SwTransfer : public virtual SwMwTransferSws,
		   public virtual SwTransferMoveControl {
	friend class SwSinkCkcThread;
public:
	SwTransfer(void *extMem, uint32_t bufferSize);
	virtual ~SwTransfer();

	int setup(uint32_t sessionId, int mediaFmt, SwMwStreamListener *event,
		  void *workOrParams, uint8_t isMove, uint8_t moveLabel);
	uint32_t sessionId() const;

	virtual int setMediaFormat(SceUInt32 format);
	virtual int start();
	virtual int reset();
	virtual int isReady();
	virtual int getState();
	virtual int setParameter(int parameter);
	virtual int attach(int value);
	virtual int transfer(int *outLifetimeSec);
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

/* second virtual base of SwContentManager (vtable 0x8109A2D8): a virtual
 * destructor only. Sony's name for it is not in the binary. */
class SwContentManagerBase {
public:
	virtual ~SwContentManagerBase() {}
};

/* ---- SwContentManager: SwMwContentManager shares its vptr at +0, the
 * second virtual base sits at +0x10 ---- */
class SwContentManager : public virtual SwMwContentManager,
			 public virtual SwContentManagerBase {
public:
	explicit SwContentManager(SwContentSupport *support);
	virtual ~SwContentManager();

	virtual int createTransfer(struct SwMwTransferSws **transfer, SwNetAddress *uri,
				   int mode, SwMwStreamListener *listener,
				   int receiveSize, struct SwMwSinkWork *work,
				   int sendBase);
	virtual int releaseTransfer(struct SwMwTransfer *transfer);
	virtual int createTransferOn(struct SwMwTransferSws **transfer, SwNetAddress *uri,
				     int mode, SwMwStreamListener *listener,
				     unsigned char label, int receiveSize,
				     struct SwMwSinkWork *work, int sendBase);

	bool isSessionInUse(uint32_t sessionId);

private:
	void releaseAllOrOne(struct SwMwTransfer *target);

	SwListBase m_transfers;	/* +0x04 */
	SwContentSupport *m_support;		/* +0x0C */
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
