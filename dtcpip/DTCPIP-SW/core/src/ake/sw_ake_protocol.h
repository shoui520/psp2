/*
 * AKE protocol context classes: the 28-byte frame owner base, the 40-byte
 * protocol object stored by SwAkeSessionBase at +0x30, and the two helper
 * objects it owns.  Layouts recovered from the original constructors.
 */
#ifndef SW_AKE_PROTOCOL_H
#define SW_AKE_PROTOCOL_H

#include <stdint.h>

class SwTripleOwner;

/* 8-byte session unit: a session id plus a virtual destructor */
class SwAkeSessionUnit {
public:
	explicit SwAkeSessionUnit(uint32_t sessionId);
	virtual ~SwAkeSessionUnit();

	int init();

private:
	uint32_t m_sessionId;		/* +0x04 */
};

/* 8-byte auxiliary session unit */
class SwAkeSessionUnitAux {
public:
	explicit SwAkeSessionUnitAux(uint32_t sessionId);
	virtual ~SwAkeSessionUnitAux();

	int init();

private:
	uint32_t m_sessionId;		/* +0x04 */
};

/* 12-byte session owner: session id and the triple owner */
class SwAkeSessionOwner {
public:
	SwAkeSessionOwner(uint32_t sessionId, SwTripleOwner *owner);
	virtual ~SwAkeSessionOwner();

private:
	uint32_t m_sessionId;		/* +0x04 */
	SwTripleOwner *m_owner;		/* +0x08 */
};

/* 20-byte frame reader: session id, callback, channel and running flag */
class SwAkeFrameReader {
public:
	SwAkeFrameReader(uint32_t sessionId, void *callback, void *channel);
	virtual ~SwAkeFrameReader();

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

	virtual int readerRun() = 0;
	virtual int process() = 0;
	virtual int ownerRun(void *arg) = 0;
	virtual int run(void *arg) = 0;
	virtual int getStateMask() = 0;
	virtual int getResult() = 0;

private:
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
	SwAkeProtocol(uint32_t sessionId, uint32_t a, uint32_t b, uint32_t c,
		      uint32_t d, uint32_t e);
	virtual ~SwAkeProtocol();

	virtual int process() = 0;
	virtual int run(void *arg) = 0;
	virtual int getStateMask() = 0;
	virtual int getResult() = 0;

private:
	uint32_t m_sessionId;		/* +0x1C */
	void *m_session;			/* +0x20 */
	uint32_t m_result;		/* +0x24 */
};

#endif /* SW_AKE_PROTOCOL_H */
