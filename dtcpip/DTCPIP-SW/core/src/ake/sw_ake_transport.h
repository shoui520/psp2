/*
 * DTCPIP-SW AKE transport, timer, endpoint, and session management classes.
 */

#ifndef SW_AKE_TRANSPORT_H
#define SW_AKE_TRANSPORT_H

#include "../osal/sw_osal_cpp.h"
#include "../sdi/sw_sdi.h"
#include "sw_ake_packet.h"
#include "../../../../DTCPIP-MW/Src/Mw/SwMwStreamListener.h"

/* ---- SwTimer (monotonic millisecond expiration timer) ---- */
class SwTimer {
public:
	SwTimer();
	virtual ~SwTimer();

	int init();
	void start(uint32_t durationMs);
	void stop();
	bool isExpired() const;
	int isRunning() const;

private:
	uint8_t m_running;
	uint8_t m_reserved[3];
	uint32_t m_startMs;
	uint32_t m_durationMs;
};

/* ---- SwAkeCmdTimerThread (fires callback on AKE command timeout) ---- */

class SwAkeCmdTimerThread : public SwThread {
public:
	explicit SwAkeCmdTimerThread(void *owner);
	virtual ~SwAkeCmdTimerThread();

	int init();
	int startTimer(uint32_t timeoutMs);
	int stopTimer();
	int acceptResponse();

	virtual int run();

public:
	uint8_t m_active;
	uint8_t m_reserved[3];
	void *m_owner;
	SwTimer m_timer;
};

extern "C" void swAkeTimerNotify(void *owner, int error);

class SwAkeSessionBase;

/* the AKE timer thread base (vtable 0x8109AC98): the run flag, the timer
 * state and the session it reports to, plus the time-window helpers */
class SwActiveThreadBase : public SwThread {
public:
	SwActiveThreadBase(SwAkeSessionBase *session, int threadType);
	uint32_t startWindow(uint32_t *start, uint32_t *end,
			     const uint32_t *duration, const uint32_t *margin);
	bool isOutsideWindow(const uint32_t *start, const uint32_t *end);
	virtual ~SwActiveThreadBase();
	int init();
	void deactivate();

	virtual int run() = 0;
	virtual int stopTimers() = 0;
	virtual void onAuthTimeout() = 0;
	virtual void onSrmTimeout() = 0;
	virtual int reset() = 0;

	uint8_t m_active;			/* +0x84 */
	uint32_t m_state;			/* +0x88 */
	SwAkeSessionBase *m_session;		/* +0x8C */
};

/* one 32-bit tick window: the start and the end it expires at */
struct SwAkeTimerWindow {
	uint32_t start;
	uint32_t end;
};

/* a tick window with its own enable flag */
struct SwAkeTimer {
	uint32_t start;
	uint32_t end;
	uint8_t active;
};

/* the sink AKE timeout thread (vtable 0x8109AAF0): one timer per awaited
 * AKE message, armed and disarmed by the session's protocol events */
class SwTimeoutThread : public SwActiveThreadBase {
public:
	int startChallengeWait();
	int stopChallengeWait();
	bool isChallengeWaitExpired();
	int startResponseWait();
	int stopResponseWait();
	bool isResponseWaitExpired();
	int startExchangeKeyWait();
	int stopExchangeKeyWait();
	bool isExchangeKeyWaitExpired();
	int startRttReadyWait();
	int stopRttReadyWait();
	bool isRttReadyWaitExpired();
	int startRttSetupWait();
	int stopRttSetupWait();
	bool isRttSetupWaitExpired();
	int startRttTestWait();
	int stopRttTestWait();
	bool isRttTestWaitExpired();
	int startRttVerifyWait();
	int stopRttVerifyWait();
	bool isRttVerifyWaitExpired();
	int startRttExchangeKeyWait();
	int stopRttExchangeKeyWait();
	bool isRttExchangeKeyWaitExpired();
	int startSrmWait();
	int stopSrmWait();
	bool isSrmWaitExpired();
	virtual int stopTimers();
	virtual void onAuthTimeout();
	virtual void onSrmTimeout();
	virtual int reset();
	int startMoveRttReadyWait();
	int stopMoveRttReadyWait();
	bool isMoveRttReadyWaitExpired();
	int startMoveRttExchangeKeyWait();
	int stopMoveRttExchangeKeyWait();
	bool isMoveRttExchangeKeyWaitExpired();
	int startMoveSrmWait();
	int stopMoveSrmWait();
	bool isMoveSrmWaitExpired();
	explicit SwTimeoutThread(SwAkeSessionBase *session);
	virtual ~SwTimeoutThread();
	virtual int run();
	virtual int prepare();
	virtual uint32_t onChallengeSent();
	virtual uint32_t onChallengeReceived();
	virtual uint32_t onResponseReceived();
	virtual uint32_t onRttReadySent();
	virtual uint32_t onRttSetupReceived();
	virtual uint32_t onRttTestReceived();
	virtual uint32_t onExchangeKeyReceived(const int *srmCheck);
	virtual uint32_t onSrmReceived();
	virtual uint32_t onMoveInitiateSent();
	virtual uint32_t onMoveInitiateAccepted();
	virtual uint32_t onMoveFinalizeSent();
	virtual uint32_t onMoveCompleteSent();
	virtual uint32_t onResponseSent(uint8_t isMove);
	virtual uint32_t onRttReadyReceived(uint8_t isMove);
	virtual uint32_t onRttVerifyReceived(uint8_t isMove);
	virtual uint32_t onMvExchangeKeyReceived(const int *srmCheck);

	SwAkeTimerWindow m_challengeWait;		/* +0x90 */
	SwAkeTimerWindow m_responseWait;		/* +0x98 */
	SwAkeTimerWindow m_exchangeKeyWait;		/* +0xA0 */
	SwAkeTimerWindow m_rttReadyWait;		/* +0xA8 */
	SwAkeTimerWindow m_rttSetupWait;		/* +0xB0 */
	SwAkeTimerWindow m_rttTestWait;			/* +0xB8 */
	SwAkeTimerWindow m_rttVerifyWait;		/* +0xC0 */
	SwAkeTimerWindow m_rttExchangeKeyWait;		/* +0xC8 */
	SwAkeTimerWindow m_srmWait;			/* +0xD0 */
	uint8_t m_challengeWaitActive;			/* +0xD8 */
	uint8_t m_responseWaitActive;			/* +0xD9 */
	uint8_t m_exchangeKeyWaitActive;		/* +0xDA */
	uint8_t m_rttReadyWaitActive;			/* +0xDB */
	uint8_t m_rttSetupWaitActive;			/* +0xDC */
	uint8_t m_rttTestWaitActive;			/* +0xDD */
	uint8_t m_rttVerifyWaitActive;			/* +0xDE */
	uint8_t m_rttExchangeKeyWaitActive;		/* +0xDF */
	uint8_t m_srmWaitActive;			/* +0xE0 */
	SwAkeTimer m_moveRttReadyWait;			/* +0xE4 */
	SwAkeTimer m_moveRttExchangeKeyWait;		/* +0xF0 */
	SwAkeTimer m_moveSrmWait;			/* +0xFC */
};

/* concrete thread base that forwards the thread type to SwThread */
class SwWorkerThreadBase : public SwThread {
public:
	explicit SwWorkerThreadBase(int threadType);
	virtual ~SwWorkerThreadBase();
};

/* ---- SwAkeTcpChannel (buffered DTCP-IP AKE TCP frame reader/writer + TTL probe) ---- */
class SwAkeTcpChannel {
public:
	SwAkeTcpChannel();
	virtual ~SwAkeTcpChannel();

	virtual int connectTo(const SwNetAddress &addr, int timeoutMs = 5000);
	virtual int attachAccepted(SwTcpSocket *clientSock, const SwSocket &serverSock);
	virtual int listenOn(const SwNetAddress &addr);
	virtual int acceptChannel(SwAkeTcpChannel **outChannel);
	virtual int waitReadable(int timeoutMs);
	virtual int sendRaw(const void *buf, uint32_t len);
	virtual int recvRaw(void *outBuf, unsigned int *outLen, int timeoutMs);
	virtual int cancel();
	virtual int abort();
	virtual int disconnectSocket();
	virtual int close();
	virtual int getPeerAddress(SwNetAddress &out);
	virtual int getLocalAddress(SwNetAddress &out);
	virtual int getPeerTtl(uint8_t *outTtl);
	int getSocketFd(int *outFd);

private:
	static int configureSocket(SwTcpSocket *sock);
	bool hasHeader() const;
	bool hasFullFrame(uint16_t payloadLen) const;

	SwTcpSocket *m_sock;		/* +0x04 */
	uint8_t m_rxBuf[1036];		/* +0x08 */
	uint32_t m_bufUsed;		/* +0x414 */
	uint8_t m_ttlEnabled;		/* +0x418 */
	uint8_t m_reserved[3];		/* +0x419 */
	SwTtlProbe m_ttlProbe;		/* +0x41C */
	int m_lastErr;			/* +0x424 */
	int m_cancelFlag;		/* +0x428 */
};

/* callback observer base (vtable 0x81099F74): the sink authentication, SRM and move
 * notifications the AKE engine raises, each a no-op unless the observer overrides it */
class SwAkeObserverBase {
public:
	SwAkeObserverBase() {}
	virtual ~SwAkeObserverBase() {}

	virtual void onLegacySinkAuthSuccess(const SwNetAddress &addr, const SwString &host) {}
	virtual void onLegacySinkAuthFailed(const SwNetAddress &addr, int err) {}
	virtual void onSinkSrmTxFailed(const SwNetAddress &addr, int err) {}
	virtual bool isValidConnection(int sock) { return true; }
	virtual void onSrmUpdated(const SwNetAddress &addr, const void *data, size_t len) {}
	virtual void onMoveAuthSucceeded(const SwNetAddress &addr, const SwString &host,
					 uint8_t label, uint32_t sessionId) {}
	virtual void onMoveAuthFailed(const SwNetAddress &addr, uint32_t sessionId, int err) {}
	virtual void onMoveFinalizeAccepted(const SwNetAddress &addr, uint8_t label) {}
	virtual void onMoveFinalizeFailed(const SwNetAddress &addr, uint8_t label, int err) {}
	virtual void onMoveCompleteAccepted(const SwNetAddress &addr, uint8_t label) {}
	virtual void onMoveCompleteFailed(const SwNetAddress &addr, uint8_t label, int err) {}
	virtual void onMoveCancelReceived(const SwNetAddress &addr, uint8_t label) {}
	virtual void onSinkAuthSuccess(const SwNetAddress &addr, const SwString &host,
				       uint32_t sessionId) {}
	virtual void onSinkAuthFailed(const SwNetAddress &addr, uint32_t sessionId, int err) {}
};

/* ---- SwAkeSessionEntry, SwAkeSessionList & SwAkeMoveSessionList ---- */
class SwSinkAuthThread;

/* one authenticated peer of a session group (vtable 0x8109CB28) */
class SwAkeSessionEntry {
public:
	explicit SwAkeSessionEntry(SwObjectList *owner);
	virtual ~SwAkeSessionEntry();

	int setPeerAddr(const SwNetAddress &addr);
	int getPeerAddr(SwNetAddress *out) const;
	int attach(SwSinkAuthThread *session);
	int getSession(SwSinkAuthThread **out) const;
	int detach();
	void setLabel(uint8_t label);
	uint8_t label() const;
	virtual int state();
	SwSinkAuthThread *takeSession();

private:
	SwNetAddress m_peerAddr;	/* +0x04 */
	uint8_t m_label;		/* +0x18 */
	SwSinkAuthThread *m_session;	/* +0x1C */
	SwObjectList *m_owner;		/* +0x20 */
};

/* the authenticated sink sessions, one SwObjectList per id (vtable 0x8109AEA8) */
class SwAkeSessionList {
public:
	SwAkeSessionList();
	virtual ~SwAkeSessionList();

	int add(uint32_t id, const SwNetAddress &addr, uint8_t label,
		SwSinkAuthThread *session);
	int detachAndFind(uint32_t id, const SwNetAddress &addr, uint8_t *outLabel,
			  SwSinkAuthThread **outSession);
	int collectAddresses(uint32_t id, SwListBase &out);
	int setLabel(uint32_t id, const SwNetAddress &addr, uint8_t label);
	int attach(uint32_t id, const SwNetAddress &addr, SwSinkAuthThread *session);
	int collectIds(SwListBase &out) const;
	int remove(const SwNetAddress &addr);
	virtual int clearSessions() const;
	int releaseSession(SwSinkAuthThread *session) const;
	int isLoopback(uint32_t id, uint8_t *outLoopback);
	int findIds(const SwNetAddress &addr, SwListBase &out) const;

private:
	void abortSessions() const;
	int allStopped() const;
	static SwObjectList *findGroup(uint32_t id, const SwListBase &groups);

	SwListBase m_groups;	/* +0x04 */
	mutable SwMutex m_mutex;	/* +0x10 */
};

/* the authenticated move sessions, one SwObjectList per id with its move
 * label and key-expiry word (vtable 0x8109AF78) */
class SwAkeMoveSessionList {
public:
	SwAkeMoveSessionList();
	virtual ~SwAkeMoveSessionList();

	int add(uint32_t id, const SwNetAddress &addr, uint8_t label, int keyExpire,
		uint8_t entryLabel, SwSinkAuthThread *session);
	int detachAndFind(uint32_t id, const SwNetAddress &addr, uint8_t label,
			  uint8_t *outLabel, SwSinkAuthThread **outSession);
	int collectAddresses(uint32_t id, SwListBase &out);
	int setLabel(uint32_t id, const SwNetAddress &addr, uint8_t label,
		     uint8_t entryLabel);
	int attach(uint32_t id, const SwNetAddress &addr, uint8_t label,
		   SwSinkAuthThread *session);
	int collectIds(SwListBase &out) const;
	int removeIfKeyExpire(const SwNetAddress &addr, const uint32_t &keyExpire);
	int remove(const SwNetAddress &addr);
	int removeIfLabel(const SwNetAddress &addr, uint8_t label);
	virtual int clearSessions() const;
	int isLoopback(uint32_t id, uint8_t *outLoopback);
	int findIds(const SwNetAddress &addr, SwListBase &out) const;
	int findIdsIfKeyExpire(const SwNetAddress &addr, const uint32_t &keyExpire,
			       SwListBase &out) const;
	int getId(uint32_t *outId, const SwNetAddress &addr, uint8_t label,
		  uint32_t filter) const;
	int getState(uint8_t *outState, const SwNetAddress &addr, uint8_t label) const;
	int deactivate(const SwNetAddress &addr, uint8_t label) const;

private:
	void abortSessions() const;
	int allStopped() const;
	static SwObjectList *findGroup(uint32_t id, const SwListBase &groups);

	SwListBase m_groups;	/* +0x04 */
	mutable SwMutex m_mutex;	/* +0x10 */
};

#endif /* SW_AKE_TRANSPORT_H */
