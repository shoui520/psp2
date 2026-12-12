/*
 * AKE protocol context classes: the 28-byte frame owner base, the 40-byte
 * protocol object stored by SwAkeSessionBase at +0x30, and the two helper
 * objects it owns.  Layouts recovered from the original constructors.
 */
#ifndef SW_AKE_PROTOCOL_H
#define SW_AKE_PROTOCOL_H

#include <stdint.h>
#include "../osal/sw_osal_cpp.h"

class SwTripleOwner;
class SwAkePacket;
class SwAkeSessionBase;
class SwAkeStateMask;
class SwAkeStateTracker;
class SwAkeTcpChannel;
class SwAkeProtocolBase;
class SwAkePacket;
class SwAkeTcpChannel;
class SwAkeCmdTimerThread;
class SwAkeConfig;
class SwSinkCkcThread;
class SwNetAddress;
class SwAkeProtocolHost;
class SwAkeFrameBase;

/* 8-byte session unit: the channel pointer plus a virtual destructor */
class SwAkeSessionUnit {
public:
	explicit SwAkeSessionUnit(SwAkeTcpChannel *channel);
	virtual ~SwAkeSessionUnit();

	int init();
	int sendRaw(const void *buf, uint32_t len);

private:
	SwAkeTcpChannel *m_channel;	/* +0x04 */
};

/* 8-byte auxiliary session unit */
class SwAkeSessionUnitAux {
public:
	explicit SwAkeSessionUnitAux(SwAkeTcpChannel *channel);
	virtual ~SwAkeSessionUnitAux();

	int init();
	int recvFrame(uint8_t *buf, unsigned int *size);
	__attribute__((always_inline)) SwAkeTcpChannel *channel() const
	{
		return m_channel;
	}

private:
	SwAkeTcpChannel *m_channel;	/* +0x04 */
};

/* 12-byte session owner: session id and the triple owner */
class SwAkeSessionOwner {
public:
	SwAkeSessionOwner(SwAkeTcpChannel *channel, SwTripleOwner *owner);
	virtual ~SwAkeSessionOwner();

	int init();
	int sendPacket(SwAkeFrameBase *frame);
	int sendFrame(SwAkeFrameBase *frame);
	__attribute__((always_inline)) SwTripleOwner *owner() const
	{
		return m_owner;
	}

private:
	SwAkeTcpChannel *m_channel;	/* +0x04 */
	SwTripleOwner *m_owner;		/* +0x08 */
};

/* 20-byte frame reader: channel, callback, triple owner and running flag */
class SwAkeFrameReader {
public:
	SwAkeFrameReader(SwAkeTcpChannel *channel, SwAkeProtocolBase *callback,
			 SwTripleOwner *triple);
	virtual ~SwAkeFrameReader();

	int stop();
	int init();
	int run();
	uint8_t isRunning() const;

	__attribute__((always_inline)) SwAkeTcpChannel *channel() const
	{
		return m_channel;
	}

public:
	SwAkeTcpChannel *m_channel;	/* +0x04 */
	SwAkeProtocolBase *m_callback;	/* +0x08 */
	SwTripleOwner *m_triple;	/* +0x0C */
	uint8_t m_running;		/* +0x10 */
	uint8_t m_reserved[3];
};

/* 28-byte base: three words, then the triple owner and two helpers */
class SwAkeProtocolBase {
public:
	SwAkeProtocolBase(SwAkeTcpChannel *channel, const SwAkeConfig *config,
			  SwAkeStateTracker *tracker);
	virtual ~SwAkeProtocolBase();

	virtual int readerRun();
	int readerStop();
	uint8_t readerIsRunning() const;
	int cancel();
	virtual int process() = 0;
	virtual int ownerRun(void *arg);
	virtual void run(SwAkeFrameBase *frame) = 0;
	virtual void onChannelError(int error) = 0;
	virtual void onTimeout(int error) = 0;
	virtual int handlePacket(SwAkePacket *command, uint8_t dependentNone,
				 uint8_t exchangeKeyNone) = 0;

	int sendControlFrame(SwAkePacket *packet);
	int buildAndSend(SwAkePacket *packet, SwAkeSessionOwner *owner);
	int sendBytePairPacket(uint8_t value, const uint8_t *first,
			       const uint8_t *second);
	int sendMoveTriplePacket(SwAkePacket *source, const uint8_t *first,
				 const uint8_t *second, const uint8_t *third,
				 uint8_t flags);
	int sendStatusResponse(SwAkePacket *source, uint8_t procedureFlags);
	int sendRttSetupResponse(SwAkePacket *source, uint8_t subfnParam);

public:
	SwAkeTcpChannel *m_channel;	/* +0x04 */
	const SwAkeConfig *m_config;	/* +0x08 */
	SwAkeStateTracker *m_tracker;	/* +0x0C */
	SwTripleOwner *m_triple;	/* +0x10 */
	SwAkeSessionOwner *m_owner;	/* +0x14 */
	SwAkeFrameReader *m_reader;	/* +0x18 */
};

/* 40-byte protocol object: base plus session id and two words */
class SwAkeProcedureInfo;

class SwAkeProtocol : public SwAkeProtocolBase {
public:
	SwAkeProtocol(uint32_t sessionId, SwAkeSessionBase *session,
		      SwAkeTcpChannel *channel, const SwAkeConfig *config,
		      SwAkeStateTracker *tracker, SwAkeProcedureInfo *procInfo);
	virtual ~SwAkeProtocol();

	virtual int process();
	virtual void run(SwAkeFrameBase *frame);
	virtual void onChannelError(int error);
	virtual void onTimeout(int error);
	virtual int handlePacket(SwAkePacket *command, uint8_t dependentNone,
				 uint8_t exchangeKeyNone);

private:
	uint32_t m_sessionId;		/* +0x1C */
	SwAkeSessionBase *m_session;	/* +0x20 */
	SwAkeProcedureInfo *m_procInfo;	/* +0x24 */
};

/* one-word protocol variant (vtable 0x8109AB88): base fields plus the session
 * pointer/word at +0x1C */
class SwAkeProtocolUnit : public SwAkeProtocolBase {
public:
	SwAkeProtocolUnit(SwAkeProtocolHost *host, SwAkeTcpChannel *channel,
			  const SwAkeConfig *config, SwAkeStateTracker *tracker);
	virtual ~SwAkeProtocolUnit();

	virtual int process();
	virtual int handlePacket(SwAkePacket *command, uint8_t dependentNone,
				 uint8_t exchangeKeyNone);
	virtual void run(SwAkeFrameBase *frame);
	virtual void onChannelError(int error);
	virtual void onTimeout(int error);
	int buildAndSend(SwAkePacket *packet, SwAkeSessionOwner *owner);
	__attribute__((always_inline)) int controlFrame(void *pkt)
	{
		return sendControlFrame((SwAkePacket *)pkt);
	}
	__attribute__((always_inline)) int statusResponse(void *pkt, uint8_t code)
	{
		return sendStatusResponse((SwAkePacket *)pkt, code);
	}

private:
	SwAkeProtocolHost *m_host;	/* +0x1C */
};

/* 0xA4-byte sink content-key-confirmation (CKC) protocol host owned by
 * SwSinkCkcThread (vtable 0x8109AB6C: process, startUnit, stopUnit, D1, D0):
 * it opens the TCP channel to the source, runs a protocol unit over it and
 * sends CONT_KEY_CONF / MV_CONT_KEY_CONF commands; name ours. */
class SwAkeProtocolHost {
public:
	SwAkeProtocolHost(uint32_t sessionId, const SwAkeConfig *config,
			  const SwNetAddress *peerAddress, SwSinkCkcThread *owner,
			  uint8_t isMove, uint8_t moveLabel);

	virtual int process();
	virtual int startUnit();
	virtual int stopUnit();
	virtual ~SwAkeProtocolHost();

	int init();
	int runStep();
	void abort();
	uint8_t isReaderRunning();

	void dispatchStatusPacket(SwAkePacket *pkt);
	void dispatchPacketWithPhase(SwAkeFrameBase *frame);
	void dispatchMovePacket(SwAkePacket *pkt);
	void handleContKeyConfResponse(SwAkePacket *response);
	void handleMvContKeyConfResponse(SwAkePacket *response);
	void releasePacket(SwAkeFrameBase *frame);
	int fail(int error);
	int waitOrFail(int error);

private:
	SwAkeStateMask *createStateMask(SwAkeStateMask **slot, uint64_t mask);
	int createStateMasks();
	int releaseStateMask(SwAkeStateMask **slot);
	int releaseStateMasks();
	int releaseObjects();
	int closeChannel();
	int finish();
	int notifyError(int error);
	int setWaiting();
	int stopSession();
	int stopReader();
	int startSession();
	void processContKeyConfResponse(SwAkePacket *response);
	void processMvContKeyConfResponse(SwAkePacket *response);
	int sendRttSetup(SwAkePacket *pkt);
	void handleMovePacket(SwAkePacket *pkt);
	int startWait();
	void releaseUnit();
	int sendMoveKey();

	uint32_t m_sessionId;			/* +0x04 */
	const SwAkeConfig *m_config;		/* +0x08 */
	const SwNetAddress *m_peerAddress;	/* +0x0C */
	SwSinkCkcThread *m_owner;		/* +0x10 */
	uint8_t m_waiting;			/* +0x14 */
	SwAkeStateMask *m_stateWait;		/* +0x18 */
	SwAkeStateMask *m_stateConfirm;		/* +0x1C */
	SwAkeStateMask *m_stateDone;		/* +0x20 */
	SwAkeStateMask *m_stateError;		/* +0x24 */
	SwAkeStateMask *m_stateMoveConfirm;	/* +0x28 */
	SwMutex m_unitMutex;			/* +0x30 */
	SwMutex m_waitMutex;			/* +0x60 */
	SwCondition *m_waitCond;		/* +0x90 */
	uint8_t m_isMove;			/* +0x94 */
	uint8_t m_moveLabel;			/* +0x95 */
	SwAkeStateTracker *m_tracker;		/* +0x98 */
	SwAkeTcpChannel *m_channel;		/* +0x9C */
	SwAkeProtocolBase *m_unit;		/* +0xA0 */
};

#endif /* SW_AKE_PROTOCOL_H */
