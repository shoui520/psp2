/*
 * DTCPIP-SW AKE wire framing and DTCP-IP AKE packet serialization/parsing.
 */

#include "sw_ake_packet.h"
#include "sw_ake_protocol.h"
#include "sw_ake_transport.h"
#include "../engine/sw_engine.h"

#include <string.h>
#include <new>

/* two independent flag bytes at +0x04/+0x05 (vtable 0x8109A894) */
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

SwFlagPair::SwFlagPair()
	: m_first(0), m_second(0)
{
}

SwFlagPair::~SwFlagPair()
{
	m_first = 0;
	m_second = 0;
}

int SwFlagPair::setFirst()
{
	m_first = 1;
	return 1;
}

int SwFlagPair::setSecond()
{
	m_second = 1;
	return 1;
}

int SwFlagPair::clearFirst()
{
	m_first = 0;
	return 0;
}

int SwFlagPair::clearSecond()
{
	m_second = 0;
	return 0;
}

unsigned char SwFlagPair::first() const
{
	return m_first;
}

unsigned char SwFlagPair::second() const
{
	return m_second;
}

/* two values and three owned polymorphic objects (vtable 0x8109AE0C) */
class SwTripleOwner {
public:
	SwTripleOwner(SwAkeTcpChannel *channel, SwAkeProtocolBase *protocol);
	virtual ~SwTripleOwner();

	int init();
	int sendPacket(SwAkePacket *pkt);
	__attribute__((always_inline)) SwAkeProtocolBase *protocol() { return m_protocol; }

private:
	SwAkeTcpChannel *m_channel;
	SwAkeProtocolBase *m_protocol;
	SwAkeSessionUnit *m_unit;
	SwAkeSessionUnitAux *m_aux;
	SwAkeCmdTimerThread *m_timer;
};

SwTripleOwner::SwTripleOwner(SwAkeTcpChannel *channel, SwAkeProtocolBase *protocol)
	: m_channel(channel), m_protocol(protocol), m_unit(NULL), m_aux(NULL),
	  m_timer(NULL)
{
}

SwTripleOwner::~SwTripleOwner()
{
	delete m_timer;
	m_timer = NULL;
	delete m_aux;
	m_aux = NULL;
	delete m_unit;
	m_unit = NULL;
}

int SwTripleOwner::init()
{
	delete m_timer;
	m_timer = NULL;
	delete m_aux;
	m_aux = NULL;
	delete m_unit;
	m_unit = NULL;
	m_unit = new (std::nothrow) SwAkeSessionUnit(m_channel);
	m_aux = new (std::nothrow) SwAkeSessionUnitAux(m_channel);
	m_timer = new (std::nothrow) SwAkeCmdTimerThread(this);
	if (m_unit == NULL || m_aux == NULL || m_timer == NULL) {
		delete m_timer;
		m_timer = NULL;
		delete m_aux;
		m_aux = NULL;
		delete m_unit;
		m_unit = NULL;
		return 2;
	}
	int err = m_unit->init();
	if (err == 0)
		err = m_aux->init();
	if (err == 0)
		err = m_timer->stopTimer();
	if (err == 0)
		m_timer->start();
	if (err != 0) {
		delete m_timer;
		m_timer = NULL;
		delete m_aux;
		m_aux = NULL;
		delete m_unit;
		m_unit = NULL;
	}
	return err;
}

int SwTripleOwner::sendPacket(SwAkePacket *pkt)
{
	if (m_unit == NULL || m_timer == NULL)
		return 4;
	int err = 0;
	SwScopedArray<uint8_t> frame(1035);
	uint32_t len = 0;
	err = pkt->serializeHeaders(frame.get(), &len);
	if (err == 0) {
		uint8_t started = 1;
		if (pkt->statusCode() != 0)
			started = (uint8_t)m_timer->startTimer(0);
		if (started)
			err = m_unit->sendRaw(frame.get(), len);
		else
			err = 1034;
	}
	return err;
}

/* session owners keep their triple owner at +8 and forward packets to it */
struct SwSessionOwnerView {
	unsigned char gap8[8];
	SwTripleOwner *owner;
};

extern "C" int swSessionSendPacketCopy(void *self, SwAkePacket *pkt)
{
	struct SwSessionOwnerView *view = (struct SwSessionOwnerView *)self;

	return view->owner->sendPacket(pkt);
}

extern "C" int swSessionSendPacketForwardCopy(void *self, SwAkePacket *pkt)
{
	struct SwSessionOwnerView *view = (struct SwSessionOwnerView *)self;

	return view->owner->sendPacket(pkt);
}

extern "C" int swAkeTimerNotify(void *owner, int error)
{
	SwTripleOwner *triple = static_cast<SwTripleOwner *>(owner);
	if (triple == NULL || triple->protocol() == NULL)
		return 0;
	return triple->protocol()->onTimeout(error);
}

/* ---- SwAkeSessionUnit ---- */

__attribute__((used)) SwAkeSessionUnit::SwAkeSessionUnit(SwAkeTcpChannel *channel)
	: m_channel(channel)
{
}

__attribute__((used)) SwAkeSessionUnit::~SwAkeSessionUnit()
{
}

__attribute__((used)) int SwAkeSessionUnit::init()
{
	return 0;
}

int SwAkeSessionUnit::sendRaw(const void *buf, uint32_t len)
{
	if (buf == NULL)
		return 5;
	return m_channel->sendRaw(buf, len);
}

/* ---- SwAkeSessionUnitAux ---- */

__attribute__((used)) SwAkeSessionUnitAux::SwAkeSessionUnitAux(SwAkeTcpChannel *channel)
	: m_channel(channel)
{
}

__attribute__((used)) SwAkeSessionUnitAux::~SwAkeSessionUnitAux()
{
}

__attribute__((used)) int SwAkeSessionUnitAux::init()
{
	return 0;
}

/* ---- SwAkeSessionOwner ---- */

__attribute__((used)) SwAkeSessionOwner::SwAkeSessionOwner(uint32_t sessionId,
							   SwTripleOwner *owner)
	: m_sessionId(sessionId), m_owner(owner)
{
}

__attribute__((used)) SwAkeSessionOwner::~SwAkeSessionOwner()
{
}

__attribute__((used)) int SwAkeSessionOwner::init()
{
	return 0;
}

/* ---- SwAkeFrameReader ---- */

__attribute__((used)) SwAkeFrameReader::SwAkeFrameReader(uint32_t sessionId,
							 void *callback,
							 void *channel)
	: m_sessionId(sessionId), m_callback(callback), m_channel(channel),
	  m_running(1)
{
	m_gap[0] = 0;
	m_gap[1] = 0;
	m_gap[2] = 0;
}

__attribute__((used)) SwAkeFrameReader::~SwAkeFrameReader()
{
}

__attribute__((used)) int SwAkeFrameReader::init()
{
	return 0;
}

__attribute__((used)) int SwAkeFrameReader::run()
{
	return 0;
}

/* ---- SwAkeProtocolBase ---- */

__attribute__((used)) SwAkeProtocolBase::SwAkeProtocolBase(uint32_t a, uint32_t b,
							   uint32_t c)
	: m_a(a), m_b(b), m_c(c), m_triple(NULL), m_owner(NULL), m_reader(NULL)
{
}

__attribute__((used)) SwAkeProtocolBase::~SwAkeProtocolBase()
{
	delete m_triple;
	m_triple = NULL;
	delete m_owner;
	m_owner = NULL;
	delete m_reader;
	m_reader = NULL;
}

/* ---- SwAkeProtocol ---- */

__attribute__((used)) SwAkeProtocol::SwAkeProtocol(uint32_t sessionId,
						   SwAkeSessionBase *session,
						   uint32_t a, uint32_t b,
						   uint32_t c, uint32_t d)
	: SwAkeProtocolBase(a, b, c), m_sessionId(sessionId),
	  m_session(session), m_result(d)
{
}

__attribute__((used)) SwAkeProtocol::~SwAkeProtocol()
{
}

__attribute__((used)) SwAkeProtocolUnit::SwAkeProtocolUnit(uint32_t value,
							   uint32_t a,
							   uint32_t b,
							   uint32_t c)
	: SwAkeProtocolBase(a, b, c), m_value(value)
{
}

__attribute__((used)) SwAkeProtocolUnit::~SwAkeProtocolUnit()
{
}

__attribute__((used)) int SwAkeProtocolBase::readerRun()
{
	return m_reader != NULL ? m_reader->run() : 4;
}

__attribute__((used)) int SwAkeProtocolBase::ownerRun(void *arg)
{
	(void)arg;
	return 4;
}

__attribute__((used)) int SwAkeProtocolBase::getStateMask()
{
	return 0;
}

__attribute__((used)) int SwAkeProtocol::process()
{
	delete m_reader;
	m_reader = NULL;
	delete m_owner;
	m_owner = NULL;
	delete m_triple;
	m_triple = NULL;
	m_triple = new (std::nothrow) SwTripleOwner(m_session ? m_session->channel() : NULL, this);
	if (m_triple == NULL)
		return 2;
	int err = m_triple->init();
	if (err == 0) {
		m_owner = new (std::nothrow) SwAkeSessionOwner(m_sessionId,
							       m_triple);
		m_reader = new (std::nothrow) SwAkeFrameReader(m_sessionId, this,
							      m_triple);
		if (m_owner != NULL && m_reader != NULL) {
			err = m_owner->init();
			if (err == 0)
				err = m_reader->init();
		} else {
			err = 2;
		}
	}
	if (err != 0) {
		delete m_reader;
		m_reader = NULL;
		delete m_owner;
		m_owner = NULL;
		delete m_triple;
		m_triple = NULL;
	}
	return err;
}

SwAkePacketVariant::~SwAkePacketVariant()
{
}

SwAkePacketVariant2::~SwAkePacketVariant2()
{
}

/* in-place status-command packet construction (vtable 0x8109B038 shape) */
static void *g_swAkeStatusVtable[34];

extern "C" void _ZN11SwAkePacketC2Eythhhhhhhhhhhh(
	void *self, unsigned long long typeMask, unsigned short payloadLen,
	unsigned char, unsigned char, unsigned char, unsigned char,
	unsigned char, unsigned char, unsigned char, unsigned char,
	unsigned char, unsigned char, unsigned char, unsigned char);

extern "C" void *swAkeStatusPacketConstruct(void *self, uint32_t payload,
					    uint32_t size)
{
	struct SwAkePacketPayloadView *view =
		(struct SwAkePacketPayloadView *)self;

	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, SW_AKE_PKT_AKE_STATUS_CMD, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	*(void **)self = g_swAkeStatusVtable;
	view->payload = (uint8_t *)(uintptr_t)payload;
	view->payloadSize = size;
	return self;
}

extern "C" void *swAkeStatusPacketConstructForward(void *self,
						   uint32_t payload,
						   uint32_t size)
{
	return swAkeStatusPacketConstruct(self, payload, size);
}

#define SW_AKE_CTOR_PAIR(n, mask)					\
extern "C" void *swAkePacketConstruct##n(void *self, uint32_t payload,	\
					 uint32_t size)			\
{									\
	struct SwAkePacketPayloadView *view =				\
		(struct SwAkePacketPayloadView *)self;			\
									\
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, mask, 0, 0, 0, 0, 0, 0,	\
					  0, 0, 0, 0, 0, 0, 0);		\
	*(void **)self = g_swAkeStatusVtable;				\
	view->payload = (uint8_t *)(uintptr_t)payload;			\
	view->payloadSize = size;					\
	return self;							\
}									\
extern "C" void *swAkePacketConstructForward##n(void *self,		\
						uint32_t payload,	\
						uint32_t size)		\
{									\
	return swAkePacketConstruct##n(self, payload, size);		\
}
SW_AKE_CTOR_PAIR(01, 0x800ull)
SW_AKE_CTOR_PAIR(02, 0x10ull)
SW_AKE_CTOR_PAIR(03, 0x100000000000ull)
SW_AKE_CTOR_PAIR(04, 0x4000ull)
SW_AKE_CTOR_PAIR(05, 0x1ull)
SW_AKE_CTOR_PAIR(06, 0x1000ull)
SW_AKE_CTOR_PAIR(07, 0x20ull)
SW_AKE_CTOR_PAIR(08, 0x4ull)
SW_AKE_CTOR_PAIR(09, 0x800000000ull)
SW_AKE_CTOR_PAIR(10, 0x400000000ull)
SW_AKE_CTOR_PAIR(11, 0x2000000000ull)
SW_AKE_CTOR_PAIR(12, 0x200000000ull)
SW_AKE_CTOR_PAIR(13, 0x1000000000ull)
SW_AKE_CTOR_PAIR(14, 0x100000000ull)
SW_AKE_CTOR_PAIR(15, 0x2ull)
SW_AKE_CTOR_PAIR(16, 0x2000ull)
SW_AKE_CTOR_PAIR(17, 0x80ull)
SW_AKE_CTOR_PAIR(18, 0x100ull)
SW_AKE_CTOR_PAIR(19, 0x200ull)
SW_AKE_CTOR_PAIR(20, 0x400ull)
SW_AKE_CTOR_PAIR(21, 0x8ull)
SW_AKE_CTOR_PAIR(22, 0x400000ull)
SW_AKE_CTOR_PAIR(23, 0x20000000ull)
SW_AKE_CTOR_PAIR(24, 0x100000ull)
SW_AKE_CTOR_PAIR(25, 0x80000000ull)
SW_AKE_CTOR_PAIR(26, 0x10000ull)
SW_AKE_CTOR_PAIR(27, 0x40000000ull)
SW_AKE_CTOR_PAIR(28, 0x200000ull)
SW_AKE_CTOR_PAIR(29, 0x40000ull)
SW_AKE_CTOR_PAIR(30, 0x20000000000ull)
SW_AKE_CTOR_PAIR(31, 0x10000000000ull)
SW_AKE_CTOR_PAIR(32, 0x80000000000ull)
SW_AKE_CTOR_PAIR(33, 0x8000000000ull)
SW_AKE_CTOR_PAIR(34, 0x40000000000ull)
SW_AKE_CTOR_PAIR(35, 0x4000000000ull)
SW_AKE_CTOR_PAIR(36, 0x1000000ull)
SW_AKE_CTOR_PAIR(37, 0x20000ull)
SW_AKE_CTOR_PAIR(38, 0x8000ull)
SW_AKE_CTOR_PAIR(39, 0x2000000ull)
SW_AKE_CTOR_PAIR(40, 0x4000000ull)
SW_AKE_CTOR_PAIR(41, 0x8000000ull)
SW_AKE_CTOR_PAIR(42, 0x10000000ull)
SW_AKE_CTOR_PAIR(43, 0x80000ull)

extern "C" void _ZN11SwAkePacketD2Ev(void *self);

#define SW_AKE_DTOR_TRIO(n)						\
extern "C" void *swAkePacketDestroy##n(void *self)			\
{									\
	struct SwAkePacketPayloadView *view =				\
		(struct SwAkePacketPayloadView *)self;			\
									\
	*(void **)self = g_swAkeStatusVtable;				\
	view->payload = NULL;						\
	_ZN11SwAkePacketD2Ev(self);					\
	return self;							\
}									\
extern "C" void swAkePacketDelete##n(void *self)			\
{									\
	swAkePacketDestroy##n(self);					\
	operator delete(self);						\
}									\
extern "C" void *swAkePacketDestroyForward##n(void *self)		\
{									\
	return swAkePacketDestroy##n(self);				\
}
SW_AKE_DTOR_TRIO(01)
SW_AKE_DTOR_TRIO(02)
SW_AKE_DTOR_TRIO(03)
SW_AKE_DTOR_TRIO(04)
SW_AKE_DTOR_TRIO(05)
SW_AKE_DTOR_TRIO(06)
SW_AKE_DTOR_TRIO(07)
SW_AKE_DTOR_TRIO(08)
SW_AKE_DTOR_TRIO(09)
SW_AKE_DTOR_TRIO(10)
SW_AKE_DTOR_TRIO(11)
SW_AKE_DTOR_TRIO(12)
SW_AKE_DTOR_TRIO(13)
SW_AKE_DTOR_TRIO(14)
SW_AKE_DTOR_TRIO(15)
SW_AKE_DTOR_TRIO(16)
SW_AKE_DTOR_TRIO(17)
SW_AKE_DTOR_TRIO(18)
SW_AKE_DTOR_TRIO(19)
SW_AKE_DTOR_TRIO(20)
SW_AKE_DTOR_TRIO(21)
SW_AKE_DTOR_TRIO(22)
SW_AKE_DTOR_TRIO(23)
SW_AKE_DTOR_TRIO(24)
SW_AKE_DTOR_TRIO(25)
SW_AKE_DTOR_TRIO(26)
SW_AKE_DTOR_TRIO(27)
SW_AKE_DTOR_TRIO(28)
SW_AKE_DTOR_TRIO(29)
SW_AKE_DTOR_TRIO(30)
SW_AKE_DTOR_TRIO(31)
SW_AKE_DTOR_TRIO(32)
SW_AKE_DTOR_TRIO(33)
SW_AKE_DTOR_TRIO(34)
SW_AKE_DTOR_TRIO(35)
SW_AKE_DTOR_TRIO(36)
SW_AKE_DTOR_TRIO(37)
SW_AKE_DTOR_TRIO(38)
SW_AKE_DTOR_TRIO(39)
SW_AKE_DTOR_TRIO(40)
SW_AKE_DTOR_TRIO(41)
SW_AKE_DTOR_TRIO(42)

/* the 0x81034840 group adds a payload length and a heap array to the packet */
extern "C" void _ZN18SwAkePacketVariantD2Ev(void *self);

struct SwAkePacketExtraView {
	void *vptr;
	unsigned char gap04[0x30];
	uint32_t size;		/* +0x34 */
	unsigned char gap38[4];
	void *array;		/* +0x3C */
};

extern "C" void *swAkePacketDestroy43(void *self)
{
	struct SwAkePacketExtraView *view = (struct SwAkePacketExtraView *)self;

	*(void **)self = g_swAkeStatusVtable;
	view->size = 0;
	delete[] (uint8_t *)view->array;
	_ZN18SwAkePacketVariantD2Ev(self);
	return self;
}

extern "C" void swAkePacketDelete43(void *self)
{
	swAkePacketDestroy43(self);
	operator delete(self);
}

extern "C" void *swAkePacketDestroyForward43(void *self)
{
	return swAkePacketDestroy43(self);
}



/* control frame with the +0x14..+0x24 fields (vtable 0x8109C604) */
static void *g_swAkeControlFrameVtable[8];

extern "C" void _ZN14SwAkeFrameBaseC2Ejthhh(void *self, unsigned int frameKind,
					    unsigned short payloadLen,
					    unsigned char frameType,
					    unsigned char akeProcedure,
					    unsigned char statusCode);
extern "C" void _ZN14SwAkeFrameBaseD2Ev(void *self);

struct SwAkeControlFrameView {
	void *vptr;
	unsigned char gap04[0x10];
	void *reservedWord;		/* +0x14 */
	void *payload;		/* +0x18 */
	void *size;		/* +0x1C */
	void *payloadArray;		/* +0x20 */
	uint32_t payloadLength;	/* +0x24 */
};

extern "C" void *swAkeControlFrameConstruct(void *self, void *payload, void *size)
{
	struct SwAkeControlFrameView *view =
		(struct SwAkeControlFrameView *)self;

	_ZN14SwAkeFrameBaseC2Ejthhh(self, 1, 0, 0, 0, 0);
	*(void **)self = g_swAkeControlFrameVtable;
	view->reservedWord = NULL;
	view->payload = payload;
	view->size = size;
	view->payloadArray = NULL;
	view->payloadLength = 0;
	return self;
}

/* control frame built from a packet source interface (vtable 0x8109C604) */
extern "C" void *swAkeControlFrameConstructFromSource(void *self, void *source)
{
	struct SwAkeControlFrameView *view =
		(struct SwAkeControlFrameView *)self;
	void **vtable = *(void ***)source;
	unsigned short payloadLen =
		((unsigned short (*)(void *))vtable[6])(source);
	unsigned char frameType =
		((unsigned char (*)(void *))vtable[5])(source);
	unsigned char akeProcedure =
		((unsigned char (*)(void *))vtable[7])(source);

	_ZN14SwAkeFrameBaseC2Ejthhh(self, 1, payloadLen, 8, frameType,
				    akeProcedure);
	*(void **)self = g_swAkeControlFrameVtable;
	view->reservedWord = source;
	view->payload = NULL;
	view->size = NULL;
	view->payloadArray = NULL;
	view->payloadLength = 0;
	return self;
}

extern "C" void *swAkeControlFrameConstructFromSourceForward(void *self,
							     void *source)
{
	return swAkeControlFrameConstructFromSource(self, source);
}

extern "C" void *swAkeControlFrameConstructForward(void *self, void *payload,
						   void *size)
{
	return swAkeControlFrameConstruct(self, payload, size);
}

extern "C" void *swAkeControlFrameDestroy(void *self)
{
	struct SwAkeControlFrameView *view =
		(struct SwAkeControlFrameView *)self;

	*(void **)self = g_swAkeControlFrameVtable;
	view->payload = NULL;
	delete[] (uint8_t *)view->payloadArray;
	_ZN14SwAkeFrameBaseD2Ev(self);
	return self;
}

extern "C" void swAkeControlFrameDelete(void *self)
{
	swAkeControlFrameDestroy(self);
	operator delete(self);
}

extern "C" void *swAkeControlFrameDestroyForward(void *self)
{
	return swAkeControlFrameDestroy(self);
}

/* ---- SwAkeFrameBase ---- */

SwAkeFrameBase::SwAkeFrameBase(uint32_t frameKind, uint16_t payloadLen, uint8_t frameType,
			       uint8_t akeProcedure, uint8_t statusCode)
	: m_frameKind(frameKind), m_frameType(frameType), m_payloadLen(payloadLen),
	  m_akeProcedure(akeProcedure), m_statusCode(statusCode),
	  m_hdr4(NULL), m_wireBuf(NULL)
{
}

SwAkeFrameBase::~SwAkeFrameBase()
{
	delete[] m_hdr4;
	m_hdr4 = NULL;
	resetWire();
}

bool SwAkeFrameBase::hasHdr4() const
{
	return m_hdr4 != NULL;
}

int SwAkeFrameBase::buildFrameHeader()
{
	delete[] m_hdr4;
	m_hdr4 = new (std::nothrow) uint8_t[4];
	if (!m_hdr4)
		return 2;
	m_hdr4[0] = m_frameType;
	uint16_t lenBe = swSwap16(m_payloadLen);
	memcpy(m_hdr4 + 1, &lenBe, 2);
	m_hdr4[3] = (uint8_t)((m_akeProcedure << 4) | (m_statusCode & 0x0Fu));
	return 0;
}

int SwAkeFrameBase::parseFrameHeader(const uint8_t *buf, uint32_t len)
{
	if (!buf || len < 4)
		return 5;
	delete[] m_hdr4;
	m_hdr4 = new (std::nothrow) uint8_t[4];
	if (!m_hdr4)
		return 2;
	memcpy(m_hdr4, buf, 4);
	m_frameType = buf[0];
	uint16_t lenBe = 0;
	memcpy(&lenBe, buf + 1, 2);
	m_payloadLen = swSwap16(lenBe);
	m_akeProcedure = (uint8_t)(buf[3] >> 4);
	m_statusCode = (uint8_t)(buf[3] & 0x0Fu);
	return 0;
}

int SwAkeFrameBase::getFrameHeader(void *out4, uint32_t *offset) const
{
	if (!out4)
		return 5;
	if (!m_hdr4)
		return 4;
	memcpy(out4, m_hdr4, 4);
	*offset += 4;
	return 0;
}

int SwAkeFrameBase::build()
{
	int err = buildFrameHeader();
	if (err != 0)
		return err;
	resetWire();
	m_wireBuf = new (std::nothrow) uint8_t[4];
	if (!m_wireBuf)
		return 2;
	memcpy(m_wireBuf, m_hdr4, 4);
	return 0;
}

int SwAkeFrameBase::parse(const uint8_t *buf, uint32_t len)
{
	return parseFrameHeader(buf, len);
}

int SwAkeFrameBase::serialize(uint8_t **outBuf, uint32_t *outLen)
{
	if (!outBuf || !outLen)
		return 5;
	int err = build();
	if (err != 0)
		return err;
	*outBuf = m_wireBuf;
	*outLen = ((SwAkePacket *)this)->payloadSize();
	return 0;
}

/* ---- SwAkePacket ---- */

SwAkePacket::SwAkePacket(uint64_t typeMask, uint16_t payloadLen, uint8_t frameType,
			 uint8_t ctypeOrResponse, uint8_t subfunction, uint8_t akeLabel,
			 uint8_t exchKey, uint8_t akeInfoFlag, uint8_t exchKeyType,
			 uint8_t subfnParam, uint8_t akeProcedure, uint8_t statusCode,
			 uint8_t versionHi, uint8_t versionLo)
	: SwAkeFrameBase(0, payloadLen, frameType, akeProcedure, statusCode),
	  m_typeMask(typeMask),
	  m_versionHi(versionHi),
	  m_versionLo(versionLo),
	  m_ctype(ctypeOrResponse),
	  m_subfunction(subfunction),
	  m_akeLabel(akeLabel),
	  m_exchKey(exchKey),
	  m_akeInfoFlag(akeInfoFlag),
	  m_exchKeyType(exchKeyType),
	  m_subfnParam(subfnParam),
	  m_akeHdr7(NULL)
{
}

SwAkePacket::~SwAkePacket()
{
	delete[] m_akeHdr7;
	m_akeHdr7 = NULL;
}

SwAkePacketData::~SwAkePacketData()
{
	m_payload = NULL;
}

int SwAkePacket::buildAkeHeader()
{
	delete[] m_akeHdr7;
	m_akeHdr7 = new (std::nothrow) uint8_t[7];
	if (!m_akeHdr7)
		return 2;
	memset(m_akeHdr7, 0, 7);
	m_akeHdr7[0] = (uint8_t)((m_versionHi << 4) | (m_versionLo & 0x0Fu));
	m_akeHdr7[1] = m_ctype;
	m_akeHdr7[2] = m_subfunction;
	m_akeHdr7[3] = m_akeLabel;
	m_akeHdr7[4] = m_exchKey;
	m_akeHdr7[5] = m_akeInfoFlag;
	m_akeHdr7[6] = (uint8_t)((m_exchKeyType << 4) | (m_subfnParam & 0x0Fu));
	return 0;
}

int SwAkePacket::parseAkeHeader(const uint8_t *buf, uint32_t len)
{
	if (!buf || len < 7)
		return 5;
	delete[] m_akeHdr7;
	m_akeHdr7 = new (std::nothrow) uint8_t[7];
	if (!m_akeHdr7)
		return 2;
	memcpy(m_akeHdr7, buf, 7);
	m_versionHi = (uint8_t)(buf[0] >> 4);
	m_versionLo = (uint8_t)(buf[0] & 0x0Fu);
	m_ctype = buf[1];
	m_subfunction = buf[2];
	m_akeLabel = buf[3];
	m_exchKey = buf[4];
	m_akeInfoFlag = buf[5];
	m_exchKeyType = (uint8_t)(buf[6] >> 4);
	m_subfnParam = (uint8_t)(buf[6] & 0x0Fu);
	return 0;
}

int SwAkePacket::getAkeHeader(void *out7) const
{
	if (!out7)
		return 5;
	if (!m_akeHdr7)
		return 4;
	memcpy(out7, m_akeHdr7, 7);
	return 0;
}

int SwAkePacket::getAkeHeader(void *out7, uint32_t *offset) const
{
	if (!out7)
		return 5;
	if (!m_akeHdr7)
		return 4;
	memcpy(out7, m_akeHdr7, 7);
	*offset += 7;
	return 0;
}

int SwAkePacket::serializeHeaders(uint8_t *out, uint32_t *offset) const
{
	*offset = 0;
	if (out == NULL)
		return 5;
	int err = SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return SwAkePacket::getAkeHeader(&out[*offset], offset);
	return err;
}

int SwAkePacketData::build()
{
	uint32_t wireLen = m_payloadSize;
	int err;

	if (wireLen < 11)
		wireLen = 11;
	err = buildFrameHeader();
	if (err != 0)
		return err;
	err = buildAkeHeader();
	if (err != 0)
		return err;

	if (!m_wireBuf) {
		m_wireBuf = new (std::nothrow) uint8_t[wireLen];
		if (!m_wireBuf)
			return 2;
		memset(m_wireBuf, 0, 11);
	}
	m_payload = m_wireBuf;
	m_payloadSize = wireLen;
	memcpy(m_wireBuf, m_hdr4, 4);
	memcpy(m_wireBuf + 4, m_akeHdr7, 7);
	return 0;
}

int SwAkePacket::buildCopy01(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy02(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy03(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy04(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy05(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy06(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy07(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy08(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy09(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy10(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy11(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy12(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy13(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy14(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy15(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy16(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy17(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy18(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}
int SwAkePacket::buildCopy19(SwAkePacket *packet)
{
	int err = packet->buildFrameHeader();
	if (err == 0)
		err = packet->buildAkeHeader();
	return err;
}

extern "C" const uint32_t g_swAkeAkeHeaderSize;
extern "C" const uint32_t g_swAkeFrameHeaderSize;

int SwAkePacketData::parse(const uint8_t *buf, uint32_t len)
{
	int err;

	(void)buf;
	(void)len;
	if (m_payload == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_payloadSize)
		return 5;
	err = parseFrameHeader(m_payload, m_payloadSize);
	if (err == 0)
		err = parseAkeHeader(m_payload + g_swAkeFrameHeaderSize,
				     m_payloadSize - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkePacket::isVersionSupported() const
{
	uint8_t result = 0;

	if (m_versionHi != 0 || m_versionLo != 0) {
		result = 1;
		result = 1;
		return result;
	}
	result = 1;
	return result;
}

bool SwAkePacket::isCommand() const
{
	return (m_typeMask & 0x0000000000007FFFull) != 0 ||
	       (m_typeMask & 0x0000103F00000000ull) != 0;
}

bool SwAkePacket::isResponse() const
{
	return (m_typeMask & 0x00000000FEFF8000ull) != 0 ||
	       (m_typeMask & 0x000007C000000000ull) != 0;
}

static uint64_t swClassifyAkePacket(uint8_t ctype, uint8_t subfn)
{
	bool isRsp = (ctype == 0x08 || ctype == 0x09 || ctype == 0x0A || ctype == 0x0C);
	if (ctype == 0x0A)
		return SW_AKE_PKT_REJECT_RSP;
	switch (subfn) {
	case SW_AKE_SUBFN_CHALLENGE:
		return isRsp ? SW_AKE_PKT_CHALLENGE_RSP : SW_AKE_PKT_CHALLENGE_CMD;
	case SW_AKE_SUBFN_RESPONSE:
		return isRsp ? SW_AKE_PKT_RESPONSE_RSP : SW_AKE_PKT_RESPONSE_CMD;
	case SW_AKE_SUBFN_EXCHANGE_KEY:
		return isRsp ? SW_AKE_PKT_EXCHANGE_KEY_RSP : SW_AKE_PKT_EXCHANGE_KEY_CMD;
	case SW_AKE_SUBFN_SRM:
		return isRsp ? SW_AKE_PKT_SRM_RSP : SW_AKE_PKT_SRM_CMD;
	case SW_AKE_SUBFN_CONTENT_KEY_REQ:
		return isRsp ? SW_AKE_PKT_CONTENT_KEY_REQ_RSP : SW_AKE_PKT_CONTENT_KEY_REQ_CMD;
	case SW_AKE_SUBFN_CAPABILITY_EXCH:
		return isRsp ? SW_AKE_PKT_CAPABILITY_EXCH_RSP : SW_AKE_PKT_CAPABILITY_EXCH_CMD;
	case SW_AKE_SUBFN_RTT_READY:
		return isRsp ? SW_AKE_PKT_RTT_READY_RSP : SW_AKE_PKT_RTT_READY_CMD;
	case SW_AKE_SUBFN_RTT_SETUP:
		return isRsp ? SW_AKE_PKT_RTT_SETUP_RSP : SW_AKE_PKT_RTT_SETUP_CMD;
	case SW_AKE_SUBFN_RTT_TEST:
		return isRsp ? SW_AKE_PKT_RTT_TEST_RSP : SW_AKE_PKT_RTT_TEST_CMD;
	case SW_AKE_SUBFN_RTT_VERIFY:
		return isRsp ? SW_AKE_PKT_RTT_VERIFY_RSP : SW_AKE_PKT_RTT_VERIFY_CMD;
	case SW_AKE_SUBFN_RTT_VERIFY_READY:
		return isRsp ? SW_AKE_PKT_RTT_VERIFY_READY_RSP : SW_AKE_PKT_RTT_VERIFY_READY_CMD;
	case SW_AKE_SUBFN_MV_INIT:
		return isRsp ? 0x0000004000000000ull : SW_AKE_PKT_MV_INIT_CMD;
	case SW_AKE_SUBFN_MV_FINALIZE:
		return isRsp ? 0x0000008000000000ull : SW_AKE_PKT_MV_FINALIZE_CMD;
	case SW_AKE_SUBFN_MV_COMPLETE:
		return isRsp ? 0x0000010000000000ull : 0x0000000400000000ull;
	case SW_AKE_SUBFN_MV_CANCEL:
		return isRsp ? 0x0000020000000000ull : 0x0000000800000000ull;
	case SW_AKE_SUBFN_STATUS:
		return isRsp ? SW_AKE_PKT_AKE_STATUS_RSP : SW_AKE_PKT_AKE_STATUS_CMD;
	default:
		return SW_AKE_PKT_UNKNOWN;
	}
}

SwAkePacket *SwAkePacket::createChallenge(bool isResponse, uint8_t akeLabel,
					  uint8_t akeProcedure, uint8_t status,
					  const uint8_t nonce8[8],
					  const void *certData, uint32_t certLen)
{
	uint8_t ctype = isResponse ? 0x09 : 0x00;
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		isResponse ? SW_AKE_PKT_CHALLENGE_RSP : SW_AKE_PKT_CHALLENGE_CMD,
		(uint16_t)(8u + 8u + certLen), 0x01, ctype, SW_AKE_SUBFN_CHALLENGE,
		akeLabel, 0xFF, 0xFF, 0x0F, 0x0F, akeProcedure, status, 0, 1);
	if (!pkt)
		return NULL;
	if (nonce8 && certData && certLen > 0) {
		SwScopedArray<uint8_t> body(8u + certLen);
		if (!body.get()) {
			delete pkt;
			return NULL;
		}
		memcpy(body.get(), nonce8, 8);
		memcpy(body.get() + 8, certData, certLen);
		pkt->setPayload(body.get(), 8u + certLen);
	}
	return pkt;
}

SwAkePacket *SwAkePacket::createResponse(bool isResponse, uint8_t akeLabel,
					 uint8_t akeProcedure, uint8_t status,
					 const uint8_t pub20[20], const uint8_t sig40[40])
{
	uint8_t ctype = isResponse ? 0x09 : 0x00;
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		isResponse ? SW_AKE_PKT_RESPONSE_RSP : SW_AKE_PKT_RESPONSE_CMD,
		(uint16_t)(8u + 60u), 0x01, ctype, SW_AKE_SUBFN_RESPONSE,
		akeLabel, 0xFF, 0xFF, 0x0F, 0x0F, akeProcedure, status, 0, 1);
	if (!pkt)
		return NULL;
	if (pub20 && sig40) {
		uint8_t body[60];
		memcpy(body, pub20, 20);
		memcpy(body + 20, sig40, 40);
		pkt->setPayload(body, sizeof(body));
	}
	return pkt;
}

SwAkePacket *SwAkePacket::createExchangeKey(bool isResponse, uint8_t akeLabel,
					    uint8_t exchKeyLabel, uint8_t akeProcedure,
					    uint8_t status, const uint8_t kx12[12],
					    uint8_t keyFlags)
{
	uint8_t ctype = isResponse ? 0x09 : 0x00;
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		isResponse ? SW_AKE_PKT_EXCHANGE_KEY_RSP : SW_AKE_PKT_EXCHANGE_KEY_CMD,
		(uint16_t)(8u + (kx12 ? 12u : 0u)), 0x01, ctype, SW_AKE_SUBFN_EXCHANGE_KEY,
		akeLabel, exchKeyLabel, keyFlags, 0x0F, 0x0F, akeProcedure, status, 0, 1);
	if (pkt && kx12)
		pkt->setPayload(kx12, 12);
	return pkt;
}

SwAkePacket *SwAkePacket::createRtt(uint8_t subfn, bool isResponse, uint8_t akeLabel,
				    uint8_t akeProcedure, uint8_t status,
				    const void *body, uint32_t bodyLen)
{
	uint8_t ctype = isResponse ? 0x09 : 0x00;
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		swClassifyAkePacket(ctype, subfn),
		(uint16_t)(8u + bodyLen), 0x01, ctype, subfn,
		akeLabel, 0xFF, 0xFF, 0x0F, 0x0F, akeProcedure, status, 0, 1);
	if (pkt && body && bodyLen > 0)
		pkt->setPayload(body, bodyLen);
	return pkt;
}

SwAkePacket *SwAkePacket::createMovePacket(uint8_t subfn, bool isResponse,
					   uint8_t akeLabel, uint8_t kxmLabel,
					   uint8_t akeProcedure, uint8_t status,
					   const void *body, uint32_t bodyLen)
{
	uint8_t ctype = isResponse ? 0x09 : 0x00;
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		swClassifyAkePacket(ctype, subfn),
		(uint16_t)(8u + bodyLen), 0x01, ctype, subfn,
		akeLabel, kxmLabel, 0xFF, 0x0F, 0x0F, akeProcedure, status, 0, 1);
	if (pkt && body && bodyLen > 0)
		pkt->setPayload(body, bodyLen);
	return pkt;
}

SwAkePacket *SwAkePacket::createStatus(bool isResponse, uint8_t akeLabel,
				       uint8_t akeProcedure, uint8_t status)
{
	uint8_t ctype = isResponse ? 0x09 : 0x01;
	return new (std::nothrow) SwAkePacketData(
		isResponse ? SW_AKE_PKT_AKE_STATUS_RSP : SW_AKE_PKT_AKE_STATUS_CMD,
		8, 0x01, ctype, SW_AKE_SUBFN_STATUS,
		akeLabel, 0xFF, 0xFF, 0x0F, 0x0F, akeProcedure, status, 0, 1);
}

int SwAkePacket::parseFrame(SwAkePacket **outPkt, const uint8_t *buf, unsigned int len)
{
	if (!outPkt)
		return 5;
	*outPkt = NULL;
	if (!buf || len < 4)
		return 5;

	uint16_t payloadLenBe = 0;
	memcpy(&payloadLenBe, buf + 1, 2);
	uint16_t payloadLen = swSwap16(payloadLenBe);
	if ((unsigned int)payloadLen + 3u != len)
		return 1006;
	if (payloadLen == 0)
		return 1006;

	uint8_t akeProc = (uint8_t)(buf[3] >> 4);
	uint8_t status = (uint8_t)(buf[3] & 0x0Fu);
	if (len < 11) {
		if (akeProc == 0 && status == 1)
			return 1006;
		return 1;
	}

	uint8_t ctype = buf[5];
	uint8_t subfn = buf[6];
	uint64_t typeMask = swClassifyAkePacket(ctype, subfn);
	SwAkePacketData *pkt = new (std::nothrow) SwAkePacketData(
		typeMask, payloadLen, buf[0], ctype, subfn,
		buf[7], buf[8], buf[9], (uint8_t)(buf[10] >> 4), (uint8_t)(buf[10] & 0x0Fu),
		akeProc, status, (uint8_t)(buf[4] >> 4), (uint8_t)(buf[4] & 0x0Fu));
	if (!pkt)
		return 2;
	int err = pkt->setPayload(buf + 11, len - 11);
	if (err == 0)
		err = pkt->parse(buf, len);
	if (err != 0) {
		delete pkt;
		return err;
	}
	*outPkt = pkt;
	return 0;
}

/* DTCP-IP tag length validator (0x81040d9c) */
struct SwTagCheckView {
	unsigned char prefix[32];
	const unsigned char *buffer;	/* +0x20 */
	unsigned int length;		/* +0x24 */
};

unsigned int g_swTagLenC0;
unsigned int g_swTagLenFF;
unsigned int g_swTagLen91;
unsigned int g_swTagLen92;
unsigned int g_swTagLen90;
unsigned int g_swTagLen82;
unsigned int g_swTagLenA0;

extern "C" int swTagLengthCheck(SwAkeFrameBase *context, unsigned char *tagOut)
{
	struct SwTagCheckView *view = (struct SwTagCheckView *)context;
	unsigned char tag;
	unsigned short expected = 7;
	unsigned char known = 1;
	unsigned char variable = 0;
	int result = 0;

	*tagOut = 0;
	if (context->hasHdr4() && view->length >= 2) {
		tag = view->buffer[1];
		*tagOut = tag;
		expected = 7;
		known = 1;
		variable = 0;
		switch (tag) {
		case 1:
			expected = 111;
			break;
		case 2:
			expected = 90;
			break;
		case 3:
			expected = 21;
			break;
		case 4:
			variable = 1;
			break;
		default:
			switch (tag) {
			case 0xC0:
				expected = (unsigned short)(g_swTagLenC0 + 7);
				break;
			case 0xFF:
				expected = (unsigned short)(g_swTagLenFF + 7);
				break;
			case 0x91:
				expected = (unsigned short)(g_swTagLen91 + 7);
				break;
			case 17:
				expected = 9;
				break;
			case 18:
				expected = 17;
				break;
			case 0x92:
				expected = (unsigned short)(g_swTagLen92 + 7);
				break;
			case 0x90:
				expected = (unsigned short)(g_swTagLen90 + 7);
				break;
			case 19:
				expected = 33;
				break;
			case 5:
				expected = 99;
				break;
			case 0x82:
				expected = (unsigned short)(g_swTagLen82 + 7);
				break;
			case 0xA0:
				expected = (unsigned short)(g_swTagLenA0 + 7);
				break;
			case 0x21:
				expected = 21;
				break;
			case 0x24:
				expected = 34;
				break;
			case 0x23:
			case 0x28:
				expected = 8;
				break;
			case 0x22:
				expected = 26;
				break;
			default:
				known = 0;
				break;
			}
			break;
		}
		if (known != 0) {
			if (variable != 0)
				return 1;
			if (expected == view->length)
				return 1;
		}
	}
	return result;
}

/* copy the frame header plus the AKE header into an output buffer */
struct SwHeaderCopyView {
	unsigned char gap[32];
	const void *data;	/* +0x20 */
	unsigned int length;	/* +0x24 */
};

extern "C" int swCopyAkeHeaders(SwAkeFrameBase *self, unsigned char *out,
				unsigned int *offset)
{
	struct SwHeaderCopyView *view = (struct SwHeaderCopyView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->data == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0) {
		memcpy(out + *offset, view->data, view->length);
		*offset += view->length;
	}
	return err;
}

/* serialize the frame header followed by the AKE header */
extern "C" int swSerializeHeadersCopy(SwAkePacket *self, unsigned char *out,
				      unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

/* concrete-class extra getters */
extern "C" int swAkeExtraClearCopy(void *self, unsigned int unused1,
				   unsigned int unused2, unsigned char *outByte,
				   unsigned int *outWord)
{
	(void)self;
	(void)unused1;
	(void)unused2;
	*outByte = 0;
	*outWord = 0;
	return 0;
}

struct SwPtr44AbsentView {
	unsigned char gap[0x2c];
	const void *pointer;
};

extern "C" int swAkeExtraOptionalCopy(void *self, unsigned int unused1,
				      unsigned int unused2, unsigned char *outByte,
				      unsigned int *outWord)
{
	struct SwPtr44AbsentView *view = (struct SwPtr44AbsentView *)self;

	(void)unused1;
	(void)unused2;
	*outByte = 0;
	*outWord = 1;
	if (view->pointer != NULL)
		return 0;
	*outWord = 0;
	return 4;
}

extern "C" unsigned short swSwap16Copy2(unsigned short val);

/* swapped 16-bit values from +0x3c/+0x44/+0x4c pointers */
struct SwPtr3CWordView {
	unsigned char gap[0x3c];
	unsigned char *pointer;
};

struct SwPtr44WordView {
	unsigned char gap[0x44];
	unsigned char *pointer;
};

struct SwPtr4CWordView {
	unsigned char gap[0x4c];
	unsigned char *pointer;
};

struct SwPtrTarget28View {
	unsigned char gap[0x28];
	unsigned char swapped[2];
	unsigned char nibble;
};


extern "C" int swPtr3CGetSwappedCopy(void *self, unsigned short *out)
{
	struct SwPtr3CWordView *view = (struct SwPtr3CWordView *)self;

	if (view->pointer == 0)
		return 4;
	memcpy(out, view->pointer, 2);
	*out = swSwap16(*out);
	return 0;
}

extern "C" int swPtr44GetSwappedCopy(void *self, unsigned short *out)
{
	struct SwPtr3CWordView *view = (struct SwPtr3CWordView *)self;

	if (view->pointer == 0)
		return 4;
	memcpy(out, view->pointer, 2);
	*out = swSwap16(*out);
	return 0;
}

extern "C" int swPtr44TargetGetCopy(void *self, unsigned short *out)
{
	struct SwPtr44WordView *view = (struct SwPtr44WordView *)self;
	struct SwPtrTarget28View *target;

	if (view->pointer == 0)
		return 4;
	target = (struct SwPtrTarget28View *)view->pointer;
	memcpy(out, target->swapped, 2);
	*out = swSwap16(*out);
	return 0;
}

extern "C" int swPtr44TargetNibbleCopy(void *self, unsigned short *out,
				       unsigned char *nibble)
{
	struct SwPtr44WordView *view = (struct SwPtr44WordView *)self;
	struct SwPtrTarget28View *target;

	if (view->pointer == 0)
		return 4;
	target = (struct SwPtrTarget28View *)view->pointer;
	memcpy(out, target->swapped, 2);
	*out = swSwap16Copy2(*out);
	target = (struct SwPtrTarget28View *)view->pointer;
	*nibble = target->nibble & 0xF;
	return 0;
}

extern "C" int swPtr4CTargetNibbleCopy(void *self, unsigned short *out,
				       unsigned char *nibble)
{
	struct SwPtr4CWordView *view = (struct SwPtr4CWordView *)self;
	struct SwPtrTarget28View *target;

	if (view->pointer == 0)
		return 4;
	target = (struct SwPtrTarget28View *)view->pointer;
	memcpy(out, target->swapped, 2);
	*out = swSwap16Copy2(*out);
	target = (struct SwPtrTarget28View *)view->pointer;
	*nibble = target->nibble & 0xF;
	return 0;
}

extern "C" int swSerializeHeadersCopy01(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy02(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy03(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy04(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy05(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy06(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy07(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy09(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy10(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy11(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy12(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy13(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy14(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy15(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy16(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy17(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy18(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

extern "C" int swSerializeHeadersCopy19(SwAkePacket *self, unsigned char *out,
					     unsigned int *offset)
{
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		return self->SwAkePacket::getAkeHeader(out + *offset, offset);
	return err;
}

/* extra header data referenced by the concrete packet subclasses */
struct SwPacketExtraView {
	unsigned char gap[0x3c];
	const void *at3c;	/* 0x3c */
	const void *at40;	/* 0x40 */
	const void *at44;	/* 0x44 */
	const void *at48;	/* 0x48 */
	const void *at4c;	/* 0x4c */
};

extern "C" int swSerializeHeadersExtra44L2CCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at44 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at44, 0x2c);
		*offset += 0x2c;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L1ACopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at44 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at44, 0x1a);
		*offset += 0x1a;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L0ECopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at40 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at40, 0xe);
		*offset += 0xe;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL01Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra48L1BCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at48 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at48, 0x1b);
		*offset += 0x1b;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL01BCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L0EBCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at40 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at40, 0xe);
		*offset += 0xe;
	}
	return err;
}

/* virtual getters returning an empty SwString by value */
extern "C" SwString swAkeStringResultCopy01(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy02(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy03(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy04(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy05(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy06(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy07(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy08(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy09(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy10(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy11(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy12(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy13(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy14(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy15(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy16(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy17(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy18(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy19(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy20(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy21(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy22(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy23(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy24(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy25(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy26(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy27(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy28(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy29(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy30(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy31(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy32(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy33(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy34(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy35(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy36(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy37(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy38(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy39(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy40(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy41(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy42(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy43(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy44(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" SwString swAkeStringResultCopy45(const void *self, unsigned char arg)
{
	(void)self;
	(void)arg;
	return SwString();
}

extern "C" int swSerializeHeadersExtra44L13Copy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at44 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at44, 0x13);
		*offset += 0x13;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L53Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at44 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at44, 0x53);
		*offset += 0x53;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra4CL5CCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at4c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at4c, 0x5c);
		*offset += 0x5c;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL02Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 2);
		*offset += 2;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL0ACopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 0xa);
		*offset += 0xa;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL04Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 4);
		*offset += 4;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L1ACopy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at44 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at44, 0x1a);
		*offset += 0x1a;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L0CCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at44 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at44, 0xc);
		*offset += 0xc;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL01Copy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra48L1BCopy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at48 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at48, 0x1b);
		*offset += 0x1b;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L01Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at40 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at40, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L13Copy3(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at44 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at44, 0x13);
		*offset += 0x13;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL02Copy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 2);
		*offset += 2;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L0ACopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at40 == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at40, 0xa);
		*offset += 0xa;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL0ACopy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketExtraView *view = (struct SwPacketExtraView *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->at3c == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->at3c, 0xa);
		*offset += 0xa;
	}
	return err;
}

/* variable-length extra blocks */
struct SwPacketVarExtra44View {
	unsigned char gap[0x44];
	const void *data;
	unsigned int length;
};

struct SwPacketVarExtra40View {
	unsigned char gap[0x40];
	const void *data;
	unsigned int length;
};

extern "C" int swSerializeHeadersVar44Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketVarExtra44View *view = (struct SwPacketVarExtra44View *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->data == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->data, view->length);
		*offset += view->length;
	}
	return err;
}

extern "C" int swSerializeHeadersVar40Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwPacketVarExtra40View *view = (struct SwPacketVarExtra40View *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (view->data == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, view->data, view->length);
		*offset += view->length;
	}
	return err;
}

extern "C" const uint32_t g_swAkeFrameHeaderSize;
extern "C" const uint32_t g_swAkeAkeHeaderSize;

extern "C" int swPacketParseAkeCopy01(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 1;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 1;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy02(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy03(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy04(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy05(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy06(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy07(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy08(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy09(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy10(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy11(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy12(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy13(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy14(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy15(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy16(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy17(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy18(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

extern "C" int swPacketParseAkeCopy19(SwAkePacket *self)
{
	int err;

	if (self->payload() == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != self->payloadSize())
		return 5;
	err = self->SwAkeFrameBase::parseFrameHeader(self->payload(),
						    self->payloadSize());
	if (err == 0)
		err = self->SwAkePacket::parseAkeHeader(
			self->payload() + g_swAkeFrameHeaderSize,
			self->payloadSize() - g_swAkeFrameHeaderSize);
	return err;
}

/* concrete-class build: single payload byte into a 1-byte wire buffer */
struct SwBuildByte3CView {
	unsigned char gap30[0x30];
	unsigned char value;		/* 0x30 */
	unsigned char gap31[0x3c - 0x31];
	unsigned char *buffer;		/* 0x3c */
};

extern "C" int swPacketBuildByteCopy01(void *self)
{
	struct SwBuildByte3CView *view = (struct SwBuildByte3CView *)self;
	int err;

	if (view->buffer != NULL) {
		delete[] view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[1];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			*view->buffer = view->value;
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuildByte40View {
	unsigned char gap30[0x30];
	unsigned char value;		/* 0x30 */
	unsigned char gap31[0x40 - 0x31];
	unsigned char *buffer;		/* 0x40 */
};

extern "C" int swPacketBuildByteCopy02(void *self)
{
	struct SwBuildByte3CView *view = (struct SwBuildByte3CView *)self;
	int err;

	if (view->buffer != NULL) {
		delete[] view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[1];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			*view->buffer = view->value;
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] view->buffer;
		view->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketBuildByteCopy03(void *self)
{
	struct SwBuildByte40View *view = (struct SwBuildByte40View *)self;
	int err;

	if (view->buffer != NULL) {
		delete[] view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[1];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			*view->buffer = view->value;
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuild10View {
	unsigned char gap30[0x30];
	const void *source;		/* 0x30 */
	unsigned char gap34[0x3c - 0x34];
	void *buffer;			/* 0x3c */
};

extern "C" int swPacketBuild10Copy01(void *self)
{
	struct SwBuild10View *view = (struct SwBuild10View *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[10];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			memcpy(view->buffer, view->source, 10);
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketBuild10Copy02(void *self)
{
	struct SwBuild10View *view = (struct SwBuild10View *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[10];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			memcpy(view->buffer, view->source, 10);
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuild10At34View {
	unsigned char gap34[0x34];
	const void *source;		/* 0x34 */
	unsigned char gap38[0x40 - 0x38];
	void *buffer;			/* 0x40 */
};

extern "C" int swPacketBuild10Copy03(void *self)
{
	struct SwBuild10At34View *view = (struct SwBuild10At34View *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[10];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			memcpy(view->buffer, view->source, 10);
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuildVarView {
	unsigned char gap30[0x30];
	const void *source;		/* 0x30 */
	unsigned int length;		/* 0x34 */
	unsigned char gap38[0x40 - 0x38];
	void *buffer;			/* 0x40 */
	unsigned int storedLen;		/* 0x44 */
};

extern "C" int swPacketBuildVarCopy01(void *self)
{
	struct SwBuildVarView *view = (struct SwBuildVarView *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->length + 8 > 0xFFFF)
		return 5;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[view->length];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy(view->buffer, view->source, view->length);
			view->storedLen = view->length;
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
		view->storedLen = 0;
	}
	return err;
}

struct SwBuildTriple26View {
	unsigned char gap30[0x30];
	const void *first;
	const void *second;
	const void *third;
	unsigned char gap3c[0x44 - 0x3c];
	void *buffer;
};

struct SwBuildTriple27View {
	unsigned char gap30[0x30];
	const void *first;
	const void *second;
	const void *third;
	unsigned char value3c;
	unsigned char gap3d[0x48 - 0x3d];
	void *buffer;
};

struct SwBuildByte810View {
	unsigned char gap30[0x30];
	unsigned char value;		/* 0x30 */
	unsigned char gap31[0x34 - 0x31];
	const void *first;		/* 0x34 */
	const void *second;		/* 0x38 */
	unsigned char gap3c[0x44 - 0x3c];
	void *buffer;			/* 0x44 */
};

struct SwBuildByte12View {
	unsigned char gap30[0x30];
	unsigned char byte30;		/* 0x30 */
	unsigned char byte31;		/* 0x31 */
	unsigned char byte32;		/* 0x32 */
	unsigned char gap33;
	const void *source;		/* 0x34 */
	unsigned char gap38[0x40 - 0x38];
	void *buffer;			/* 0x40 */
};

extern "C" int swPacketBuildTriple26Copy01(void *self)
{
	struct SwBuildTriple26View *view = (struct SwBuildTriple26View *)self;
	int err;

	if (view->first == NULL || view->second == NULL || view->third == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[26];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)view->buffer, view->first, 8);
			memcpy((unsigned char *)view->buffer + 8, view->second, 8);
			memcpy((unsigned char *)view->buffer + 16, view->third, 10);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}
extern "C" int swPacketBuildTriple26Copy02(void *self)
{
	struct SwBuildTriple26View *view = (struct SwBuildTriple26View *)self;
	int err;

	if (view->first == NULL || view->second == NULL || view->third == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[26];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)view->buffer, view->first, 8);
			memcpy((unsigned char *)view->buffer + 8, view->second, 8);
			memcpy((unsigned char *)view->buffer + 16, view->third, 10);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}
extern "C" int swPacketBuildTriple27Copy01(void *self)
{
	struct SwBuildTriple27View *view = (struct SwBuildTriple27View *)self;
	int err;

	if (view->first == NULL || view->second == NULL || view->third == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[27];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)view->buffer, view->first, 8);
			memcpy((unsigned char *)view->buffer + 8, view->second, 8);
			memcpy((unsigned char *)view->buffer + 16, view->third, 10);
			((unsigned char *)view->buffer)[26] = view->value3c;
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}
extern "C" int swPacketBuildTriple27Copy02(void *self)
{
	struct SwBuildTriple27View *view = (struct SwBuildTriple27View *)self;
	int err;

	if (view->first == NULL || view->second == NULL || view->third == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[27];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)view->buffer, view->first, 8);
			memcpy((unsigned char *)view->buffer + 8, view->second, 8);
			memcpy((unsigned char *)view->buffer + 16, view->third, 10);
			((unsigned char *)view->buffer)[26] = view->value3c;
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte810Copy01(void *self)
{
	struct SwBuildByte810View *view = (struct SwBuildByte810View *)self;
	int err;

	if (view->first == NULL || view->second == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[19];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)view->buffer)[0] = view->value;
			memcpy((unsigned char *)view->buffer + 1, view->first, 8);
			memcpy((unsigned char *)view->buffer + 9, view->second, 10);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte810Copy02(void *self)
{
	struct SwBuildByte810View *view = (struct SwBuildByte810View *)self;
	int err;

	if (view->first == NULL || view->second == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[19];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)view->buffer)[0] = view->value;
			memcpy((unsigned char *)view->buffer + 1, view->first, 8);
			memcpy((unsigned char *)view->buffer + 9, view->second, 10);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte12Copy01(void *self)
{
	struct SwBuildByte12View *view = (struct SwBuildByte12View *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[14];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)view->buffer)[0] = view->byte30;
			((unsigned char *)view->buffer)[1] =
				(unsigned char)((((unsigned int)view->byte31 << 4) & 0xF0) |
						(view->byte32 & 0x0F));
			memcpy((unsigned char *)view->buffer + 2, view->source, 12);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte12Copy02(void *self)
{
	struct SwBuildByte12View *view = (struct SwBuildByte12View *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[14];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)view->buffer)[0] = view->byte30;
			((unsigned char *)view->buffer)[1] =
				(unsigned char)((((unsigned int)view->byte31 << 4) & 0xF0) |
						(view->byte32 & 0x0F));
			memcpy((unsigned char *)view->buffer + 2, view->source, 12);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

extern "C" unsigned int swSwap32Copy(unsigned int value)
{
	return (value << 24) | ((value & 0x0000FF00u) << 8) |
	       ((value & 0x00FF0000u) >> 8) | (value >> 24);
}

struct SwBuildSwap16View {
	unsigned char gap30[0x30];
	unsigned short value;		/* 0x30 */
	unsigned char gap32[0x3c - 0x32];
	void *buffer;			/* 0x3c */
};

extern "C" int swPacketBuildSwap16Copy01(void *self)
{
	struct SwBuildSwap16View *view = (struct SwBuildSwap16View *)self;
	int err;

	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[2];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		unsigned short swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			swapped = swSwap16(view->value);
			memcpy(view->buffer, &swapped, 2);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketBuildSwap16Copy02(void *self)
{
	struct SwBuildSwap16View *view = (struct SwBuildSwap16View *)self;
	int err;

	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[2];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		unsigned short swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			swapped = swSwap16(view->value);
			memcpy(view->buffer, &swapped, 2);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuildSwap32View {
	unsigned char gap30[0x30];
	unsigned int value;		/* 0x30 */
	unsigned char gap34[0x3c - 0x34];
	void *buffer;			/* 0x3c */
};

extern "C" int swPacketBuildSwap32Copy01(void *self)
{
	struct SwBuildSwap32View *view = (struct SwBuildSwap32View *)self;
	int err;

	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[4];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		unsigned int swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			swapped = swSwap32Copy(view->value);
			memcpy(view->buffer, &swapped, 4);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuildFlags44View {
	unsigned char gap30[0x30];
	unsigned char highBitFlag;		/* 0x30 */
	unsigned char gap31[0x34 - 0x31];
	unsigned int word34;		/* 0x34 */
	const void *source;		/* 0x38 */
	unsigned char gap3c[0x44 - 0x3c];
	void *buffer;			/* 0x44 */
};

extern "C" int swPacketBuildFlags44Copy(void *self)
{
	struct SwBuildFlags44View *view = (struct SwBuildFlags44View *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[44];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		unsigned int swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			if (view->highBitFlag != 0)
				swapped = swSwap32Copy(view->word34 | 0x80000000u);
			else
				swapped = swSwap32Copy(view->word34 & 0x7FFFFFFFu);
			memcpy(view->buffer, &swapped, 4);
			memcpy((unsigned char *)view->buffer + 4, view->source, 40);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuildTriple40View {
	unsigned char gap30[0x30];
	const void *first;		/* 0x30 */
	unsigned short word34;		/* 0x34 */
	unsigned char byte36;		/* 0x36 */
	unsigned char byte37;		/* 0x37 */
	const void *second;		/* 0x38 */
	unsigned char gap3c[0x44 - 0x3c];
	void *buffer;			/* 0x44 */
};

extern "C" int swPacketBuildTriple40Copy(void *self)
{
	struct SwBuildTriple40View *view = (struct SwBuildTriple40View *)self;
	int err;

	if (view->first == NULL || view->second == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[83];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		unsigned short swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy(view->buffer, view->first, 40);
			swapped = swSwap16(view->word34);
			memcpy((unsigned char *)view->buffer + 40, &swapped, 2);
			((unsigned char *)view->buffer)[42] =
				(unsigned char)(((view->byte36 << 4) & 0xF0) |
						(view->byte37 & 0x0F));
			memcpy((unsigned char *)view->buffer + 43,
			       view->second, 40);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuildComplex92View {
	unsigned char gap30[0x30];
	const void *first;		/* 0x30 */
	unsigned short word34;		/* 0x34 */
	unsigned char byte36;		/* 0x36 */
	unsigned char byte37;		/* 0x37 */
	unsigned int word38;		/* 0x38 */
	const void *third;		/* 0x3c */
	const void *fourth;		/* 0x40 */
	unsigned char gap44[0x4c - 0x44];
	void *buffer;			/* 0x4c */
};

extern "C" int swPacketBuildComplex92Copy(void *self)
{
	struct SwBuildComplex92View *view = (struct SwBuildComplex92View *)self;
	int err;

	if (view->first == NULL || view->third == NULL || view->fourth == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[92];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		unsigned short swapped16;
		unsigned int swapped32;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy(view->buffer, view->first, 40);
			swapped16 = swSwap16(view->word34);
			memcpy((unsigned char *)view->buffer + 40, &swapped16, 2);
			((unsigned char *)view->buffer)[42] =
				(unsigned char)(((view->byte36 << 4) & 0xF0) |
						(view->byte37 & 0x0F));
			swapped32 = swSwap32Copy(view->word38);
			memcpy((unsigned char *)view->buffer + 43, &swapped32, 4);
			memcpy((unsigned char *)view->buffer + 47, view->third, 5);
			memcpy((unsigned char *)view->buffer + 52,
			       view->fourth, 40);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

struct SwBuildFlags12View {
	unsigned char gap30[0x30];
	unsigned char byte30;		/* 0x30 */
	unsigned char byte31;		/* 0x31 */
	unsigned char byte32;		/* 0x32 */
	unsigned char byte33;		/* 0x33 */
	unsigned char byte34;		/* 0x34 */
	unsigned char byte35;		/* 0x35 */
	unsigned char gap36[0x38 - 0x36];
	const void *source;		/* 0x38 */
	unsigned char gap3c[0x44 - 0x3c];
	void *buffer;			/* 0x44 */
};

extern "C" int swPacketBuildFlags12Copy(void *self)
{
	struct SwBuildFlags12View *view = (struct SwBuildFlags12View *)self;
	int err;

	if (view->source == NULL)
		return 1;
	if (view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	view->buffer = new (std::nothrow) unsigned char[12];
	if (view->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)view->buffer)[0] = view->byte30;
			((unsigned char *)view->buffer)[1] =
				(unsigned char)(((view->byte31 << 4) & 0xF0) |
						(view->byte32 & 0x0F));
			((unsigned char *)view->buffer)[2] = view->byte33;
			((unsigned char *)view->buffer)[3] =
				(unsigned char)(((view->byte34 << 7) & 0xFE) |
						(view->byte35 & 0x01));
			memcpy((unsigned char *)view->buffer + 4,
			       view->source, 8);
		}
	}
	if (err != 0 && view->buffer != NULL) {
		delete[] (unsigned char *)view->buffer;
		view->buffer = NULL;
	}
	return err;
}

/* parse-with-extra-block views (per concrete-class offsets) */
struct SwParse52View {
	unsigned char gap30[0x30];
	void *cached;
	const unsigned char *raw;
	unsigned int length;
	void *buffer;
};

struct SwParse56View {
	unsigned char gap34[0x34];
	void *cached;
	const unsigned char *raw;
	unsigned int length;
	void *buffer;
	unsigned int capacity;
};

struct SwParse60View {
	unsigned char gap3c[0x3c];
	const unsigned char *raw;
	unsigned int length;
	void *buffer;
	unsigned int capacity;
};

struct SwParse64View {
	unsigned char gap40[0x40];
	const unsigned char *raw;
	unsigned int length;
	void *buffer;
	unsigned int capacity;
};

struct SwParse68View {
	unsigned char gap44[0x44];
	const unsigned char *raw;
	unsigned int length;
	void *buffer;
	unsigned int capacity;
};

extern "C" int swPacketParseExtraCopy01(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 44 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[44];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 44);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy02(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 104 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->capacity = 104;
	v->buffer = new (std::nothrow) unsigned char[v->capacity];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0)
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, v->capacity);
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
		v->capacity = 0;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy03(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 26 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[26];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 26);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy04(void *self)
{
	struct SwParse56View *v = (struct SwParse56View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 14 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[14];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 14);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy05(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[1];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy06(void *self)
{
	struct SwParse64View *v = (struct SwParse64View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 27 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[27];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 27);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy07(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[1];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy08(void *self)
{
	struct SwParse56View *v = (struct SwParse56View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 14 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[14];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 14);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy09(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 19 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[19];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 19);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy10(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 83 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[83];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 83);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy11(void *self)
{
	struct SwParse68View *v = (struct SwParse68View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 92 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[92];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 92);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy12(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 2 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[2];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 2);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy13(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[10];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 10);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy14(void *self)
{
	struct SwParse56View *v = (struct SwParse56View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (v->length < g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 48)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->capacity = v->length - g_swAkeFrameHeaderSize - g_swAkeAkeHeaderSize;
	v->buffer = new (std::nothrow) unsigned char[v->capacity];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0)
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, v->capacity);
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
		v->capacity = 0;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy15(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 4 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[4];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 4);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy16(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 26 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[26];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 26);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy17(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 12 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[12];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 12);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy18(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[1];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy19(void *self)
{
	struct SwParse64View *v = (struct SwParse64View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 27 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[27];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 27);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy20(void *self)
{
	struct SwParse56View *v = (struct SwParse56View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[1];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy21(void *self)
{
	struct SwParse60View *v = (struct SwParse60View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 19 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[19];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 19);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy22(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 2 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[2];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 2);
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy23(void *self)
{
	struct SwParse56View *v = (struct SwParse56View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[10];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 10);
			v->cached = v->buffer;
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy24(void *self)
{
	struct SwParse52View *v = (struct SwParse52View *)self;
	int err;

	if (v->raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != v->length)
		return 5;
	if (v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	v->buffer = new (std::nothrow) unsigned char[10];
	if (v->buffer == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			v->raw, v->length);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				v->raw + g_swAkeFrameHeaderSize,
				v->length - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(v->buffer,
			       v->raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 10);
			v->cached = v->buffer;
		}
	}
	if (err != 0 && v->buffer != NULL) {
		delete[] (unsigned char *)v->buffer;
		v->buffer = NULL;
	}
	return err;
}
