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
	SwAkeFrameReader(SwAkeTcpChannel *channel, void *callback,
			 SwTripleOwner *triple);
	virtual ~SwAkeFrameReader();

	int init();
	int run();

	__attribute__((always_inline)) SwAkeTcpChannel *channel() const
	{
		return m_channel;
	}
	__attribute__((always_inline)) void clearRunning() { m_running = 0; }
	__attribute__((always_inline)) uint8_t running() const { return m_running; }

public:
	SwAkeTcpChannel *m_channel;	/* +0x04 */
	void *m_callback;		/* +0x08 */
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
	virtual int process() = 0;
	virtual int ownerRun(void *arg);
	virtual void run(SwAkeFrameBase *frame) = 0;
	virtual void onChannelError(int error) = 0;
	virtual void onTimeout(int error) = 0;
	virtual int handlePacket(SwAkePacket *command, uint8_t dependentNone,
				 uint8_t exchangeKeyNone) = 0;

	int sendControlFrame(SwAkePacket *packet);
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

/* 0xA4-byte protocol host: four words, five zero words, two mutexes, state
 * and mode bytes and three trailing words (vtable 0x8109AB6C). The five
 * virtuals are the unit's protocol entry points (0x8101F6E2/0x8101F774/
 * 0x8101F884/0x8101FD9C/0x8101FDD8); name ours. */
class SwAkeProtocolHost {
public:
	SwAkeProtocolHost(uint32_t a, const SwAkeConfig *config, uint32_t c,
			  uint32_t d, uint8_t mode, uint8_t kind);
	virtual ~SwAkeProtocolHost();

	virtual int process();
	virtual int startUnit();
	virtual int stopUnit();

	int startSession();
	int runStep();
	int sendMoveKey();
	int sendRttSetup(SwAkePacket *pkt);
	void dispatchStatusPacket(SwAkePacket *pkt);
	void dispatchPacketWithPhase(SwAkeFrameBase *frame);
	int handleMovePacket(SwAkePacket *pkt);
	void dispatchMovePacket(SwAkePacket *pkt);
	void releasePacket(SwAkeFrameBase *frame);

public:
	uint32_t m_a;			/* +0x04 */
	const SwAkeConfig *m_config;	/* +0x08 */
	uint32_t m_c;			/* +0x0C */
	uint32_t m_d;			/* +0x10 */
	uint8_t m_flags;		/* +0x14 */
	SwAkeStateMask *m_r0;		/* +0x18 */
	SwAkeStateMask *m_r1;		/* +0x1C */
	SwAkeStateMask *m_r2;		/* +0x20 */
	SwAkeStateMask *m_r3;		/* +0x24 */
	SwAkeStateMask *m_r4;		/* +0x28 */
	SwMutex m_mutex1;		/* +0x30 */
	SwMutex m_mutex2;		/* +0x60 */
	SwCondition *m_cond;		/* +0x90 */
	uint8_t m_mode;			/* +0x94 */
	uint8_t m_kind;			/* +0x95 */
	SwAkeStateTracker *m_tracker;	/* +0x98 */
	SwAkeTcpChannel *m_channel;	/* +0x9C */
	SwAkeProtocolBase *m_unit;	/* +0xA0 */
};

#endif /* SW_AKE_PROTOCOL_H */
