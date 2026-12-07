/*
 * AKE protocol context classes: the 28-byte frame owner base, the 40-byte
 * protocol object stored by SwAkeSessionBase at +0x30, and the two helper
 * objects it owns.  Layouts recovered from the original constructors.
 */
#ifndef SW_AKE_PROTOCOL_H
#define SW_AKE_PROTOCOL_H

#include <stdint.h>

class SwTripleOwner;
class SwAkeSessionBase;
class SwAkeTcpChannel;
class SwAkeCmdTimerThread;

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

private:
	SwAkeTcpChannel *m_channel;	/* +0x04 */
};

/* 12-byte session owner: session id and the triple owner */
class SwAkeSessionOwner {
public:
	SwAkeSessionOwner(uint32_t sessionId, SwTripleOwner *owner);
	virtual ~SwAkeSessionOwner();

	int init();

private:
	uint32_t m_sessionId;		/* +0x04 */
	SwTripleOwner *m_owner;		/* +0x08 */
};

/* 20-byte frame reader: session id, callback, channel and running flag */
class SwAkeFrameReader {
public:
	SwAkeFrameReader(uint32_t sessionId, void *callback, void *channel);
	virtual ~SwAkeFrameReader();

	int init();
	int run();

private:
	uint32_t m_sessionId;		/* +0x04 */
	void *m_callback;		/* +0x08 */
	void *m_channel;		/* +0x0C */
	uint8_t m_running;		/* +0x10 */
	uint8_t m_gap[3];
};

/* 28-byte base: three words, then the triple owner and two helpers */
class SwAkeProtocolBase {
public:
	SwAkeProtocolBase(uint32_t a, uint32_t b, uint32_t c);
	virtual ~SwAkeProtocolBase();

	virtual int readerRun();
	virtual int process() = 0;
	virtual int ownerRun(void *arg);
	virtual int run(void *arg) = 0;
	virtual int getStateMask();
	virtual int onTimeout(int error) = 0;

protected:
	uint32_t m_a;			/* +0x04 */
	uint32_t m_b;			/* +0x08 */
	uint32_t m_c;			/* +0x0C */
	SwTripleOwner *m_triple;	/* +0x10 */
	SwAkeSessionOwner *m_owner;	/* +0x14 */
	SwAkeFrameReader *m_reader;	/* +0x18 */
};

/* 40-byte protocol object: base plus session id and two words */
class SwAkeProtocol : public SwAkeProtocolBase {
public:
	SwAkeProtocol(uint32_t sessionId, SwAkeSessionBase *session,
		      uint32_t a, uint32_t b, uint32_t c, uint32_t d);
	virtual ~SwAkeProtocol();

	virtual int process();
	virtual int run(void *arg);
	virtual int onTimeout(int error);

private:
	uint32_t m_sessionId;		/* +0x1C */
	SwAkeSessionBase *m_session;	/* +0x20 */
	uint32_t m_result;		/* +0x24 */
};

/* one-word protocol variant (vtable 0x8109AB88): base fields plus the session
 * pointer/word at +0x1C */
class SwAkeProtocolUnit : public SwAkeProtocolBase {
public:
	SwAkeProtocolUnit(uint32_t value, uint32_t a, uint32_t b, uint32_t c);
	virtual ~SwAkeProtocolUnit();

private:
	uint32_t m_value;		/* +0x1C */
};

#endif /* SW_AKE_PROTOCOL_H */
