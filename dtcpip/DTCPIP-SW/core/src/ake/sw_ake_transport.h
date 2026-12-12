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
class SwAkeCmdTimerCallback {
public:
	virtual ~SwAkeCmdTimerCallback() {}
	virtual void onAkeTimeout(int errorCode) = 0;
};

class SwAkeCmdTimerThread : public SwThread {
public:
	explicit SwAkeCmdTimerThread(void *owner);
	virtual ~SwAkeCmdTimerThread();

	int startTimer(uint32_t timeoutMs);
	int stopTimer();

	virtual int run();

public:
	uint8_t m_active;
	uint8_t m_reserved[3];
	void *m_owner;
	SwTimer m_timer;
};

extern "C" int swAkeTimerNotify(void *owner, int error);

/* abstract worker base that tracks an activity flag before joining */
class SwActiveThreadBase : public SwThread {
public:
	SwActiveThreadBase(uint32_t arg, int threadType);
	virtual ~SwActiveThreadBase();

	virtual int run() = 0;

public:
	uint8_t m_active;
	uint8_t m_reserved[3];
	uint32_t m_value;
	uint32_t m_arg;
};

/* Sony's timeout-worker operation table (vtable 0x8109AAF0): thread base
 * operations followed by the timeout-state slots the worker dispatches. */
class SwTimeoutStateOps {
public:
	virtual ~SwTimeoutStateOps() = 0;
	virtual int getResult() = 0;
	virtual void stop() = 0;
	virtual bool isStopped() = 0;
	virtual int getState() = 0;
	virtual int join() = 0;
	virtual int run() = 0;
	virtual int clearTimeoutState() = 0;
	virtual int handleTimeoutStateA() = 0;
	virtual int handleTimeoutStateB() = 0;
	virtual int resetTimeoutState() = 0;
};

/* timeout/state worker (vtable 0x8109AAF0): twelve timeout slots, the first nine
 * kept as parallel word/flag arrays and the last three as slot records */
class SwTimeoutThread : public SwActiveThreadBase {
public:
	explicit SwTimeoutThread(uint32_t arg);
	virtual ~SwTimeoutThread();

	virtual int run();
	virtual int clearTimeoutFlags();

	int resetTimeoutState();
	int handleTimeoutState(uint32_t *message);
	int handleTimeoutStateAlt(uint32_t *message);

public:
	struct TimeoutSlot {
		uint32_t start;
		uint32_t end;
		uint8_t flag;
		uint8_t padding[3];
	};

	uint32_t m_timeoutWords[18];	/* +0x90 */
	uint8_t m_timeoutFlags[9];	/* +0xD8 */
	uint8_t m_timeoutGap[3];	/* +0xE1 */
	struct TimeoutSlot m_timeoutExtra[3];	/* +0xE4 */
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
	__attribute__((always_inline)) int sendPacket(SwAkePacket *pkt)
	{
		if (!pkt)
			return 5;
		if (!m_sock)
			return 4;
		uint8_t *wire = NULL;
		uint32_t len = 0;
		int err = pkt->serialize(&wire, &len);
		if (err != 0)
			return err;
		uint32_t sentTotal = 0;
		while (sentTotal < len) {
			if (m_cancelFlag)
				return 1024;
			if (!m_sock->waitWritable(5000, &m_cancelFlag))
				return 207;
			int n = m_sock->send(wire + sentTotal, len - sentTotal);
			if (n <= 0)
				return 207;
			sentTotal += (uint32_t)n;
		}
		return 0;
	}
	virtual int sendRaw(const void *buf, uint32_t len);
	virtual int recvRaw(void *outBuf, unsigned int *outLen, int timeoutMs);
	virtual int cancel();
	virtual int abort();
	virtual int disconnectSocket();
	virtual int close();
	virtual int getPeerAddress(SwNetAddress &out);
	virtual int getLocalAddress(SwNetAddress &out);
	virtual int getPeerTtl();
	int getSocketFd(int *outFd);

private:
	static int configureSocket(SwTcpSocket *sock);
	int fillBuffer(int timeoutMs);
	bool hasHeader() const { return m_bufUsed >= 3; }
	__attribute__((always_inline)) bool hasFullFrame(uint16_t payloadLen) const { return m_bufUsed >= (uint32_t)payloadLen + 3u; }

	SwTcpSocket *m_sock;		/* +0x04 */
	uint8_t m_rxBuf[1036];		/* +0x08 */
	uint32_t m_bufUsed;		/* +0x414 */
	uint8_t m_ttlEnabled;		/* +0x418 */
	uint8_t m_reserved[3];		/* +0x419 */
	SwTtlProbe m_ttlProbe;		/* +0x41C */
	int m_lastErr;			/* +0x424 */
	int m_cancelFlag;		/* +0x428 */
};

/* callback observer base (vtable 0x81099F74): a virtual destructor only */
class SwAkeObserverBase {
public:
	SwAkeObserverBase();
	virtual ~SwAkeObserverBase();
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
