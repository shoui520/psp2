/*
 * DTCPIP-SW AKE wire framing and DTCP-IP AKE packet serialization/parsing.
 */

#include <stdio.h>

#include "sw_ake_packet.h"
#include "sw_ake_protocol.h"
#include "sw_ake_transport.h"
#include "../engine/sw_engine.h"

#include <string.h>
#include <new>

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
	int sendControlFrame(void *frame, uint32_t size);
	int recvPacket(SwAkePacket **outPkt);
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

/* the control frame's interface (vtable at +0x00) */
struct SwAkeControlFrameInterface {
	virtual int build() = 0;	/* 0x00 */
	virtual void destroy() = 0;	/* 0x04 */
	virtual void release() = 0;	/* 0x08 */
};

/* raw-payload control frame sender (0x8102B7D0): stamp the frame tail,
 * build a control frame and hand it to sendPacket */
extern "C" void *swAkeControlFrameConstruct(void *self, void *payload,
					   void *size);
int SwTripleOwner::sendControlFrame(void *frame, uint32_t size)
{
	if (m_unit == NULL)
		return 4;
	if (size < 4)
		return 5;
	uint8_t *frameBytes = static_cast<uint8_t *>(frame);

	frameBytes[3] &= (unsigned char)0xF0u;
	frameBytes[3] |= (unsigned char)8u;
	SwAkeControlFrameInterface *control = NULL;
	void *block = ::operator new(40, std::nothrow);

	if (block != NULL)
		control = (SwAkeControlFrameInterface *)swAkeControlFrameConstruct(
			block, frame, (void *)(uintptr_t)size);
	int result;

	if (control != NULL) {
		result = control->build();
		if (result == 0)
			result = sendPacket((SwAkePacket *)control);
		control->release();
	} else {
		result = 2;
	}
	return result;
}

/* receive one raw frame on the auxiliary unit, parse it, and answer control
 * frames / expired responses (0x8102BBFC) */
extern "C" int swSdiDeviceConfigureCopy(void *self, void *arg, void *flags);
extern "C" int swTimerExpiredAt8CCopy(void *self);

int SwTripleOwner::recvPacket(SwAkePacket **outPkt)
{
	if (outPkt == NULL)
		return 5;
	*outPkt = NULL;
	if (m_aux == NULL || m_timer == NULL)
		return 1;
	uint8_t buffer[1036];
	int length = 0;
	int err = swSdiDeviceConfigureCopy(m_aux, buffer, &length);

	if (err != 0) {
		*outPkt = NULL;
		return err;
	}
	err = SwAkePacket::parseFrame(outPkt, buffer, (unsigned int)length);
	if (err != 0) {
		if (err == 1006 || err == 1007) {
			err = sendControlFrame(buffer, (uint32_t)length);
			if (err == 0)
				err = 1011;
		} else if (err == 1008 || err == 1009) {
			err = 1010;
		}
		return err;
	}
	if (*outPkt == NULL)
		return 1;
	int keep = 1;

	if ((*outPkt)->isResponse())
		keep = swTimerExpiredAt8CCopy(m_timer);
	if (keep == 0) {
		delete *outPkt;
		*outPkt = NULL;
		return 1035;
	}
	return 0;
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
extern "C" int swSessionSendPacketCopy(void *self, SwAkePacket *pkt)
{
	SwAkeSessionOwner *owner = (SwAkeSessionOwner *)self;

	return owner->owner()->sendPacket(pkt);
}

extern "C" int swSessionSendPacketForwardCopy(void *self, SwAkePacket *pkt)
{
	SwAkeSessionOwner *owner = (SwAkeSessionOwner *)self;

	return owner->owner()->sendPacket(pkt);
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

__attribute__((used)) SwAkeFrameReader::SwAkeFrameReader(
	SwAkeTcpChannel *channel, void *callback, SwTripleOwner *triple)
	: m_channel(channel), m_callback(callback), m_triple(triple),
	  m_running(1)
{
	m_reserved[0] = 0;
	m_reserved[1] = 0;
	m_reserved[2] = 0;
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

__attribute__((used)) int SwAkeProtocolUnit::process()
{
	if (m_triple != NULL) {
		delete m_triple;
		m_triple = NULL;
	}
	if (m_owner != NULL) {
		delete m_owner;
		m_owner = NULL;
	}
	if (m_reader != NULL) {
		delete m_reader;
		m_reader = NULL;
	}
	m_triple = new (std::nothrow) SwTripleOwner(
		(SwAkeTcpChannel *)(uintptr_t)m_a, this);
	if (m_triple == NULL)
		return 2;
	int err = m_triple->init();
	if (err == 0) {
		m_owner = new (std::nothrow) SwAkeSessionOwner(m_a, m_triple);
		m_reader = new (std::nothrow) SwAkeFrameReader(
					(SwAkeTcpChannel *)(uintptr_t)m_a, this, m_triple);
		if (m_owner != NULL && m_reader != NULL) {
			err = m_owner->init();
			if (err == 0)
				err = m_reader->init();
		} else {
			err = 2;
		}
	}
	if (err != 0) {
		if (m_triple != NULL) {
			delete m_triple;
			m_triple = NULL;
		}
		if (m_owner != NULL) {
			delete m_owner;
			m_owner = NULL;
		}
		if (m_reader != NULL) {
			delete m_reader;
			m_reader = NULL;
		}
	}
	return err;
}

/* packet dispatch for the protocol unit: byte-value command, status response
 * fallback and type-mask filtering (0x81021128) */
extern "C" void *swAkeByteValueConstruct(
	void *self, unsigned char r1byte, unsigned char value,
	unsigned char r3byte, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam);
extern "C" int swSessionCheckAndSendAltCopy(void *unused, void *packet,
					    void *owner);
extern "C" void *swAkePacketDestroy29(void *self);
extern "C" void *swAkeStatusRspConstruct(void *self, SwAkePacket *source,
					 unsigned char procedureFlags);
extern "C" void *swAkePacketDestroy35(void *self);
extern "C" int swPtr3CEmitCopy1(void *self, unsigned char *out);
extern "C" const unsigned char g_swAkeUnitModeByte;
extern "C" const unsigned char g_swAkeByteValueR3;
extern "C" const unsigned short g_swAkeByteValuePayloadLen;
extern "C" const unsigned char g_swAkeByteValueCtype;
extern "C" const unsigned char g_swAkeBytePairStatus;
extern "C" const unsigned char g_swAkeBytePairFrameType;
extern "C" const unsigned char g_swAkeBytePairVersionHi;
extern "C" const unsigned char g_swAkeBytePairVersionLo;
extern "C" const unsigned char g_swAkeBytePairSubfunction;
extern "C" const unsigned char g_swAkeBytePairLabel;
extern "C" const unsigned char g_swAkeBytePairInfoFlag;
extern "C" const unsigned char g_swAkeBytePairExchKeyType;
extern "C" const unsigned char g_swAkeBytePairSubfnParam;

__attribute__((used)) int SwAkeProtocolUnit::handlePacket(SwAkePacket *source,
							uint8_t mode,
							uint8_t arg)
{
	(void)arg;
	if (m_owner == NULL)
		return 4;
	uint64_t type = source->rawTypeMask();
	int result = 0;
	int built = 0;

	if (type != 1ull && type != 2ull && type != 4ull && type != 0x10ull &&
	    type != 0x20ull && type != 0x80ull && type != 0x100ull &&
	    type != 0x200ull && type != 0x400ull && type != 0x800ull &&
	    type != 0x1000ull && type != 0x2000ull) {
		if (type == 0x100000000000ull)
			return 1;
		if (type != 0x100000000ull && type != 0x200000000ull &&
		    type != 0x400000000ull) {
			if (type == 0x800000000ull) {
				uint8_t emitted = 0;

				result = swPtr3CEmitCopy1(source, &emitted);
				if (result == 0) {
					uint8_t first = (mode != 0) ?
						g_swAkeUnitModeByte : 1;
					uint8_t packet[64];

					swAkeByteValueConstruct(
						packet, first, emitted,
						g_swAkeByteValueR3,
						g_swAkeByteValuePayloadLen,
						g_swAkeBytePairStatus,
						g_swAkeBytePairFrameType,
						g_swAkeBytePairVersionHi,
						g_swAkeBytePairVersionLo,
						g_swAkeByteValueCtype,
						g_swAkeBytePairSubfunction,
						g_swAkeBytePairLabel,
						g_swAkeBytePairInfoFlag,
						g_swAkeBytePairExchKeyType,
						g_swAkeBytePairSubfnParam);
					built = 1;
					result = swSessionCheckAndSendAltCopy(
						this, packet, m_owner);
					swAkePacketDestroy29(packet);
				}
			} else if (type != 0x1000000000ull &&
				   type != 0x2000000000ull) {
				return 1;
			}
		}
	}
	if (!built) {
		uint8_t packet[64];

		swAkeStatusRspConstruct(packet, source, 7);
		result = swSessionCheckAndSendAltCopy(this, packet, m_owner);
		swAkePacketDestroy35(packet);
	}
	return result;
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
	  m_session(session),
	  m_procInfo(reinterpret_cast<SwAkeProcedureInfo *>((uintptr_t)d))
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
	SwAkePacket *pkt = (SwAkePacket *)arg;

	if (!pkt->isCommand() && !pkt->isStatusCommand())
		return 1;
	if (m_owner == NULL)
		return 4;
	return swSessionSendPacketCopy(m_owner, pkt);
}

extern "C" void *swAkeControlFrameConstructFromSource(void *self, void *source);
extern "C" int swAkeControlFrameBuild(void *self);
extern "C" void *swAkeControlFrameDestroy(void *self);
extern "C" void *swAkeStatusRspConstruct(void *self, SwAkePacket *source,
					 unsigned char procedureFlags);
extern "C" void *swAkePacketDestroy35(void *self);

/* control-frame sender: build the 40-byte control frame from the source and
 * send it through the session owner (0x8102DDEC) */
__attribute__((used)) int SwAkeProtocolBase::sendControlFrame(void *source)
{
	if (m_owner == NULL)
		return 4;
	uint32_t storage[10];
	int err;

	swAkeControlFrameConstructFromSource(storage, source);
	err = swAkeControlFrameBuild(storage);
	if (err == 0)
		err = swSessionSendPacketForwardCopy(
			m_owner, (SwAkePacket *)storage);
	if (err != 0)
		err = 1039;
	swAkeControlFrameDestroy(storage);
	return err;
}

extern "C" void *swAkeBytePairConstruct(
	void *self, unsigned char value, const unsigned char *first,
	const unsigned char *second, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam);
extern "C" int swSessionCheckAndSendCopy(void *unused, void *packet,
					 void *owner);
extern "C" void *swAkePacketDestroy33(void *self);
extern "C" const unsigned char g_swAkeBytePairProcedure;
extern "C" const unsigned short g_swAkeBytePairPayloadLen;
extern "C" const unsigned char g_swAkeBytePairStatus;
extern "C" const unsigned char g_swAkeBytePairFrameType;
extern "C" const unsigned char g_swAkeBytePairVersionHi;
extern "C" const unsigned char g_swAkeBytePairVersionLo;
extern "C" const unsigned char g_swAkeBytePairCtype;
extern "C" const unsigned char g_swAkeBytePairSubfunction;
extern "C" const unsigned char g_swAkeBytePairLabel;
extern "C" const unsigned char g_swAkeBytePairExchKey;
extern "C" const unsigned char g_swAkeBytePairInfoFlag;
extern "C" const unsigned char g_swAkeBytePairExchKeyType;
extern "C" const unsigned char g_swAkeBytePairSubfnParam;

/* move command with three source pointers: only type mask 0x400000000 is
 * accepted; build/send/destroy the 80-byte packet (0x81024014) */
extern "C" void *swAkeMoveTripleConstruct(
	void *self, const unsigned char *first, const unsigned char *second,
	const unsigned char *third, unsigned char flags,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType,
	unsigned char subfnParam);
extern "C" void *swAkePacketDestroy30(void *self);
extern "C" const unsigned short g_swAkeMoveTriplePayloadLen;
extern "C" const unsigned char g_swAkeMoveTripleCtype;

__attribute__((used)) int SwAkeProtocolBase::sendMoveTriplePacket(
	SwAkePacket *source, const uint8_t *first, const uint8_t *second,
	const uint8_t *third, uint8_t flags)
{
	if (m_owner == NULL)
		return 4;
	if (source->rawTypeMask() != 0x400000000ull)
		return 1;
	uint8_t packet[80];
	int err;

	swAkeMoveTripleConstruct(
		packet, first, second, third, flags,
		g_swAkeBytePairProcedure, g_swAkeMoveTriplePayloadLen,
		g_swAkeBytePairStatus, g_swAkeBytePairFrameType,
		g_swAkeBytePairVersionHi, g_swAkeBytePairVersionLo,
		g_swAkeMoveTripleCtype, g_swAkeBytePairSubfunction,
		g_swAkeBytePairLabel, g_swAkeBytePairExchKey,
		g_swAkeBytePairInfoFlag, g_swAkeBytePairExchKeyType,
		g_swAkeBytePairSubfnParam);
	err = swSessionCheckAndSendCopy(this, packet, m_owner);
	swAkePacketDestroy30(packet);
	return err;
}
__attribute__((used)) int SwAkeProtocolBase::sendBytePairPacket(
	uint8_t value, const uint8_t *first, const uint8_t *second)
{
	if (m_owner == NULL)
		return 4;
	uint8_t packet[72];
	int err;

	swAkeBytePairConstruct(packet, value, first, second,
			       g_swAkeBytePairProcedure,
			       g_swAkeBytePairPayloadLen, g_swAkeBytePairStatus,
			       g_swAkeBytePairFrameType, g_swAkeBytePairVersionHi,
			       g_swAkeBytePairVersionLo, g_swAkeBytePairCtype,
			       g_swAkeBytePairSubfunction, g_swAkeBytePairLabel,
			       g_swAkeBytePairExchKey, g_swAkeBytePairInfoFlag,
			       g_swAkeBytePairExchKeyType,
			       g_swAkeBytePairSubfnParam);
	err = swSessionCheckAndSendCopy(this, packet, m_owner);
	swAkePacketDestroy33(packet);
	return err;
}

extern "C" unsigned char swByteAt04Copy2(void *self);
extern "C" unsigned char swByteGet05Copy2(void *self);
extern "C" void *swAkeRttSetupRspConstruct(
	void *self, unsigned char subfunction, unsigned char akeLabel,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType);
extern "C" void swAkePacketDelete21(void *self);
extern "C" unsigned char _ZNK11SwAkePacket9versionLoEv(const void *self);

/* RTT-setup response sender: build a 56-byte packet when the source type byte
 * is 0x40, send it through the session owner (0x8102DC72) */
__attribute__((used)) int SwAkeProtocolBase::sendRttSetupResponse(
	SwAkePacket *source, uint8_t subfnParam)
{
	if (m_owner == NULL)
		return 4;
	void *pkt = NULL;
	int err = 0;

	if (_ZNK11SwAkePacket9versionLoEv(source) == 0x40) {
		pkt = ::operator new(56, std::nothrow);
		if (pkt != NULL)
			swAkeRttSetupRspConstruct(
				pkt, swByteAt04Copy2((void *)(uintptr_t)m_b),
				swByteGet05Copy2((void *)(uintptr_t)m_b),
				subfnParam, 1, 8, 0xFF, 12, 0xFF, 0xFF, 255,
				255, 255, 15);
	} else {
		err = 1;
	}
	if (err == 0 && pkt == NULL)
		err = 2;
	if (err == 0) {
		err = ((SwAkePacket *)pkt)->build();
		if (err == 0)
			err = swSessionSendPacketCopy(m_owner,
						      (SwAkePacket *)pkt);
	}
	if (pkt != NULL)
		swAkePacketDelete21(pkt);
	return err;
}

/* status-response sender: build the 64-byte status packet from the source and
 * send it through the session owner (0x8102DE62) */
__attribute__((used)) int SwAkeProtocolBase::sendStatusResponse(
	SwAkePacket *source, uint8_t procedureFlags)
{
	if (m_owner == NULL)
		return 4;
	uint32_t storage[16];
	int err;

	swAkeStatusRspConstruct(storage, source, procedureFlags);
	err = SwAkePacket::buildCopy15((SwAkePacket *)storage);
	if (err == 0)
		err = swSessionSendPacketCopy(m_owner, (SwAkePacket *)storage);
	if (err != 0)
		err = 1038;
	swAkePacketDestroy35(storage);
	return err;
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
		m_reader = new (std::nothrow) SwAkeFrameReader(
					(SwAkeTcpChannel *)(uintptr_t)m_sessionId, this,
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
extern "C" unsigned long long g_swMaskStatusCmd;

extern "C" void *swAkeStatusPacketConstruct(void *self, uint32_t payload,
					    uint32_t size)
{
	struct SwAkePacketData *view =
		(struct SwAkePacketData *)self;

	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskStatusCmd, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	*(void **)self = g_swAkeStatusVtable;
	view->m_payload = (uint8_t *)(uintptr_t)payload;
	view->m_payloadSize = size;
	return self;
}

extern "C" void *swAkeStatusPacketConstructForward(void *self,
						   uint32_t payload,
						   uint32_t size)
{
	return swAkeStatusPacketConstruct(self, payload, size);
}

/* status-command creator (vtable 0x8109B038, mask 0x40): the base call takes
 * the payload length and narrowed header bytes, then the payload pair is
 * cleared (0x810303E0) */
extern "C" void *swAkeStatusCreatorConstruct(
	void *self, unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskStatusCmd, payloadLen,
					  frameType, ctype, subfunction,
					  akeLabel, exchKey, akeInfoFlag,
					  exchKeyType, subfnParam,
					  akeProcedure, statusCode, versionHi,
					  versionLo);
	struct SwAkePacketData *view =
		(struct SwAkePacketData *)self;

	*(void **)self = g_swAkeStatusVtable;
	view->m_payload = NULL;
	view->m_payloadSize = 0;
	return self;
}

extern "C" void *swAkeStatusCreatorForward(
	void *self, unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeStatusCreatorConstruct(self, akeProcedure, payloadLen,
					   statusCode, frameType, versionHi,
					   versionLo, ctype, subfunction,
					   akeLabel, exchKey, akeInfoFlag,
					   exchKeyType, subfnParam);
}

/* RTT-verify-ready creator (vtable 0x8109B0C8, mask 0x800): the base call is
 * the marshaller, then the payload pair is cleared (0x810309C8) */
static void *g_swAkeRttVerifyReadyCreatorVtable[34];

extern "C" unsigned long long g_swMaskCtor01;
extern "C" void *swAkeChallengeCreateCopy(
	void *self, unsigned long long typeMask, unsigned short payloadLen,
	unsigned char, unsigned char, unsigned char, unsigned char,
	unsigned char, unsigned char, unsigned char, unsigned char,
	unsigned char, unsigned char, unsigned char, unsigned char);

extern "C" void *swAkeRttVerifyReadyCreatorConstruct(
	void *self, unsigned char labelLow, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char ctype,
	unsigned char subfunction, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	swAkeChallengeCreateCopy(self, g_swMaskCtor01, payloadLen, frameType,
				 ctype, subfunction,
				 (unsigned char)((((unsigned int)labelHigh << 1) &
						 0xFEu) | (labelLow & 1u)),
				 exchKey, akeInfoFlag, exchKeyType,
				 subfnParam, akeProcedure, statusCode,
				 versionHi, versionLo);
	struct SwAkePacketData *view =
		(struct SwAkePacketData *)self;

	*(void **)self = g_swAkeRttVerifyReadyCreatorVtable;
	view->m_payload = NULL;
	view->m_payloadSize = 0;
	return self;
}

extern "C" void *swAkeRttVerifyReadyCreatorForward(
	void *self, unsigned char labelLow, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char ctype,
	unsigned char subfunction, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	return swAkeRttVerifyReadyCreatorConstruct(
		self, labelLow, exchKey, akeInfoFlag, payloadLen,
		exchKeyType, subfnParam, akeProcedure, statusCode, frameType,
		ctype, subfunction, labelHigh, versionHi, versionLo);
}

/* content-key-request creator (vtable 0x8109B164, mask 0x10): the base call is
 * the marshaller, then the payload pair is cleared (0x81030ED4) */
static void *g_swAkeContentKeyCreatorVtable[34];

extern "C" unsigned long long g_swMaskCtor02;

extern "C" void *swAkeContentKeyCreatorConstruct(
	void *self, unsigned char ctype, unsigned char subfunction,
	unsigned char labelLow, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	swAkeChallengeCreateCopy(self, g_swMaskCtor02, payloadLen, frameType,
				 ctype, subfunction,
				 (unsigned char)((((unsigned int)labelHigh << 1) &
						 0xFEu) | (labelLow & 1u)),
				 exchKey, akeInfoFlag, exchKeyType,
				 subfnParam, akeProcedure, statusCode,
				 versionHi, versionLo);
	struct SwAkePacketData *view =
		(struct SwAkePacketData *)self;

	*(void **)self = g_swAkeContentKeyCreatorVtable;
	view->m_payload = NULL;
	view->m_payloadSize = 0;
	return self;
}

extern "C" void *swAkeContentKeyCreatorForward(
	void *self, unsigned char ctype, unsigned char subfunction,
	unsigned char labelLow, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	return swAkeContentKeyCreatorConstruct(
		self, ctype, subfunction, labelLow, exchKey, akeInfoFlag,
		payloadLen, exchKeyType, subfnParam, akeProcedure, statusCode,
		frameType, labelHigh, versionHi, versionLo);
}

extern "C" unsigned long long g_swMaskCtor01;
extern "C" unsigned long long g_swMaskCtor02;
extern "C" unsigned long long g_swMaskCtor03;
extern "C" unsigned long long g_swMaskCtor04;
extern "C" unsigned long long g_swMaskCtor05;
extern "C" unsigned long long g_swMaskCtor06;
extern "C" unsigned long long g_swMaskCtor07;
extern "C" unsigned long long g_swMaskCtor08;
extern "C" unsigned long long g_swMaskCtor09;
extern "C" unsigned long long g_swMaskCtor10;
extern "C" unsigned long long g_swMaskCtor11;
extern "C" unsigned long long g_swMaskCtor12;
extern "C" unsigned long long g_swMaskCtor13;
extern "C" unsigned long long g_swMaskCtor14;
extern "C" unsigned long long g_swMaskCtor15;
extern "C" unsigned long long g_swMaskCtor16;
extern "C" unsigned long long g_swMaskCtor17;
extern "C" unsigned long long g_swMaskCtor18;
extern "C" unsigned long long g_swMaskCtor19;
extern "C" unsigned long long g_swMaskCtor20;
extern "C" unsigned long long g_swMaskCtor21;
extern "C" unsigned long long g_swMaskCtor22;
extern "C" unsigned long long g_swMaskCtor23;
extern "C" unsigned long long g_swMaskCtor24;
extern "C" unsigned long long g_swMaskCtor25;
extern "C" unsigned long long g_swMaskCtor26;
extern "C" unsigned long long g_swMaskCtor27;
extern "C" unsigned long long g_swMaskCtor28;
extern "C" unsigned long long g_swMaskCtor29;
extern "C" unsigned long long g_swMaskCtor30;
extern "C" unsigned long long g_swMaskCtor31;
extern "C" unsigned long long g_swMaskCtor32;
extern "C" unsigned long long g_swMaskCtor33;
extern "C" unsigned long long g_swMaskCtor34;
extern "C" unsigned long long g_swMaskCtor36;
extern "C" unsigned long long g_swMaskCtor37;
extern "C" unsigned long long g_swMaskCtor38;
extern "C" unsigned long long g_swMaskCtor39;
extern "C" unsigned long long g_swMaskCtor40;
extern "C" unsigned long long g_swMaskCtor41;
extern "C" unsigned long long g_swMaskCtor42;
extern "C" unsigned long long g_swMaskCtor43;

#define SW_AKE_CTOR_PAIR(n, mask)					\
extern "C" void *swAkePacketConstruct##n(void *self, uint32_t payload,	\
					 uint32_t size)			\
{									\
	struct SwAkePacketData *view =					\
		(struct SwAkePacketData *)self;				\
									\
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor##n, 0, 0, 0,	\
					  0, 0, 0, 0, 0, 0, 0, 0, 0, 0);	\
	*(void **)self = g_swAkeStatusVtable;				\
	view->m_payload = (uint8_t *)(uintptr_t)payload;			\
	view->m_payloadSize = size;					\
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
SW_AKE_CTOR_PAIR(04, 0x4000ull)
SW_AKE_CTOR_PAIR(07, 0x20ull)
SW_AKE_CTOR_PAIR(14, 0x100000000ull)
SW_AKE_CTOR_PAIR(17, 0x80ull)
SW_AKE_CTOR_PAIR(20, 0x400ull)
SW_AKE_CTOR_PAIR(22, 0x400000ull)
SW_AKE_CTOR_PAIR(23, 0x20000000ull)
SW_AKE_CTOR_PAIR(24, 0x100000ull)
SW_AKE_CTOR_PAIR(26, 0x10000ull)
SW_AKE_CTOR_PAIR(29, 0x40000ull)
SW_AKE_CTOR_PAIR(33, 0x8000000000ull)
SW_AKE_CTOR_PAIR(37, 0x20000ull)
SW_AKE_CTOR_PAIR(38, 0x8000ull)
SW_AKE_CTOR_PAIR(39, 0x2000000ull)
SW_AKE_CTOR_PAIR(43, 0x80000ull)

/* challenge-command packet (macro group 05, vtable 0x8109B338): wire build
 * (0x81032842). The D1/D0/D2 trio is covered by swAkePacketDestroy05 /
 * swAkePacketDelete05 / swAkePacketDestroyForward05. */
extern "C" int _ZN14SwAkeFrameBase16buildFrameHeaderEv(void *self);
extern "C" int _ZN11SwAkePacket14buildAkeHeaderEv(void *self);

extern "C" int swPacketVariantBuildCopy05(void *self)
{
	struct SwAkeGroup05Packet *pkt =
		(struct SwAkeGroup05Packet *)self;
	int result;

	if (pkt->m_head == NULL || pkt->m_bodySource == NULL)
		return 1;
	if (pkt->m_bodySourceLength != 88)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_bodyLength = 104;
	pkt->m_body = new (std::nothrow) uint8_t[pkt->m_bodyLength];
	if (pkt->m_body == NULL)
		return 2;
	result = _ZN14SwAkeFrameBase16buildFrameHeaderEv(self);
	if (result == 0) {
		result = _ZN11SwAkePacket14buildAkeHeaderEv(self);
		if (result == 0) {
			struct SwAkeGroup05Image {
				unsigned char head[16];
				unsigned char body[88];
			} *built = (struct SwAkeGroup05Image *)pkt->m_body;

			memcpy(built->head, pkt->m_head, 0x10u);
			memcpy(built->body, pkt->m_bodySource,
			       pkt->m_bodySourceLength);
		}
	}
	if (result != 0) {
		if (pkt->m_body != NULL) {
			delete[] pkt->m_body;
			pkt->m_body = NULL;
		}
		pkt->m_bodyLength = 0;
	}
	return result;
}

/* session-side per-type acceptance gate: validate the packet, then weigh
 * the four done flags at +0x23..+0x26 (0x81033A6A / 0x81035312) */
extern "C" unsigned char g_swByteEd42 = 0;

extern "C" int _ZNK11SwAkePacket18isVersionSupportedEv(const void *self);
extern "C" int swAkeStatusGateFifteenCopy(void *self);

extern "C" int swAkeSessionCheckGateCopy1(void *self, int value, int label,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeInfoFlag() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

extern "C" int swAkeSessionCheckGateCopy2(void *self, int value, int label,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeInfoFlag() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* three-flag gate variant (0x81037212) */
extern "C" int swAkeSessionCheckGateCopy4(void *self, int value, int label,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* pure duplicate of the four-flag gate (0x81036BA6) */
extern "C" int swAkeSessionCheckGateCopy3(void *self, int value, int label,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeInfoFlag() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* another three-flag gate duplicate (0x81033412) */
extern "C" int swAkeSessionCheckGateCopy7(void *self, int value, int label,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* matched-conditions gate: the tracker's finalize state must agree with
 * +0x23 and +0x24 must be 8 (0x8103950E / 0x81039C68) */
extern "C" int _ZNK18SwAkeProcedureInfo12akeProcedureEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo6isMoveEv(const void *self);

extern "C" int swAkeSessionCheckGateCopy8(void *self, int value, void *tracker,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 8) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

extern "C" int swAkeSessionCheckGateCopy9(void *self, int value, void *tracker,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 8) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* compound handler: the tracker's finalize, procedure and subfunction bytes
 * must agree with +0x23/+0x24/+0x26, the +0x25 bitfield gates on the label
 * (0x8103130E) */
extern "C" int _ZNK18SwAkeProcedureInfo8akeLabelEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo12akeProcedureEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo6isMoveEv(const void *self);
extern "C" unsigned char swByteGet06Copy(void *self);

extern "C" int swAkeSessionCheckGateCopy10(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
	    pkt->rawAkeLabel()) {
		*outResult = 2;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() >> 1) != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) != 0) {
			*outResult = 1;
			ok = 0;
		}
	} else if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = 0;
	}
	unsigned char subfnOk = 1;

	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
		*outResult = 2;
		subfnOk = 0;
	}
	if (subfnOk != 0) {
		if (ok != 0) {
			*outAccepted = 1;
			*outResult = 0;
		} else if (g_swByteEd42 != 0) {
			*outAccepted = 0;
		} else {
			*outAccepted = 1;
			*outResult = 0;
		}
	} else {
		*outAccepted = 0;
	}
	return 0;
}

/* four flags plus the label-conditioned +0x25 bit (0x81034A74) */
extern "C" int swAkeSessionCheckGateCopy11(void *self, void *procedure,
					    int label,
					    unsigned char *outAccepted,
					    uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() >> 1) != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) != 0) {
			*outResult = 1;
			ok = 0;
		}
	} else if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeInfoFlag() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* matched finalize, +0x24 == 8 and the label-conditioned +0x25 bit
 * (0x81038D4A) */
extern "C" int swAkeSessionCheckGateCopy12(void *self, void *procedure,
					    void *tracker,
					    unsigned char *outAccepted,
					    uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 8) {
		*outResult = 1;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() >> 1) != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) != 0) {
			*outResult = 1;
			ok = 0;
		}
	} else if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* composite handler: the procedure mask must cover +0x24, which must also
 * read as a response, and the subfunction byte must match (0x8103634C) */

extern "C" int swAkeIsResponseTypeCopy(unsigned char value);

extern "C" int swAkeSessionCheckGateCopy13(void *self, int value, void *tracker,
					    unsigned char *outAccepted,
					    uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;
	unsigned char procOk = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if ((_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) &
	     pkt->rawAkeLabel()) != pkt->rawAkeLabel() ||
	    swAkeIsResponseTypeCopy(pkt->rawAkeLabel()) == 0) {
		*outResult = 2;
		procOk = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	unsigned char subfnOk = 1;

	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
		*outResult = 2;
		subfnOk = 0;
	}
	if (procOk != 0 && subfnOk != 0) {
		if (ok != 0) {
			*outAccepted = 1;
			*outResult = 0;
		} else if (g_swByteEd42 != 0) {
			*outAccepted = 0;
		} else {
			*outAccepted = 1;
			*outResult = 0;
		}
	}
	return 0;
}

/* finalize, procedure and the exact +0x25 value must match, plus the
 * subfunction byte (0x8103869E) */
extern "C" int swAkeSessionCheckGateCopy14(void *self, int value, void *tracker,
					    unsigned char *outAccepted,
					    uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
	    pkt->rawAkeLabel()) {
		*outResult = 2;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() >> 1) != 0) {
		*outResult = 1;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = 0;
	}
	unsigned char subfnOk = 1;

	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
		*outResult = 2;
		subfnOk = 0;
	}
	if (subfnOk != 0) {
		if (ok != 0) {
			*outAccepted = 1;
			*outResult = 0;
		} else if (g_swByteEd42 != 0) {
			*outAccepted = 0;
		} else {
			*outAccepted = 1;
			*outResult = 0;
		}
	}
	return 0;
}

/* compound handler: the tracker's finalize, procedure and subfunction bytes
 * must agree with +0x23/+0x24/+0x26, the +0x25 bitfield gates on the label
 * (0x81037B58) */
extern "C" int _ZNK18SwAkeProcedureInfo8akeLabelEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo12akeProcedureEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(const void *self);
extern "C" int _ZNK18SwAkeProcedureInfo6isMoveEv(const void *self);
extern "C" unsigned char swByteGet06Copy(void *self);

extern "C" int swAkeSessionCheckGateCopy15(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
	    pkt->rawAkeLabel()) {
		*outResult = 2;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() >> 1) != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) != 0) {
			*outResult = 1;
			ok = 0;
		}
	} else if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = 0;
	}
	unsigned char subfnOk = 1;

	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
		*outResult = 2;
		subfnOk = 0;
	}
	if (subfnOk != 0) {
		if (ok != 0) {
			*outAccepted = 1;
			*outResult = 0;
		} else if (g_swByteEd42 != 0) {
			*outAccepted = 0;
		} else {
			*outAccepted = 1;
			*outResult = 0;
		}
	} else {
		*outAccepted = 0;
	}
	return 0;
}

/* two-branch handler: with a label the tracker's finalize/procedure must
 * match; without one the procedure's type masks must cover +0x23/+0x24
 * (0x81032A62) */
extern "C" unsigned char swByteAt04Copy2(void *self);
extern "C" unsigned char swByteGet05Copy2(void *self);
extern "C" int _ZNK18SwAkeProcedureInfo6isMoveEv(const void *self);

extern "C" int swAkeSessionCheckGateCopy16(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if ((pkt->rawExchangeKey() >> 1) != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
		    pkt->rawSubfunction()) {
			*outResult = 2;
			ok = 0;
		}
		if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
		    pkt->rawAkeLabel()) {
			*outResult = 2;
			ok = 0;
		}
		if ((pkt->rawExchangeKey() & 1) != 0) {
			*outResult = 1;
			ok = 0;
		}
		unsigned char subfnOk = 1;

		if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
			*outResult = 2;
			subfnOk = 0;
		}
		if (subfnOk != 0) {
			if (ok != 0) {
				*outAccepted = 1;
				*outResult = 0;
			} else if (g_swByteEd42 != 0) {
				*outAccepted = 0;
			} else {
				*outAccepted = 1;
				*outResult = 0;
			}
		} else {
			*outAccepted = 0;
		}
	} else {
		unsigned char coveredOk = 1;

		if ((swByteAt04Copy2(procedure) & pkt->rawSubfunction()) !=
		    pkt->rawSubfunction() ||
		    swAkeIsResponseTypeCopy(pkt->rawSubfunction()) == 0) {
			*outResult = 1;
			coveredOk = 0;
		}
		if ((swByteGet05Copy2(procedure) & pkt->rawAkeLabel()) !=
		    pkt->rawAkeLabel()) {
			*outResult = 1;
			coveredOk = 0;
		}
		if ((pkt->rawExchangeKey() & 1) == 0) {
			*outResult = 1;
			ok = 0;
		}
		unsigned char moveOk = 1;

		if (_ZNK18SwAkeProcedureInfo6isMoveEv(tracker) != 0 &&
		    swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
			*outResult = 2;
			moveOk = 0;
		}
		if (coveredOk != 0) {
			if (moveOk != 0) {
				if (ok != 0) {
					*outAccepted = 1;
					*outResult = 0;
				} else if (g_swByteEd42 != 0) {
					*outAccepted = 0;
				} else {
					*outAccepted = 1;
					*outResult = 0;
				}
			} else {
				*outAccepted = 0;
			}
		} else {
			*outAccepted = 0;
		}
	}
	return 0;
}

/* pure duplicate of the four-flag gate (0x81035AE4) */
extern "C" int swAkeSessionCheckGateCopy6(void *self, int value, int label,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeInfoFlag() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* bitfield gate variant: the +0x25 byte must be exactly 1 (0x81032226) */
extern "C" int swAkeSessionCheckGateCopy5(void *self, int value, int label,
					  unsigned char *outAccepted,
					  uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() >> 1) != 0) {
		*outResult = 1;
		ok = 0;
	}
	if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeInfoFlag() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

extern "C" void _ZN11SwAkePacketD2Ev(void *self);

#define SW_AKE_DTOR_TRIO(n)						\
extern "C" void *swAkePacketDestroy##n(void *self)			\
{									\
	struct SwAkePacketData *view =					\
		(struct SwAkePacketData *)self;				\
									\
	*(void **)self = g_swAkeStatusVtable;				\
	view->m_payload = NULL;						\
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
SW_AKE_DTOR_TRIO(16)
SW_AKE_DTOR_TRIO(17)
SW_AKE_DTOR_TRIO(18)
SW_AKE_DTOR_TRIO(19)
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
SW_AKE_DTOR_TRIO(36)
SW_AKE_DTOR_TRIO(37)
SW_AKE_DTOR_TRIO(38)
SW_AKE_DTOR_TRIO(39)
SW_AKE_DTOR_TRIO(40)
SW_AKE_DTOR_TRIO(41)
SW_AKE_DTOR_TRIO(42)

/* the 0x81034840 group adds a payload length and a heap array to the packet */
extern "C" void _ZN18SwAkePacketVariantD2Ev(void *self);

extern "C" void *swAkePacketDestroy43(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;

	*(void **)self = g_swAkeStatusVtable;
	pkt->m_raw = NULL;
	delete[] pkt->m_body;
	pkt->m_body = NULL;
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

extern "C" void *swAkeControlFrameConstruct(void *self, void *payload, void *size)
{
	SwAkeControlFrame *frame = (SwAkeControlFrame *)self;

	_ZN14SwAkeFrameBaseC2Ejthhh(self, 1, 0, 0, 0, 0);
	*(void **)self = g_swAkeControlFrameVtable;
	frame->setSource(NULL);
	frame->m_payload = payload;
	frame->m_payloadSize = size;
	frame->m_payloadArray = NULL;
	frame->m_payloadLength = 0;
	return self;
}

/* control frame built from a packet source interface (vtable 0x8109C604) */
struct SwAkePacketSourceTable {
	void *prefix[5];
	unsigned char (*frameType)(void *);
	unsigned short (*payloadLength)(void *);
	unsigned char (*akeProcedure)(void *);
	unsigned char (*statusCode)(void *);
	int (*serializeHeaders)(void *, uint8_t *, uint32_t *);
};

struct SwAkePacketSource {
	struct SwAkePacketSourceTable *table;	/* +0x00 */
};

extern "C" void *swAkeControlFrameConstructFromSource(void *self, void *source)
{
	SwAkeControlFrame *frame = (SwAkeControlFrame *)self;
	struct SwAkePacketSourceTable *table =
		((struct SwAkePacketSource *)source)->table;
	unsigned short payloadLen = table->payloadLength(source);
	unsigned char frameType = table->frameType(source);
	unsigned char akeProcedure = table->akeProcedure(source);

	_ZN14SwAkeFrameBaseC2Ejthhh(self, 1, payloadLen, 8, frameType,
				    akeProcedure);
	*(void **)self = g_swAkeControlFrameVtable;
	frame->setSource(source);
	frame->m_payload = NULL;
	frame->m_payloadSize = NULL;
	frame->m_payloadArray = NULL;
	frame->m_payloadLength = 0;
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
	SwAkeControlFrame *frame = (SwAkeControlFrame *)self;

	*(void **)self = g_swAkeControlFrameVtable;
	frame->m_payload = NULL;
	delete[] (uint8_t *)frame->m_payloadArray;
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

bool SwAkePacket::isStatusCommand() const
{
	return m_typeMask == SW_AKE_PKT_AKE_STATUS_CMD;
}

bool SwAkePacket::isCommand() const
{
	return m_typeMask == SW_AKE_PKT_CHALLENGE_CMD ||
	       m_typeMask == SW_AKE_PKT_RESPONSE_CMD ||
	       m_typeMask == SW_AKE_PKT_EXCHANGE_KEY_CMD ||
	       m_typeMask == SW_AKE_PKT_SRM_CMD ||
	       m_typeMask == SW_AKE_PKT_CONTENT_KEY_REQ_CMD ||
	       m_typeMask == 0x20ull ||
	       m_typeMask == SW_AKE_PKT_RTT_READY_CMD ||
	       m_typeMask == SW_AKE_PKT_RTT_SETUP_CMD ||
	       m_typeMask == SW_AKE_PKT_RTT_TEST_CMD ||
	       m_typeMask == SW_AKE_PKT_RTT_VERIFY_CMD ||
	       m_typeMask == SW_AKE_PKT_RTT_VERIFY_READY_CMD ||
	       m_typeMask == 0x1000ull ||
	       m_typeMask == SW_AKE_PKT_MV_INIT_CMD ||
	       m_typeMask == SW_AKE_PKT_MV_FINALIZE_CMD ||
	       m_typeMask == 0x100000000000ull ||
	       m_typeMask == 0x100000000ull ||
	       m_typeMask == SW_AKE_PKT_BG_SRM_CMD ||
	       m_typeMask == 0x400000000ull ||
	       m_typeMask == 0x800000000ull ||
	       m_typeMask == 0x1000000000ull ||
	       m_typeMask == 0x2000000000ull;
}

bool SwAkePacket::isResponse() const
{
	return m_typeMask == SW_AKE_PKT_CHALLENGE_RSP ||
	       m_typeMask == SW_AKE_PKT_RESPONSE_RSP ||
	       m_typeMask == SW_AKE_PKT_EXCHANGE_KEY_RSP ||
	       m_typeMask == SW_AKE_PKT_SRM_RSP ||
	       m_typeMask == SW_AKE_PKT_CONTENT_KEY_REQ_RSP ||
	       m_typeMask == SW_AKE_PKT_RTT_READY_RSP ||
	       m_typeMask == SW_AKE_PKT_RTT_SETUP_RSP ||
	       m_typeMask == SW_AKE_PKT_RTT_TEST_RSP ||
	       m_typeMask == SW_AKE_PKT_RTT_VERIFY_RSP ||
	       m_typeMask == SW_AKE_PKT_RTT_VERIFY_READY_RSP ||
	       m_typeMask == SW_AKE_PKT_CAPABILITY_EXCH_RSP ||
	       m_typeMask == SW_AKE_PKT_BG_SRM_RSP ||
	       m_typeMask == SW_AKE_PKT_REJECT_RSP ||
	       m_typeMask == SW_AKE_PKT_CAPABILITY_EXCH_CMD ||
	       m_typeMask == 0x80000000ull ||
	       m_typeMask == 0x4000000000ull ||
	       m_typeMask == 0x8000000000ull ||
	       m_typeMask == 0x10000000000ull ||
	       m_typeMask == 0x20000000000ull ||
	       m_typeMask == 0x40000000000ull ||
	       m_typeMask == 0x80000000000ull;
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


/* status-command acceptance gate: version check, then the seven fixed
 * header bytes must be 0xFF/0x0F (0x810307DA) */
extern "C" int _ZNK11SwAkePacket18isVersionSupportedEv(const void *self);
extern "C" unsigned char g_swAkeStatusGateFlag;

extern "C" int swAkeStatusCommandGate(void *self, void *procedure, void *tracker,
				      unsigned char *outAccepted,
				      uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)procedure;
	(void)tracker;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawCtype() != 0xFF) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchKeyType() != 0x0F) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawSubfnParam() != 0x0F) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0xFF) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawSubfunction() != 0xFF) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0xFF) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeInfoFlag() != 0xFF) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swAkeStatusGateFlag != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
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
unsigned int g_swTagLenC0;
unsigned int g_swTagLenFF;
unsigned int g_swTagLen91;
unsigned int g_swTagLen92;
unsigned int g_swTagLen90;
unsigned int g_swTagLen82;
unsigned int g_swTagLenA0;

extern "C" int swTagLengthCheck(SwAkeFrameBase *context, unsigned char *tagOut)
{
	SwAkeControlFrame *frame = (SwAkeControlFrame *)context;
	unsigned char tag;
	unsigned short expected = 7;
	unsigned char known = 1;
	unsigned char variable = 0;
	int result = 0;

	*tagOut = 0;
	if (context->hasHdr4() && frame->m_payloadLength >= 2) {
		tag = frame->m_payloadArray[1];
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
			if (expected == frame->m_payloadLength)
				return 1;
		}
	}
	return result;
}

/* copy the frame header plus the AKE header into an output buffer */
extern "C" int swCopyAkeHeaders(SwAkeFrameBase *self, unsigned char *out,
				unsigned int *offset)
{
	SwAkeControlFrame *frame = (SwAkeControlFrame *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (frame->m_payloadArray == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0) {
		memcpy(out + *offset, frame->m_payloadArray,
		       frame->m_payloadLength);
		*offset += frame->m_payloadLength;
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

extern "C" int swAkeExtraOptionalCopy(void *self, unsigned int unused1,
				      unsigned int unused2, unsigned char *outByte,
				      unsigned int *outWord)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)unused1;
	(void)unused2;
	*outByte = 0;
	*outWord = 1;
	if (pkt->akeHeader() != NULL)
		return 0;
	*outWord = 0;
	return 4;
}

extern "C" unsigned short swSwap16Copy2(unsigned short val);

/* swapped 16-bit values from +0x3c/+0x44/+0x4c pointers */

extern "C" int swPtr3CGetSwappedCopy(void *self, unsigned short *out)
{
	SwAkeRttSetupPacket *pkt = (SwAkeRttSetupPacket *)self;

	if (pkt->m_body == NULL)
		return 4;
	memcpy(out, pkt->m_body, 2);
	*out = swSwap16(*out);
	return 0;
}

extern "C" int swPtr44GetSwappedCopy(void *self, unsigned short *out)
{
	SwAkeRttSetupPacket *pkt = (SwAkeRttSetupPacket *)self;

	if (pkt->m_body == NULL)
		return 4;
	memcpy(out, pkt->m_body, 2);
	*out = swSwap16(*out);
	return 0;
}

extern "C" int swPtr44TargetGetCopy(void *self, unsigned short *out)
{
	SwAkeRejectRspPacket *pkt = (SwAkeRejectRspPacket *)self;

	if (pkt->m_body == NULL)
		return 4;
	memcpy(out, pkt->m_body + 0x28, 2);
	*out = swSwap16(*out);
	return 0;
}

extern "C" int swPtr44TargetNibbleCopy(void *self, unsigned short *out,
				       unsigned char *nibble)
{
	SwAkeRejectRspPacket *pkt = (SwAkeRejectRspPacket *)self;

	if (pkt->m_body == NULL)
		return 4;
	memcpy(out, pkt->m_body + 0x28, 2);
	*out = swSwap16Copy2(*out);
	*nibble = pkt->m_body[0x2A] & 0xF;
	return 0;
}

extern "C" int swPtr4CTargetNibbleCopy(void *self, unsigned short *out,
				       unsigned char *nibble)
{
	SwAkeMoveInitPacket *pkt = (SwAkeMoveInitPacket *)self;

	if (pkt->m_body == NULL)
		return 4;
	memcpy(out, pkt->m_body + 0x28, 2);
	*out = swSwap16Copy2(*out);
	*nibble = pkt->m_body[0x2A] & 0xF;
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

extern "C" int swSerializeHeadersExtra44L2CCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeFlags44Packet *pkt = (struct SwAkeFlags44Packet *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x2c);
		*offset += 0x2c;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L1ACopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeRejectRspPacket *pkt = (struct SwAkeRejectRspPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x1a);
		*offset += 0x1a;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L0ECopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0xe);
		*offset += 0xe;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL01Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeByteValuePacket *pkt = (struct SwAkeByteValuePacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra48L1BCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeMoveTriplePacket *pkt = (struct SwAkeMoveTriplePacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x1b);
		*offset += 0x1b;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL01BCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeByteValuePacket *pkt = (struct SwAkeByteValuePacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L0EBCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0xe);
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
	struct SwAkeBytePairPacket *pkt = (struct SwAkeBytePairPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x13);
		*offset += 0x13;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L53Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeResponsePacket *pkt = (struct SwAkeResponsePacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x53);
		*offset += 0x53;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra4CL5CCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeMoveInitPacket *pkt = (struct SwAkeMoveInitPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x5c);
		*offset += 0x5c;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL02Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeRttSetupPacket *pkt = (struct SwAkeRttSetupPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 2);
		*offset += 2;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL0ACopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0xa);
		*offset += 0xa;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL04Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeMoveExtensionRspPacket *pkt = (struct SwAkeMoveExtensionRspPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 4);
		*offset += 4;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L1ACopy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeTriple26Packet *pkt = (struct SwAkeTriple26Packet *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x1a);
		*offset += 0x1a;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L0CCopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeRttReadyRspPacket *pkt = (struct SwAkeRttReadyRspPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0xc);
		*offset += 0xc;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL01Copy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeByteValuePacket *pkt = (struct SwAkeByteValuePacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra48L1BCopy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeMoveTriplePacket *pkt = (struct SwAkeMoveTriplePacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x1b);
		*offset += 0x1b;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L01Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeByteCommandPacket *pkt = (struct SwAkeByteCommandPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 1);
		*offset += 1;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra44L13Copy3(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeBytePairPacket *pkt = (struct SwAkeBytePairPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0x13);
		*offset += 0x13;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL02Copy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeRttSetupPacket *pkt = (struct SwAkeRttSetupPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 2);
		*offset += 2;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra40L0ACopy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeRttVerifyReadyRspPacket *pkt = (struct SwAkeRttVerifyReadyRspPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0xa);
		*offset += 0xa;
	}
	return err;
}

extern "C" int swSerializeHeadersExtra3CL0ACopy2(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, 0xa);
		*offset += 0xa;
	}
	return err;
}

extern "C" int swSerializeHeadersVar44Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, pkt->m_bodyLength);
		*offset += pkt->m_bodyLength;
	}
	return err;
}

extern "C" int swSerializeHeadersVar40Copy(SwAkePacket *self, unsigned char *out,
					   unsigned int *offset)
{
	struct SwAkeSrmPacket *pkt = (struct SwAkeSrmPacket *)self;
	int err;

	*offset = 0;
	if (out == NULL)
		return 5;
	if (pkt->m_body == NULL)
		return 4;
	err = self->SwAkeFrameBase::getFrameHeader(out, offset);
	if (err == 0)
		err = self->SwAkePacket::getAkeHeader(out + *offset, offset);
	if (err == 0) {
		memcpy(out + *offset, pkt->m_body, pkt->m_bodyLength);
		*offset += pkt->m_bodyLength;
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
extern "C" int swPacketBuildByteCopy01(void *self)
{
	struct SwAkeByteValuePacket *pkt = (struct SwAkeByteValuePacket *)self;
	int err;

	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[1];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			*pkt->m_body = pkt->m_value;
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildByteCopy02(void *self)
{
	struct SwAkeByteValuePacket *pkt = (struct SwAkeByteValuePacket *)self;
	int err;

	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[1];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			*pkt->m_body = pkt->m_value;
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildByteCopy03(void *self)
{
	struct SwAkeByteCommandPacket *pkt = (struct SwAkeByteCommandPacket *)self;
	int err;

	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[1];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			*pkt->m_body = pkt->m_value;
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuild10Copy01(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_rttData == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[10];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			memcpy(pkt->m_body, pkt->m_rttData, 10);
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuild10Copy02(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_rttData == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[10];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			memcpy(pkt->m_body, pkt->m_rttData, 10);
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuild10Copy03(void *self)
{
	struct SwAkeRttVerifyReadyRspPacket *pkt = (struct SwAkeRttVerifyReadyRspPacket *)self;
	int err;

	if (pkt->m_source == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[10];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0)
			memcpy(pkt->m_body, pkt->m_source, 10);
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildVarCopy01(void *self)
{
	struct SwAkeSrmPacket *pkt = (struct SwAkeSrmPacket *)self;
	int err;

	if (pkt->m_source == NULL)
		return 1;
	if (pkt->m_length + 8 > 0xFFFF)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[pkt->m_length];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy(pkt->m_body, pkt->m_source, pkt->m_length);
			pkt->m_bodyLength = pkt->m_length;
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
		pkt->m_bodyLength = 0;
	}
	return err;
}

extern "C" int swPacketBuildTriple26Copy01(void *self)
{
	struct SwAkeTriple26Packet *pkt = (struct SwAkeTriple26Packet *)self;
	int err;

	if (pkt->m_first == NULL || pkt->m_second == NULL || pkt->m_third == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[26];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)pkt->m_body, pkt->m_first, 8);
			memcpy((unsigned char *)pkt->m_body + 8, pkt->m_second, 8);
			memcpy((unsigned char *)pkt->m_body + 16, pkt->m_third, 10);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}
extern "C" int swPacketBuildTriple26Copy02(void *self)
{
	struct SwAkeTriple26Packet *pkt = (struct SwAkeTriple26Packet *)self;
	int err;

	if (pkt->m_first == NULL || pkt->m_second == NULL || pkt->m_third == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[26];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)pkt->m_body, pkt->m_first, 8);
			memcpy((unsigned char *)pkt->m_body + 8, pkt->m_second, 8);
			memcpy((unsigned char *)pkt->m_body + 16, pkt->m_third, 10);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}
extern "C" int swPacketBuildTriple27Copy01(void *self)
{
	struct SwAkeMoveTriplePacket *pkt = (struct SwAkeMoveTriplePacket *)self;
	int err;

	if (pkt->m_first == NULL || pkt->m_second == NULL || pkt->m_third == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[27];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)pkt->m_body, pkt->m_first, 8);
			memcpy((unsigned char *)pkt->m_body + 8, pkt->m_second, 8);
			memcpy((unsigned char *)pkt->m_body + 16, pkt->m_third, 10);
			((unsigned char *)pkt->m_body)[26] = pkt->m_flags;
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}
extern "C" int swPacketBuildTriple27Copy02(void *self)
{
	struct SwAkeMoveTriplePacket *pkt = (struct SwAkeMoveTriplePacket *)self;
	int err;

	if (pkt->m_first == NULL || pkt->m_second == NULL || pkt->m_third == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[27];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy((unsigned char *)pkt->m_body, pkt->m_first, 8);
			memcpy((unsigned char *)pkt->m_body + 8, pkt->m_second, 8);
			memcpy((unsigned char *)pkt->m_body + 16, pkt->m_third, 10);
			((unsigned char *)pkt->m_body)[26] = pkt->m_flags;
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte810Copy01(void *self)
{
	struct SwAkeBytePairPacket *pkt = (struct SwAkeBytePairPacket *)self;
	int err;

	if (pkt->m_first == NULL || pkt->m_second == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[19];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)pkt->m_body)[0] = pkt->m_value;
			memcpy((unsigned char *)pkt->m_body + 1, pkt->m_first, 8);
			memcpy((unsigned char *)pkt->m_body + 9, pkt->m_second, 10);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte810Copy02(void *self)
{
	struct SwAkeBytePairPacket *pkt = (struct SwAkeBytePairPacket *)self;
	int err;

	if (pkt->m_first == NULL || pkt->m_second == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[19];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)pkt->m_body)[0] = pkt->m_value;
			memcpy((unsigned char *)pkt->m_body + 1, pkt->m_first, 8);
			memcpy((unsigned char *)pkt->m_body + 9, pkt->m_second, 10);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte12Copy01(void *self)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	if (pkt->m_source == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[14];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)pkt->m_body)[0] = pkt->m_firstByte;
			((unsigned char *)pkt->m_body)[1] =
				(unsigned char)((((unsigned int)pkt->m_nibbleHigh << 4) & 0xF0) |
						(pkt->m_nibbleLow & 0x0F));
			memcpy((unsigned char *)pkt->m_body + 2, pkt->m_source, 12);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}
extern "C" int swPacketBuildByte12Copy02(void *self)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	if (pkt->m_source == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[14];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)pkt->m_body)[0] = pkt->m_firstByte;
			((unsigned char *)pkt->m_body)[1] =
				(unsigned char)((((unsigned int)pkt->m_nibbleHigh << 4) & 0xF0) |
						(pkt->m_nibbleLow & 0x0F));
			memcpy((unsigned char *)pkt->m_body + 2, pkt->m_source, 12);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" unsigned int swSwap32Copy(unsigned int value)
{
	return (value << 24) | ((value & 0x0000FF00u) << 8) |
	       ((value & 0x00FF0000u) >> 8) | (value >> 24);
}

extern "C" int swPacketBuildSwap16Copy01(void *self)
{
	struct SwAkeRttSetupPacket *pkt = (struct SwAkeRttSetupPacket *)self;
	int err;

	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[2];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		unsigned short swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			swapped = swSwap16(pkt->m_rttValue);
			memcpy(pkt->m_body, &swapped, 2);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildSwap16Copy02(void *self)
{
	struct SwAkeRttSetupPacket *pkt = (struct SwAkeRttSetupPacket *)self;
	int err;

	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[2];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		unsigned short swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			swapped = swSwap16(pkt->m_rttValue);
			memcpy(pkt->m_body, &swapped, 2);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildSwap32Copy01(void *self)
{
	struct SwAkeMoveExtensionRspPacket *pkt = (struct SwAkeMoveExtensionRspPacket *)self;
	int err;

	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[4];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		unsigned int swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			swapped = swSwap32Copy(pkt->m_moveFlags);
			memcpy(pkt->m_body, &swapped, 4);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildFlags44Copy(void *self)
{
	struct SwAkeFlags44Packet *pkt = (struct SwAkeFlags44Packet *)self;
	int err;

	if (pkt->m_source == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[44];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		unsigned int swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			if (pkt->m_highBitFlag != 0)
				swapped = swSwap32Copy(pkt->m_keyWord | 0x80000000u);
			else
				swapped = swSwap32Copy(pkt->m_keyWord & 0x7FFFFFFFu);
			memcpy(pkt->m_body, &swapped, 4);
			memcpy((unsigned char *)pkt->m_body + 4, pkt->m_source, 40);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildTriple40Copy(void *self)
{
	struct SwAkeResponsePacket *pkt = (struct SwAkeResponsePacket *)self;
	int err;

	if (pkt->m_publicKey == NULL || pkt->m_signature == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[83];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		unsigned short swapped;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy(pkt->m_body, pkt->m_publicKey, 40);
			swapped = swSwap16(pkt->m_srmVersion);
			memcpy(pkt->m_body + 40, &swapped, 2);
			pkt->m_body[42] =
				(unsigned char)(((pkt->m_reservedNibble << 4) &
						 0xF0) |
						(pkt->m_srmGeneration & 0x0F));
			memcpy(pkt->m_body + 43, pkt->m_signature, 40);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildComplex92Copy(void *self)
{
	struct SwAkeMoveInitPacket *pkt = (struct SwAkeMoveInitPacket *)self;
	int err;

	if (pkt->m_publicKey == NULL || pkt->m_deviceId == NULL ||
	    pkt->m_signature == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[92];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		unsigned short swapped16;
		unsigned int swapped32;

		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			memcpy(pkt->m_body, pkt->m_publicKey, 40);
			swapped16 = swSwap16(pkt->m_srmVersion);
			memcpy(pkt->m_body + 40, &swapped16, 2);
			pkt->m_body[42] =
				(unsigned char)(((pkt->m_reservedNibble << 4) &
						 0xF0) |
						(pkt->m_srmGeneration & 0x0F));
			swapped32 = swSwap32Copy(pkt->m_moveFlags);
			memcpy(pkt->m_body + 43, &swapped32, 4);
			memcpy(pkt->m_body + 47, pkt->m_deviceId, 5);
			memcpy(pkt->m_body + 52, pkt->m_signature, 40);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketBuildFlags12Copy(void *self)
{
	struct SwAkeRttReadyRspPacket *pkt = (struct SwAkeRttReadyRspPacket *)self;
	int err;

	if (pkt->m_source == NULL)
		return 1;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[12];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::buildFrameHeader();
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::buildAkeHeader();
		if (err == 0) {
			((unsigned char *)pkt->m_body)[0] = pkt->m_bodyFirst;
			((unsigned char *)pkt->m_body)[1] =
				(unsigned char)(((pkt->m_nibbleHigh << 4) & 0xF0) |
						(pkt->m_nibbleLow & 0x0F));
			((unsigned char *)pkt->m_body)[2] = pkt->m_bodySecond;
			((unsigned char *)pkt->m_body)[3] =
				(unsigned char)(((pkt->m_bitsHigh << 7) & 0xFE) |
						(pkt->m_bitLow & 0x01));
			memcpy((unsigned char *)pkt->m_body + 4,
			       pkt->m_source, 8);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

/* parse-with-extra-block views (per concrete-class offsets) */
extern "C" int swPacketParseExtraCopy01(void *self)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 44 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[44];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 44);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy02(void *self)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 104 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_bodyLength = 104;
	pkt->m_body = new (std::nothrow) unsigned char[pkt->m_bodyLength];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0)
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, pkt->m_bodyLength);
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
		pkt->m_bodyLength = 0;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy03(void *self)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 26 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[26];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 26);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy04(void *self)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 14 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[14];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 14);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy05(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[1];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy06(void *self)
{
	struct SwAkeMoveTriplePacket *pkt = (struct SwAkeMoveTriplePacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 27 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[27];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 27);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy07(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[1];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy08(void *self)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 14 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[14];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 14);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy09(void *self)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 19 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[19];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 19);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy10(void *self)
{
	struct SwAkeResponsePacket *pkt = (struct SwAkeResponsePacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 83 !=
	    pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[83];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 83);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy11(void *self)
{
	struct SwAkeMoveInitPacket *pkt = (struct SwAkeMoveInitPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 92 !=
	    pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[92];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 92);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy12(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 2 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[2];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 2);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy13(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[10];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 10);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy14(void *self)
{
	struct SwAkeSrmPacket *pkt = (struct SwAkeSrmPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (pkt->m_rawLength <
	    g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 48)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_bodyLength = pkt->m_rawLength - g_swAkeFrameHeaderSize -
			    g_swAkeAkeHeaderSize;
	pkt->m_body = new (std::nothrow) unsigned char[pkt->m_bodyLength];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0)
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize,
			       pkt->m_bodyLength);
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] pkt->m_body;
		pkt->m_body = NULL;
		pkt->m_bodyLength = 0;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy15(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 4 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[4];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 4);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy16(void *self)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 26 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[26];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 26);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy17(void *self)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 12 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[12];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 12);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy18(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[1];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy19(void *self)
{
	struct SwAkeMoveTriplePacket *pkt = (struct SwAkeMoveTriplePacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 27 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[27];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 27);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy20(void *self)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[1];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy21(void *self)
{
	struct SwAkeGroup05Packet *pkt = (struct SwAkeGroup05Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 19 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[19];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 19);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy22(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 2 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[2];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 2);
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy23(void *self)
{
	struct SwAkeByte12Packet *pkt = (struct SwAkeByte12Packet *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[10];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 10);
			pkt->m_source = pkt->m_body;
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

extern "C" int swPacketParseExtraCopy24(void *self)
{
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;
	int err;

	if (pkt->m_raw == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != pkt->m_rawLength)
		return 5;
	if (pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	pkt->m_body = new (std::nothrow) unsigned char[10];
	if (pkt->m_body == NULL) {
		err = 2;
	} else {
		err = ((SwAkeFrameBase *)self)->SwAkeFrameBase::parseFrameHeader(
			pkt->m_raw, pkt->m_rawLength);
		if (err == 0)
			err = ((SwAkePacket *)self)->SwAkePacket::parseAkeHeader(
				pkt->m_raw + g_swAkeFrameHeaderSize,
				pkt->m_rawLength - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(pkt->m_body,
			       pkt->m_raw + g_swAkeFrameHeaderSize +
				       g_swAkeAkeHeaderSize, 10);
			pkt->m_rttData = pkt->m_body;
		}
	}
	if (err != 0 && pkt->m_body != NULL) {
		delete[] (unsigned char *)pkt->m_body;
		pkt->m_body = NULL;
	}
	return err;
}

/* RTT_TEST command debug dump: build the multi-line trace text (0x81039E14) */
extern "C" void _ZN8SwStringC1Ev(void *self);
extern "C" void _ZN8SwString14assignCStrCopyEPS_PKc(void *self,
						    const char *text);
extern "C" void _ZN8SwStringD1Ev(void *self);
extern "C" const char *_ZNK8SwString5c_strEv(const void *self);

static __attribute__((always_inline)) const char *
swAkeStringTempCStr(const SwString &value)
{
	return _ZNK8SwString5c_strEv(&value);
}

/* a 10-byte computed MAC */
struct SwAkeMac {
	unsigned char value[10];
};

extern "C" void swAkeRttTestDumpCopy(SwString *out, const void *packet,
				     uint32_t mode)
{
	struct SwAkeRttTestPacket *pkt =
		(struct SwAkeRttTestPacket *)packet;
	char buffer[104];

	_ZN8SwStringC1Ev(out);
	_ZN8SwString14assignCStrCopyEPS_PKc(
		out, "(( pkt )) RTT_TEST cmd data is below !!\n");
	if (mode != 0) {
		SwString result = swAkeStringResultCopy01(packet,
							 (uint8_t)mode);

		_ZN8SwString14assignCStrCopyEPS_PKc(
			out, _ZNK8SwString5c_strEv(&result));
		_ZN8SwStringD1Ev(&result);
	}
	if (pkt->m_body != NULL) {
		struct SwAkeMac *info =
			(struct SwAkeMac *)pkt->m_body;

		memset(buffer, 0, 0x65u);
		_ZN8SwString14assignCStrCopyEPS_PKc(out,
						    "(( pkt )) AKE Info[10]\n");
		snprintf(buffer, 0x64u,
			 "    mac_value[10]  :  %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n",
			 info->value[0], info->value[1],
			 info->value[2], info->value[3],
			 info->value[4], info->value[5],
			 info->value[6], info->value[7],
			 info->value[8], info->value[9]);
		_ZN8SwString14assignCStrCopyEPS_PKc(out, buffer);
		memset(buffer, 0, 0x65u);
	}
}

/* challenge packet construction: the in-place chunk maps the 12 wide stack
 * arguments to the payload length and the 12 packet header bytes (0x810300F4).
 * The 64-bit type mask occupies r2:r3 (r1 is padding), the payload length is
 * the first stack argument. */
static void *g_swAkePacketVtable[37];

extern "C" void _ZN11SwAkePacketC2Eythhhhhhhhhhhh(
	void *self, uint64_t typeMask, unsigned short payloadLen,
	unsigned char frameType, unsigned char ctypeOrResponse,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char versionHi, unsigned char versionLo);

extern "C" void *_ZN11SwAkePacketC2EPvjjthhhhhhhhhhhh(
	void *self, uint64_t typeMask, unsigned short payloadLen,
	unsigned char stack8c, unsigned char stack90, unsigned char stack94,
	unsigned char stack98, unsigned char stack9c, unsigned char stacka0,
	unsigned char stacka4, unsigned char stacka8, unsigned char stackac,
	unsigned char stackb0, unsigned char stackb4, unsigned char stackb8)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(
		self, typeMask, payloadLen, stack8c, stack90, stack94, stack98, stack9c, stacka0, stacka4, stacka8, stackac,
		stackb0, stackb4, stackb8);
	*(void **)self = g_swAkePacketVtable;
	return self;
}

/* the wide-argument forwarder to the challenge chunk (0x81030228) */
extern "C" void *swAkeChallengeCreateCopy(
	void *self, uint64_t typeMask, unsigned short payloadLen,
	unsigned char stack8c, unsigned char stack90, unsigned char stack94,
	unsigned char stack98, unsigned char stack9c, unsigned char stacka0,
	unsigned char stacka4, unsigned char stacka8, unsigned char stackac,
	unsigned char stackb0, unsigned char stackb4, unsigned char stackb8)
{
	return _ZN11SwAkePacketC2EPvjjthhhhhhhhhhhh(
		self, typeMask, payloadLen, stack8c, stack90, stack94, stack98, stack9c, stacka0, stacka4, stacka8, stackac,
		stackb0, stackb4, stackb8);
}

/* per-type challenge creator (vtable 0x8109B200): build in place with the
 * type mask literal, then stamp the type vtable and the +0x30..+0x44 fields
 * (0x81031560) */
static void *g_swAkeChallengeVtable[15];

/* the per-type mask literal Sony keeps at 0x81091B98 */
extern "C" unsigned long long g_swMaskMoveExtension;

extern "C" void *swAkeChallengeCreatorCopy1(
	void *self, unsigned char r1byte, uint32_t r2word, unsigned char r3byte,
	unsigned short stack88, unsigned char stack8c, unsigned char stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	uint32_t stackb8)
{
	swAkeChallengeCreateCopy(self, g_swMaskMoveExtension, stack88, stack9c,
				 stacka0, stacka4, stacka8, r1byte, r3byte,
				 stack8c, stack90, stack94, stack98, stackac,
				 stackb0);
	struct SwAkeMoveExtensionPacket *pkt =
		(struct SwAkeMoveExtensionPacket *)self;

	*(void **)self = g_swAkeChallengeVtable;
	pkt->m_statusByte = stackb4;
	pkt->m_version = stackb8 & 0x7FFFFFFFu;
	pkt->m_payload = r2word;
	pkt->m_raw = 0;
	pkt->m_rawLength = 0;
	pkt->m_body = 0;
	return self;
}

/* forwarder to creator 1 (0x810316DA) */
extern "C" void *swAkeChallengeCreatorForwardCopy1(
	void *self, unsigned char r1byte, uint32_t r2word, unsigned char r3byte,
	unsigned short stack88, unsigned char stack8c, unsigned char stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	uint32_t stackb8)
{
	return swAkeChallengeCreatorCopy1(self, r1byte, r2word, r3byte, stack88,
					  stack8c, stack90, stack94, stack98,
					  stack9c, stacka0, stacka4, stacka8,
					  stackac, stackb0, stackb4, stackb8);
}

/* per-type challenge creator 2 (vtable 0x8109B29C, mask 0x4000): the payload
 * length comes from the r2 half-word (0x81031DEC) */
static void *g_swAkeChallengeVtable2[15];

extern "C" unsigned long long g_swMaskMvFinalize;

extern "C" void *swAkeChallengeCreatorCopy2(
	void *self, unsigned char r1byte, unsigned short r2half,
	unsigned char r3byte, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0)
{
	swAkeChallengeCreateCopy(self, g_swMaskMvFinalize, r2half,
				 stack94, stack98, stack9c, stacka0, stacka8,
				 r1byte, r3byte, stack88, stack8c, stack90,
				 stackac, stackb0);
	struct SwAkeMoveFinalizePacket *pkt =
		(struct SwAkeMoveFinalizePacket *)self;

	*(void **)self = g_swAkeChallengeVtable2;
	pkt->m_flags = 0;
	pkt->m_payload = 0;
	return self;
}

/* the 15-argument forwarder to creator 2 (0x81031F4C) */
extern "C" void *swAkeChallengeCreatorForwardCopy2(
	void *self, unsigned char r1byte, unsigned short r2half,
	unsigned char r3byte, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0)
{
	return swAkeChallengeCreatorCopy2(
		self, r1byte, r2half, r3byte, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0);
}

/* per-type challenge creator 3 (vtable 0x8109B338, mask 0x1): the payload
 * length is the base length plus the +0x24 word plus the header size, and
 * one byte packs a two-bit field (0x81032434) */
static void *g_swAkeChallengeVtable3[15];

extern "C" unsigned long long g_swMaskChallengeCmd;
extern "C" const uint32_t g_swChallengeBaseLen;

extern "C" void *swAkeChallengeCreatorCopy3(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char stack88, uint32_t stack8c,
	uint32_t stack90, uint32_t stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0,
	unsigned char stackb4, unsigned char stackb8)
{
	unsigned short payloadLen =
		(unsigned short)(g_swChallengeBaseLen + stack94 + 0x10);

	swAkeChallengeCreateCopy(
		self, g_swMaskChallengeCmd, payloadLen, stackac, r1byte, r2byte,
		(unsigned char)(((stackb0 << 1) & 0xFE) | (r3byte & 1)),
		stack88, stack98, stack9c, stacka0, stacka4, stacka8, stackb4,
		stackb8);
	struct SwAkeGroup05Packet *pkt =
		(struct SwAkeGroup05Packet *)self;

	*(void **)self = g_swAkeChallengeVtable3;
	pkt->m_head = (const uint8_t *)(uintptr_t)stack8c;
	pkt->m_bodySource = (const uint8_t *)(uintptr_t)stack90;
	pkt->m_bodySourceLength = stack94;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	pkt->m_bodyLength = 0;
	return self;
}

/* the forwarder to creator 3 (0x810325DA) */
extern "C" void *swAkeChallengeCreatorForwardCopy3(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char stack88, uint32_t stack8c,
	uint32_t stack90, uint32_t stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0,
	unsigned char stackb4, unsigned char stackb8)
{
	return swAkeChallengeCreatorCopy3(
		self, r1byte, r2byte, r3byte, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0,
		stackb4, stackb8);
}

/* per-type challenge creator 4 (vtable 0x8109B3D4, mask 0x1000): the payload
 * length is the u16 at stack 0x8C and the r1..r3 words land at +0x30..+0x38
 * (0x81032E30) */
static void *g_swAkeChallengeVtable4[15];

extern "C" unsigned long long g_swMaskRttSetup;

extern "C" void *swAkeChallengeCreatorCopy4(
	void *self, uint32_t r1word, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned short stack8c, unsigned char stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8)
{
	swAkeChallengeCreateCopy(self, g_swMaskRttSetup, stack8c, stacka0,
				 stacka4, stacka8, stackac, stackb0, stack88,
				 stack90, stack94, stack98, stack9c, stackb4,
				 stackb8);
	struct SwAkeGroup05Packet *pkt =
		(struct SwAkeGroup05Packet *)self;

	*(void **)self = g_swAkeChallengeVtable4;
	pkt->m_head = (const uint8_t *)(uintptr_t)r1word;
	pkt->m_bodySource = (const uint8_t *)(uintptr_t)r2word;
	pkt->m_bodySourceLength = r3word;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to creator 4 (0x81032F98) */
extern "C" void *swAkeChallengeCreatorForwardCopy4(
	void *self, uint32_t r1word, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned short stack8c, unsigned char stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8)
{
	return swAkeChallengeCreatorCopy4(
		self, r1word, r2word, r3word, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0,
		stackb4, stackb8);
}

/* per-type challenge creator 5 (vtable 0x8109B470, mask 0x20): the payload
 * length is the r2 half-word (0x81033670) */
static void *g_swAkeChallengeVtable6[15];

extern "C" unsigned long long g_swMaskMovePhase;

extern "C" void *swAkeChallengeCreatorCopy5(
	void *self, unsigned char r1byte, unsigned short r2half,
	unsigned char r3byte, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac)
{
	swAkeChallengeCreateCopy(self, g_swMaskMovePhase, r2half,
				 stack94, stack98, stack9c, stacka0, stacka4,
				 r1byte, r3byte, stack88, stack8c, stack90,
				 stacka8, stackac);
	struct SwAkeGroup05Packet *pkt =
		(struct SwAkeGroup05Packet *)self;

	*(void **)self = g_swAkeChallengeVtable6;
	pkt->m_head = NULL;
	pkt->m_bodySource = NULL;
	return self;
}

/* the forwarder to creator 5 (0x810337AC) */
extern "C" void *swAkeChallengeCreatorForwardCopy5(
	void *self, unsigned char r1byte, unsigned short r2half,
	unsigned char r3byte, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac)
{
	return swAkeChallengeCreatorCopy5(
		self, r1byte, r2half, r3byte, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac);
}

/* per-type challenge creator 6 (vtable 0x8109B5A8, mask 0x800000000): the
 * payload length is the u16 at stack 0x88, one byte packs a two-bit field
 * and r2 lands at +0x30 (0x810344F4) */
static void *g_swAkeChallengeVtable7[15];

extern "C" unsigned long long g_swMaskMoveB;

extern "C" void *swAkeChallengeCreatorCopy6(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0,
	unsigned char stackb4)
{
	swAkeChallengeCreateCopy(
		self, g_swMaskMoveB, stack88, stack9c, stacka0, stacka4,
		(unsigned char)(((stacka8 << 1) & 0xFE) | (r1byte & 1)),
		stackac, r3byte, stack8c, stack90, stack94, stack98, stackb0,
		stackb4);
	struct SwAkeFlags44Packet *pkt =
		(struct SwAkeFlags44Packet *)self;

	*(void **)self = g_swAkeChallengeVtable7;
	pkt->m_highBitFlag = r2byte;
	pkt->m_keyWord = 0;
	pkt->m_source = NULL;
	pkt->m_raw = NULL;
	return self;
}

/* the forwarder to creator 6 (0x81034672) */
extern "C" void *swAkeChallengeCreatorForwardCopy6(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0,
	unsigned char stackb4)
{
	return swAkeChallengeCreatorCopy6(
		self, r1byte, r2byte, r3byte, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0,
		stackb4);
}

/* per-type challenge creator 7 (vtable 0x8109B644, mask 0x400000000): the
 * payload length is the u16 at stack 0x90, the r1..r3 words land at
 * +0x30..+0x38 and the +0x3C byte comes from stack 0x88 (0x81034CE4) */
static void *g_swAkeChallengeVtable8[15];

extern "C" unsigned long long g_swMaskMoveC;

extern "C" void *swAkeChallengeCreatorCopy7(
	void *self, uint32_t r1word, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned char stack8c, unsigned short stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8, unsigned char stackbc, unsigned char stackc0)
{
	swAkeChallengeCreateCopy(self, g_swMaskMoveC, stack90, stacka4,
				 stacka8, stackac, stackb0, stackb4, stack8c,
				 stack94, stack98, stack9c, stacka0, stackb8,
				 stackbc);
	struct SwAkeMoveTriplePacket *pkt =
		(struct SwAkeMoveTriplePacket *)self;

	*(void **)self = g_swAkeChallengeVtable8;
	pkt->m_first = (const uint8_t *)(uintptr_t)r1word;
	pkt->m_second = (const uint8_t *)(uintptr_t)r2word;
	pkt->m_third = (const uint8_t *)(uintptr_t)r3word;
	pkt->m_flags = stack88;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to creator 7 (0x81034E62) */
extern "C" void *swAkeChallengeCreatorForwardCopy7(
	void *self, uint32_t r1word, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned char stack8c, unsigned short stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8, unsigned char stackbc, unsigned char stackc0)
{
	return swAkeChallengeCreatorCopy7(
		self, r1word, r2word, r3word, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0,
		stackb4, stackb8, stackbc, stackc0);
}

/* per-type challenge creator 8 (vtable 0x8109B6E0, mask 0x2000000000): the
 * payload length is the r3 half-word and r1 lands at +0x30 (0x810355A0) */
static void *g_swAkeChallengeVtable9[15];

extern "C" unsigned long long g_swMaskMoveD;

extern "C" void *swAkeChallengeCreatorCopy8(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned short r3half, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0)
{
	swAkeChallengeCreateCopy(self, g_swMaskMoveD, r3half, stack98,
				 stack9c, stacka0, stacka4, stacka8, r2byte,
				 stack88, stack8c, stack90, stack94, stackac,
				 stackb0);
	struct SwAkeFlags44Packet *pkt =
		(struct SwAkeFlags44Packet *)self;

	*(void **)self = g_swAkeChallengeVtable9;
	pkt->m_highBitFlag = r1byte;
	pkt->m_keyWord = 0;
	pkt->m_source = NULL;
	pkt->m_raw = NULL;
	return self;
}

/* the forwarder to creator 8 (0x810356FA) */
extern "C" void *swAkeChallengeCreatorForwardCopy8(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned short r3half, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0)
{
	return swAkeChallengeCreatorCopy8(
		self, r1byte, r2byte, r3half, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0);
}

/* per-type challenge creator 9 (vtable 0x8109B77C, mask 0x200000000): the
 * payload length is the u16 at stack 0x98 and three stack bytes plus one
 * word land at +0x30..+0x34 (0x81035D1C) */
static void *g_swAkeChallengeVtable10[15];

extern "C" unsigned long long g_swMaskMoveE;

extern "C" void *swAkeChallengeCreatorCopy9(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char stack88, unsigned char stack8c,
	uint32_t stack90, unsigned char stack94, unsigned short stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0,
	unsigned char stackb4, unsigned char stackb8, unsigned char stackbc)
{
	swAkeChallengeCreateCopy(self, g_swMaskMoveE, stack98, stackac, r1byte,
				 r2byte, stackb0, r3byte, stack94, stack9c,
				 stacka0, stacka4, stacka8, stackb4, stackb8);
	struct SwAkeByte12Packet *pkt =
		(struct SwAkeByte12Packet *)self;

	*(void **)self = g_swAkeChallengeVtable10;
	pkt->m_firstByte = stack88;
	pkt->m_nibbleHigh = stack8c;
	pkt->m_nibbleLow = stackbc;
	pkt->m_source = (const uint8_t *)(uintptr_t)stack90;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to creator 9 (0x81035EA8) */
extern "C" void *swAkeChallengeCreatorForwardCopy9(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char stack88, unsigned char stack8c,
	uint32_t stack90, unsigned char stack94, unsigned short stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac, unsigned char stackb0,
	unsigned char stackb4, unsigned char stackb8, unsigned char stackbc)
{
	return swAkeChallengeCreatorCopy9(
		self, r1byte, r2byte, r3byte, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0,
		stackb4, stackb8, stackbc);
}

/* per-type challenge creator 10 (vtable 0x8109B818, mask 0x1000000000):
 * payload length is the u16 at stack 0x8C, r1 lands at +0x30 and the r2/r3
 * words at +0x34/+0x38 (0x810365C4) */
static void *g_swAkeChallengeVtable11[15];

extern "C" unsigned long long g_swMaskMoveF;

extern "C" void *swAkeChallengeCreatorCopy10(
	void *self, unsigned char r1byte, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned short stack8c, unsigned char stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8)
{
	swAkeChallengeCreateCopy(self, g_swMaskMoveF, stack8c, stacka0,
				 stacka4, stacka8, stackac, stackb0, stack88,
				 stack90, stack94, stack98, stack9c, stackb4,
				 stackb8);
	struct SwAkeByte12Packet *pkt =
		(struct SwAkeByte12Packet *)self;

	*(void **)self = g_swAkeChallengeVtable11;
	pkt->m_firstByte = r1byte;
	pkt->m_source = (const uint8_t *)(uintptr_t)r2word;
	pkt->m_raw = (const uint8_t *)(uintptr_t)r3word;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	pkt->m_bodyCapacity = 0;
	return self;
}

/* the forwarder to creator 10 (0x81036736) */
extern "C" void *swAkeChallengeCreatorForwardCopy10(
	void *self, unsigned char r1byte, uint32_t r2word, uint32_t r3word,
	unsigned char stack88, unsigned short stack8c, unsigned char stack90,
	unsigned char stack94, unsigned char stack98, unsigned char stack9c,
	unsigned char stacka0, unsigned char stacka4, unsigned char stacka8,
	unsigned char stackac, unsigned char stackb0, unsigned char stackb4,
	unsigned char stackb8)
{
	return swAkeChallengeCreatorCopy10(
		self, r1byte, r2word, r3word, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac, stackb0,
		stackb4, stackb8);
}

/* per-type challenge creator 11 (vtable 0x8109B8B4, mask 0x100000000): the
 * payload length is the r3 half-word (0x81036E18) */
static void *g_swAkeChallengeVtable12[15];

extern "C" unsigned long long g_swMaskMoveA;

extern "C" void *swAkeChallengeCreatorCopy11(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned short r3half, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac)
{
	swAkeChallengeCreateCopy(self, g_swMaskMoveA, r3half, stack98,
				 stack9c, stacka0, stacka4, r1byte, r2byte,
				 stack88, stack8c, stack90, stack94, stacka8,
				 stackac);
	struct SwAkeMoveFinalizePacket *pkt =
		(struct SwAkeMoveFinalizePacket *)self;

	*(void **)self = g_swAkeChallengeVtable12;
	pkt->m_flags = 0;
	pkt->m_payload = 0;
	return self;
}

/* the forwarder to creator 11 (0x81036F54) */
extern "C" void *swAkeChallengeCreatorForwardCopy11(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned short r3half, unsigned char stack88, unsigned char stack8c,
	unsigned char stack90, unsigned char stack94, unsigned char stack98,
	unsigned char stack9c, unsigned char stacka0, unsigned char stacka4,
	unsigned char stacka8, unsigned char stackac)
{
	return swAkeChallengeCreatorCopy11(
		self, r1byte, r2byte, r3half, stack88, stack8c, stack90, stack94,
		stack98, stack9c, stacka0, stacka4, stacka8, stackac);
}

/* per-type challenge creator 12: the AKE Response packet (vtable 0x8109B950,
 * mask 0x2).  The body is 40-byte public key + SRM version + generation
 * nibble + 40-byte signature (0x810373D8) */
static void *g_swAkeChallengeVtable13[15];

extern "C" unsigned long long g_swMaskResponseCmd;

extern "C" void *swAkeChallengeCreatorCopy12(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char exchKey,
	const unsigned char *publicKey, unsigned short srmVersion,
	unsigned char srmGeneration, const unsigned char *signature,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char reservedNibble)
{
	swAkeChallengeCreateCopy(self, g_swMaskResponseCmd, payloadLen,
				 frameType, r1byte, r2byte,
				 (unsigned char)(((((unsigned int)labelHigh << 1) &
						  0xFEu) |
						 (r3byte & 1u)) &
						0xFFu),
				 exchKey, akeInfoLen, exchKeyType, subfnParam,
				 akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkeResponsePacket *pkt = (struct SwAkeResponsePacket *)self;

	*(void **)self = g_swAkeChallengeVtable13;
	pkt->m_publicKey = publicKey;
	pkt->m_srmVersion = srmVersion;
	pkt->m_reservedNibble = reservedNibble;
	pkt->m_srmGeneration = srmGeneration;
	pkt->m_signature = signature;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to creator 12 (0x81037598) */
extern "C" void *swAkeChallengeCreatorForwardCopy12(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char exchKey,
	const unsigned char *publicKey, unsigned short srmVersion,
	unsigned char srmGeneration, const unsigned char *signature,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char reservedNibble)
{
	return swAkeChallengeCreatorCopy12(
		self, r1byte, r2byte, r3byte, exchKey, publicKey, srmVersion,
		srmGeneration, signature, akeInfoLen, payloadLen, exchKeyType,
		subfnParam, akeProcedure, statusCode, frameType, labelHigh,
		versionHi, versionLo, reservedNibble);
}

/* the 0x81037800 group is the AKE Response packet: D1 clears the key and
 * signature pointers plus the received-frame pointer, frees the 83-byte
 * body and chains to the variant D2 */
extern "C" void *swAkePacketDestroy14(void *self)
{
	struct SwAkeResponsePacket *pkt = (struct SwAkeResponsePacket *)self;

	*(void **)self = g_swAkeChallengeVtable13;
	pkt->m_publicKey = NULL;
	pkt->m_signature = NULL;
	pkt->m_raw = NULL;
	delete[] pkt->m_body;
	_ZN18SwAkePacketVariantD2Ev(self);
	return self;
}

extern "C" void swAkePacketDelete14(void *self)
{
	swAkePacketDestroy14(self);
	operator delete(self);
}

extern "C" void *swAkePacketDestroyForward14(void *self)
{
	return swAkePacketDestroy14(self);
}

/* per-type challenge creator 13: the AKE Move Init packet (vtable 0x8109B9EC,
 * mask 0x2000).  The body is 40-byte public key + SRM version + generation
 * byte + 32-bit move flags + 5-byte device ID + 40-byte signature
 * (0x81037DD8) */
static void *g_swAkeChallengeVtable14[15];

extern "C" unsigned long long g_swMaskMvInit;

extern "C" void *swAkeChallengeCreatorCopy13(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *publicKey,
	unsigned short srmVersion, unsigned char srmGeneration,
	unsigned char moveFlag, const unsigned char *deviceId,
	const unsigned char *signature, unsigned char akeInfoLen,
	unsigned short payloadLen, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionLo, unsigned char labelHigh,
	unsigned char labelLow, unsigned char versionHi,
	unsigned char reservedNibble, unsigned int moveFlags)
{
	swAkeChallengeCreateCopy(self, g_swMaskMvInit, payloadLen,
				 frameType, r1byte, r2byte,
				 (unsigned char)(((((unsigned int)labelHigh << 1) &
						  0xFEu) |
						 (labelLow & 1u)) &
						0xFFu),
				 r3byte, akeInfoLen, exchKeyType, subfnParam,
				 akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkeMoveInitPacket *pkt =
		(struct SwAkeMoveInitPacket *)self;

	*(void **)self = g_swAkeChallengeVtable14;
	pkt->m_publicKey = publicKey;
	pkt->m_srmVersion = srmVersion;
	pkt->m_reservedNibble = reservedNibble;
	pkt->m_srmGeneration = srmGeneration;
	pkt->m_moveFlags = ((moveFlags << 1) & 0xFFFFFFFEu) | (moveFlag & 1u);
	pkt->m_deviceId = deviceId;
	pkt->m_signature = signature;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to creator 13 (0x81037FD4) */
extern "C" void *swAkeChallengeCreatorForwardCopy13(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *publicKey,
	unsigned short srmVersion, unsigned char srmGeneration,
	unsigned char moveFlag, const unsigned char *deviceId,
	const unsigned char *signature, unsigned char akeInfoLen,
	unsigned short payloadLen, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionLo, unsigned char labelHigh,
	unsigned char labelLow, unsigned char versionHi,
	unsigned char reservedNibble, unsigned int moveFlags)
{
	return swAkeChallengeCreatorCopy13(
		self, r1byte, r2byte, r3byte, publicKey, srmVersion,
		srmGeneration, moveFlag, deviceId, signature, akeInfoLen,
		payloadLen, exchKeyType, subfnParam, akeProcedure, statusCode,
		frameType, versionLo, labelHigh, labelLow, versionHi,
		reservedNibble, moveFlags);
}

/* the 0x81038290 group is the AKE Move Init packet: D1 clears the key,
 * signature, device-ID and received-frame pointers, frees the 92-byte body
 * and chains to the variant D2 */
extern "C" void *swAkePacketDestroy15(void *self)
{
	struct SwAkeMoveInitPacket *pkt = (struct SwAkeMoveInitPacket *)self;

	*(void **)self = g_swAkeChallengeVtable14;
	pkt->m_publicKey = NULL;
	pkt->m_signature = NULL;
	pkt->m_deviceId = NULL;
	pkt->m_raw = NULL;
	delete[] pkt->m_body;
	_ZN18SwAkePacketVariantD2Ev(self);
	return self;
}

extern "C" void swAkePacketDelete15(void *self)
{
	swAkePacketDestroy15(self);
	operator delete(self);
}

extern "C" void *swAkePacketDestroyForward15(void *self)
{
	return swAkePacketDestroy15(self);
}

/* per-type challenge creator 14: the AKE RTT Ready packet (vtable
 * 0x8109BA88, mask 0x80).  The payload pointer and size are left empty
 * (0x81038910) */
static void *g_swAkeChallengeVtable15[15];

extern "C" unsigned long long g_swMaskRttReady;

extern "C" void *swAkeChallengeCreatorCopy14(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char exchKey,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	swAkeChallengeCreateCopy(self, g_swMaskRttReady, payloadLen,
				 frameType, r1byte, r2byte,
				 (unsigned char)(((((unsigned int)labelHigh << 1) &
						  0xFEu) |
						 (r3byte & 1u)) &
						0xFFu),
				 exchKey, akeInfoLen, exchKeyType, subfnParam,
				 akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeChallengeVtable15;
	pkt->clearPayload();
	return self;
}

/* the forwarder to creator 14 (0x81038A70) */
extern "C" void *swAkeChallengeCreatorForwardCopy14(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char exchKey,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	return swAkeChallengeCreatorCopy14(
		self, r1byte, r2byte, r3byte, exchKey, akeInfoLen, payloadLen,
		exchKeyType, subfnParam, akeProcedure, statusCode, frameType,
		labelHigh, versionHi, versionLo);
}

/* per-type challenge creator 15: the AKE RTT Setup packet (vtable
 * 0x8109BB24, mask 0x100).  The 2-byte body carries the RTT value
 * (0x81038F64) */
static void *g_swAkeChallengeVtable16[15];

extern "C" unsigned long long g_swMaskRttSetupCmd;

extern "C" void *swAkeChallengeCreatorCopy15(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short rttValue,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char akeLabel,
	unsigned char versionHi, unsigned char versionLo)
{
	swAkeChallengeCreateCopy(self, g_swMaskRttSetupCmd, payloadLen,
				 frameType, r1byte, r2byte, akeLabel, r3byte,
				 akeInfoLen, exchKeyType, subfnParam,
				 akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkeRttSetupPacket *pkt = (struct SwAkeRttSetupPacket *)self;

	*(void **)self = g_swAkeChallengeVtable16;
	pkt->m_rttValue = rttValue;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to creator 15 (0x810390BC) */
extern "C" void *swAkeChallengeCreatorForwardCopy15(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short rttValue,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char akeLabel,
	unsigned char versionHi, unsigned char versionLo)
{
	return swAkeChallengeCreatorCopy15(
		self, r1byte, r2byte, r3byte, rttValue, akeInfoLen, payloadLen,
		exchKeyType, subfnParam, akeProcedure, statusCode, frameType,
		akeLabel, versionHi, versionLo);
}

/* per-type challenge creator 16: the AKE RTT Test packet (vtable
 * 0x8109BBC0, mask 0x200).  The 10-byte body is copied from the caller's
 * RTT data (0x81039720) */
static void *g_swAkeChallengeVtable17[15];

extern "C" unsigned long long g_swMaskRttTest;

extern "C" void *swAkeChallengeCreatorCopy16(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *rttData,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char akeLabel,
	unsigned char versionHi, unsigned char versionLo)
{
	swAkeChallengeCreateCopy(self, g_swMaskRttTest, payloadLen,
				 frameType, r1byte, r2byte, akeLabel, r3byte,
				 akeInfoLen, exchKeyType, subfnParam,
				 akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;

	*(void **)self = g_swAkeChallengeVtable17;
	pkt->m_rttData = rttData;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to creator 16 (0x81039870) */
extern "C" void *swAkeChallengeCreatorForwardCopy16(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *rttData,
	unsigned char akeInfoLen, unsigned short payloadLen,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned char akeProcedure, unsigned char statusCode,
	unsigned char frameType, unsigned char akeLabel,
	unsigned char versionHi, unsigned char versionLo)
{
	return swAkeChallengeCreatorCopy16(
		self, r1byte, r2byte, r3byte, rttData, akeInfoLen, payloadLen,
		exchKeyType, subfnParam, akeProcedure, statusCode, frameType,
		akeLabel, versionHi, versionLo);
}

/* per-type challenge creator 17: the AKE RTT Verify packet (vtable
 * 0x8109BC5C, mask 0x400).  The payload pointer and size are left empty
 * (0x81039F98) */
static void *g_swAkeChallengeVtable18[15];

extern "C" unsigned long long g_swMaskRttVerify;

extern "C" void *swAkeChallengeCreatorCopy17(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoLen,
	unsigned short payloadLen, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char akeLabel, unsigned char versionHi,
	unsigned char versionLo)
{
	swAkeChallengeCreateCopy(self, g_swMaskRttVerify, payloadLen,
				 frameType, r1byte, r2byte, akeLabel, r3byte,
				 akeInfoLen, exchKeyType, subfnParam,
				 akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeChallengeVtable18;
	pkt->clearPayload();
	return self;
}

/* the forwarder to creator 17 (0x8103A0D4) */
extern "C" void *swAkeChallengeCreatorForwardCopy17(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoLen,
	unsigned short payloadLen, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char akeLabel, unsigned char versionHi,
	unsigned char versionLo)
{
	return swAkeChallengeCreatorCopy17(
		self, r1byte, r2byte, r3byte, akeInfoLen, payloadLen,
		exchKeyType, subfnParam, akeProcedure, statusCode, frameType,
		akeLabel, versionHi, versionLo);
}

/* session-side RTT Test acceptance gate: version and status checks, then the
 * packet's subfunction must match the tracker, the label must be 8 and the
 * exchange-key byte must be 0 (0x8103A392) */
extern "C" int swAkeSessionCheckGateCopy17(void *self, int value,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 8) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if (ok != 0) {
		*outAccepted = 1;
		*outResult = 0;
	} else if (g_swByteEd42 != 0) {
		*outAccepted = 0;
	} else {
		*outAccepted = 1;
		*outResult = 0;
	}
	return 0;
}

/* RTT Verify packet dump: the packet carries no AKE info block (0x8103A50E) */
extern "C" void swAkeRttVerifyDumpCopy(SwString *out, const void *packet,
				       unsigned char mode)
{
	_ZN8SwStringC1Ev(out);
	_ZN8SwString14assignCStrCopyEPS_PKc(
		out, "(( pkt )) RTT_VERIFY cmd data is below !!\n");
	if (mode != 0) {
		_ZN8SwString14assignCStrCopyEPS_PKc(
			out, swAkeStringTempCStr(swAkeStringResultCopy01(
				     packet, mode)));
	}
	_ZN8SwString14assignCStrCopyEPS_PKc(
		out, "(( pkt )) No AKE info as RTT_VERIFY cmd ...\n");
}

/* per-type challenge creator 18: the AKE SRM packet (vtable 0x8109BCF8,
 * mask 0x8).  The payload length is the base length plus the caller's SRM
 * body length; the body source/length live at +0x30/+0x34 (0x8103A5DC) */
static void *g_swAkeChallengeVtable19[15];

extern "C" unsigned long long g_swMaskSrm;

extern "C" void *swAkeChallengeCreatorCopy18(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *source, uint32_t length,
	unsigned char akeInfoLen, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char subfunction, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	swAkeChallengeCreateCopy(self, g_swMaskSrm,
				 (unsigned short)(g_swChallengeBaseLen + length),
				 frameType, r1byte, subfunction,
				 (unsigned char)(((((unsigned int)labelHigh << 1) &
						  0xFEu) |
						 (r2byte & 1u)) &
						0xFFu),
				 r3byte, akeInfoLen, exchKeyType, subfnParam,
				 akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkeSrmPacket *pkt = (struct SwAkeSrmPacket *)self;

	*(void **)self = g_swAkeChallengeVtable19;
	pkt->m_source = source;
	pkt->m_length = length;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	pkt->m_bodyLength = 0;
	return self;
}

/* the forwarder to creator 18 (0x8103A772) */
extern "C" void *swAkeChallengeCreatorForwardCopy18(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *source, uint32_t length,
	unsigned char akeInfoLen, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char subfunction, unsigned char labelHigh,
	unsigned char versionHi, unsigned char versionLo)
{
	return swAkeChallengeCreatorCopy18(
		self, r1byte, r2byte, r3byte, source, length, akeInfoLen,
		exchKeyType, subfnParam, akeProcedure, statusCode, frameType,
		subfunction, labelHigh, versionHi, versionLo);
}

/* the 0x8103A956 group is the AKE SRM packet: D1 clears the body source
 * and received-frame pointers, frees the variable-length body and chains
 * to the variant D2 */
extern "C" void *swAkePacketDestroy20(void *self)
{
	struct SwAkeSrmPacket *pkt = (struct SwAkeSrmPacket *)self;

	*(void **)self = g_swAkeChallengeVtable19;
	pkt->m_source = NULL;
	pkt->m_raw = NULL;
	delete[] pkt->m_body;
	_ZN18SwAkePacketVariantD2Ev(self);
	return self;
}

extern "C" void swAkePacketDelete20(void *self)
{
	swAkePacketDestroy20(self);
	operator delete(self);
}

extern "C" void *swAkePacketDestroyForward20(void *self)
{
	return swAkePacketDestroy20(self);
}

/* session-side SRM acceptance gate: version and status checks, then the
 * subfunction must be 4, the label 0, the exchange-key byte's upper bits 0
 * and its low bit must match the procedure label; finally the AKE info flag
 * must match the tracker (0x8103ABE2) */
extern "C" int swAkeSessionCheckGateCopy18(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char ok = 1;

	if (pkt->rawSubfunction() != 4) {
		*outResult = 1;
		ok = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		ok = 0;
	}
	if ((((int8_t)pkt->rawExchangeKey()) >> 1) & 0x7F) {
		*outResult = 1;
		ok = 0;
	}
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) != 0) {
			*outResult = 1;
			ok = 0;
		}
	} else if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = 0;
	}
	unsigned char subfnOk = 1;

	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
		*outResult = 2;
		subfnOk = 0;
	}
	if (subfnOk != 0) {
		if (ok != 0) {
			*outAccepted = 1;
			*outResult = 0;
		} else if (g_swByteEd42 != 0) {
			*outAccepted = 0;
		} else {
			*outAccepted = 1;
			*outResult = 0;
		}
	} else {
		*outAccepted = 0;
	}
	return 0;
}

/* generic SwAkePacketVariant2 construction: the caller supplies the type
 * mask (r2:r3) and the 13 header bytes; the base ctor receives them in its
 * own order, then the variant2 vtable is stamped (0x8103AE54) */
extern "C" void *_ZTV19SwAkePacketVariant2[];

extern "C" void *swAkePacketVariant2Construct(
	void *self, unsigned long long typeMask, unsigned short payloadLen,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, typeMask, payloadLen,
					  frameType, ctype, subfunction,
					  akeLabel, exchKey, akeInfoFlag,
					  exchKeyType, subfnParam,
					  akeProcedure, statusCode,
					  versionHi, versionLo);
	*(void **)self = &_ZTV19SwAkePacketVariant2[2];
	return self;
}

/* the forwarder to the generic variant2 constructor (0x8103AF88) */
extern "C" void *swAkePacketVariant2ConstructForward(
	void *self, unsigned long long typeMask, unsigned short payloadLen,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkePacketVariant2Construct(
		self, typeMask, payloadLen, ctype, subfunction, akeLabel,
		exchKey, akeInfoFlag, akeProcedure, statusCode, frameType,
		versionHi, versionLo, exchKeyType, subfnParam);
}

/* per-type response constructor: the BG SRM response packet (vtable
 * 0x8109BEB4, mask 0x20000000).  The generic variant2 ctor receives the
 * header bytes, then the payload pointer/size are cleared (0x8103B654) */
static void *g_swAkeBgSrmRspVtable[34];

extern "C" unsigned long long g_swMaskBgSrmRsp;

extern "C" void *swAkeBgSrmRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskBgSrmRsp,
					    payloadLen, ctype, subfunction,
					    akeLabel, r1byte, r2byte, r3byte,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeBgSrmRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the BG SRM response constructor (0x8103B790) */
extern "C" void *swAkeBgSrmRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeBgSrmRspConstruct(
		self, r1byte, r2byte, r3byte, payloadLen, statusCode,
		frameType, versionHi, versionLo, ctype, subfunction,
		akeLabel, exchKeyType, subfnParam);
}

/* per-type response constructor: the content-key request response packet
 * (vtable 0x8109BF44, mask 0x100000).  Header bytes go through the generic
 * variant2 ctor, then the payload pointer/size are cleared (0x8103BAD8) */
static void *g_swAkeContentKeyReqRspVtable[34];

extern "C" unsigned long long g_swMaskContentKeyReqRsp;

extern "C" void *swAkeContentKeyReqRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskContentKeyReqRsp,
					    payloadLen, ctype, r1byte, r2byte,
					    r3byte, akeInfoFlag, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeContentKeyReqRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the content-key request response constructor (0x8103BC14) */
extern "C" void *swAkeContentKeyReqRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeContentKeyReqRspConstruct(
		self, r1byte, r2byte, r3byte, akeInfoFlag, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKeyType, subfnParam);
}

/* per-type response constructor: the move-extension response packet (vtable
 * 0x8109BFD4, mask 0x80000000).  The generic variant2 ctor receives the
 * header bytes, then the 32-bit move flags and the body pointers are set
 * (0x8103C060) */
static void *g_swAkeMoveExtensionRspVtable[34];

extern "C" unsigned long long g_swMaskMoveExtensionRsp;

extern "C" void *swAkeMoveExtensionRspConstruct(
	void *self, unsigned char r1byte, unsigned short r2half,
	unsigned char r3byte, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKeyHigh,
	unsigned char exchKeyLow, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned int valueHigh, unsigned char valueLow)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskMoveExtensionRsp, r2half, ctype, subfunction,
		akeLabel,
		(unsigned char)(((((unsigned int)exchKeyHigh << 1) &
				  0xFEu) |
				 (exchKeyLow & 1u)) &
				0xFFu),
		akeInfoFlag, r1byte, r3byte, frameType, versionHi, versionLo,
		exchKeyType, subfnParam);
	struct SwAkeMoveExtensionRspPacket *pkt =
		(struct SwAkeMoveExtensionRspPacket *)self;

	*(void **)self = g_swAkeMoveExtensionRspVtable;
	pkt->m_moveFlags = ((valueHigh << 1) & 0xFFFFFFFEu) |
			   (valueLow & 1u);
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the move-extension response constructor (0x8103C1F8) */
extern "C" void *swAkeMoveExtensionRspConstructForward(
	void *self, unsigned char r1byte, unsigned short r2half,
	unsigned char r3byte, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKeyHigh,
	unsigned char exchKeyLow, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam,
	unsigned int valueHigh, unsigned char valueLow)
{
	return swAkeMoveExtensionRspConstruct(
		self, r1byte, r2half, r3byte, frameType, versionHi,
		versionLo, ctype, subfunction, akeLabel, exchKeyHigh,
		exchKeyLow, akeInfoFlag, exchKeyType, subfnParam, valueHigh,
		valueLow);
}

/* session-side move-extension response gate: version and status checks, then
 * subfunction 0, label 0, exchange-key upper bits 0 and low bit 1, AKE info
 * flag 0 (0x8103C632) */
extern "C" int swAkeStatusGateZeroCopy(const void *self);
extern "C" int swAkeSessionCheckGateCopy19(void *self, int value, int label,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = true;

	if (pkt->rawSubfunction() != 0)
		ok = false;
	if (pkt->rawAkeLabel() != 0)
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F) {
		*outResult = 1;
		ok = false;
	}
	if ((pkt->rawExchangeKey() & 1) == 0) {
		*outResult = 1;
		ok = false;
	}
	if (pkt->rawAkeInfoFlag() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type response constructor: the challenge response packet (vtable
 * 0x8109C064, mask 0x10000).  Header bytes go through the generic variant2
 * ctor, then the payload pointer/size are cleared (0x8103C7D0) */
static void *g_swAkeChallengeRspVtable[34];

extern "C" unsigned long long g_swMaskChallengeRsp;

extern "C" void *swAkeChallengeRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskChallengeRsp,
					    payloadLen, ctype, r1byte, r2byte,
					    r3byte, akeInfoFlag, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeChallengeRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the challenge response constructor (0x8103C90C) */
extern "C" void *swAkeChallengeRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeChallengeRspConstruct(
		self, r1byte, r2byte, r3byte, akeInfoFlag, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKeyType, subfnParam);
}

/* session-side move-extension command gate: version and status checks, then
 * tracker subfunction vs packet, tracker procedure vs label, exchange-key
 * upper bits 0 and low bit vs procedure label, tracker byte vs AKE info flag
 * (0x8103CBCA) */
extern "C" int swAkeSessionCheckGateCopy20(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
	    pkt->rawAkeLabel())
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F)
		ok = false;
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) == 0)
			ok = false;
	} else if ((pkt->rawExchangeKey() & 1) != 0) {
		ok = false;
	}
	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag())
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* session-side simple command gate: version and status checks, then
 * subfunction 0, label 0 and exchange-key 0 (0x8103D33A) */
extern "C" int swAkeSessionCheckGateCopy21(void *self, int value, int label,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = true;

	if (pkt->rawSubfunction() != 0)
		ok = false;
	if (pkt->rawAkeLabel() != 0)
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type response constructor: the reject response packet (vtable
 * 0x8109C0F4, mask 0x40000000).  The body is three caller buffers (8+8+10
 * bytes); header bytes go through the generic variant2 ctor (0x8103CD58) */
static void *g_swAkeRejectRspVtable[34];

extern "C" unsigned long long g_swMaskRejectRsp;

extern "C" void *swAkeRejectRspConstruct(
	void *self, const unsigned char *first, const unsigned char *second,
	const unsigned char *third, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskRejectRsp,
					    payloadLen, ctype, subfunction,
					    akeLabel, exchKey, akeInfoFlag,
					    akeProcedure, statusCode, frameType,
					    versionHi, versionLo, exchKeyType,
					    subfnParam);
	struct SwAkeRejectRspPacket *pkt =
		(struct SwAkeRejectRspPacket *)self;

	*(void **)self = g_swAkeRejectRspVtable;
	pkt->m_first = first;
	pkt->m_second = second;
	pkt->m_third = third;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the reject response constructor (0x8103CEC0) */
extern "C" void *swAkeRejectRspConstructForward(
	void *self, const unsigned char *first, const unsigned char *second,
	const unsigned char *third, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkeRejectRspConstruct(
		self, first, second, third, akeProcedure, payloadLen,
		statusCode, frameType, versionHi, versionLo, ctype,
		subfunction, akeLabel, exchKey, akeInfoFlag, exchKeyType,
		subfnParam);
}

/* per-type response constructor: the RTT-ready response packet (vtable
 * 0x8109C184, mask 0x200000).  Six body bytes are stored separately, then
 * the 8-byte source tail; header bytes go through the generic variant2 ctor
 * (0x8103D490) */
static void *g_swAkeRttReadyRspVtable[34];

extern "C" unsigned long long g_swMaskRttReadyRsp;

extern "C" void *swAkeRttReadyRspConstruct(
	void *self, unsigned char bodyFirst, unsigned char nibbleHigh,
	unsigned char bitLow, const unsigned char *source,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char nibbleLow,
	unsigned char bodySecond, unsigned char bitsHigh)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskRttReadyRsp, payloadLen, ctype, subfunction,
		akeLabel, exchKey, akeInfoFlag, akeProcedure, statusCode,
		frameType, versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkeRttReadyRspPacket *pkt =
		(struct SwAkeRttReadyRspPacket *)self;

	*(void **)self = g_swAkeRttReadyRspVtable;
	pkt->m_bodyFirst = bodyFirst;
	pkt->m_nibbleHigh = nibbleHigh;
	pkt->m_nibbleLow = nibbleLow;
	pkt->m_bodySecond = bodySecond;
	pkt->m_bitsHigh = bitsHigh;
	pkt->m_bitLow = bitLow;
	pkt->m_source = source;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the RTT-ready response constructor (0x8103D664) */
extern "C" void *swAkeRttReadyRspConstructForward(
	void *self, unsigned char bodyFirst, unsigned char nibbleHigh,
	unsigned char bitLow, const unsigned char *source,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType,
	unsigned char subfnParam, unsigned char nibbleLow,
	unsigned char bodySecond, unsigned char bitsHigh)
{
	return swAkeRttReadyRspConstruct(
		self, bodyFirst, nibbleHigh, bitLow, source, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo, ctype,
		subfunction, akeLabel, exchKey, akeInfoFlag, exchKeyType,
		subfnParam, nibbleLow, bodySecond, bitsHigh);
}

/* session-side exchange-key response gate: version and status checks, then
 * subfunction, label, exchange-key and AKE info flag must all be 0
 * (0x8103DBAC) */
extern "C" int swAkeSessionCheckGateCopy22(void *self, int value, int label,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = true;

	if (pkt->rawSubfunction() != 0)
		ok = false;
	if (pkt->rawAkeLabel() != 0)
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (pkt->rawAkeInfoFlag() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type response constructor: the exchange-key response packet (vtable
 * 0x8109C214, mask 0x40000).  Header bytes go through the generic variant2
 * ctor, then the payload pointer/size are cleared (0x8103DD10) */
static void *g_swAkeExchangeKeyRspVtable[34];

extern "C" unsigned long long g_swMaskExchangeKeyRsp;

extern "C" void *swAkeExchangeKeyRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskExchangeKeyRsp,
					    payloadLen, ctype, r1byte, r2byte,
					    exchKey, r3byte, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeExchangeKeyRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the exchange-key response constructor (0x8103DE4C) */
extern "C" void *swAkeExchangeKeyRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeExchangeKeyRspConstruct(
		self, r1byte, r2byte, r3byte, akeProcedure, payloadLen,
		statusCode, frameType, versionHi, versionLo, ctype, exchKey,
		exchKeyType, subfnParam);
}

/* the response-ctype classifier at 0x81021922: the byte is one of the eight
 * response type codes (out-of-line copy the gates call) */
extern "C" int swAkeIsResponseTypeCopy(unsigned char value)
{
	return value == 1 || value == 2 || value == 4 || value == 8 ||
	       value == 16 || value == 32 || value == 64 || value == 128;
}

/* session-side gate: version and status checks, then tracker subfunction vs
 * packet, tracker procedure covering the packet label (and the label being a
 * response type), exchange-key 0 and tracker byte vs AKE info flag
 * (0x8103E10A) */
extern "C" int swAkeSessionCheckGateCopy23(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if ((_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) &
	     pkt->rawAkeLabel()) != pkt->rawAkeLabel() ||
	    !swAkeIsResponseTypeCopy(pkt->rawAkeLabel()))
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag())
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* session-side gate: version and status checks, then subfunction 0, label 0,
 * exchange-key upper bits 0 and low bit vs procedure label, AKE info flag 0
 * (0x8103E7A8) */
extern "C" int swAkeSessionCheckGateCopy24(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)tracker;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = true;

	if (pkt->rawSubfunction() != 0)
		ok = false;
	if (pkt->rawAkeLabel() != 0)
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F)
		ok = false;
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) == 0)
			ok = false;
	} else if ((pkt->rawExchangeKey() & 1) != 0) {
		ok = false;
	}
	if (pkt->rawAkeInfoFlag() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type constructor: the one-byte-body packet (vtable 0x8109C2A4, mask
 * 0x20000000000).  The byte value lands at +0x30 after the generic variant2
 * ctor (0x8103E274) */
static void *g_swAkeByteValueVtable[34];

extern "C" unsigned long long g_swMaskMoveExtensionB;

extern "C" void *swAkeByteValueConstruct(
	void *self, unsigned char r1byte, unsigned char value,
	unsigned char r3byte, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskMoveExtensionB, payloadLen, ctype, subfunction,
		akeLabel, r1byte, akeInfoFlag, r3byte, statusCode, frameType,
		versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkeByteValuePacket *pkt = (struct SwAkeByteValuePacket *)self;

	*(void **)self = g_swAkeByteValueVtable;
	pkt->m_value = value;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the one-byte-body constructor (0x8103E3CE) */
extern "C" void *swAkeByteValueConstructForward(
	void *self, unsigned char r1byte, unsigned char value,
	unsigned char r3byte, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkeByteValueConstruct(
		self, r1byte, value, r3byte, payloadLen, statusCode, frameType,
		versionHi, versionLo, ctype, subfunction, akeLabel,
		akeInfoFlag, exchKeyType, subfnParam);
}

/* per-type constructor: the three-part move packet (vtable 0x8109C334, mask
 * 0x10000000000).  The body is 8+8+10 bytes plus a trailing flag byte; header
 * bytes go through the generic variant2 ctor (0x8103E948) */
static void *g_swAkeMoveTripleVtable[34];

extern "C" unsigned long long g_swMaskMoveExtensionC;

extern "C" void *swAkeMoveTripleConstruct(
	void *self, const unsigned char *first, const unsigned char *second,
	const unsigned char *third, unsigned char flags,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskMoveExtensionC, payloadLen, ctype, subfunction,
		akeLabel, exchKey, akeInfoFlag, akeProcedure, statusCode,
		frameType, versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkeMoveTriplePacket *pkt =
		(struct SwAkeMoveTriplePacket *)self;

	*(void **)self = g_swAkeMoveTripleVtable;
	pkt->m_first = first;
	pkt->m_second = second;
	pkt->m_third = third;
	pkt->m_flags = flags;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the three-part move constructor (0x8103EAC6) */
extern "C" void *swAkeMoveTripleConstructForward(
	void *self, const unsigned char *first, const unsigned char *second,
	const unsigned char *third, unsigned char flags,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKey,
	unsigned char akeInfoFlag, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeMoveTripleConstruct(
		self, first, second, third, flags, akeProcedure, payloadLen,
		statusCode, frameType, versionHi, versionLo, ctype,
		subfunction, akeLabel, exchKey, akeInfoFlag, exchKeyType,
		subfnParam);
}

/* session-side gate: version and status checks, then subfunction, label,
 * exchange-key and AKE info flag must all be 0 (0x8103EF76) */
extern "C" int swAkeSessionCheckGateCopy25(void *self, int value, int label,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = true;

	if (pkt->rawSubfunction() != 0)
		ok = false;
	if (pkt->rawAkeLabel() != 0)
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (pkt->rawAkeInfoFlag() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type constructor: the one-byte-body command packet (vtable 0x8109C3C4,
 * mask 0x80000000000).  The byte value lands at +0x30, then the raw/body
 * pointers are cleared (0x8103F0DC) */
static void *g_swAkeByteCommandVtable[34];

extern "C" unsigned long long g_swMaskMoveExtensionD;

extern "C" void *swAkeByteCommandConstruct(
	void *self, unsigned char value, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskMoveExtensionD, payloadLen, ctype, subfunction,
		akeLabel, exchKey, akeInfoFlag, akeProcedure, statusCode,
		frameType, versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkeByteCommandPacket *pkt =
		(struct SwAkeByteCommandPacket *)self;

	*(void **)self = g_swAkeByteCommandVtable;
	pkt->m_value = value;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the one-byte-body command constructor (0x8103F236) */
extern "C" void *swAkeByteCommandConstructForward(
	void *self, unsigned char value, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkeByteCommandConstruct(
		self, value, akeProcedure, payloadLen, statusCode, frameType,
		versionHi, versionLo, ctype, subfunction, akeLabel, exchKey,
		akeInfoFlag, exchKeyType, subfnParam);
}

/* session-side gate: version and status checks, then subfunction, label,
 * exchange-key and AKE info flag must all be 0 (0x8103F620) */
extern "C" int swAkeSessionCheckGateCopy26(void *self, int value, int label,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)value;
	(void)label;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = true;

	if (pkt->rawSubfunction() != 0)
		ok = false;
	if (pkt->rawAkeLabel() != 0)
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (pkt->rawAkeInfoFlag() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type constructor: the move-extension packet (vtable 0x8109C454, mask
 * 0x8000000000).  Header bytes go through the generic variant2 ctor, then
 * the payload pointer/size are cleared (0x8103F7A8) */
static void *g_swAkeMoveExtensionVtable[34];

extern "C" unsigned long long g_swMaskMoveExtensionE;

extern "C" void *swAkeMoveExtensionConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskMoveExtensionE,
					    payloadLen, ctype, r1byte, r2byte,
					    exchKey, r3byte, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeMoveExtensionVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the move-extension constructor (0x8103F8E4) */
extern "C" void *swAkeMoveExtensionConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeMoveExtensionConstruct(
		self, r1byte, r2byte, r3byte, akeProcedure, payloadLen,
		statusCode, frameType, versionHi, versionLo, ctype, exchKey,
		exchKeyType, subfnParam);
}

/* session-side gate: same checks as 0x8103E10A (0x8103FBA2) */
extern "C" int swAkeSessionCheckGateCopy27(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if ((_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) &
	     pkt->rawAkeLabel()) != pkt->rawAkeLabel() ||
	    !swAkeIsResponseTypeCopy(pkt->rawAkeLabel()))
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag())
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type constructor: the byte + two-part body packet (vtable 0x8109C4E4,
 * mask 0x40000000000).  The body is 1+8+10 bytes; header bytes go through
 * the generic variant2 ctor (0x8103FD0C) */
static void *g_swAkeBytePairVtable[34];

extern "C" unsigned long long g_swMaskMoveExtensionF;

extern "C" void *swAkeBytePairConstruct(
	void *self, unsigned char value, const unsigned char *first,
	const unsigned char *second, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskMoveExtensionF, payloadLen, ctype, subfunction,
		akeLabel, exchKey, akeInfoFlag, akeProcedure, statusCode,
		frameType, versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkeBytePairPacket *pkt = (struct SwAkeBytePairPacket *)self;

	*(void **)self = g_swAkeBytePairVtable;
	pkt->m_value = value;
	pkt->m_first = first;
	pkt->m_second = second;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the byte + two-part body constructor (0x8103FE7E) */
extern "C" void *swAkeBytePairConstructForward(
	void *self, unsigned char value, const unsigned char *first,
	const unsigned char *second, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkeBytePairConstruct(
		self, value, first, second, akeProcedure, payloadLen,
		statusCode, frameType, versionHi, versionLo, ctype,
		subfunction, akeLabel, exchKey, akeInfoFlag, exchKeyType,
		subfnParam);
}

/* per-type constructor: the capability-exchange command packet (vtable
 * 0x8109C574, mask 0x4000000000).  Header bytes go through the generic
 * variant2 ctor, then the payload pointer/size are cleared (0x810404B4) */
static void *g_swAkeCapabilityExchVtable[34];

extern "C" unsigned long long g_swMaskCapabilityExch;

extern "C" void *swAkeCapabilityExchConstruct(
	void *self, unsigned char akeInfoFlag, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskCapabilityExch, payloadLen, ctype, subfunction,
		akeLabel, exchKey, akeInfoFlag, akeProcedure, statusCode,
		frameType, versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeCapabilityExchVtable;
	pkt->clearPayload();
	return self;
}


/* the (payload, size) capability-exchange wrapper: Sony calls the generic
 * variant2 forwarder with an all-zero header and then stores the payload
 * pointer/size (0x810406E8; group 35) */
extern "C" void *swAkePacketConstruct35(void *self, uint32_t payload,
					uint32_t size)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskCapabilityExch, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeCapabilityExchVtable;
	pkt->setPayloadView((uint8_t *)(uintptr_t)payload, size);
	return self;
}

/* the forwarder to the capability-exchange (payload, size) wrapper
 * (0x81040774) */
extern "C" void *swAkePacketConstructForward35(void *self,
					       uint32_t payload,
					       uint32_t size)
{
	return swAkePacketConstruct35(self, payload, size);
}

/* the forwarder to the capability-exchange constructor (0x810405F0) */
extern "C" void *swAkeCapabilityExchConstructForward(
	void *self, unsigned char akeInfoFlag, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char subfunction, unsigned char akeLabel,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeCapabilityExchConstruct(
		self, akeInfoFlag, akeProcedure, payloadLen, statusCode,
		frameType, versionHi, versionLo, ctype, subfunction,
		akeLabel, exchKey, exchKeyType, subfnParam);
}

/* control-frame build (vtable 0x8109C604 slot 3): serialize the source packet
 * into a 1035-byte scratch, strip the 4-byte frame header and keep the body
 * (0x81040B4C) */
extern "C" const uint32_t g_swAkeFrameHeaderSize;

extern "C" int swAkeControlFrameBuild(void *self)
{
	SwAkeControlFrame *frame = (SwAkeControlFrame *)self;
	struct SwAkePacketSourceTable *table;
	int err;

	if (frame->source() == NULL)
		return 1;
	if (frame->m_payloadArray != NULL) {
		delete[] (uint8_t *)frame->m_payloadArray;
		frame->m_payloadArray = NULL;
	}
	SwScopedArray<uint8_t> scratch(1035);

	table = ((struct SwAkePacketSource *)frame->source())->table;
	err = table->serializeHeaders(frame->source(), scratch.get(),
				      (uint32_t *)&frame->m_payloadLength);
	if (err == 0) {
		frame->m_payloadLength =
			(uint32_t)(uintptr_t)frame->m_payloadLength -
			g_swAkeFrameHeaderSize;
		frame->m_payloadArray = new (std::nothrow)
			unsigned char[frame->m_payloadLength];
		if (frame->m_payloadArray != NULL) {
			err = ((SwAkeFrameBase *)self)
				      ->SwAkeFrameBase::buildFrameHeader();
			if (err == 0)
				memcpy(frame->m_payloadArray,
				       scratch.get() + g_swAkeFrameHeaderSize,
				       frame->m_payloadLength);
		} else {
			err = 2;
		}
	}
	if (err != 0) {
		delete[] (uint8_t *)frame->m_payloadArray;
		frame->m_payloadArray = NULL;
		frame->m_payloadLength = 0;
	}
	return err;
}

/* control-frame parse (vtable 0x8109C604 slot 0): validate the 4-byte frame
 * header and copy the body after it (0x81040C66) */
extern "C" int swAkeControlFrameParse(void *self)
{
	SwAkeControlFrame *frame = (SwAkeControlFrame *)self;
	uint32_t rawLength = (uint32_t)(uintptr_t)frame->m_payloadSize;
	int err;

	if (frame->m_payload == NULL)
		return 5;
	if (rawLength < g_swAkeFrameHeaderSize)
		return 5;
	if (frame->m_payloadArray != NULL) {
		delete[] (uint8_t *)frame->m_payloadArray;
		frame->m_payloadArray = NULL;
	}
	frame->m_payloadLength = rawLength - g_swAkeFrameHeaderSize;
	frame->m_payloadArray = new (std::nothrow)
		unsigned char[frame->m_payloadLength];
	if (frame->m_payloadArray != NULL) {
		err = ((SwAkeFrameBase *)self)
			      ->SwAkeFrameBase::parseFrameHeader(
				      (const uint8_t *)frame->m_payload,
				      rawLength);
		if (err == 0)
			memcpy(frame->m_payloadArray,
			       (const uint8_t *)frame->m_payload +
				       g_swAkeFrameHeaderSize,
			       frame->m_payloadLength);
	} else {
		err = 2;
	}
	if (err != 0) {
		delete[] (uint8_t *)frame->m_payloadArray;
		frame->m_payloadArray = NULL;
		frame->m_payloadLength = 0;
	}
	return err;
}

/* per-type response constructor: the RTT setup response packet (vtable
 * 0x8109BE24, mask 0x400000).  Unlike the earlier creators this calls the
 * base SwAkePacket C2 directly with the fully ordered header bytes, then
 * stamps the type vtable and clears the payload pair (0x8103B140) */
static void *g_swAkeRttSetupRspVtable[34];

extern "C" unsigned long long g_swMaskRttSetupRsp;

extern "C" void *swAkeRttSetupRspConstruct(
	void *self, unsigned char subfunction, unsigned char akeLabel,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(
		self, g_swMaskRttSetupRsp, payloadLen, frameType, ctype,
		subfunction, akeLabel, exchKey, akeInfoFlag, exchKeyType,
		subfnParam, akeProcedure, statusCode, versionHi, versionLo);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeRttSetupRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the RTT setup response constructor (0x8103B27C) */
extern "C" void *swAkeRttSetupRspConstructForward(
	void *self, unsigned char subfunction, unsigned char akeLabel,
	unsigned char subfnParam, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char akeInfoFlag,
	unsigned char exchKeyType)
{
	return swAkeRttSetupRspConstruct(
		self, subfunction, akeLabel, subfnParam, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKey, akeInfoFlag, exchKeyType);
}

/* session-side gate: same checks as 0x8103CBCA (0x8103BED2) */
extern "C" int swAkeSessionCheckGateCopy28(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
	    pkt->rawAkeLabel())
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F)
		ok = false;
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) == 0)
			ok = false;
	} else if ((pkt->rawExchangeKey() & 1) != 0) {
		ok = false;
	}
	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag())
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type response constructor: the AKE response response packet (vtable
 * 0x8109C6DC, mask 0x20000).  Header bytes go through the generic variant2
 * ctor, then the payload pointer/size are cleared (0x81041530) */
static void *g_swAkeResponseRspVtable[34];

extern "C" unsigned long long g_swMaskResponseRsp;

extern "C" void *swAkeResponseRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskResponseRsp,
					    payloadLen, ctype, r1byte, r2byte,
					    r3byte, akeInfoFlag, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeResponseRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the AKE response response constructor (0x8104166C) */
extern "C" void *swAkeResponseRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeResponseRspConstruct(
		self, r1byte, r2byte, r3byte, akeInfoFlag, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKeyType, subfnParam);
}

/* per-type response constructor: the capability-exchange response packet
 * (vtable 0x8109C76C, mask 0x8000).  Header bytes go through the generic
 * variant2 ctor, then the payload pair is cleared (0x81041AB8) */
static void *g_swAkeCapabilityExchRspVtable[34];

extern "C" unsigned long long g_swMaskCapabilityExchRsp;

extern "C" void *swAkeCapabilityExchRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskCapabilityExchRsp,
					    payloadLen, ctype, r1byte, r2byte,
					    exchKey, r3byte, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeCapabilityExchRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the capability-exchange response constructor
 * (0x81041BF4) */
extern "C" void *swAkeCapabilityExchRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeProcedure,
	unsigned short payloadLen, unsigned char statusCode,
	unsigned char frameType, unsigned char versionHi,
	unsigned char versionLo, unsigned char ctype,
	unsigned char exchKey, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeCapabilityExchRspConstruct(
		self, r1byte, r2byte, r3byte, akeProcedure, payloadLen,
		statusCode, frameType, versionHi, versionLo, ctype, exchKey,
		exchKeyType, subfnParam);
}

/* per-type response constructor: the RTT test response packet (vtable
 * 0x8109C7FC, mask 0x2000000).  Same layout as the AKE response-response
 * ctor; header bytes go through the generic variant2 ctor (0x81042020) */
static void *g_swAkeRttTestRspVtable[34];

extern "C" unsigned long long g_swMaskRttTestRsp;

extern "C" void *swAkeRttTestRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskRttTestRsp,
					    payloadLen, ctype, r1byte, r2byte,
					    r3byte, akeInfoFlag, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeRttTestRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the RTT test response constructor (0x8104215C) */
extern "C" void *swAkeRttTestRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned char akeInfoFlag,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeRttTestRspConstruct(
		self, r1byte, r2byte, r3byte, akeInfoFlag, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKeyType, subfnParam);
}

/* per-type response constructor: the RTT verify response packet (vtable
 * 0x8109C88C, mask 0x4000000).  The 2-byte body carries the RTT value, like
 * the RTT setup command; header bytes go through the generic variant2 ctor
 * (0x81042598) */
static void *g_swAkeRttVerifyRspVtable[34];

extern "C" unsigned long long g_swMaskRttVerifyRsp;

extern "C" void *swAkeRttVerifyRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short rttValue,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKey,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskRttVerifyRsp,
					    payloadLen, ctype, r1byte, r2byte,
					    exchKey, r3byte, akeProcedure,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkeRttSetupPacket *pkt = (struct SwAkeRttSetupPacket *)self;

	*(void **)self = g_swAkeRttVerifyRspVtable;
	pkt->m_rttValue = rttValue;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the RTT verify response constructor (0x810426F0) */
extern "C" void *swAkeRttVerifyRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short rttValue,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKey,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkeRttVerifyRspConstruct(
		self, r1byte, r2byte, r3byte, rttValue, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKey, exchKeyType, subfnParam);
}

/* session-side RTT verify response gate: tracker subfunction vs packet,
 * label 8, exchange-key upper bits 0 and low bit vs procedure label
 * (0x8104241A) */
extern "C" int swAkeSessionCheckGateCopy29(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (pkt->rawAkeLabel() != 8)
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F)
		ok = false;
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) == 0)
			ok = false;
	} else if ((pkt->rawExchangeKey() & 1) != 0) {
		ok = false;
	}
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type response constructor: the RTT verify-ready response packet
 * (vtable 0x8109C91C, mask 0x8000000).  The 10-byte body source lands at
 * +0x34; +0x30 is left untouched like Sony's ctor (0x81042CB4) */
static void *g_swAkeRttVerifyReadyRspVtable[34];

extern "C" unsigned long long g_swMaskRttVerifyReadyRsp;

extern "C" void *swAkeRttVerifyReadyRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *source,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKey,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskRttVerifyReadyRsp, payloadLen, ctype, r1byte,
		r2byte, exchKey, r3byte, akeProcedure, statusCode, frameType,
		versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkeRttVerifyReadyRspPacket *pkt =
		(struct SwAkeRttVerifyReadyRspPacket *)self;

	*(void **)self = g_swAkeRttVerifyReadyRspVtable;
	pkt->m_source = source;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the RTT verify-ready response constructor (0x81042E04) */
extern "C" void *swAkeRttVerifyReadyRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *source,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKey,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkeRttVerifyReadyRspConstruct(
		self, r1byte, r2byte, r3byte, source, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKey, exchKeyType, subfnParam);
}

/* session-side RTT verify-ready response gate: tracker subfunction vs
 * packet, label 8 and exchange-key 0 (0x81042B42) */
extern "C" int swAkeSessionCheckGateCopy30(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)procedure;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (pkt->rawAkeLabel() != 8)
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* session-side RTT verify-ready response gate (vtable slot 33): tracker
 * subfunction vs packet, label 8 and exchange-key 0 (0x8104320C) */
extern "C" int swAkeSessionCheckGateCopy31(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)procedure;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (pkt->rawAkeLabel() != 8)
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* session-side gate: same checks as 0x8103CBCA (0x8104192A) */
extern "C" int swAkeSessionCheckGateCopy32(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
	    pkt->rawAkeLabel())
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F)
		ok = false;
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) == 0)
			ok = false;
	} else if ((pkt->rawExchangeKey() & 1) != 0) {
		ok = false;
	}
	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag())
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* session-side gate: tracker subfunction, procedure vs label, exchange-key
 * upper bits 0 and low bit 1, tracker byte vs AKE info flag (0x81041EB2) */
extern "C" int swAkeSessionCheckGateCopy33(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)procedure;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) !=
	    pkt->rawAkeLabel())
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F)
		ok = false;
	if ((pkt->rawExchangeKey() & 1) == 0)
		ok = false;
	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag())
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* per-type response constructor: the capability-exchange response packet
 * (vtable 0x8109C9AC, mask 0x10000000).  The 10-byte body source lands at
 * +0x30; header bytes go through the generic variant2 ctor (0x81043398) */
static void *g_swAkeCapabilityExchResponseVtable[34];

extern "C" unsigned long long g_swMaskCapabilityExchResponse;

extern "C" void *swAkeCapabilityExchResponseConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *source,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKey,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(
		self, g_swMaskCapabilityExchResponse, payloadLen, ctype, r1byte,
		r2byte, exchKey, r3byte, akeProcedure, statusCode, frameType,
		versionHi, versionLo, exchKeyType, subfnParam);
	struct SwAkeRttTestPacket *pkt = (struct SwAkeRttTestPacket *)self;

	*(void **)self = g_swAkeCapabilityExchResponseVtable;
	pkt->m_rttData = source;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the capability-exchange response constructor
 * (0x810434E8) */
extern "C" void *swAkeCapabilityExchResponseConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, const unsigned char *source,
	unsigned char akeProcedure, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char exchKey,
	unsigned char exchKeyType, unsigned char subfnParam)
{
	return swAkeCapabilityExchResponseConstruct(
		self, r1byte, r2byte, r3byte, source, akeProcedure,
		payloadLen, statusCode, frameType, versionHi, versionLo,
		ctype, exchKey, exchKeyType, subfnParam);
}

/* per-type response constructor: the SRM response packet (vtable
 * 0x8109CA3C, mask 0x80000).  Header bytes go through the generic variant2
 * ctor, then the payload pointer/size are cleared (0x81043A68) */
static void *g_swAkeSrmRspVtable[34];

extern "C" unsigned long long g_swMaskSrmRsp;

extern "C" void *swAkeSrmRspConstruct(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	swAkePacketVariant2ConstructForward(self, g_swMaskSrmRsp,
					    payloadLen, ctype, subfunction,
					    akeLabel, r1byte, r2byte, r3byte,
					    statusCode, frameType, versionHi,
					    versionLo, exchKeyType,
					    subfnParam);
	struct SwAkePacketData *pkt = (struct SwAkePacketData *)self;

	*(void **)self = g_swAkeSrmRspVtable;
	pkt->clearPayload();
	return self;
}

/* the forwarder to the SRM response constructor (0x81043BA4) */
extern "C" void *swAkeSrmRspConstructForward(
	void *self, unsigned char r1byte, unsigned char r2byte,
	unsigned char r3byte, unsigned short payloadLen,
	unsigned char statusCode, unsigned char frameType,
	unsigned char versionHi, unsigned char versionLo,
	unsigned char ctype, unsigned char subfunction,
	unsigned char akeLabel, unsigned char exchKeyType,
	unsigned char subfnParam)
{
	return swAkeSrmRspConstruct(
		self, r1byte, r2byte, r3byte, payloadLen, statusCode,
		frameType, versionHi, versionLo, ctype, subfunction,
		akeLabel, exchKeyType, subfnParam);
}

/* session-side gate: same checks as 0x81042B42 (0x810438E8) */
extern "C" int swAkeSessionCheckGateCopy34(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)procedure;
	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) ==
		   pkt->rawSubfunction());

	if (pkt->rawAkeLabel() != 8)
		ok = false;
	if (pkt->rawExchangeKey() != 0)
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* session-side gate: subfunction 4, label 0, exchange-key upper bits 0 and
 * low bit vs procedure label, tracker byte vs AKE info flag (0x81043E62) */
extern "C" int swAkeSessionCheckGateCopy35(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	*outAccepted = 0;
	*outResult = 0;
	if (pkt->akeHeader() == NULL)
		return 4;
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateZeroCopy(self) == 0)
		return 0;
	bool ok = (pkt->rawSubfunction() == 4);

	if (pkt->rawAkeLabel() != 0)
		ok = false;
	if ((pkt->rawExchangeKey() >> 1) & 0x7F)
		ok = false;
	if (_ZNK18SwAkeProcedureInfo8akeLabelEv(procedure) != 0) {
		if ((pkt->rawExchangeKey() & 1) == 0)
			ok = false;
	} else if ((pkt->rawExchangeKey() & 1) != 0) {
		ok = false;
	}
	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag())
		ok = false;
	if (ok || g_swByteEd42 == 0)
		*outAccepted = 1;
	else
		*outAccepted = 0;
	return 0;
}

/* session-side gate (0x81031B7C): version and status checks, then
 * subfunction/label/exchange-key must be 0 and the tracker byte must equal
 * the AKE info flag */
extern "C" int swAkeSessionCheckGateCopy36(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)procedure;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char flagsOk = 1;

	if (pkt->rawSubfunction() != 0) {
		*outResult = 1;
		flagsOk = 0;
	}
	if (pkt->rawAkeLabel() != 0) {
		*outResult = 1;
		flagsOk = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		flagsOk = 0;
	}
	unsigned char subfnOk = 1;

	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
		*outResult = 2;
		subfnOk = 0;
	}
	if (subfnOk != 0) {
		if (flagsOk != 0) {
			*outAccepted = 1;
			*outResult = 0;
		} else if (g_swByteEd42 != 0) {
			*outAccepted = 0;
		} else {
			*outAccepted = 1;
			*outResult = 0;
		}
	} else {
		*outAccepted = 0;
	}
	return 0;
}

/* session-side gate (0x8103427C): version and status checks, then procedure
 * vs subfunction, procedure mask and classified label, exchange-key 0 and the
 * tracker byte vs AKE info flag; procedure mismatches report result 2 */
extern "C" int swAkeSessionCheckGateCopy37(void *self, void *procedure,
					   void *tracker,
					   unsigned char *outAccepted,
					   uint32_t *outResult)
{
	SwAkePacket *pkt = (SwAkePacket *)self;

	(void)procedure;
	*outAccepted = 0;
	*outResult = 1;
	if (pkt->akeHeader() == NULL) {
		*outResult = 0;
		return 4;
	}
	if (_ZNK11SwAkePacket18isVersionSupportedEv(self) == 0)
		return 0;
	if (swAkeStatusGateFifteenCopy(self) == 0)
		return 0;
	unsigned char procOk = 1;
	unsigned char maskOk = 1;

	if (_ZNK18SwAkeProcedureInfo12akeProcedureEv(tracker) !=
	    pkt->rawSubfunction()) {
		*outResult = 2;
		procOk = 0;
	}
	if ((_ZNK18SwAkeProcedureInfo15exchangeKeyTypeEv(tracker) &
	     pkt->rawAkeLabel()) != pkt->rawAkeLabel() ||
	    !swAkeIsResponseTypeCopy(pkt->rawAkeLabel())) {
		*outResult = 2;
		maskOk = 0;
	}
	if (pkt->rawExchangeKey() != 0) {
		*outResult = 1;
		procOk = 0;
	}
	unsigned char subfnOk = 1;

	if (swByteGet06Copy(tracker) != pkt->rawAkeInfoFlag()) {
		*outResult = 2;
		subfnOk = 0;
	}
	if (maskOk != 0 && subfnOk != 0) {
		if (procOk != 0) {
			*outAccepted = 1;
			*outResult = 0;
		} else if (g_swByteEd42 != 0) {
			*outAccepted = 0;
		} else {
			*outAccepted = 1;
			*outResult = 0;
		}
	} else {
		*outAccepted = 0;
	}
	return 0;
}

/* per-type response constructor: the AKE status response packet (vtable
 * 0x8109C64C, mask 0x1000000, 8-byte payload).  The header bytes come from
 * the virtual getters of the source packet; the 12th argument is the low
 * nibble of a3 (0x81041198) */
static void *g_swAkeStatusRspVtable[34];

extern "C" unsigned long long g_swMaskStatusRsp;

extern "C" void *swAkeStatusRspConstruct(void *self, SwAkePacket *source,
					 unsigned char procedureFlags)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(
		self, g_swMaskStatusRsp, 8, 0x0A, source->rawCtype(),
		source->rawSubfunction(), source->rawAkeLabel(),
		source->rawExchangeKey(), source->rawAkeInfoFlag(),
		source->rawExchKeyType(), procedureFlags & 0x0F,
		source->frameType(), source->akeProcedure(),
		source->rawVersionHi(), source->rawVersionLo());
	struct SwAkeStatusRspPacket *pkt =
		(struct SwAkeStatusRspPacket *)self;

	*(void **)self = g_swAkeStatusRspVtable;
	pkt->m_raw = NULL;
	pkt->m_rawLength = 0;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the AKE status response constructor (0x810412BC) */
extern "C" void *swAkePacketDestroy35(void *self)
{
	struct SwAkeStatusRspPacket *pkt = (struct SwAkeStatusRspPacket *)self;

	*(void **)self = g_swAkeStatusRspVtable;
	pkt->m_raw = NULL;
	delete[] pkt->m_body;
	_ZN11SwAkePacketD2Ev(self);
	return self;
}

extern "C" void swAkePacketDelete35(void *self)
{
	swAkePacketDestroy35(self);
	operator delete(self);
}

extern "C" void *swAkePacketDestroyForward35(void *self)
{
	return swAkePacketDestroy35(self);
}

extern "C" void *swAkeStatusRspConstructForward(void *self,
						SwAkePacket *source,
						unsigned char procedureFlags)
{
	return swAkeStatusRspConstruct(self, source, procedureFlags);
}

/* the AKE response (payload, size) wrapper: raw/length land at +0x3C/+0x40
 * and the build-state pointers are zeroed (0x81037728; group 15) */
extern "C" void *swAkePacketConstruct15(void *self, uint32_t payload,
					uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor15, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeResponsePacket *pkt = (struct SwAkeResponsePacket *)self;

	*(void **)self = g_swAkeChallengeVtable13;
	pkt->m_publicKey = NULL;
	pkt->m_srmVersion = 0;
	pkt->m_reservedNibble = 0;
	pkt->m_srmGeneration = 0;
	pkt->m_signature = NULL;
	pkt->m_raw = (const uint8_t *)(uintptr_t)payload;
	pkt->m_rawLength = size;
	pkt->m_body = NULL;
	return self;
}

/* the forwarder to the response (payload, size) wrapper (0x810377E8) */
extern "C" void *swAkePacketConstructForward15(void *self, uint32_t payload,
					       uint32_t size)
{
	return swAkePacketConstruct15(self, payload, size);
}


/* offset-tail wrappers still on the generic payload view (reverted) */

/* the per-type (payload, size) wrappers: each stamps its own class tail
 * with the payload as the raw frame bytes, matching Sony (groups 03-42) */
extern "C" unsigned int swGetTickMsCopy01(void *unused);

static void *g_swAkeCtorVtable16[34];

extern "C" void *swAkePacketConstruct16(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor16, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeMoveInitPacket *view = (struct SwAkeMoveInitPacket *)self;

	*(void **)self = g_swAkeCtorVtable16;
	view->m_publicKey = NULL;
	view->m_srmVersion = 0;
	view->m_reservedNibble = 0;
	view->m_srmGeneration = 0;
	view->m_moveFlags = 0;
	view->m_deviceId = NULL;
	view->m_signature = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward16(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct16(self, payload, size);
}

static void *g_swAkeCtorVtable18[34];

extern "C" void *swAkePacketConstruct18(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor18, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRttSetupPacket *view = (struct SwAkeRttSetupPacket *)self;

	*(void **)self = g_swAkeCtorVtable18;
	view->m_rttValue = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward18(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct18(self, payload, size);
}

static void *g_swAkeCtorVtable19[34];

extern "C" void *swAkePacketConstruct19(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor19, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRttTestPacket *view = (struct SwAkeRttTestPacket *)self;

	*(void **)self = g_swAkeCtorVtable19;
	view->m_rttData = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward19(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct19(self, payload, size);
}

static void *g_swAkeCtorVtable21[34];

extern "C" void *swAkePacketConstruct21(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor21, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeSrmPacket *view = (struct SwAkeSrmPacket *)self;

	*(void **)self = g_swAkeCtorVtable21;
	view->m_source = NULL;
	view->m_length = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	view->m_bodyLength = 0;
	return self;
}

extern "C" void *swAkePacketConstructForward21(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct21(self, payload, size);
}

static void *g_swAkeCtorVtable25[34];

extern "C" void *swAkePacketConstruct25(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor25, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRttTestPacket *view = (struct SwAkeRttTestPacket *)self;

	*(void **)self = g_swAkeCtorVtable25;
	view->m_rttData = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward25(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct25(self, payload, size);
}

static void *g_swAkeCtorVtable27[34];

extern "C" void *swAkePacketConstruct27(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor27, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRejectRspPacket *view = (struct SwAkeRejectRspPacket *)self;

	*(void **)self = g_swAkeCtorVtable27;
	view->m_first = NULL;
	view->m_second = NULL;
	view->m_third = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward27(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct27(self, payload, size);
}

static void *g_swAkeCtorVtable28[34];

extern "C" void *swAkePacketConstruct28(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor28, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRttReadyRspPacket *view = (struct SwAkeRttReadyRspPacket *)self;

	*(void **)self = g_swAkeCtorVtable28;
	view->m_bodyFirst = 0;
	view->m_nibbleHigh = 0;
	view->m_nibbleLow = 0;
	view->m_bodySecond = 0;
	view->m_bitsHigh = 0;
	view->m_bitLow = 0;
	view->m_source = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward28(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct28(self, payload, size);
}

static void *g_swAkeCtorVtable30[34];

extern "C" void *swAkePacketConstruct30(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor30, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeByteValuePacket *view = (struct SwAkeByteValuePacket *)self;

	*(void **)self = g_swAkeCtorVtable30;
	view->m_value = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward30(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct30(self, payload, size);
}

static void *g_swAkeCtorVtable31[34];

extern "C" void *swAkePacketConstruct31(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor31, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeMoveTriplePacket *view = (struct SwAkeMoveTriplePacket *)self;

	*(void **)self = g_swAkeCtorVtable31;
	view->m_first = NULL;
	view->m_second = NULL;
	view->m_third = NULL;
	view->m_flags = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward31(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct31(self, payload, size);
}

static void *g_swAkeCtorVtable32[34];

extern "C" void *swAkePacketConstruct32(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor32, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeByteCommandPacket *view = (struct SwAkeByteCommandPacket *)self;

	*(void **)self = g_swAkeCtorVtable32;
	view->m_value = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward32(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct32(self, payload, size);
}

static void *g_swAkeCtorVtable36[34];

extern "C" void *swAkePacketConstruct36(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor36, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeStatusRspPacket *view = (struct SwAkeStatusRspPacket *)self;

	*(void **)self = g_swAkeCtorVtable36;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward36(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct36(self, payload, size);
}

static void *g_swAkeCtorVtable40[34];

extern "C" void *swAkePacketConstruct40(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor40, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRttSetupPacket *view = (struct SwAkeRttSetupPacket *)self;

	*(void **)self = g_swAkeCtorVtable40;
	view->m_rttValue = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward40(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct40(self, payload, size);
}

static void *g_swAkeCtorVtable41[34];

extern "C" void *swAkePacketConstruct41(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor41, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRttVerifyReadyRspPacket *view = (struct SwAkeRttVerifyReadyRspPacket *)self;

	*(void **)self = g_swAkeCtorVtable41;
	view->m_source = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	view->m_state = swGetTickMsCopy01(NULL);
	return self;
}

extern "C" void *swAkePacketConstructForward41(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct41(self, payload, size);
}

static void *g_swAkeCtorVtable42[34];

extern "C" void *swAkePacketConstruct42(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor42, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeRttTestPacket *view = (struct SwAkeRttTestPacket *)self;

	*(void **)self = g_swAkeCtorVtable42;
	view->m_rttData = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward42(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct42(self, payload, size);
}


/* semantic per-type (payload, size) wrappers (groups 03,05,06,08-13,34) */

static void *g_swAkeCtorVtable03[34];

extern "C" void *swAkePacketConstruct03(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor03, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeFlags44Packet *view = (struct SwAkeFlags44Packet *)self;

	*(void **)self = g_swAkeCtorVtable03;
	view->m_highBitFlag = 1;
	view->m_keyWord = 0;
	view->m_source = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward03(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct03(self, payload, size);
}

static void *g_swAkeCtorVtable05[34];

extern "C" void *swAkePacketConstruct05(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor05, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeGroup05Packet *view = (struct SwAkeGroup05Packet *)self;

	*(void **)self = g_swAkeCtorVtable05;
	view->m_head = NULL;
	view->m_bodySource = NULL;
	view->m_bodySourceLength = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	view->m_bodyLength = 0;
	return self;
}

extern "C" void *swAkePacketConstructForward05(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct05(self, payload, size);
}

static void *g_swAkeCtorVtable06[34];

extern "C" void *swAkePacketConstruct06(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor06, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeTriple26Packet *view = (struct SwAkeTriple26Packet *)self;

	*(void **)self = g_swAkeCtorVtable06;
	view->m_first = NULL;
	view->m_second = NULL;
	view->m_third = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward06(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct06(self, payload, size);
}

static void *g_swAkeCtorVtable08[34];

extern "C" void *swAkePacketConstruct08(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor08, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeByte12Packet *view = (struct SwAkeByte12Packet *)self;

	*(void **)self = g_swAkeCtorVtable08;
	view->m_firstByte = 0;
	view->m_nibbleHigh = 0;
	view->m_nibbleLow = 0;
	view->m_source = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward08(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct08(self, payload, size);
}

/* per-type creator for the byte+source packet (vtable 0x8109B50C, mask 0x4):
 * the base call takes the narrowed bytes, then the three leading bytes and
 * the source word land at +0x30..+0x34 (0x81033C4C) */
extern "C" void *swAkeByte12CreatorConstruct(
	void *self, unsigned char subfunction, unsigned char akeLabel, unsigned char akeInfoFlag,
	unsigned char firstByte, unsigned char nibbleHigh, uint32_t source, unsigned char exchKeyType,
	unsigned short payloadLen, unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char versionHi, unsigned char ctype,
	unsigned char exchKey, unsigned char versionLo, unsigned char frameType,
	unsigned char nibbleLow)
{
	swAkeChallengeCreateCopy(self, g_swMaskCtor08, payloadLen, ctype, subfunction, akeLabel, exchKey,
				 akeInfoFlag, exchKeyType, subfnParam, akeProcedure, statusCode, versionHi, versionLo, frameType);
	struct SwAkeByte12Packet *view = (struct SwAkeByte12Packet *)self;

	*(void **)self = g_swAkeCtorVtable08;
	view->m_firstByte = firstByte;
	view->m_nibbleHigh = nibbleHigh;
	view->m_nibbleLow = nibbleLow;
	view->m_source = (const uint8_t *)(uintptr_t)source;
	view->m_raw = NULL;
	view->m_rawLength = 0;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkeByte12CreatorForward08(
	void *self, unsigned char subfunction, unsigned char akeLabel, unsigned char akeInfoFlag,
	unsigned char firstByte, unsigned char nibbleHigh, uint32_t source, unsigned char exchKeyType,
	unsigned short payloadLen, unsigned char subfnParam, unsigned char akeProcedure,
	unsigned char statusCode, unsigned char versionHi, unsigned char ctype,
	unsigned char exchKey, unsigned char versionLo, unsigned char frameType,
	unsigned char nibbleLow)
{
	return swAkeByte12CreatorConstruct(self, subfunction, akeLabel, akeInfoFlag, firstByte, nibbleHigh, source, exchKeyType,
					   payloadLen, subfnParam, akeProcedure, statusCode, versionHi, ctype,
					   exchKey, versionLo, frameType, nibbleLow);
}

static void *g_swAkeCtorVtable09[34];

extern "C" void *swAkePacketConstruct09(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor09, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeByteValuePacket *view = (struct SwAkeByteValuePacket *)self;

	*(void **)self = g_swAkeCtorVtable09;
	view->m_value = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward09(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct09(self, payload, size);
}

static void *g_swAkeCtorVtable10[34];

extern "C" void *swAkePacketConstruct10(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor10, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeMoveTriplePacket *view = (struct SwAkeMoveTriplePacket *)self;

	*(void **)self = g_swAkeCtorVtable10;
	view->m_first = NULL;
	view->m_second = NULL;
	view->m_third = NULL;
	view->m_flags = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward10(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct10(self, payload, size);
}

static void *g_swAkeCtorVtable11[34];

extern "C" void *swAkePacketConstruct11(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor11, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeByteValuePacket *view = (struct SwAkeByteValuePacket *)self;

	*(void **)self = g_swAkeCtorVtable11;
	view->m_value = 0;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward11(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct11(self, payload, size);
}

static void *g_swAkeCtorVtable12[34];

extern "C" void *swAkePacketConstruct12(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor12, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeByte12Packet *view = (struct SwAkeByte12Packet *)self;

	*(void **)self = g_swAkeCtorVtable12;
	view->m_firstByte = 0;
	view->m_nibbleHigh = 0;
	view->m_nibbleLow = 0;
	view->m_source = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward12(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct12(self, payload, size);
}

static void *g_swAkeCtorVtable13[34];

extern "C" void *swAkePacketConstruct13(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor13, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeBytePairPacket *view = (struct SwAkeBytePairPacket *)self;

	*(void **)self = g_swAkeCtorVtable13;
	view->m_value = 0;
	view->m_first = NULL;
	view->m_second = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward13(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct13(self, payload, size);
}

static void *g_swAkeCtorVtable34[34];

extern "C" void *swAkePacketConstruct34(void *self, uint32_t payload,
					    uint32_t size)
{
	_ZN11SwAkePacketC2Eythhhhhhhhhhhh(self, g_swMaskCtor34, 0, 0, 0, 0,
					  0, 0, 0, 0, 0, 0, 0, 0, 0);
	struct SwAkeBytePairPacket *view = (struct SwAkeBytePairPacket *)self;

	*(void **)self = g_swAkeCtorVtable34;
	view->m_value = 0;
	view->m_first = NULL;
	view->m_second = NULL;
	view->m_raw = (const uint8_t *)(uintptr_t)payload;
	view->m_rawLength = size;
	view->m_body = NULL;
	return self;
}

extern "C" void *swAkePacketConstructForward34(void *self,
					       uint32_t payload, uint32_t size)
{
	return swAkePacketConstruct34(self, payload, size);
}

/* per-type slot-33 gate dispatch (Sony calls the derived vtable entry; our
 * classes are not modelled as C++ types, so route by the packet type mask) */

extern "C" int swAkeStatusGateFifteenAllCopy(void *, void *, void *,
					      unsigned char *, uint32_t *);

typedef int (*SwPacketGateFn)(void *, void *, void *,
				 unsigned char *, uint32_t *);

static __attribute__((always_inline)) int swPacketAcceptanceGate(SwAkePacket *pkt, void *procedure, void *info,
			  unsigned char *accepted, uint32_t *result)
{
	switch (pkt->rawTypeMask()) {
	case 0x40ull: return ((SwPacketGateFn)swAkeStatusCommandGate)(pkt, procedure, info, accepted, result);
	case 0x800ull: return ((SwPacketGateFn)swAkeExtraOptionalCopy)(pkt, procedure, info, accepted, result);
	case 0x10ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy10)(pkt, procedure, info, accepted, result);
	case 0x100000000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy36)(pkt, procedure, info, accepted, result);
	case 0x4000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy5)(pkt, procedure, info, accepted, result);
	case 0x1ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy16)(pkt, procedure, info, accepted, result);
	case 0x1000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy7)(pkt, procedure, info, accepted, result);
	case 0x20ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy1)(pkt, procedure, info, accepted, result);
	case 0x4ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy37)(pkt, procedure, info, accepted, result);
	case 0x800000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy11)(pkt, procedure, info, accepted, result);
	case 0x400000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy2)(pkt, procedure, info, accepted, result);
	case 0x2000000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy6)(pkt, procedure, info, accepted, result);
	case 0x200000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy13)(pkt, procedure, info, accepted, result);
	case 0x1000000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy3)(pkt, procedure, info, accepted, result);
	case 0x100000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy4)(pkt, procedure, info, accepted, result);
	case 0x2ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy15)(pkt, procedure, info, accepted, result);
	case 0x2000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy14)(pkt, procedure, info, accepted, result);
	case 0x80ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy12)(pkt, procedure, info, accepted, result);
	case 0x100ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy8)(pkt, procedure, info, accepted, result);
	case 0x200ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy9)(pkt, procedure, info, accepted, result);
	case 0x400ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy17)(pkt, procedure, info, accepted, result);
	case 0x8ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy18)(pkt, procedure, info, accepted, result);
	case 0x400000ull: return ((SwPacketGateFn)swAkeStatusGateFifteenAllCopy)(pkt, procedure, info, accepted, result);
	case 0x20000000ull: return ((SwPacketGateFn)swAkeExtraClearCopy)(pkt, procedure, info, accepted, result);
	case 0x100000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy28)(pkt, procedure, info, accepted, result);
	case 0x80000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy19)(pkt, procedure, info, accepted, result);
	case 0x10000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy20)(pkt, procedure, info, accepted, result);
	case 0x40000000ull: return ((SwPacketGateFn)swAkeSessionCheckGateCopy21)(pkt, procedure, info, accepted, result);
	default:
		*accepted = 0;
		*result = 1;
		return 1;
	}
}

extern "C" int swByteReturnZeroCopy1(void *, unsigned char);
extern "C" int swByteReturnZeroCopy2(void *, unsigned char);
extern "C" int swByteReturnOneCopy1(void *, unsigned char);
extern "C" int swByteReturnOneCopy2(void *, unsigned char);
extern "C" int swByteReturnOneCopy3(void *, unsigned char);
extern "C" int swByteReturnOneCopy4(void *, unsigned char);
extern "C" int swByteReturnOneCopy5(void *, unsigned char);
extern "C" int swByteReturnOneCopy6(void *, unsigned char);
extern "C" int swIsZeroCopy1(void *, unsigned char);
extern "C" int swIsZeroCopy2(void *, unsigned char);
extern "C" int swIsZeroCopy3(void *, unsigned char);
extern "C" int swIsZeroCopy4(void *, unsigned char);
extern "C" int swIsZeroCopy5(void *, unsigned char);
extern "C" int swIsZeroCopy6(void *, unsigned char);
extern "C" int swIsZeroCopy7(void *, unsigned char);
extern "C" int swIsZeroCopy8(void *, unsigned char);
extern "C" int swIsZeroCopy9(void *, unsigned char);
extern "C" int swIsZeroCopy10(void *, unsigned char);
extern "C" int swIsZeroCopy11(void *, unsigned char);
extern "C" int swIsZeroCopy12(void *, unsigned char);
extern "C" int swIsZeroCopy13(void *, unsigned char);

static __attribute__((always_inline)) int swPacketTypeByteFlag(SwAkePacket *pkt, unsigned char label)
{
	switch (pkt->rawTypeMask()) {
	case 0x800ull: return swByteReturnZeroCopy1(pkt, label);
	case 0x10ull: return swByteReturnOneCopy1(pkt, label);
	case 0x100000000000ull: return swByteReturnZeroCopy2(pkt, label);
	case 0x4000ull: return swIsZeroCopy1(pkt, label);
	case 0x1ull: return swByteReturnOneCopy4(pkt, label);
	case 0x1000ull: return swIsZeroCopy2(pkt, label);
	case 0x20ull: return swIsZeroCopy5(pkt, label);
	case 0x4ull: return swIsZeroCopy9(pkt, label);
	case 0x800000000ull: return swByteReturnOneCopy2(pkt, label);
	case 0x400000000ull: return swIsZeroCopy6(pkt, label);
	case 0x2000000000ull: return swIsZeroCopy3(pkt, label);
	case 0x200000000ull: return swIsZeroCopy10(pkt, label);
	case 0x1000000000ull: return swIsZeroCopy7(pkt, label);
	case 0x100000000ull: return swIsZeroCopy4(pkt, label);
	case 0x2ull: return swByteReturnOneCopy5(pkt, label);
	case 0x2000ull: return swIsZeroCopy8(pkt, label);
	case 0x80ull: return swByteReturnOneCopy6(pkt, label);
	case 0x100ull: return swIsZeroCopy12(pkt, label);
	case 0x200ull: return swIsZeroCopy13(pkt, label);
	case 0x400ull: return swIsZeroCopy11(pkt, label);
	case 0x8ull: return swByteReturnOneCopy3(pkt, label);
	default: return 1;
	}
}

static __attribute__((always_inline)) int swPacketExchangeKeyLowBit(SwAkePacket *pkt)
{
	if (pkt->rawTypeMask() == 0x1ull)
		return pkt->rawExchangeKey() & 1;
	return 0;
}

static __attribute__((always_inline)) int swPacketTypeOneFlag(SwAkePacket *pkt)
{
	return pkt->rawTypeMask() == 0x100000000ull ? 1 : 0;
}

extern "C" int swPacketTypeStatusCommandCopy(void *pkt);
extern "C" int swPacketTypeStatusResponseCopy(void *pkt);
extern "C" int swPacketTypeRejectResponseCopy(void *pkt);
extern "C" int swPacketTypeMoveCopy(void *pkt);
extern "C" int swSessionReleasePacketCopy(void *self, void *pkt);
extern "C" int swSessionPhaseReleaseCopy(void *self, int error);
extern "C" int _ZNK18SwAkeProcedureInfo8akeLabelEv(const void *self);

__attribute__((used)) int SwAkeProtocolUnit::run(void *arg)
{
	SwAkeProtocolUnit *unit = this;
	SwAkePacket *pkt = (SwAkePacket *)arg;
	SwAkeProtocolHost *host =
		(SwAkeProtocolHost *)unit->unitHostValue();
	SwAkeProcedureInfo info;
	unsigned char accepted = 0;
	uint32_t gateResult = 0;
	int result = 0;

	if (pkt->isAkeFrame()) {
		if (pkt->isCommand()) {
			unsigned char label = (unsigned char)
				_ZNK18SwAkeProcedureInfo8akeLabelEv(
					unit->procedureInfo());

			if (swPacketTypeByteFlag(pkt, label) == 0) {
				result = unit->controlFrame(pkt);
				swSessionReleasePacketCopy(host, pkt);
				goto done;
			}
			if (((SwAkeStateTracker *)(uintptr_t)unit->tracker())->allowsTypeMaskForResponse(
				    pkt->rawTypeMask(), pkt, label) == 0) {
				unsigned char code =
					(swPacketExchangeKeyLowBit(pkt) != 0 ||
					 swPacketTypeOneFlag(pkt) != 0) ? 1 : 7;

				result = unit->statusResponse(pkt, code);
				swSessionReleasePacketCopy(host, pkt);
				goto done;
			}
			result = swPacketAcceptanceGate(pkt,
						 unit->procedureInfo(),
						 &info, &accepted, &gateResult);
			if (result == 0) {
				if (accepted != 0) {
					host->dispatchMovePacket(pkt);
					goto done;
				}
				if (gateResult != 1) {
					result = gateResult == 2 ?
						unit->statusResponse(pkt, 7) : 1;
					swSessionReleasePacketCopy(host, pkt);
					goto done;
				}
				result = unit->controlFrame(pkt);
				swSessionReleasePacketCopy(host, pkt);
				goto done;
			}
			result = 1;
			swSessionReleasePacketCopy(host, pkt);
			goto done;
		}
		if (swPacketTypeStatusCommandCopy(pkt) != 0) {
			if (((SwAkeStateTracker *)(uintptr_t)unit->tracker())->allowsTypeMask(
				    pkt->rawTypeMask()) != 0) {
				result = swPacketAcceptanceGate(
					pkt,
					unit->procedureInfo(),
					&info, &accepted, &gateResult);
				if (result == 0) {
					if (accepted != 0) {
						host->dispatchStatusPacket(pkt);
						goto done;
					}
					if (gateResult != 1) {
						result = 1;
						swSessionReleasePacketCopy(host, pkt);
						goto done;
					}
					result = unit->controlFrame(pkt);
					swSessionReleasePacketCopy(host, pkt);
					goto done;
				}
				result = 1;
				swSessionReleasePacketCopy(host, pkt);
				goto done;
			}
			result = 1;
			swSessionReleasePacketCopy(host, pkt);
			goto done;
		}
		if (pkt->isResponse()) {
			if (((SwAkeStateTracker *)(uintptr_t)unit->tracker())->allowsTypeMask(
				    pkt->rawTypeMask()) == 0) {
				result = 1041;
				swSessionReleasePacketCopy(host, pkt);
				goto done;
			}
			if (swPacketTypeRejectResponseCopy(pkt) != 0 ||
			    swPacketTypeMoveCopy(pkt) != 0) {
				result = swPacketAcceptanceGate(
					pkt,
					unit->procedureInfo(),
					&info, &accepted, &gateResult);
				if (result == 0) {
					if (accepted != 0) {
						if (swPacketTypeMoveCopy(pkt) != 0)
							host->dispatchPacketWithPhase(pkt);
						else
							host->dispatchStatusPacket(pkt);
					} else {
						host->dispatchPacketWithPhase(pkt);
					}
					goto done;
				}
				result = 1;
				swSessionReleasePacketCopy(host, pkt);
				goto done;
			}
			host->dispatchPacketWithPhase(pkt);
			goto done;
		}
		if (swPacketTypeStatusResponseCopy(pkt) == 0) {
			result = 1;
			swSessionReleasePacketCopy(host, pkt);
			goto done;
		}
		if (((SwAkeStateTracker *)(uintptr_t)unit->tracker())->allowsCtype(pkt) == 0) {
			result = 1042;
			swSessionReleasePacketCopy(host, pkt);
			goto done;
		}
		host->dispatchPacketWithPhase(pkt);
		goto done;
	}
	if (pkt->isControlFrame()) {
		if (((SwAkeStateTracker *)(uintptr_t)unit->tracker())->allowsSerializedCtype(pkt) != 0) {
			host->dispatchPacketWithPhase(pkt);
		} else {
			result = 1043;
			swSessionReleasePacketCopy(host, pkt);
		}
	} else {
		result = 1;
		swSessionReleasePacketCopy(host, pkt);
	}
done:
	if (result != 0)
		swSessionPhaseReleaseCopy(host, result);
	return result;
}

/* ---- SwAkeProtocol control-frame dispatcher (Sony 0x8102280E) ---- */

extern "C" unsigned int swWordGetD4Copy(void *self);
extern "C" unsigned int swTailE2Copy(void *self);
extern "C" int swPtr44GetTriple8Copy(void *self, void *out8a, void *out8b,
				     void *out10);
extern "C" int swPtr3CEmitCopy1(void *self, unsigned char *out);
extern "C" int swPtr3CEmitCopy2(void *self, unsigned char *out);
extern "C" int swPtr3CGetSwappedCopy(void *self, unsigned short *out);
extern "C" int swCkcRequestCopy(void *self, void *arg);
extern "C" int swSessionCheckAndSendCopy(void *unused, void *packet,
					 void *owner);
extern "C" unsigned char swByteGet06Copy(void *self);

int SwAkeProtocol::sendControlFrame(void *source, uint32_t frameFlags, uint32_t moveFlags)
{
	SwAkePacket *packet = static_cast<SwAkePacket *>(source);
	uint8_t flagA = (uint8_t)frameFlags;
	uint8_t flagB = (uint8_t)moveFlags;
	uint8_t buf[72] __attribute__((aligned(8)));
	uint8_t nonce8[8] __attribute__((aligned(8)));
	uint8_t out8a[8] __attribute__((aligned(8)));
	uint8_t out8b[8] __attribute__((aligned(8)));
	uint8_t in10[10] __attribute__((aligned(8)));
	uint8_t out10[10] __attribute__((aligned(8)));
	uint32_t mac[5] __attribute__((aligned(8)));
	uint8_t ckcA = 0;
	uint8_t ckcB = 0;
	uint8_t ckcC = 0;
	bool ckcFlag = false;
	uint8_t one = 0;
	uint16_t rttValue = 0;
	uint8_t bodyFirst;
	uint8_t bodySecond;
	uint8_t bodyThird;
	uint8_t info;
	int err = 0;
	bool responded = false;
	uint64_t type;

	if (m_owner == NULL)
		return 4;

	type = packet->rawTypeMask();
	memset(nonce8, 0, sizeof(nonce8));

	switch (type) {
	case 1:
		if (flagA != 0) {
			bodyFirst = m_procInfo->akeProcedure();
			bodySecond = m_procInfo->exchangeKeyType();
			bodyThird = 0x1C;
			info = swByteGet06Copy(m_procInfo);
		} else {
			bodyFirst = packet->akeProcedure();
			bodySecond = packet->rawExchKeyType();
			bodyThird = 1;
			info = packet->rawAkeInfoFlag();
		}
		swAkeChallengeRspConstruct(buf, bodyFirst, bodySecond, bodyThird, info, 1, 8,
					   0xFE, 9, 0x0E, 0x0E, 1, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy25(buf);
		break;
	case 2:
		bodyThird = (flagA != 0) ? 0xC9 : 1;
		swAkeResponseRspConstruct(buf, m_procInfo->akeProcedure(),
					  m_procInfo->exchangeKeyType(), bodyThird,
					  swByteGet06Copy(m_procInfo), 1, 8,
					  0xFE, 9, 0x0E, 0x0E, 2, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy36(buf);
		break;
	case 4:
		swAkeExchangeKeyRspConstruct(buf, m_procInfo->akeProcedure(),
					     packet->rawExchKeyType(),
					     swByteGet06Copy(m_procInfo), 1, 8,
					     0xFE, 9, 0x0E, 0x0E, 3, 0xB4,
					     0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy28(buf);
		break;
	case 8:
		bodyFirst = (flagA != 0) ? 0x00 : 1;
		swAkeSrmRspConstruct(buf, bodyFirst, swByteGet06Copy(m_procInfo), 1, 8,
				     0xFE, 9, 0x0E, 0x0E, 4, 4, 0x00, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy42(buf);
		break;
	case 0x10:
		bodyFirst = m_procInfo->akeProcedure();
		bodySecond = m_procInfo->exchangeKeyType();
		bodyThird = (flagA != 0) ? 0xF9 : 1;
		info = swByteGet06Copy(m_procInfo);
		swAkeContentKeyReqRspConstruct(buf, bodyFirst, bodySecond, bodyThird, info, 1, 8,
					       0xFE, 9, 0x0E, 0x0E, 0xC0,
					       0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy23(buf);
		break;
	case 0x20: {
		SdiDevice *device = NULL;

		err = 1;
		if (SdiDevice::getInstance(&device) == 0 && device != NULL)
			err = device->getCkcInfo(nonce8, &ckcFlag, &ckcA, &ckcB,
						 (uint8_t)m_sessionId);
		if (err == 0) {
			swAkeRttReadyRspConstruct(buf, ckcB, ckcC, ckcA, nonce8,
						  1, 20, 0xFE, 9, 0x0E, 0x0E,
						  0x80, 0x98, 0x1C, 0x00, 0x00,
						  0x00, 0xBA, 0x00, 0x2F, 0x00);
			responded = true;
			err = swSessionCheckAndSendCopy(this, buf, m_owner);
			swAkePacketDestroy27(buf);
		}
		break;
	}
	case 0x80:
		bodySecond = (flagB != 0) ? 0xC0 : 8;
		bodyThird = (flagA != 0) ? 0x00 : 1;
		swAkeRttTestRspConstruct(buf, m_procInfo->akeProcedure(), bodySecond, bodyThird,
					 swByteGet06Copy(m_procInfo), 1, 8,
					 0xFE, 9, 0x0E, 0x0E, 145, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy38(buf);
		break;
	case 0x100:
		err = swPtr3CGetSwappedCopy(packet, &rttValue);
		if (err == 0) {
			bodySecond = (flagB != 0) ? 0xC4 : 8;
			swAkeRttVerifyRspConstruct(buf, m_procInfo->akeProcedure(),
						   bodySecond,
						   swByteGet06Copy(m_procInfo),
						   rttValue, 1, 10, 0xFE, 9,
						   0x0E, 0x0E, 17, 0xD0, 0x00,
						   0xBA);
			responded = true;
			err = swSessionCheckAndSendCopy(this, buf, m_owner);
			swAkePacketDestroy39(buf);
		}
		break;
	case 0x200: {
		unsigned int setup = swWordGetD4Copy(m_session);

		if (setup == 0) {
			SwSinkAkeSession *sink =
				static_cast<SwSinkAkeSession *>(m_session);

			err = sink->createRttSetupPacket(
				m_procInfo->akeProcedure(), 8,
				swByteGet06Copy(m_procInfo),
				(const void *)(uintptr_t)swTailE2Copy(m_session));
			if (err == 0) {
				setup = swWordGetD4Copy(m_session);
				if (setup == 0)
					err = 2;
			}
		}
		if (setup != 0) {
			responded = true;
			err = swSessionCheckAndSendCopy(this, (void *)(uintptr_t)setup,
							m_owner);
		}
		break;
	}
	case 0x400:
		err = swCkcRequestCopy(m_session, out10);
		if (err == 0) {
			bodySecond = (flagB != 0) ? 0xDE : 8;
			swAkeCapabilityExchResponseConstruct(
				buf, m_procInfo->akeProcedure(), bodySecond,
				swByteGet06Copy(m_procInfo), out10, 1, 18, 0xFE,
				9, 0x0E, 0x0E, 146, 0x48, 0x00, 0xBA);
			responded = true;
			err = swSessionCheckAndSendCopy(this, buf, m_owner);
			swAkePacketDestroy41(buf);
		}
		break;
	case 0x800:
		bodyFirst = (flagA != 0) ? 0x00 : 1;
		swAkeBgSrmRspConstruct(buf, bodyFirst, swByteGet06Copy(m_procInfo), 1,
				       8, 0xFE, 9, 0x0E, 0x0E, 144, 0xC4,
				       0x1B, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy22(buf);
		break;
	case 0x1000: {
		SdiDevice *device = NULL;

		err = swPtr44GetTriple8Copy(packet, out8a, out8b, in10);
		if (err == 0) {
			err = 1;
			if (SdiDevice::getInstance(&device) == 0 &&
			    device != NULL)
				err = device->computeMoveCompleteMac(
					mac, (uint8_t)m_sessionId, out8a, out8b, in10);
			if (err == 0) {
				swAkeRejectRspConstruct(
					buf, out8a, out8b,
					reinterpret_cast<const uint8_t *>(mac),
					1, 34, 0xFE, 9, 0x0E, 0x0E, 19,
					0xA8, 0xA9, 0xAA, 0xAB, 0x00, 0xBA);
				responded = true;
				err = swSessionCheckAndSendCopy(this, buf, m_owner);
				swAkePacketDestroy26(buf);
			}
		}
		break;
	}
	case 0x2000:
		swAkeCapabilityExchRspConstruct(buf, m_procInfo->akeProcedure(),
						m_procInfo->exchangeKeyType(),
						swByteGet06Copy(m_procInfo),
						1, 8, 0xFE, 9, 0x0E, 0x0E,
						5, 1, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy37(buf);
		break;
	case 0x4000:
		swAkeMoveExtensionRspConstruct(buf, 1, 12, 0xFE, 9, 0x0E, 0x0E,
					       130, 0x00, 0x2F, 0x00, 1, 0x23,
					       0x00, 0xBA, 0x0008D01C, 1);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy24(buf);
		break;
	case 0x100000000:
		swAkeCapabilityExchConstruct(buf, packet->rawAkeInfoFlag(), 1, 8,
					     0xFE, 9, 0x0E, 0x0E, 160, 0xC4,
					     0xC9, 0x08, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy34(buf);
		break;
	case 0x200000000:
		swAkeMoveExtensionConstruct(buf, m_procInfo->akeProcedure(),
					    packet->rawExchKeyType(),
					    swByteGet06Copy(m_procInfo),
					    1, 8, 0xFE, 9, 0x0E, 0x0E, 33,
					    0xE0, 0x00, 0xBA);
		responded = true;
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy32(buf);
		break;
	case 0x800000000:
		err = swPtr3CEmitCopy1(packet, &one);
		if (err == 0) {
			bodyFirst = (flagA != 0) ? 0x23 : 1;
			swAkeByteValueConstruct(buf, bodyFirst, one, 1, 9, 0xFE, 9,
						0x0E, 0x0E, 40, 0x00, 0x2F,
						0xC4, 0x00, 0xBA);
			responded = true;
			err = swSessionCheckAndSendCopy(this, buf, m_owner);
			swAkePacketDestroy29(buf);
		}
		break;
	case 0x2000000000:
		err = swPtr3CEmitCopy2(packet, &one);
		if (err == 0) {
			swAkeByteCommandConstruct(buf, one, 1, 9, 0xFE, 9, 0x0E,
						  0x0E, 35, 0x1D, 0x00, 0x00,
						  0x00, 0x00, 0xBA);
			responded = true;
			err = swSessionCheckAndSendCopy(this, buf, m_owner);
			swAkePacketDestroy31(buf);
		}
		break;
	case 0x400000000ULL:
	case 0x1000000000ULL:
	case 0x100000000000ULL:
		return 1;
	default:
		return 1;
	}

	if (!responded) {
		swAkeStatusRspConstruct(buf, packet, 7);
		err = swSessionCheckAndSendCopy(this, buf, m_owner);
		swAkePacketDestroy35(buf);
	}
	return err;
}

