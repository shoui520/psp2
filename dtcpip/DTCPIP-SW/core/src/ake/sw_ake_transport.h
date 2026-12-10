/*
 * DTCPIP-SW AKE transport, timer, endpoint, and session management classes.
 */

#ifndef SW_AKE_TRANSPORT_H
#define SW_AKE_TRANSPORT_H

#include "../osal/sw_osal_cpp.h"
#include "../sdi/sw_sdi.h"
#include "sw_ake_packet.h"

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

/* callback observer variants (vtables 0x8109A2BC/0x8109A2D8): virtual dtors only */
class SwAkeObserverB {
public:
	virtual ~SwAkeObserverB();
};

class SwAkeObserverC {
public:
	SwAkeObserverC();
	virtual ~SwAkeObserverC();
};

/* event observer base (vtable 0x8109A004): a virtual destructor only */
class SwMwEventObserver {
public:
	SwMwEventObserver();
	virtual ~SwMwEventObserver();
};

/* callback observer base (vtable 0x81099F74): a virtual destructor only */
class SwAkeObserverBase {
public:
	SwAkeObserverBase();
	virtual ~SwAkeObserverBase();
};

/* ---- SwAkeSessionRecord & SwAkeSessionList ---- */
class SwSinkAuthThread;

/* 0x24-byte list entry (ctor 0x81046A90): a virtual destructor and the
 * state() query, the peer address at +4, the label byte at +0x18, the
 * attached auth thread at +0x1C and the owning container at +0x20 */
class SwAkeSessionEntry {
public:
	explicit SwAkeSessionEntry(void *owner = NULL);
	virtual ~SwAkeSessionEntry();

	virtual int state();

	SwNetAddress peerAddr;		/* +0x04 */
	uint8_t label;			/* +0x18 */
	uint8_t reserved[3];		/* +0x19 */
	SwSinkAuthThread *session;	/* +0x1C */
	void *owner;			/* +0x20 */

	/* table-model metadata carried after the 0x24-byte Sony layout */
	uint32_t sessionId;
	uint8_t akeLabel;
	uint8_t kxmLabel;
	uint8_t isMove;
	uint8_t authenticated;
	uint32_t keyExpireSec;
	uint8_t active;

	int setPeerAddr(const SwNetAddress &addr);
	int getPeerAddr(SwNetAddress *out) const;
};

class SwAkeSessionList {
public:
	SwAkeSessionList();
	virtual ~SwAkeSessionList() { clearAll(); }

	int add(SwAkeSessionEntry *entry);
	int removeById(uint32_t sessionId);
	int findIdsByAddr(const SwNetAddress &addr, SwPtrList<uint32_t> &outIds);
	int findIdsByAddrLabel(const SwNetAddress &addr, uint32_t label,
			       SwPtrList<uint32_t> &outIds);
	int getIdByAddrLabel(uint32_t *outId, const SwNetAddress &addr,
			     uint8_t label, uint32_t filter);
	int getLabelByAddrLabel(uint8_t *outLabel, const SwNetAddress &addr,
				uint8_t label);
	int deactivateByAddr(const SwNetAddress &addr, uint8_t gate);
	SwAkeSessionEntry *findByAddr(const SwNetAddress &addr);
	SwAkeSessionEntry *findById(uint32_t sessionId);
	SwAkeSessionEntry *findByLabel(uint8_t label);
	void clearAll();

public:
	SwPtrList<SwAkeSessionEntry> m_entries;
	SwMutex m_mutex;
};

#endif /* SW_AKE_TRANSPORT_H */
