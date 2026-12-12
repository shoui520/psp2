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
	int sendPacket(SwAkeFrameBase *frame);
	int sendControlFrame(uint8_t *data, uint32_t size);
	int recvPacket(SwAkeFrameBase **out);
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

/* answer an unsupported command with a NOT IMPLEMENTED control frame built
 * from its raw bytes (0x8102B7D0) */
int SwTripleOwner::sendControlFrame(uint8_t *data, uint32_t size)
{
	if (m_unit == NULL)
		return 4;
	if (g_swAkeFrameHeaderSize > size)
		return 5;

	int err = 0;

	data[3] &= 0xF0;
	data[3] |= SwAkeControlFrame::CTYPE;

	SwAkeFrameBase *frame = new (std::nothrow) SwAkeControlFrame(data, size);

	if (frame == NULL) {
		err = 2;
	} else {
		err = frame->parse();
		if (err == 0)
			err = sendPacket(frame);
	}
	if (frame != NULL) {
		delete frame;
		frame = NULL;
	}
	return err;
}

/* receive one raw frame on the auxiliary unit, parse it, and answer
 * unsupported commands / expired responses (0x8102BBFC) */
extern "C" int swSdiDeviceConfigureCopy(void *self, void *arg, void *flags);
extern "C" int swTimerExpiredAt8CCopy(void *self);

int SwTripleOwner::recvPacket(SwAkeFrameBase **out)
{
	if (out == NULL)
		return 5;
	*out = NULL;
	if (m_aux == NULL || m_timer == NULL)
		return 1;

	int err = 0;
	uint32_t size = 0;
	uint8_t buffer[1036];

	err = swSdiDeviceConfigureCopy(m_aux, buffer, &size);
	if (err == 0) {
		err = SwAkeFrameBase::create(out, buffer, size);
		if (err == 0) {
			if (*out == NULL) {
				err = 1;
			} else {
				uint8_t expected = 1;

				if ((*out)->isResponseType())
					expected = swTimerExpiredAt8CCopy(m_timer);
				if (!expected) {
					SwAkeFrameBase *frame = *out;

					if (frame != NULL) {
						delete frame;
						frame = NULL;
					}
					err = 1035;
				}
			}
		} else if (err == 1006 || err == 1007) {
			err = sendControlFrame(buffer, size);
			if (err == 0)
				err = 1011;
		} else if (err == 1008 || err == 1009) {
			err = 1010;
		}
	} else {
		*out = NULL;
	}
	return err;
}

int SwTripleOwner::sendPacket(SwAkeFrameBase *frame)
{
	if (m_unit == NULL || m_timer == NULL)
		return 4;

	int err = 0;
	SwScopedArray<uint8_t> buffer(1035);
	uint32_t size = 0;

	err = frame->serialize(buffer.get(), &size);
	if (err == 0) {
		uint8_t started = 1;

		if (frame->isCommandType())
			started = m_timer->startTimer(0);
		if (started)
			err = m_unit->sendRaw(buffer.get(), size);
		else
			err = 1034;
	}
	return err;
}

/* session owners keep their triple owner at +8 and forward frames to it */
extern "C" int swSessionSendPacketCopy(void *self, SwAkeFrameBase *frame)
{
	SwAkeSessionOwner *owner = (SwAkeSessionOwner *)self;

	return owner->owner()->sendPacket(frame);
}

extern "C" int swSessionSendPacketForwardCopy(void *self, SwAkeFrameBase *frame)
{
	SwAkeSessionOwner *owner = (SwAkeSessionOwner *)self;

	return owner->owner()->sendPacket(frame);
}

extern "C" void swAkeTimerNotify(void *owner, int error)
{
	SwTripleOwner *triple = static_cast<SwTripleOwner *>(owner);

	triple->protocol()->onTimeout(error);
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

__attribute__((used)) SwAkeSessionOwner::SwAkeSessionOwner(
	SwAkeTcpChannel *channel, SwTripleOwner *owner)
	: m_channel(channel), m_owner(owner)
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
	SwAkeTcpChannel *channel, SwAkeProtocolBase *callback, SwTripleOwner *triple)
	: m_channel(channel), m_callback(callback), m_triple(triple),
	  m_running(1)
{
}

__attribute__((used)) SwAkeFrameReader::~SwAkeFrameReader()
{
	stop();
}

int SwAkeFrameReader::stop()
{
	m_channel->abort();
	m_running = 0;
	return 0;
}

__attribute__((used)) int SwAkeFrameReader::init()
{
	return 0;
}

/* receive frames until stopped: hand each to the protocol, report a closed
 * channel or a fatal receive error, retry the transient ones */
__attribute__((used)) int SwAkeFrameReader::run()
{
	int err = 0;

	while (m_running) {
		SwAkeFrameBase *frame = NULL;

		err = m_triple->recvPacket(&frame);
		if (err == 0) {
			if (frame == NULL) {
				m_callback->onChannelError(1);
				err = 0;
				break;
			}
			m_callback->run(frame);
		} else if (err != 9 && err != 1011 && err != 1035 && err != 1010) {
			if (err != 1012)
				m_callback->onChannelError(err);
			err = 0;
			break;
		}
	}
	if (!m_running)
		err = 0;
	m_running = 0;
	return err;
}

uint8_t SwAkeFrameReader::isRunning() const
{
	return m_running;
}

/* ---- SwAkeProtocolBase ---- */

__attribute__((used)) SwAkeProtocolBase::SwAkeProtocolBase(
	SwAkeTcpChannel *channel, const SwAkeConfig *config,
	SwAkeStateTracker *tracker)
	: m_channel(channel), m_config(config), m_tracker(tracker), m_triple(NULL),
	  m_owner(NULL), m_reader(NULL)
{
}

__attribute__((used)) int SwAkeProtocolUnit::process()
{
	int err = 0;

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
	m_triple = new (std::nothrow) SwTripleOwner(m_channel, this);
	if (m_triple == NULL) {
		err = 2;
	} else {
		err = m_triple->init();
		if (err == 0) {
			m_owner = new (std::nothrow) SwAkeSessionOwner(m_channel,
								       m_triple);
			m_reader = new (std::nothrow) SwAkeFrameReader(m_channel,
								       this,
								       m_triple);
			if (m_owner == NULL || m_reader == NULL) {
				err = 2;
			} else {
				err = m_owner->init();
				if (err == 0)
					err = m_reader->init();
			}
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

/* answer a command the unit does not run itself: MV_CANCEL gets its own
 * response, every other known command a REJECTED response (0x81021128) */
extern "C" int swSessionCheckAndSendAltCopy(void *self, SwAkePacket *packet,
					    SwAkeSessionOwner *owner);

__attribute__((used)) int SwAkeProtocolUnit::handlePacket(
	SwAkePacket *command, uint8_t dependentNone, uint8_t exchangeKeyNone)
{
	if (m_owner == NULL)
		return 4;

	int err = 0;
	uint64_t type = command->typeMask();
	bool responded = false;

	if (type == SW_AKE_CHALLENGE_CMD || type == SW_AKE_RESPONSE_CMD ||
	    type == SW_AKE_EXCHANGE_KEY_CMD || type == SW_AKE_AKE_CANCEL_CMD ||
	    type == SW_AKE_CONTENT_KEY_REQ_CMD ||
	    type == SW_AKE_RTT_READY_CMD || type == SW_AKE_RTT_SETUP_CMD ||
	    type == SW_AKE_RTT_TEST_CMD || type == SW_AKE_RTT_VERIFY_CMD ||
	    type == SW_AKE_BG_RTT_INITIATE_CMD ||
	    type == SW_AKE_CONT_KEY_CONF_CMD || type == SW_AKE_RESPONSE2_CMD) {
	} else if (type == SW_AKE_MV_INITIATE_CMD) {
		return 1;
	} else if (type == SW_AKE_MV_INITIATE_RSP_CMD ||
		   type == SW_AKE_MV_EXCHANGE_KEY_CMD ||
		   type == SW_AKE_MV_CONT_KEY_CONF_CMD) {
	} else if (type == SW_AKE_MV_CANCEL_CMD) {
		SwAkeMvCancelCmd *cancel = static_cast<SwAkeMvCancelCmd *>(command);
		uint8_t cancelCode = 0;

		err = cancel->getCancelCode(&cancelCode);
		if (err == 0) {
			uint8_t dependent = 0;

			if (dependentNone)
				dependent = SwAkeMvCancelRsp::DEPENDENT_NONE;
			else
				dependent = SwAkeMvCancelRsp::DEPENDENT;

			SwAkeMvCancelRsp response(dependent, cancelCode);

			responded = true;
			err = swSessionCheckAndSendAltCopy(this, &response, m_owner);
		}
	} else if (type == SW_AKE_MV_FINALIZE_CMD ||
		   type == SW_AKE_MV_COMPLETE_CMD) {
	} else {
		return 1;
	}
	if (!responded) {
		SwAkeRejectedRsp response(command, SwAkeRejectedRsp::ANY_OTHER_ERROR);

		responded = true;
		err = swSessionCheckAndSendAltCopy(this, &response, m_owner);
	}
	return err;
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

__attribute__((used)) SwAkeProtocol::SwAkeProtocol(
	uint32_t sessionId, SwAkeSessionBase *session, SwAkeTcpChannel *channel,
	const SwAkeConfig *config, SwAkeStateTracker *tracker,
	SwAkeProcedureInfo *procInfo)
	: SwAkeProtocolBase(channel, config, tracker), m_sessionId(sessionId),
	  m_session(session), m_procInfo(procInfo)
{
}

__attribute__((used)) SwAkeProtocol::~SwAkeProtocol()
{
}

__attribute__((used)) SwAkeProtocolUnit::SwAkeProtocolUnit(
	SwAkeProtocolHost *host, SwAkeTcpChannel *channel,
	const SwAkeConfig *config, SwAkeStateTracker *tracker)
	: SwAkeProtocolBase(channel, config, tracker), m_host(host)
{
}

__attribute__((used)) SwAkeProtocolUnit::~SwAkeProtocolUnit()
{
}

__attribute__((used)) int SwAkeProtocolBase::readerRun()
{
	return m_reader != NULL ? m_reader->run() : 4;
}

int SwAkeProtocolBase::readerStop()
{
	if (m_reader == NULL)
		return 0;
	return m_reader->stop();
}

uint8_t SwAkeProtocolBase::readerIsRunning() const
{
	uint8_t running = 0;

	if (m_reader != NULL)
		return m_reader->isRunning();
	return running;
}

int SwAkeProtocolBase::cancel()
{
	return readerStop();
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

/* control-frame sender: answer the packet with a NOT IMPLEMENTED control
 * frame through the session owner (0x8102DDEC) */
__attribute__((used)) int SwAkeProtocolBase::sendControlFrame(SwAkePacket *packet)
{
	if (m_owner == NULL)
		return 4;

	int err = 0;
	SwAkeControlFrame frame(packet);

	err = frame.build();
	if (err == 0)
		err = swSessionSendPacketForwardCopy(m_owner, &frame);
	if (err != 0)
		err = 1039;
	return err;
}

extern "C" int swSessionCheckAndSendCopy(void *self, SwAkePacket *packet,
					 SwAkeSessionOwner *owner);

/* MV_FINALIZE response with the finalize status, content nonce and MAC
 * (0x81023EC2) */
__attribute__((used)) int SwAkeProtocolBase::sendBytePairPacket(
	uint8_t value, const uint8_t *first, const uint8_t *second)
{
	if (m_owner == NULL)
		return 4;

	int err = 0;
	SwAkeMvFinalizeRsp response(value, first, second);

	err = swSessionCheckAndSendCopy(this, &response, m_owner);
	return err;
}

/* MV_CONT_KEY_CONF response, only for an MV_CONT_KEY_CONF command
 * (0x81024014) */
__attribute__((used)) int SwAkeProtocolBase::sendMoveTriplePacket(
	SwAkePacket *source, const uint8_t *first, const uint8_t *second,
	const uint8_t *third, uint8_t flags)
{
	if (m_owner == NULL)
		return 4;

	int err = 0;

	if (source->typeMask() == SW_AKE_MV_CONT_KEY_CONF_CMD) {
		SwAkeMvContKeyConfRsp response(first, second, third, flags);

		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else {
		return 1;
	}
	return err;
}

/* status response to a STATUS command (0x8102DC72) */
__attribute__((used)) int SwAkeProtocolBase::sendRttSetupResponse(
	SwAkePacket *source, uint8_t subfnParam)
{
	if (m_owner == NULL)
		return 4;

	int err = 0;
	uint64_t type = source->typeMask();
	SwAkePacket *response = NULL;

	if (type == SW_AKE_STATUS_CMD) {
		response = new (std::nothrow) SwAkeStatusRsp(
			m_config->akeProcedure(), m_config->exchangeKeyType(),
			subfnParam);
	} else {
		err = 1;
	}
	if (err == 0 && response == NULL)
		err = 2;
	if (err == 0) {
		err = response->build();
		if (err == 0)
			err = swSessionSendPacketCopy(m_owner, response);
	}
	if (response != NULL) {
		delete response;
		response = NULL;
	}
	return err;
}

/* REJECTED response to a command (0x8102DE62) */
__attribute__((used)) int SwAkeProtocolBase::sendStatusResponse(
	SwAkePacket *source, uint8_t procedureFlags)
{
	if (m_owner == NULL)
		return 4;

	int err = 0;
	SwAkeRejectedRsp response(source, procedureFlags);

	err = response.build();
	if (err == 0)
		err = swSessionSendPacketCopy(m_owner, &response);
	if (err != 0)
		err = 1038;
	return err;
}

__attribute__((used)) int SwAkeProtocol::process()
{
	int err = 0;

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
	m_triple = new (std::nothrow) SwTripleOwner(m_channel, this);
	if (m_triple == NULL) {
		err = 2;
	} else {
		err = m_triple->init();
		if (err == 0) {
			m_owner = new (std::nothrow) SwAkeSessionOwner(m_channel,
								       m_triple);
			m_reader = new (std::nothrow) SwAkeFrameReader(m_channel,
								       this,
								       m_triple);
			if (m_owner == NULL || m_reader == NULL) {
				err = 2;
			} else {
				err = m_owner->init();
				if (err == 0)
					err = m_reader->init();
			}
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

/* ---- SwAkePacket ---- */

SwAkePacket::SwAkePacket(uint64_t typeMask, uint16_t length, uint8_t ctype,
			 uint8_t subfunction, uint8_t akeProcedure,
			 uint8_t exchangeKey, uint8_t dependent,
			 uint8_t akeLabel, uint8_t number, uint8_t status,
			 uint8_t type, uint8_t reserved, uint8_t category,
			 uint8_t akeId)
	: SwAkeFrameBase(0, length, ctype, type, reserved),
	  m_typeMask(typeMask),
	  m_category(category),
	  m_akeId(akeId),
	  m_subfunction(subfunction),
	  m_akeProcedure(akeProcedure),
	  m_exchangeKey(exchangeKey),
	  m_dependent(dependent),
	  m_akeLabel(akeLabel),
	  m_number(number),
	  m_status(status),
	  m_akeHeader(NULL)
{
}

int SwAkePacket::buildAkeHeader()
{
	int err = 0;

	if (m_akeHeader != NULL) {
		delete[] m_akeHeader;
		m_akeHeader = NULL;
	}
	m_akeHeader = new (std::nothrow) uint8_t[7];
	if (m_akeHeader == NULL) {
		err = 2;
	} else {
		memset(m_akeHeader, 0, 7);
		m_akeHeader[0] = (m_category << 4) | (m_akeId & 0xF);
		m_akeHeader[1] = m_subfunction;
		m_akeHeader[2] = m_akeProcedure;
		m_akeHeader[3] = m_exchangeKey;
		m_akeHeader[4] = m_dependent;
		m_akeHeader[5] = m_akeLabel;
		m_akeHeader[6] = (m_number << 4) | (m_status & 0xF);
	}
	if (err != 0 && m_akeHeader != NULL) {
		delete[] m_akeHeader;
		m_akeHeader = NULL;
	}
	return err;
}

int SwAkePacket::parseAkeHeader(const uint8_t *data, uint32_t size)
{
	if (data == NULL)
		return 5;
	if (size < 7)
		return 5;

	int err = 0;

	if (m_akeHeader != NULL) {
		delete[] m_akeHeader;
		m_akeHeader = NULL;
	}
	m_akeHeader = new (std::nothrow) uint8_t[7];
	if (m_akeHeader == NULL) {
		err = 2;
	} else {
		memcpy(m_akeHeader, data, 7);
		m_category = data[0] >> 4;
		m_akeId = data[0] & 0xF;
		m_subfunction = data[1];
		m_akeProcedure = data[2];
		m_exchangeKey = data[3];
		m_dependent = data[4];
		m_akeLabel = data[5];
		m_number = data[6] >> 4;
		m_status = data[6] & 0xF;
	}
	if (err != 0 && m_akeHeader != NULL) {
		delete[] m_akeHeader;
		m_akeHeader = NULL;
	}
	return err;
}

bool SwAkePacket::isSingleBit(uint8_t value)
{
	return value == 0x01 || value == 0x02 || value == 0x04 ||
	       value == 0x08 || value == 0x10 || value == 0x20 ||
	       value == 0x40 || value == 0x80;
}

bool SwAkePacket::isVersionSupported() const
{
	uint8_t supported = 0;

	if (m_category != 0 || m_akeId != 0) {
		supported = 1;
		supported = 1;
		return supported;
	}
	supported = 1;
	return supported;
}

int SwAkePacket::getAkeHeader(void *out, uint32_t *offset) const
{
	if (out == NULL)
		return 5;
	if (m_akeHeader == NULL)
		return 4;
	memcpy(out, m_akeHeader, 7);
	*offset += 7;
	return 0;
}

SwAkePacket::~SwAkePacket()
{
	delete[] m_akeHeader;
}

int SwAkePacket::getAkeHeader(void *out) const
{
	if (out == NULL)
		return 5;
	if (m_akeHeader == NULL)
		return 4;

	int err = 0;

	memcpy(out, m_akeHeader, 7);
	return err;
}

uint64_t SwAkePacket::typeMask() const
{
	return m_typeMask;
}

uint8_t SwAkePacket::category() const
{
	return m_category;
}

uint8_t SwAkePacket::akeId() const
{
	return m_akeId;
}

uint8_t SwAkePacket::subfunction() const
{
	return m_subfunction;
}

uint8_t SwAkePacket::akeProcedure() const
{
	return m_akeProcedure;
}

uint8_t SwAkePacket::exchangeKey() const
{
	return m_exchangeKey;
}

uint8_t SwAkePacket::dependent() const
{
	return m_dependent;
}

uint8_t SwAkePacket::akeLabel() const
{
	return m_akeLabel;
}

uint8_t SwAkePacket::number() const
{
	return m_number;
}

uint8_t SwAkePacket::status() const
{
	return m_status;
}

bool SwAkePacket::isCommand() const
{
	return m_typeMask == SW_AKE_CHALLENGE_CMD ||
	       m_typeMask == SW_AKE_RESPONSE_CMD ||
	       m_typeMask == SW_AKE_EXCHANGE_KEY_CMD ||
	       m_typeMask == SW_AKE_SRM_CMD ||
	       m_typeMask == SW_AKE_AKE_CANCEL_CMD ||
	       m_typeMask == SW_AKE_CONTENT_KEY_REQ_CMD ||
	       m_typeMask == SW_AKE_RTT_READY_CMD ||
	       m_typeMask == SW_AKE_RTT_SETUP_CMD ||
	       m_typeMask == SW_AKE_RTT_TEST_CMD ||
	       m_typeMask == SW_AKE_RTT_VERIFY_CMD ||
	       m_typeMask == SW_AKE_BG_RTT_INITIATE_CMD ||
	       m_typeMask == SW_AKE_CONT_KEY_CONF_CMD ||
	       m_typeMask == SW_AKE_RESPONSE2_CMD ||
	       m_typeMask == SW_AKE_CAPABILITY_REQ_CMD ||
	       m_typeMask == SW_AKE_MV_INITIATE_CMD ||
	       m_typeMask == SW_AKE_MV_INITIATE_RSP_CMD ||
	       m_typeMask == SW_AKE_MV_EXCHANGE_KEY_CMD ||
	       m_typeMask == SW_AKE_MV_CONT_KEY_CONF_CMD ||
	       m_typeMask == SW_AKE_MV_CANCEL_CMD ||
	       m_typeMask == SW_AKE_MV_FINALIZE_CMD ||
	       m_typeMask == SW_AKE_MV_COMPLETE_CMD;
}

bool SwAkePacket::isStatusCommand() const
{
	return m_typeMask == SW_AKE_STATUS_CMD;
}

bool SwAkePacket::isResponse() const
{
	return m_typeMask == SW_AKE_CHALLENGE_RSP ||
	       m_typeMask == SW_AKE_RESPONSE_RSP ||
	       m_typeMask == SW_AKE_EXCHANGE_KEY_RSP ||
	       m_typeMask == SW_AKE_SRM_RSP ||
	       m_typeMask == SW_AKE_AKE_CANCEL_RSP ||
	       m_typeMask == SW_AKE_CONTENT_KEY_REQ_RSP ||
	       m_typeMask == SW_AKE_STATUS_RSP ||
	       m_typeMask == SW_AKE_RTT_READY_RSP ||
	       m_typeMask == SW_AKE_RTT_SETUP_RSP ||
	       m_typeMask == SW_AKE_RTT_TEST_RSP ||
	       m_typeMask == SW_AKE_RTT_VERIFY_RSP ||
	       m_typeMask == SW_AKE_BG_RTT_INITIATE_RSP ||
	       m_typeMask == SW_AKE_CONT_KEY_CONF_RSP ||
	       m_typeMask == SW_AKE_RESPONSE2_RSP ||
	       m_typeMask == SW_AKE_CAPABILITY_REQ_RSP ||
	       m_typeMask == SW_AKE_MV_INITIATE_RSP_RSP ||
	       m_typeMask == SW_AKE_MV_EXCHANGE_KEY_RSP ||
	       m_typeMask == SW_AKE_MV_CONT_KEY_CONF_RSP ||
	       m_typeMask == SW_AKE_MV_CANCEL_RSP ||
	       m_typeMask == SW_AKE_MV_FINALIZE_RSP ||
	       m_typeMask == SW_AKE_MV_COMPLETE_RSP;
}

bool SwAkePacket::isRejectedResponse() const
{
	return m_typeMask == SW_AKE_REJECTED_RSP;
}

bool SwAkePacket::isContKeyConfResponse() const
{
	return m_typeMask == SW_AKE_CONT_KEY_CONF_RSP;
}

bool SwAkePacket::isMvContKeyConfResponse() const
{
	return m_typeMask == SW_AKE_MV_CONT_KEY_CONF_RSP;
}

SwString SwAkePacket::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeFrameBase ---- */

SwAkeFrameBase::SwAkeFrameBase(uint32_t kind, uint16_t length, uint8_t ctype,
			       uint8_t type, uint8_t reserved)
	: m_kind(kind), m_type(type), m_length(length), m_reserved(reserved),
	  m_ctype(ctype), m_frameHeader(NULL)
{
}

int SwAkeFrameBase::buildFrameHeader()
{
	int err = 0;
	uint16_t length;

	if (m_frameHeader != NULL) {
		delete[] m_frameHeader;
		m_frameHeader = NULL;
	}
	m_frameHeader = new (std::nothrow) uint8_t[4];
	if (m_frameHeader == NULL) {
		err = 2;
	} else {
		memset(m_frameHeader, 0, 4);
		m_frameHeader[0] = m_type;
		length = swHtons(m_length);
		memcpy(m_frameHeader + 1, &length, 2);
		m_frameHeader[3] = (m_reserved << 4) | (m_ctype & 0xF);
	}
	if (err != 0 && m_frameHeader != NULL) {
		delete[] m_frameHeader;
		m_frameHeader = NULL;
	}
	return err;
}

int SwAkeFrameBase::parseFrameHeader(const uint8_t *data, uint32_t size)
{
	if (data == NULL)
		return 5;
	if (size < 4)
		return 5;

	int err = 0;

	if (m_frameHeader != NULL) {
		delete[] m_frameHeader;
		m_frameHeader = NULL;
	}
	m_frameHeader = new (std::nothrow) uint8_t[4];
	if (m_frameHeader == NULL) {
		err = 2;
	} else {
		memcpy(m_frameHeader, data, 4);
		m_type = data[0];
		memcpy(&m_length, data + 1, 2);
		m_length = swNtohs(m_length);
		m_reserved = data[3] >> 4;
		m_ctype = data[3] & 0xF;
	}
	if (err != 0 && m_frameHeader != NULL) {
		delete[] m_frameHeader;
		m_frameHeader = NULL;
	}
	return err;
}

int SwAkeFrameBase::getFrameHeader(void *out, uint32_t *offset) const
{
	if (out == NULL)
		return 5;
	if (m_frameHeader == NULL)
		return 4;
	memcpy(out, m_frameHeader, 4);
	*offset += 4;
	return 0;
}

bool SwAkeFrameBase::hasFrameHeader() const
{
	return m_frameHeader != NULL;
}

SwAkeFrameBase::~SwAkeFrameBase()
{
	delete[] m_frameHeader;
}

int SwAkeFrameBase::create(SwAkeFrameBase **out, const uint8_t *data,
			   uint32_t size)
{
	if (out == NULL)
		return 5;
	*out = NULL;
	if (data == NULL)
		return 5;
	if (size < 4)
		return 5;

	uint16_t length = 0;

	memcpy(&length, data + 1, 2);
	length = swNtohs(length);
	if (length + 3 != size)
		return 1;

	int err = 0;
	uint8_t reserved = (data[3] >> 4) & 0xF;
	uint8_t ctype = data[3] & 0xF;

	if (length == 0) {
		err = 1;
	} else if (length == 1 || length == 2) {
		if (reserved == 0) {
			if (SwAkeCommand::CTYPE == ctype ||
			    SwAkeStatusCmd::CTYPE == ctype) {
				err = 1006;
			} else if (SwAkeControlFrame::CTYPE == ctype) {
				*out = new (std::nothrow) SwAkeControlFrame(data, size);
				err = 0;
			} else if (SwAkeResponse::CTYPE == ctype ||
				   SwAkeRejectedRsp::CTYPE == ctype ||
				   SwAkeStatusRsp::CTYPE == ctype) {
				err = 1008;
			} else {
				err = 1;
			}
		} else {
			err = 1;
		}
	} else if (reserved == 0) {
		uint8_t subfunction = data[5];

		if (SwAkeCommand::CTYPE == ctype) {
			err = 1006;
			if (SwAkeChallengeCmd::SUBFUNCTION == subfunction) {
				if (SwAkeChallengeCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeChallengeCmd(data, size);
					err = 0;
				}
			} else if (SwAkeResponseCmd::SUBFUNCTION == subfunction) {
				if (SwAkeResponseCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeResponseCmd(data, size);
					err = 0;
				}
			} else if (SwAkeExchangeKeyCmd::SUBFUNCTION == subfunction) {
				if (SwAkeExchangeKeyCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeExchangeKeyCmd(data, size);
					err = 0;
				}
			} else if (SwAkeSrmCmd::SUBFUNCTION == subfunction) {
				*out = new (std::nothrow) SwAkeSrmCmd(data, size);
				err = 0;
			} else if (SwAkeCancelCmd::SUBFUNCTION == subfunction) {
				if (SwAkeCancelCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeCancelCmd(data, size);
					err = 0;
				}
			} else if (SwAkeContentKeyReqCmd::SUBFUNCTION == subfunction) {
				if (SwAkeContentKeyReqCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeContentKeyReqCmd(data, size);
					err = 0;
				}
			} else if (SwAkeRttReadyCmd::SUBFUNCTION == subfunction) {
				if (SwAkeRttReadyCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttReadyCmd(data, size);
					err = 0;
				}
			} else if (SwAkeRttSetupCmd::SUBFUNCTION == subfunction) {
				if (SwAkeRttSetupCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttSetupCmd(data, size);
					err = 0;
				}
			} else if (SwAkeRttTestCmd::SUBFUNCTION == subfunction) {
				if (SwAkeRttTestCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttTestCmd(data, size);
					err = 0;
				}
			} else if (SwAkeRttVerifyCmd::SUBFUNCTION == subfunction) {
				if (SwAkeRttVerifyCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttVerifyCmd(data, size);
					err = 0;
				}
			} else if (SwAkeBgRttInitiateCmd::SUBFUNCTION == subfunction) {
				if (SwAkeBgRttInitiateCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeBgRttInitiateCmd(data, size);
					err = 0;
				}
			} else if (SwAkeContKeyConfCmd::SUBFUNCTION == subfunction) {
				if (SwAkeContKeyConfCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeContKeyConfCmd(data, size);
					err = 0;
				}
			} else if (SwAkeResponse2Cmd::SUBFUNCTION == subfunction) {
				if (SwAkeResponse2Cmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeResponse2Cmd(data, size);
					err = 0;
				}
			} else if (SwAkeCapabilityReqCmd::SUBFUNCTION == subfunction) {
				if (SwAkeCapabilityReqCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeCapabilityReqCmd(data, size);
					err = 0;
				}
			} else if (SwAkeMvInitiateCmd::SUBFUNCTION == subfunction) {
				if (SwAkeMvInitiateCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvInitiateCmd(data, size);
					err = 0;
				}
			} else if (SwAkeMvInitiateRspCmd::SUBFUNCTION == subfunction) {
				if (SwAkeMvInitiateRspCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvInitiateRspCmd(data, size);
					err = 0;
				}
			} else if (SwAkeMvExchangeKeyCmd::SUBFUNCTION == subfunction) {
				if (SwAkeMvExchangeKeyCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvExchangeKeyCmd(data, size);
					err = 0;
				}
			} else if (SwAkeMvContKeyConfCmd::SUBFUNCTION == subfunction) {
				if (SwAkeMvContKeyConfCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvContKeyConfCmd(data, size);
					err = 0;
				}
			} else if (SwAkeMvCancelCmd::SUBFUNCTION == subfunction) {
				if (SwAkeMvCancelCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvCancelCmd(data, size);
					err = 0;
				}
			} else if (SwAkeMvFinalizeCmd::SUBFUNCTION == subfunction) {
				if (SwAkeMvFinalizeCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvFinalizeCmd(data, size);
					err = 0;
				}
			} else if (SwAkeMvCompleteCmd::SUBFUNCTION == subfunction) {
				if (SwAkeMvCompleteCmd::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvCompleteCmd(data, size);
					err = 0;
				}
			} else {
				err = 1007;
			}
		} else if (SwAkeStatusCmd::CTYPE == ctype) {
			err = 1006;
			if (SwAkeStatusCmd::LENGTH == length) {
				*out = new (std::nothrow) SwAkeStatusCmd(data, size);
				err = 0;
			}
		} else if (SwAkeControlFrame::CTYPE == ctype) {
			*out = new (std::nothrow) SwAkeControlFrame(data, size);
			err = 0;
		} else if (SwAkeResponse::CTYPE == ctype) {
			err = 1008;
			if (SwAkeChallengeRsp::SUBFUNCTION == subfunction) {
				if (SwAkeChallengeRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeChallengeRsp(data, size);
					err = 0;
				}
			} else if (SwAkeResponseRsp::SUBFUNCTION == subfunction) {
				if (SwAkeResponseRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeResponseRsp(data, size);
					err = 0;
				}
			} else if (SwAkeExchangeKeyRsp::SUBFUNCTION == subfunction) {
				if (SwAkeExchangeKeyRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeExchangeKeyRsp(data, size);
					err = 0;
				}
			} else if (SwAkeSrmRsp::SUBFUNCTION == subfunction) {
				if (SwAkeSrmRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeSrmRsp(data, size);
					err = 0;
				}
			} else if (SwAkeCancelRsp::SUBFUNCTION == subfunction) {
				if (SwAkeCancelRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeCancelRsp(data, size);
					err = 0;
				}
			} else if (SwAkeContentKeyReqRsp::SUBFUNCTION == subfunction) {
				if (SwAkeContentKeyReqRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeContentKeyReqRsp(data, size);
					err = 0;
				}
			} else if (SwAkeRttReadyRsp::SUBFUNCTION == subfunction) {
				if (SwAkeRttReadyRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttReadyRsp(data, size);
					err = 0;
				}
			} else if (SwAkeRttSetupRsp::SUBFUNCTION == subfunction) {
				if (SwAkeRttSetupRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttSetupRsp(data, size);
					err = 0;
				}
			} else if (SwAkeRttTestRsp::SUBFUNCTION == subfunction) {
				if (SwAkeRttTestRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttTestRsp(data, size);
					err = 0;
				}
			} else if (SwAkeRttVerifyRsp::SUBFUNCTION == subfunction) {
				if (SwAkeRttVerifyRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeRttVerifyRsp(data, size);
					err = 0;
				}
			} else if (SwAkeBgRttInitiateRsp::SUBFUNCTION == subfunction) {
				if (SwAkeBgRttInitiateRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeBgRttInitiateRsp(data, size);
					err = 0;
				}
			} else if (SwAkeContKeyConfRsp::SUBFUNCTION == subfunction) {
				if (SwAkeContKeyConfRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeContKeyConfRsp(data, size);
					err = 0;
				}
			} else if (SwAkeResponse2Rsp::SUBFUNCTION == subfunction) {
				if (SwAkeResponse2Rsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeResponse2Rsp(data, size);
					err = 0;
				}
			} else if (SwAkeCapabilityReqRsp::SUBFUNCTION == subfunction) {
				if (SwAkeCapabilityReqRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeCapabilityReqRsp(data, size);
					err = 0;
				}
			} else if (SwAkeMvInitiateRspRsp::SUBFUNCTION == subfunction) {
				if (SwAkeMvInitiateRspRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvInitiateRspRsp(data, size);
					err = 0;
				}
			} else if (SwAkeMvExchangeKeyRsp::SUBFUNCTION == subfunction) {
				if (SwAkeMvExchangeKeyRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvExchangeKeyRsp(data, size);
					err = 0;
				}
			} else if (SwAkeMvContKeyConfRsp::SUBFUNCTION == subfunction) {
				if (SwAkeMvContKeyConfRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvContKeyConfRsp(data, size);
					err = 0;
				}
			} else if (SwAkeMvCancelRsp::SUBFUNCTION == subfunction) {
				if (SwAkeMvCancelRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvCancelRsp(data, size);
					err = 0;
				}
			} else if (SwAkeMvFinalizeRsp::SUBFUNCTION == subfunction) {
				if (SwAkeMvFinalizeRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvFinalizeRsp(data, size);
					err = 0;
				}
			} else if (SwAkeMvCompleteRsp::SUBFUNCTION == subfunction) {
				if (SwAkeMvCompleteRsp::LENGTH == length) {
					*out = new (std::nothrow) SwAkeMvCompleteRsp(data, size);
					err = 0;
				}
			} else {
				err = 1009;
			}
		} else if (SwAkeRejectedRsp::CTYPE == ctype) {
			err = 1008;
			if (SwAkeRejectedRsp::LENGTH == length) {
				*out = new (std::nothrow) SwAkeRejectedRsp(data, size);
				err = 0;
			}
		} else if (SwAkeStatusRsp::CTYPE == ctype) {
			err = 1008;
			if (SwAkeStatusRsp::LENGTH == length) {
				*out = new (std::nothrow) SwAkeStatusRsp(data, size);
				err = 0;
			}
		} else {
			err = 1;
		}
	} else {
		err = 1;
	}
	if (err == 0) {
		if (*out == NULL)
			err = 2;
		else
			err = (*out)->parse();
	} else if (err != 1006 && err != 1007 && err != 1008 && err != 1009) {
		/* Sony's log of an unexpected frame is compiled out */
	}
	return err;
}

int SwAkeFrameBase::getFrameHeader(void *out) const
{
	if (out == NULL)
		return 5;
	if (m_frameHeader == NULL)
		return 4;

	int err = 0;

	memcpy(out, m_frameHeader, 4);
	return err;
}

uint8_t SwAkeFrameBase::type() const
{
	return m_type;
}

uint16_t SwAkeFrameBase::length() const
{
	return m_length;
}

uint8_t SwAkeFrameBase::reserved() const
{
	return m_reserved;
}

uint8_t SwAkeFrameBase::ctype() const
{
	return m_ctype;
}

bool SwAkeFrameBase::isAkeFrame() const
{
	return m_kind == 0;
}

bool SwAkeFrameBase::isControlFrame() const
{
	return m_kind == 1;
}

bool SwAkeFrameBase::isValidCtype(uint8_t value)
{
	uint8_t ctype = value & 0xF;

	return ctype == SW_AKE_CTYPE_CONTROL ||
	       ctype == SW_AKE_CTYPE_STATUS ||
	       ctype == SW_AKE_RESPONSE_NOT_IMPLEMENTED ||
	       ctype == SW_AKE_RESPONSE_ACCEPTED ||
	       ctype == SW_AKE_RESPONSE_REJECTED ||
	       ctype == SW_AKE_RESPONSE_STABLE;
}

bool SwAkeFrameBase::isCommandType() const
{
	return m_ctype == SW_AKE_CTYPE_CONTROL ||
	       m_ctype == SW_AKE_CTYPE_STATUS;
}

bool SwAkeFrameBase::isResponseType() const
{
	return m_ctype == SW_AKE_RESPONSE_NOT_IMPLEMENTED ||
	       m_ctype == SW_AKE_RESPONSE_ACCEPTED ||
	       m_ctype == SW_AKE_RESPONSE_REJECTED ||
	       m_ctype == SW_AKE_RESPONSE_STABLE;
}

SwString SwAkeFrameBase::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeCommand ---- */

SwAkeCommand::SwAkeCommand(uint64_t typeMask, uint16_t length,
		uint8_t subfunction, uint8_t akeProcedure,
		uint8_t exchangeKey, uint8_t dependent,
		uint8_t akeLabel, uint8_t type, uint8_t reserved,
		uint8_t ctype, uint8_t category, uint8_t akeId,
		uint8_t number, uint8_t status)
	: SwAkePacket(typeMask, length, ctype, subfunction, akeProcedure,
		      exchangeKey, dependent, akeLabel, number, status,
		      type, reserved, category, akeId)
{
}

/* a command carries number 0 and status 0xF ("no information") */
bool SwAkeCommand::hasNoStatus() const
{
	return (m_number == 0 && m_status == 0xF) || g_swAkeStrictCheck == 0;
}

SwAkeCommand::~SwAkeCommand()
{
}

/* ---- SwAkeResponse ---- */

SwAkeResponse::SwAkeResponse(uint64_t typeMask, uint16_t length,
		uint8_t subfunction, uint8_t akeProcedure,
		uint8_t exchangeKey, uint8_t dependent,
		uint8_t akeLabel, uint8_t type, uint8_t reserved,
		uint8_t ctype, uint8_t category, uint8_t akeId,
		uint8_t number, uint8_t status)
	: SwAkePacket(typeMask, length, ctype, subfunction, akeProcedure,
		      exchangeKey, dependent, akeLabel, number, status,
		      type, reserved, category, akeId)
{
}

/* an accepted response carries number 0 and status 0 ("no error") */
bool SwAkeResponse::hasNoError() const
{
	return (m_number == 0 && m_status == 0) || g_swAkeStrictCheck == 0;
}

SwAkeResponse::~SwAkeResponse()
{
}

/* ---- SwAkeStatusCmd ---- */

SwAkeStatusCmd::SwAkeStatusCmd(uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkePacket(SW_AKE_STATUS_CMD, length, ctype, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, number, status, type, reserved, category, akeId),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeStatusCmd::SwAkeStatusCmd(const uint8_t *data, uint32_t size)
	: SwAkePacket(SW_AKE_STATUS_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeStatusCmd::~SwAkeStatusCmd()
{
	m_data = NULL;
}

int SwAkeStatusCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeStatusCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeStatusCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeStatusCmd::check(const SwAkeConfig *config,
		               const SwAkeProcedureInfo *procedure,
		               uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	bool valid = true;

	if (m_subfunction != 0xFF) {
		*error = 1;
		valid = false;
	}
	if (m_number != 0x0F) {
		*error = 1;
		valid = false;
	}
	if (m_status != 0x0F) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0xFF) {
		*error = 1;
		valid = false;
	}
	if (m_akeProcedure != 0xFF) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0xFF) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0xFF) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeStatusCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeStatusCmd::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeBgRttInitiateCmd ---- */

SwAkeBgRttInitiateCmd::SwAkeBgRttInitiateCmd(uint8_t dependentLow,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentHigh,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_BG_RTT_INITIATE_CMD, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeBgRttInitiateCmd::SwAkeBgRttInitiateCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_BG_RTT_INITIATE_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeBgRttInitiateCmd::~SwAkeBgRttInitiateCmd()
{
	m_data = NULL;
}

int SwAkeBgRttInitiateCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeBgRttInitiateCmd::parse()
{
	if (m_data == NULL)
		return 1;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 1;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeBgRttInitiateCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeBgRttInitiateCmd::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader != NULL)
		return 0;
	*error = 0;
	return 4;
}

int SwAkeBgRttInitiateCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeBgRttInitiateCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeBgRttInitiateCmd::dependentFlag() const
{
	return false;
}

bool SwAkeBgRttInitiateCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeBgRttInitiateCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return false;
}

/* ---- SwAkeCancelCmd ---- */

SwAkeCancelCmd::SwAkeCancelCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentLow,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependentHigh,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_AKE_CANCEL_CMD, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeCancelCmd::SwAkeCancelCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_AKE_CANCEL_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeCancelCmd::~SwAkeCancelCmd()
{
	m_data = NULL;
}

int SwAkeCancelCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeCancelCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeCancelCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeCancelCmd::check(const SwAkeConfig *config,
		               const SwAkeProcedureInfo *procedure,
		               uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		valid = false;
	}
	if (procedure->exchangeKeyType() != m_exchangeKey) {
		*error = 2;
		valid = false;
	}
	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) != 0) {
			*error = 1;
			valid = false;
		}
	} else if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	bool labelOk = true;

	if (procedure->akeLabel() != m_akeLabel) {
		*error = 2;
		labelOk = false;
	}
	if (labelOk) {
		if (valid) {
			*accepted = 1;
			*error = 0;
		} else if (g_swAkeStrictCheck != 0) {
			*accepted = 0;
		} else {
			*accepted = 1;
			*error = 0;
		}
	} else {
		*accepted = 0;
	}
	return 0;
}

int SwAkeCancelCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeCancelCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeCancelCmd::dependentFlag() const
{
	return false;
}

bool SwAkeCancelCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeCancelCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return true;
}

/* ---- SwAkeMvInitiateCmd ---- */

SwAkeMvInitiateCmd::SwAkeMvInitiateCmd(uint8_t akeLabel,
	const uint8_t *moveData,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t number,
	uint8_t status,
	uint8_t moveFlag,
	uint32_t moveValue)
	: SwAkeCommand(SW_AKE_MV_INITIATE_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_moveFlag(moveFlag),
	  m_moveValue(moveValue & 0x7FFFFFFF),
	  m_moveData(moveData),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvInitiateCmd::SwAkeMvInitiateCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_MV_INITIATE_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_moveFlag(1),
	  m_moveValue(0),
	  m_moveData(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvInitiateCmd::~SwAkeMvInitiateCmd()
{
	m_moveData = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvInitiateCmd::build()
{
	int err;

	if (m_moveData == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[44];
	if (m_body == NULL) {
		err = 2;
	} else {
		uint32_t value;
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			if (m_moveFlag != 0)
				value = swHtonl(m_moveValue | 0x80000000);
			else
				value = swHtonl(m_moveValue & 0x7FFFFFFF);
			memcpy(m_body, &value, 4);
			memcpy(m_body + 4, m_moveData, 40);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvInitiateCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 44 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[44];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 44);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvInitiateCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 44;
	return 0;
}

int SwAkeMvInitiateCmd::check(const SwAkeConfig *config,
		                   const SwAkeProcedureInfo *procedure,
		                   uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool flagsOk = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		flagsOk = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		flagsOk = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		flagsOk = false;
	}
	bool labelOk = true;

	if (procedure->akeLabel() != m_akeLabel) {
		*error = 2;
		labelOk = false;
	}
	if (labelOk) {
		if (flagsOk) {
			*accepted = 1;
			*error = 0;
		} else if (g_swAkeStrictCheck != 0) {
			*accepted = 0;
		} else {
			*accepted = 1;
			*error = 0;
		}
	} else {
		*accepted = 0;
	}
	return 0;
}

int SwAkeMvInitiateCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 44);
		*size += 44;
	}
	return err;
}

uint8_t SwAkeMvInitiateCmd::moveFlag() const
{
	return m_moveFlag;
}

int SwAkeMvInitiateCmd::getMoveInfo(void *value, void *data) const
{
	if (value == NULL || data == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	memcpy(value, m_body, 4);
	memcpy(data, m_body + 4, 40);
	return 0;
}

SwString SwAkeMvInitiateCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeMvInitiateCmd::dependentFlag() const
{
	return false;
}

bool SwAkeMvInitiateCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeMvInitiateCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return false;
}

/* ---- SwAkeCapabilityReqCmd ---- */

SwAkeCapabilityReqCmd::SwAkeCapabilityReqCmd(uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentHigh,
	uint8_t dependentLow,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_CAPABILITY_REQ_CMD, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeCapabilityReqCmd::SwAkeCapabilityReqCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_CAPABILITY_REQ_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeCapabilityReqCmd::~SwAkeCapabilityReqCmd()
{
	m_data = NULL;
}

int SwAkeCapabilityReqCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeCapabilityReqCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeCapabilityReqCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeCapabilityReqCmd::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeCapabilityReqCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeCapabilityReqCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeCapabilityReqCmd::dependentFlag() const
{
	return false;
}

bool SwAkeCapabilityReqCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeCapabilityReqCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeChallengeCmd ---- */

SwAkeChallengeCmd::SwAkeChallengeCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentLow,
	uint8_t akeLabel,
	const uint8_t *nonce,
	const uint8_t *certificate,
	uint32_t certificateLength,
	uint8_t type,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependentHigh,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_CHALLENGE_CMD, g_swAkeControlLength + certificateLength + 16, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_nonce(nonce),
	  m_certificate(certificate),
	  m_certificateLength(certificateLength),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL),
	  m_bodyLength(0)
{
}

SwAkeChallengeCmd::SwAkeChallengeCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_CHALLENGE_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_nonce(NULL),
	  m_certificate(NULL),
	  m_certificateLength(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL),
	  m_bodyLength(0)
{
}

SwAkeChallengeCmd::~SwAkeChallengeCmd()
{
	m_nonce = NULL;
	m_certificate = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeChallengeCmd::build()
{
	int err;

	if (m_nonce == NULL || m_certificate == NULL)
		return 1;
	if (m_certificateLength != 88)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_bodyLength = 104;
	m_body = new (std::nothrow) uint8_t[m_bodyLength];
	if (m_body == NULL)
		return 2;
	err = buildFrameHeader();
	if (err == 0) {
		err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_nonce, 16);
			memcpy(m_body + 16, m_certificate, m_certificateLength);
		}
	}
	if (err != 0) {
		if (m_body != NULL) {
			delete[] m_body;
			m_body = NULL;
		}
		m_bodyLength = 0;
	}
	return err;
}

int SwAkeChallengeCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 104 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_bodyLength = 104;
	m_body = new (std::nothrow) uint8_t[m_bodyLength];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, m_bodyLength);
		}
	}
	if (err != 0) {
		if (m_body != NULL) {
			delete[] m_body;
			m_body = NULL;
		}
		m_bodyLength = 0;
	}
	return err;
}

int SwAkeChallengeCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = m_bodyLength;
	return 0;
}

int SwAkeChallengeCmd::check(const SwAkeConfig *config,
		                  const SwAkeProcedureInfo *procedure,
		                  uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if (config->versionFlag() != 0) {
		if (procedure->akeProcedure() != m_akeProcedure) {
			*error = 2;
			valid = false;
		}
		if (procedure->exchangeKeyType() != m_exchangeKey) {
			*error = 2;
			valid = false;
		}
		if ((m_dependent & 1) != 0) {
			*error = 1;
			valid = false;
		}
		bool labelOk = true;

		if (procedure->akeLabel() != m_akeLabel) {
			*error = 2;
			labelOk = false;
		}
		if (labelOk) {
			if (valid) {
				*accepted = 1;
				*error = 0;
			} else if (g_swAkeStrictCheck != 0) {
				*accepted = 0;
			} else {
				*accepted = 1;
				*error = 0;
			}
		} else {
			*accepted = 0;
		}
	} else {
		bool procOk = true;

		if ((config->akeProcedure() & m_akeProcedure) != m_akeProcedure ||
		    !isSingleBit(m_akeProcedure)) {
			*error = 1;
			procOk = false;
		}
		if ((config->exchangeKeyType() & m_exchangeKey) != m_exchangeKey) {
			*error = 1;
			procOk = false;
		}
		if ((m_dependent & 1) == 0) {
			*error = 1;
			valid = false;
		}
		bool labelOk = true;

		if (procedure->isMove() != 0 && procedure->akeLabel() != m_akeLabel) {
			*error = 2;
			labelOk = false;
		}
		if (procOk) {
			if (labelOk) {
				if (valid) {
					*accepted = 1;
					*error = 0;
				} else if (g_swAkeStrictCheck != 0) {
					*accepted = 0;
				} else {
					*accepted = 1;
					*error = 0;
				}
			} else {
				*accepted = 0;
			}
		} else {
			*accepted = 0;
		}
	}
	return 0;
}

int SwAkeChallengeCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, m_bodyLength);
		*size += m_bodyLength;
	}
	return err;
}

SwString SwAkeChallengeCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeChallengeCmd::dependentFlag() const
{
	return (m_dependent & 1) != 0;
}

bool SwAkeChallengeCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeChallengeCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return true;
}

/* ---- SwAkeContKeyConfCmd ---- */

SwAkeContKeyConfCmd::SwAkeContKeyConfCmd(const uint8_t *counter,
	const uint8_t *contentNonce,
	const uint8_t *mac,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_CONT_KEY_CONF_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_counter(counter),
	  m_contentNonce(contentNonce),
	  m_mac(mac),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeContKeyConfCmd::SwAkeContKeyConfCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_CONT_KEY_CONF_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_counter(NULL),
	  m_contentNonce(NULL),
	  m_mac(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeContKeyConfCmd::~SwAkeContKeyConfCmd()
{
	m_counter = NULL;
	m_contentNonce = NULL;
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeContKeyConfCmd::build()
{
	int err;

	if (m_counter == NULL || m_contentNonce == NULL || m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[26];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_counter, 8);
			memcpy(m_body + 8, m_contentNonce, 8);
			memcpy(m_body + 16, m_mac, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeContKeyConfCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 26 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[26];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 26);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeContKeyConfCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 26;
	return 0;
}

int SwAkeContKeyConfCmd::check(const SwAkeConfig *config,
		                    const SwAkeProcedureInfo *procedure,
		                    uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeContKeyConfCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 26);
		*size += 26;
	}
	return err;
}

int SwAkeContKeyConfCmd::getConfirmation(void *counter, void *contentNonce, void *mac) const
{
	if (counter == NULL || contentNonce == NULL || mac == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	memcpy(counter, m_body, 8);
	memcpy(contentNonce, m_body + 8, 8);
	memcpy(mac, m_body + 16, 10);
	return 0;
}

SwString SwAkeContKeyConfCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeContKeyConfCmd::dependentFlag() const
{
	return false;
}

bool SwAkeContKeyConfCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeContKeyConfCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeContentKeyReqCmd ---- */

SwAkeContentKeyReqCmd::SwAkeContentKeyReqCmd(uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_CONTENT_KEY_REQ_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeContentKeyReqCmd::SwAkeContentKeyReqCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_CONTENT_KEY_REQ_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeContentKeyReqCmd::~SwAkeContentKeyReqCmd()
{
	m_data = NULL;
}

int SwAkeContentKeyReqCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeContentKeyReqCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeContentKeyReqCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeContentKeyReqCmd::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeContentKeyReqCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeContentKeyReqCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeContentKeyReqCmd::dependentFlag() const
{
	return false;
}

bool SwAkeContentKeyReqCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeContentKeyReqCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeExchangeKeyCmd ---- */

SwAkeExchangeKeyCmd::SwAkeExchangeKeyCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint8_t exchangeKeyLabel,
	uint8_t reservedBits,
	const uint8_t *scrambledKey,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status,
	uint8_t cipherAlgorithm)
	: SwAkeCommand(SW_AKE_EXCHANGE_KEY_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_exchangeKeyLabel(exchangeKeyLabel),
	  m_reservedBits(reservedBits),
	  m_cipherAlgorithm(cipherAlgorithm),
	  m_scrambledKey(scrambledKey),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeExchangeKeyCmd::SwAkeExchangeKeyCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_EXCHANGE_KEY_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_exchangeKeyLabel(0),
	  m_reservedBits(0),
	  m_cipherAlgorithm(0),
	  m_scrambledKey(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeExchangeKeyCmd::~SwAkeExchangeKeyCmd()
{
	m_scrambledKey = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeExchangeKeyCmd::build()
{
	int err;

	if (m_scrambledKey == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[14];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_exchangeKeyLabel;
			m_body[1] = (m_reservedBits << 4) | (m_cipherAlgorithm & 0xF);
			memcpy(m_body + 2, m_scrambledKey, 12);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeExchangeKeyCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 14 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[14];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 14);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeExchangeKeyCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 14;
	return 0;
}

int SwAkeExchangeKeyCmd::check(const SwAkeConfig *config,
		                    const SwAkeProcedureInfo *procedure,
		                    uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool procOk = true;
	bool keyOk = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		procOk = false;
	}
	if ((procedure->exchangeKeyType() & m_exchangeKey) != m_exchangeKey || !isSingleBit(m_exchangeKey)) {
		*error = 2;
		keyOk = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		procOk = false;
	}
	bool labelOk = true;

	if (procedure->akeLabel() != m_akeLabel) {
		*error = 2;
		labelOk = false;
	}
	if (keyOk && labelOk) {
		if (procOk) {
			*accepted = 1;
			*error = 0;
		} else if (g_swAkeStrictCheck != 0) {
			*accepted = 0;
		} else {
			*accepted = 1;
			*error = 0;
		}
	} else {
		*accepted = 0;
	}
	return 0;
}

int SwAkeExchangeKeyCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 14);
		*size += 14;
	}
	return err;
}

SwString SwAkeExchangeKeyCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeExchangeKeyCmd::dependentFlag() const
{
	return false;
}

bool SwAkeExchangeKeyCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeExchangeKeyCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole != 0;
}

/* ---- SwAkeMvCancelCmd ---- */

SwAkeMvCancelCmd::SwAkeMvCancelCmd(uint8_t dependentLow,
	uint8_t cancelCode,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentHigh,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_MV_CANCEL_CMD, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_cancelCode(cancelCode),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvCancelCmd::SwAkeMvCancelCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_MV_CANCEL_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_cancelCode(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvCancelCmd::~SwAkeMvCancelCmd()
{
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvCancelCmd::build()
{
	int err;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_cancelCode;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCancelCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCancelCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 1;
	return 0;
}

int SwAkeMvCancelCmd::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) != 0) {
			*error = 1;
			valid = false;
		}
	} else if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeMvCancelCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 1);
		*size += 1;
	}
	return err;
}

int SwAkeMvCancelCmd::getCancelCode(uint8_t *cancelCode) const
{
	if (m_body == NULL)
		return 4;
	*cancelCode = m_body[0];
	return 0;
}

SwString SwAkeMvCancelCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeMvCancelCmd::dependentFlag() const
{
	return false;
}

bool SwAkeMvCancelCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeMvCancelCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return true;
}

/* ---- SwAkeMvContKeyConfCmd ---- */

SwAkeMvContKeyConfCmd::SwAkeMvContKeyConfCmd(const uint8_t *counter,
	const uint8_t *contentNonce,
	const uint8_t *mac,
	uint8_t moveFlag,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_MV_CONT_KEY_CONF_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_counter(counter),
	  m_contentNonce(contentNonce),
	  m_mac(mac),
	  m_moveFlag(moveFlag),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvContKeyConfCmd::SwAkeMvContKeyConfCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_MV_CONT_KEY_CONF_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_counter(NULL),
	  m_contentNonce(NULL),
	  m_mac(NULL),
	  m_moveFlag(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvContKeyConfCmd::~SwAkeMvContKeyConfCmd()
{
	m_counter = NULL;
	m_contentNonce = NULL;
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvContKeyConfCmd::build()
{
	int err;

	if (m_counter == NULL || m_contentNonce == NULL || m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[27];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_counter, 8);
			memcpy(m_body + 8, m_contentNonce, 8);
			memcpy(m_body + 16, m_mac, 10);
			m_body[26] = m_moveFlag;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvContKeyConfCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 27 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[27];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 27);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvContKeyConfCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 27;
	return 0;
}

int SwAkeMvContKeyConfCmd::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeMvContKeyConfCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 27);
		*size += 27;
	}
	return err;
}

int SwAkeMvContKeyConfCmd::getConfirmation(void *counter, void *contentNonce, void *mac,
				uint8_t *moveFlag) const
{
	if (counter == NULL || contentNonce == NULL || mac == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	memcpy(counter, m_body, 8);
	memcpy(contentNonce, m_body + 8, 8);
	memcpy(mac, m_body + 16, 10);
	*moveFlag = m_body[26];
	return 0;
}

SwString SwAkeMvContKeyConfCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeMvContKeyConfCmd::dependentFlag() const
{
	return false;
}

bool SwAkeMvContKeyConfCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeMvContKeyConfCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeMvCompleteCmd ---- */

SwAkeMvCompleteCmd::SwAkeMvCompleteCmd(uint8_t completeStatus,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_MV_COMPLETE_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_completeStatus(completeStatus),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvCompleteCmd::SwAkeMvCompleteCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_MV_COMPLETE_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_completeStatus(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvCompleteCmd::~SwAkeMvCompleteCmd()
{
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvCompleteCmd::build()
{
	int err;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_completeStatus;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCompleteCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCompleteCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 1;
	return 0;
}

int SwAkeMvCompleteCmd::check(const SwAkeConfig *config,
		                   const SwAkeProcedureInfo *procedure,
		                   uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeMvCompleteCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 1);
		*size += 1;
	}
	return err;
}

int SwAkeMvCompleteCmd::getCompleteStatus(uint8_t *completeStatus) const
{
	if (m_body == NULL)
		return 4;
	*completeStatus = m_body[0];
	return 0;
}

SwString SwAkeMvCompleteCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeMvCompleteCmd::dependentFlag() const
{
	return false;
}

bool SwAkeMvCompleteCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeMvCompleteCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeMvExchangeKeyCmd ---- */

SwAkeMvExchangeKeyCmd::SwAkeMvExchangeKeyCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint8_t exchangeKeyLabel,
	uint8_t reservedBits,
	const uint8_t *scrambledKey,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status,
	uint8_t cipherAlgorithm)
	: SwAkeCommand(SW_AKE_MV_EXCHANGE_KEY_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_exchangeKeyLabel(exchangeKeyLabel),
	  m_reservedBits(reservedBits),
	  m_cipherAlgorithm(cipherAlgorithm),
	  m_scrambledKey(scrambledKey),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvExchangeKeyCmd::SwAkeMvExchangeKeyCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_MV_EXCHANGE_KEY_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_exchangeKeyLabel(0),
	  m_reservedBits(0),
	  m_cipherAlgorithm(0),
	  m_scrambledKey(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvExchangeKeyCmd::~SwAkeMvExchangeKeyCmd()
{
	m_scrambledKey = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvExchangeKeyCmd::build()
{
	int err;

	if (m_scrambledKey == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[14];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_exchangeKeyLabel;
			m_body[1] = (m_reservedBits << 4) | (m_cipherAlgorithm & 0xF);
			memcpy(m_body + 2, m_scrambledKey, 12);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvExchangeKeyCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 14 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[14];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 14);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvExchangeKeyCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 14;
	return 0;
}

int SwAkeMvExchangeKeyCmd::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool procOk = true;
	bool keyOk = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		procOk = false;
	}
	if ((procedure->exchangeKeyType() & m_exchangeKey) != m_exchangeKey || !isSingleBit(m_exchangeKey)) {
		*error = 2;
		keyOk = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		procOk = false;
	}
	bool labelOk = true;

	if (procedure->akeLabel() != m_akeLabel) {
		*error = 2;
		labelOk = false;
	}
	if (keyOk && labelOk) {
		if (procOk) {
			*accepted = 1;
			*error = 0;
		} else if (g_swAkeStrictCheck != 0) {
			*accepted = 0;
		} else {
			*accepted = 1;
			*error = 0;
		}
	} else {
		*accepted = 0;
	}
	return 0;
}

int SwAkeMvExchangeKeyCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 14);
		*size += 14;
	}
	return err;
}

SwString SwAkeMvExchangeKeyCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeMvExchangeKeyCmd::dependentFlag() const
{
	return false;
}

bool SwAkeMvExchangeKeyCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeMvExchangeKeyCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole != 0;
}

/* ---- SwAkeMvFinalizeCmd ---- */

SwAkeMvFinalizeCmd::SwAkeMvFinalizeCmd(uint8_t finalizeStatus,
	const uint8_t *contentNonce,
	const uint8_t *mac,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_MV_FINALIZE_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_finalizeStatus(finalizeStatus),
	  m_contentNonce(contentNonce),
	  m_mac(mac),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvFinalizeCmd::SwAkeMvFinalizeCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_MV_FINALIZE_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_finalizeStatus(0),
	  m_contentNonce(NULL),
	  m_mac(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvFinalizeCmd::~SwAkeMvFinalizeCmd()
{
	m_contentNonce = NULL;
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvFinalizeCmd::build()
{
	int err;

	if (m_contentNonce == NULL || m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[19];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_finalizeStatus;
			memcpy(m_body + 1, m_contentNonce, 8);
			memcpy(m_body + 9, m_mac, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvFinalizeCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 19 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[19];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 19);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvFinalizeCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 19;
	return 0;
}

int SwAkeMvFinalizeCmd::check(const SwAkeConfig *config,
		                   const SwAkeProcedureInfo *procedure,
		                   uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeMvFinalizeCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 19);
		*size += 19;
	}
	return err;
}

int SwAkeMvFinalizeCmd::getFinalize(uint8_t *finalizeStatus, void *contentNonce, void *mac) const
{
	if (contentNonce == NULL || mac == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*finalizeStatus = m_body[0];
	memcpy(contentNonce, m_body + 1, 8);
	memcpy(mac, m_body + 9, 10);
	return 0;
}

SwString SwAkeMvFinalizeCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeMvFinalizeCmd::dependentFlag() const
{
	return false;
}

bool SwAkeMvFinalizeCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeMvFinalizeCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeMvInitiateRspCmd ---- */

SwAkeMvInitiateRspCmd::SwAkeMvInitiateRspCmd(uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_MV_INITIATE_RSP_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeMvInitiateRspCmd::SwAkeMvInitiateRspCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_MV_INITIATE_RSP_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeMvInitiateRspCmd::~SwAkeMvInitiateRspCmd()
{
	m_data = NULL;
}

int SwAkeMvInitiateRspCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeMvInitiateRspCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeMvInitiateRspCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeMvInitiateRspCmd::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeMvInitiateRspCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeMvInitiateRspCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeMvInitiateRspCmd::dependentFlag() const
{
	return false;
}

bool SwAkeMvInitiateRspCmd::isMoveInitiateResponse() const
{
	return true;
}

bool SwAkeMvInitiateRspCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeResponseCmd ---- */

SwAkeResponseCmd::SwAkeResponseCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentLow,
	uint8_t akeLabel,
	const uint8_t *publicKey,
	uint16_t srmVersion,
	uint8_t srmGeneration,
	const uint8_t *signature,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependentHigh,
	uint8_t number,
	uint8_t status,
	uint8_t reservedBits)
	: SwAkeCommand(SW_AKE_RESPONSE_CMD, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_publicKey(publicKey),
	  m_srmVersion(srmVersion),
	  m_reservedBits(reservedBits),
	  m_srmGeneration(srmGeneration),
	  m_signature(signature),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeResponseCmd::SwAkeResponseCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_RESPONSE_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_publicKey(NULL),
	  m_srmVersion(0),
	  m_reservedBits(0),
	  m_srmGeneration(0),
	  m_signature(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeResponseCmd::~SwAkeResponseCmd()
{
	m_publicKey = NULL;
	m_signature = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeResponseCmd::build()
{
	int err;

	if (m_publicKey == NULL || m_signature == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[83];
	if (m_body == NULL) {
		err = 2;
	} else {
		uint16_t version;
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_publicKey, 40);
			version = swHtons(m_srmVersion);
			memcpy(m_body + 40, &version, 2);
			m_body[42] = (m_reservedBits << 4) | (m_srmGeneration & 0xF);
			memcpy(m_body + 43, m_signature, 40);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeResponseCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 83 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[83];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 83);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeResponseCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 83;
	return 0;
}

int SwAkeResponseCmd::getSrmInfo(uint16_t *version, uint8_t *generation) const
{
	if (m_body == NULL)
		return 4;
	memcpy(version, m_body + 40, 2);
	*version = swNtohs(*version);
	*generation = m_body[42] & 0xF;
	return 0;
}

int SwAkeResponseCmd::getSrmVersion(uint16_t *version) const
{
	if (m_body == NULL)
		return 4;
	memcpy(version, m_body + 40, 2);
	*version = swNtohs(*version);
	return 0;
}

int SwAkeResponseCmd::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		valid = false;
	}
	if (procedure->exchangeKeyType() != m_exchangeKey) {
		*error = 2;
		valid = false;
	}
	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) != 0) {
			*error = 1;
			valid = false;
		}
	} else if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	bool labelOk = true;

	if (procedure->akeLabel() != m_akeLabel) {
		*error = 2;
		labelOk = false;
	}
	if (labelOk) {
		if (valid) {
			*accepted = 1;
			*error = 0;
		} else if (g_swAkeStrictCheck != 0) {
			*accepted = 0;
		} else {
			*accepted = 1;
			*error = 0;
		}
	} else {
		*accepted = 0;
	}
	return 0;
}

int SwAkeResponseCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 83);
		*size += 83;
	}
	return err;
}

SwString SwAkeResponseCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeResponseCmd::dependentFlag() const
{
	return false;
}

bool SwAkeResponseCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeResponseCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return true;
}

/* ---- SwAkeResponse2Cmd ---- */

SwAkeResponse2Cmd::SwAkeResponse2Cmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	const uint8_t *publicKey,
	uint16_t srmVersion,
	uint8_t srmGeneration,
	uint8_t capabilityLow,
	const uint8_t *deviceId,
	const uint8_t *signature,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependentHigh,
	uint8_t dependentLow,
	uint8_t number,
	uint8_t status,
	uint8_t reservedBits,
	uint32_t capabilityHigh)
	: SwAkeCommand(SW_AKE_RESPONSE2_CMD, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_publicKey(publicKey),
	  m_srmVersion(srmVersion),
	  m_reservedBits(reservedBits),
	  m_srmGeneration(srmGeneration),
	  m_capability((capabilityHigh << 1) | (capabilityLow & 1)),
	  m_deviceId(deviceId),
	  m_signature(signature),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeResponse2Cmd::SwAkeResponse2Cmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_RESPONSE2_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_publicKey(NULL),
	  m_srmVersion(0),
	  m_reservedBits(0),
	  m_srmGeneration(0),
	  m_capability(0),
	  m_deviceId(NULL),
	  m_signature(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeResponse2Cmd::~SwAkeResponse2Cmd()
{
	m_publicKey = NULL;
	m_signature = NULL;
	m_deviceId = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeResponse2Cmd::build()
{
	int err;

	if (m_publicKey == NULL || m_deviceId == NULL || m_signature == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[92];
	if (m_body == NULL) {
		err = 2;
	} else {
		uint16_t version;
		uint32_t capability;
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_publicKey, 40);
			version = swHtons(m_srmVersion);
			memcpy(m_body + 40, &version, 2);
			m_body[42] = (m_reservedBits << 4) | (m_srmGeneration & 0xF);
			capability = swHtonl(m_capability);
			memcpy(m_body + 43, &capability, 4);
			memcpy(m_body + 47, m_deviceId, 5);
			memcpy(m_body + 52, m_signature, 40);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeResponse2Cmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 92 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[92];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 92);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeResponse2Cmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 92;
	return 0;
}

int SwAkeResponse2Cmd::getSrmInfo(uint16_t *version, uint8_t *generation) const
{
	if (m_body == NULL)
		return 4;
	memcpy(version, m_body + 40, 2);
	*version = swNtohs(*version);
	*generation = m_body[42] & 0xF;
	return 0;
}

int SwAkeResponse2Cmd::getSrmVersion(uint16_t *version) const
{
	if (m_body == NULL)
		return 4;
	memcpy(version, m_body + 40, 2);
	*version = swNtohs(*version);
	return 0;
}

int SwAkeResponse2Cmd::getCapabilityFlag(uint8_t *flag) const
{
	if (m_body == NULL)
		return 4;
	*flag = m_body[46] & 1;
	return 0;
}

int SwAkeResponse2Cmd::getDeviceId(void *deviceId) const
{
	if (deviceId == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	memcpy(deviceId, m_body + 47, 5);
	return 0;
}

int SwAkeResponse2Cmd::check(const SwAkeConfig *config,
		                  const SwAkeProcedureInfo *procedure,
		                  uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		valid = false;
	}
	if (procedure->exchangeKeyType() != m_exchangeKey) {
		*error = 2;
		valid = false;
	}
	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	bool labelOk = true;

	if (procedure->akeLabel() != m_akeLabel) {
		*error = 2;
		labelOk = false;
	}
	if (labelOk) {
		if (valid) {
			*accepted = 1;
			*error = 0;
		} else if (g_swAkeStrictCheck != 0) {
			*accepted = 0;
		} else {
			*accepted = 1;
			*error = 0;
		}
	} else {
		*accepted = 0;
	}
	return 0;
}

int SwAkeResponse2Cmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 92);
		*size += 92;
	}
	return err;
}

SwString SwAkeResponse2Cmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeResponse2Cmd::dependentFlag() const
{
	return false;
}

bool SwAkeResponse2Cmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeResponse2Cmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole == 0;
}

/* ---- SwAkeRttReadyCmd ---- */

SwAkeRttReadyCmd::SwAkeRttReadyCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentLow,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependentHigh,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_RTT_READY_CMD, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeRttReadyCmd::SwAkeRttReadyCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_RTT_READY_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeRttReadyCmd::~SwAkeRttReadyCmd()
{
	m_data = NULL;
}

int SwAkeRttReadyCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeRttReadyCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeRttReadyCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeRttReadyCmd::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		valid = false;
	}
	if (m_exchangeKey != 8) {
		*error = 1;
		valid = false;
	}
	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) != 0) {
			*error = 1;
			valid = false;
		}
	} else if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeRttReadyCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeRttReadyCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeRttReadyCmd::dependentFlag() const
{
	return false;
}

bool SwAkeRttReadyCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeRttReadyCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return true;
}

/* ---- SwAkeRttSetupCmd ---- */

SwAkeRttSetupCmd::SwAkeRttSetupCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint16_t trialCount,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_RTT_SETUP_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_trialCount(trialCount),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeRttSetupCmd::SwAkeRttSetupCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_RTT_SETUP_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_trialCount(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeRttSetupCmd::~SwAkeRttSetupCmd()
{
	m_data = NULL;
	delete[] m_body;
}

int SwAkeRttSetupCmd::build()
{
	int err;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[2];
	if (m_body == NULL) {
		err = 2;
	} else {
		uint16_t trialCount;
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			trialCount = swHtons(m_trialCount);
			memcpy(m_body, &trialCount, 2);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttSetupCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 2 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[2];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 2);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttSetupCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 2;
	return 0;
}

int SwAkeRttSetupCmd::getTrialCount(uint16_t *trialCount) const
{
	if (m_body == NULL)
		return 4;
	memcpy(trialCount, m_body, 2);
	*trialCount = swNtohs(*trialCount);
	return 0;
}

int SwAkeRttSetupCmd::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		valid = false;
	}
	if (m_exchangeKey != 8) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeRttSetupCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 2);
		*size += 2;
	}
	return err;
}

SwString SwAkeRttSetupCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeRttSetupCmd::dependentFlag() const
{
	return false;
}

bool SwAkeRttSetupCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeRttSetupCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole != 0;
}

/* ---- SwAkeRttTestCmd ---- */

SwAkeRttTestCmd::SwAkeRttTestCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	const uint8_t *mac,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_RTT_TEST_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_mac(mac),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeRttTestCmd::SwAkeRttTestCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_RTT_TEST_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_mac(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeRttTestCmd::~SwAkeRttTestCmd()
{
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeRttTestCmd::build()
{
	int err;

	if (m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[10];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_mac, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttTestCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[10];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttTestCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 10;
	return 0;
}

int SwAkeRttTestCmd::check(const SwAkeConfig *config,
		                const SwAkeProcedureInfo *procedure,
		                uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		valid = false;
	}
	if (m_exchangeKey != 8) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeRttTestCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 10);
		*size += 10;
	}
	return err;
}

SwString SwAkeRttTestCmd::toString(uint8_t indent) const
{
	char buffer[104];
	SwString out;

	out.append("(( pkt )) RTT_TEST cmd data is below !!\n");
	if (indent != 0)
		out.append(SwAkePacket::toString(indent).c_str());
	if (m_body != NULL) {
		memset(buffer, 0, 0x65);
		out.append("(( pkt )) AKE Info[10]\n");
		snprintf(buffer, 0x64,
			 "    mac_value[10]  :  %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X\n",
			 m_body[0], m_body[1], m_body[2], m_body[3], m_body[4],
			 m_body[5], m_body[6], m_body[7], m_body[8], m_body[9]);
		out.append(buffer);
		memset(buffer, 0, 0x65);
	}
	return out;
}

bool SwAkeRttTestCmd::dependentFlag() const
{
	return false;
}

bool SwAkeRttTestCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeRttTestCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole != 0;
}

/* ---- SwAkeRttVerifyCmd ---- */

SwAkeRttVerifyCmd::SwAkeRttVerifyCmd(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_RTT_VERIFY_CMD, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeRttVerifyCmd::SwAkeRttVerifyCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_RTT_VERIFY_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeRttVerifyCmd::~SwAkeRttVerifyCmd()
{
	m_data = NULL;
}

int SwAkeRttVerifyCmd::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeRttVerifyCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeRttVerifyCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeRttVerifyCmd::check(const SwAkeConfig *config,
		                  const SwAkeProcedureInfo *procedure,
		                  uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (procedure->akeProcedure() != m_akeProcedure) {
		*error = 2;
		valid = false;
	}
	if (m_exchangeKey != 8) {
		*error = 1;
		valid = false;
	}
	if (m_dependent != 0) {
		*error = 1;
		valid = false;
	}
	if (valid) {
		*accepted = 1;
		*error = 0;
	} else if (g_swAkeStrictCheck != 0) {
		*accepted = 0;
	} else {
		*accepted = 1;
		*error = 0;
	}
	return 0;
}

int SwAkeRttVerifyCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeRttVerifyCmd::toString(uint8_t indent) const
{
	SwString out;

	out.append("(( pkt )) RTT_VERIFY cmd data is below !!\n");
	if (indent != 0)
		out.append(SwAkePacket::toString(indent).c_str());
	out.append("(( pkt )) No AKE info as RTT_VERIFY cmd ...\n");
	return out;
}

bool SwAkeRttVerifyCmd::dependentFlag() const
{
	return false;
}

bool SwAkeRttVerifyCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeRttVerifyCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return sinkRole != 0;
}

/* ---- SwAkeSrmCmd ---- */

SwAkeSrmCmd::SwAkeSrmCmd(uint8_t akeProcedure,
	uint8_t dependentLow,
	uint8_t akeLabel,
	const uint8_t *srm,
	uint32_t srmLength,
	uint8_t type,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t exchangeKey,
	uint8_t dependentHigh,
	uint8_t number,
	uint8_t status)
	: SwAkeCommand(SW_AKE_SRM_CMD, g_swAkeControlLength + srmLength, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_srm(srm),
	  m_srmLength(srmLength),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL),
	  m_bodyLength(0)
{
}

SwAkeSrmCmd::SwAkeSrmCmd(const uint8_t *data, uint32_t size)
	: SwAkeCommand(SW_AKE_SRM_CMD, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_srm(NULL),
	  m_srmLength(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL),
	  m_bodyLength(0)
{
}

SwAkeSrmCmd::~SwAkeSrmCmd()
{
	m_srm = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeSrmCmd::build()
{
	int err;

	if (m_srm == NULL)
		return 1;
	if (m_srmLength + g_swAkeControlLength > 0xFFFF)
		return 5;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[m_srmLength];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_srm, m_srmLength);
			m_bodyLength = m_srmLength;
		}
	}
	if (err != 0) {
		if (m_body != NULL) {
			delete[] m_body;
			m_body = NULL;
		}
		m_bodyLength = 0;
	}
	return err;
}

int SwAkeSrmCmd::parse()
{
	if (m_data == NULL)
		return 5;
	if (m_size < g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 48)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_bodyLength = m_size - (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize);
	m_body = new (std::nothrow) uint8_t[m_bodyLength];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, m_bodyLength);
		}
	}
	if (err != 0) {
		if (m_body != NULL) {
			delete[] m_body;
			m_body = NULL;
		}
		m_bodyLength = 0;
	}
	return err;
}

int SwAkeSrmCmd::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = m_bodyLength;
	return 0;
}

int SwAkeSrmCmd::check(const SwAkeConfig *config,
		            const SwAkeProcedureInfo *procedure,
		            uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 1;
	if (m_akeHeader == NULL) {
		*error = 0;
		return 4;
	}
	if (!isVersionSupported())
		return 0;
	if (!hasNoStatus())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 4) {
		*error = 1;
		valid = false;
	}
	if (m_exchangeKey != 0) {
		*error = 1;
		valid = false;
	}
	if ((((int8_t)m_dependent) >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) != 0) {
			*error = 1;
			valid = false;
		}
	} else if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	bool labelOk = true;

	if (procedure->akeLabel() != m_akeLabel) {
		*error = 2;
		labelOk = false;
	}
	if (labelOk) {
		if (valid) {
			*accepted = 1;
			*error = 0;
		} else if (g_swAkeStrictCheck != 0) {
			*accepted = 0;
		} else {
			*accepted = 1;
			*error = 0;
		}
	} else {
		*accepted = 0;
	}
	return 0;
}

int SwAkeSrmCmd::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, m_bodyLength);
		*size += m_bodyLength;
	}
	return err;
}

SwString SwAkeSrmCmd::toString(uint8_t indent) const
{
	return SwString();
}

bool SwAkeSrmCmd::dependentFlag() const
{
	return false;
}

bool SwAkeSrmCmd::isMoveInitiateResponse() const
{
	return false;
}

bool SwAkeSrmCmd::isAllowedFrom(uint8_t sinkRole) const
{
	return true;
}

/* ---- SwAkeStatusRsp ---- */

SwAkeStatusRsp::SwAkeStatusRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t status,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number)
	: SwAkePacket(SW_AKE_STATUS_RSP, length, ctype, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, number, status, type, reserved, category, akeId),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeStatusRsp::SwAkeStatusRsp(const uint8_t *data, uint32_t size)
	: SwAkePacket(SW_AKE_STATUS_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeStatusRsp::~SwAkeStatusRsp()
{
	m_data = NULL;
}

int SwAkeStatusRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeStatusRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeStatusRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeStatusRsp::check(const SwAkeConfig *config,
		               const SwAkeProcedureInfo *procedure,
		               uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	bool valid = (m_number == 0xF);
	if (m_dependent != 0xFF)
		valid = false;
	if (m_akeLabel != 0xFF)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeStatusRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeStatusRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeBgRttInitiateRsp ---- */

SwAkeBgRttInitiateRsp::SwAkeBgRttInitiateRsp(uint8_t dependent,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_BG_RTT_INITIATE_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeBgRttInitiateRsp::SwAkeBgRttInitiateRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_BG_RTT_INITIATE_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeBgRttInitiateRsp::~SwAkeBgRttInitiateRsp()
{
	m_data = NULL;
}

int SwAkeBgRttInitiateRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeBgRttInitiateRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeBgRttInitiateRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeBgRttInitiateRsp::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	return 0;
}

int SwAkeBgRttInitiateRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeBgRttInitiateRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeCancelRsp ---- */

SwAkeCancelRsp::SwAkeCancelRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_AKE_CANCEL_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeCancelRsp::SwAkeCancelRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_AKE_CANCEL_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeCancelRsp::~SwAkeCancelRsp()
{
	m_data = NULL;
}

int SwAkeCancelRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeCancelRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeCancelRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeCancelRsp::check(const SwAkeConfig *config,
		               const SwAkeProcedureInfo *procedure,
		               uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (procedure->exchangeKeyType() != m_exchangeKey)
		valid = false;
	if ((m_dependent >> 1) & 0x7F)
		valid = false;
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) == 0)
			valid = false;
	} else if ((m_dependent & 1) != 0) {
		valid = false;
	}
	if (procedure->akeLabel() != m_akeLabel)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeCancelRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeCancelRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeCapabilityReqRsp ---- */

SwAkeCapabilityReqRsp::SwAkeCapabilityReqRsp(uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependentHigh,
	uint8_t dependentLow,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status,
	uint32_t capabilityHigh,
	uint8_t capabilityLow)
	: SwAkeResponse(SW_AKE_CAPABILITY_REQ_RSP, length, subfunction, akeProcedure, exchangeKey, (dependentHigh << 1) | (dependentLow & 1), akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_capability((capabilityHigh << 1) | (capabilityLow & 1)),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeCapabilityReqRsp::SwAkeCapabilityReqRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_CAPABILITY_REQ_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_capability(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeCapabilityReqRsp::~SwAkeCapabilityReqRsp()
{
	delete[] m_body;
}

int SwAkeCapabilityReqRsp::build()
{
	int err;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[4];
	if (m_body == NULL) {
		err = 2;
	} else {
		uint32_t capability;
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			capability = swHtonl(m_capability);
			memcpy(m_body, &capability, 4);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeCapabilityReqRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 4 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[4];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 4);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeCapabilityReqRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 4;
	return 0;
}

int SwAkeCapabilityReqRsp::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if ((m_dependent >> 1) & 0x7F) {
		*error = 1;
		valid = false;
	}
	if ((m_dependent & 1) == 0) {
		*error = 1;
		valid = false;
	}
	if (m_akeLabel != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeCapabilityReqRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 4);
		*size += 4;
	}
	return err;
}

SwString SwAkeCapabilityReqRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeChallengeRsp ---- */

SwAkeChallengeRsp::SwAkeChallengeRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_CHALLENGE_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeChallengeRsp::SwAkeChallengeRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_CHALLENGE_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeChallengeRsp::~SwAkeChallengeRsp()
{
	m_data = NULL;
}

int SwAkeChallengeRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeChallengeRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeChallengeRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeChallengeRsp::check(const SwAkeConfig *config,
		                  const SwAkeProcedureInfo *procedure,
		                  uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (procedure->exchangeKeyType() != m_exchangeKey)
		valid = false;
	if ((m_dependent >> 1) & 0x7F)
		valid = false;
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) == 0)
			valid = false;
	} else if ((m_dependent & 1) != 0) {
		valid = false;
	}
	if (procedure->akeLabel() != m_akeLabel)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeChallengeRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeChallengeRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeContKeyConfRsp ---- */

SwAkeContKeyConfRsp::SwAkeContKeyConfRsp(const uint8_t *counter,
	const uint8_t *contentNonce,
	const uint8_t *mac,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_CONT_KEY_CONF_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_counter(counter),
	  m_contentNonce(contentNonce),
	  m_mac(mac),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeContKeyConfRsp::SwAkeContKeyConfRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_CONT_KEY_CONF_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_counter(NULL),
	  m_contentNonce(NULL),
	  m_mac(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeContKeyConfRsp::~SwAkeContKeyConfRsp()
{
	m_counter = NULL;
	m_contentNonce = NULL;
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeContKeyConfRsp::build()
{
	int err;

	if (m_counter == NULL || m_contentNonce == NULL || m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[26];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_counter, 8);
			memcpy(m_body + 8, m_contentNonce, 8);
			memcpy(m_body + 16, m_mac, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeContKeyConfRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 26 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[26];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 26);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeContKeyConfRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 26;
	return 0;
}

int SwAkeContKeyConfRsp::check(const SwAkeConfig *config,
		                    const SwAkeProcedureInfo *procedure,
		                    uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeContKeyConfRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 26);
		*size += 26;
	}
	return err;
}

SwString SwAkeContKeyConfRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeContentKeyReqRsp ---- */

SwAkeContentKeyReqRsp::SwAkeContentKeyReqRsp(uint8_t exchangeKeyLabel,
	uint8_t reservedBits,
	uint8_t oddEven,
	const uint8_t *nonce,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status,
	uint8_t cipherAlgorithm,
	uint8_t reservedByte,
	uint8_t reservedFlags)
	: SwAkeResponse(SW_AKE_CONTENT_KEY_REQ_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_exchangeKeyLabel(exchangeKeyLabel),
	  m_reservedBits(reservedBits),
	  m_cipherAlgorithm(cipherAlgorithm),
	  m_reservedByte(reservedByte),
	  m_reservedFlags(reservedFlags),
	  m_oddEven(oddEven),
	  m_nonce(nonce),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeContentKeyReqRsp::SwAkeContentKeyReqRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_CONTENT_KEY_REQ_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_exchangeKeyLabel(0),
	  m_reservedBits(0),
	  m_cipherAlgorithm(0),
	  m_reservedByte(0),
	  m_reservedFlags(0),
	  m_oddEven(0),
	  m_nonce(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeContentKeyReqRsp::~SwAkeContentKeyReqRsp()
{
	m_nonce = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeContentKeyReqRsp::build()
{
	int err;

	if (m_nonce == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[12];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_exchangeKeyLabel;
			m_body[1] = (m_reservedBits << 4) | (m_cipherAlgorithm & 0xF);
			m_body[2] = m_reservedByte;
			m_body[3] = (m_reservedFlags << 7) | (m_oddEven & 1);
			memcpy(m_body + 4, m_nonce, 8);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeContentKeyReqRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 12 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[12];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 12);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeContentKeyReqRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 12;
	return 0;
}

int SwAkeContentKeyReqRsp::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (m_akeLabel != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeContentKeyReqRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 12);
		*size += 12;
	}
	return err;
}

SwString SwAkeContentKeyReqRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeExchangeKeyRsp ---- */

SwAkeExchangeKeyRsp::SwAkeExchangeKeyRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_EXCHANGE_KEY_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeExchangeKeyRsp::SwAkeExchangeKeyRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_EXCHANGE_KEY_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeExchangeKeyRsp::~SwAkeExchangeKeyRsp()
{
	m_data = NULL;
}

int SwAkeExchangeKeyRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeExchangeKeyRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeExchangeKeyRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeExchangeKeyRsp::check(const SwAkeConfig *config,
		                    const SwAkeProcedureInfo *procedure,
		                    uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if ((procedure->exchangeKeyType() & m_exchangeKey) != m_exchangeKey || !isSingleBit(m_exchangeKey))
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (procedure->akeLabel() != m_akeLabel)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeExchangeKeyRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeExchangeKeyRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeMvCancelRsp ---- */

SwAkeMvCancelRsp::SwAkeMvCancelRsp(uint8_t dependent,
	uint8_t cancelCode,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_MV_CANCEL_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_cancelCode(cancelCode),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvCancelRsp::SwAkeMvCancelRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_MV_CANCEL_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_cancelCode(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvCancelRsp::~SwAkeMvCancelRsp()
{
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvCancelRsp::build()
{
	int err;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_cancelCode;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCancelRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCancelRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = m_body;
	*size = 1;
	return 0;
}

int SwAkeMvCancelRsp::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if ((m_dependent >> 1) & 0x7F)
		valid = false;
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) == 0)
			valid = false;
	} else if ((m_dependent & 1) != 0) {
		valid = false;
	}
	if (m_akeLabel != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeMvCancelRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 1);
		*size += 1;
	}
	return err;
}

SwString SwAkeMvCancelRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeMvContKeyConfRsp ---- */

SwAkeMvContKeyConfRsp::SwAkeMvContKeyConfRsp(const uint8_t *counter,
	const uint8_t *contentNonce,
	const uint8_t *mac,
	uint8_t moveFlag,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_MV_CONT_KEY_CONF_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_counter(counter),
	  m_contentNonce(contentNonce),
	  m_mac(mac),
	  m_moveFlag(moveFlag),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvContKeyConfRsp::SwAkeMvContKeyConfRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_MV_CONT_KEY_CONF_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_counter(NULL),
	  m_contentNonce(NULL),
	  m_mac(NULL),
	  m_moveFlag(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvContKeyConfRsp::~SwAkeMvContKeyConfRsp()
{
	m_counter = NULL;
	m_contentNonce = NULL;
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvContKeyConfRsp::build()
{
	int err;

	if (m_counter == NULL || m_contentNonce == NULL || m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[27];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_counter, 8);
			memcpy(m_body + 8, m_contentNonce, 8);
			memcpy(m_body + 16, m_mac, 10);
			m_body[26] = m_moveFlag;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvContKeyConfRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 27 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[27];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 27);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvContKeyConfRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 27;
	return 0;
}

int SwAkeMvContKeyConfRsp::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (m_akeLabel != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeMvContKeyConfRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 27);
		*size += 27;
	}
	return err;
}

SwString SwAkeMvContKeyConfRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeMvCompleteRsp ---- */

SwAkeMvCompleteRsp::SwAkeMvCompleteRsp(uint8_t completeStatus,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_MV_COMPLETE_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_completeStatus(completeStatus),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvCompleteRsp::SwAkeMvCompleteRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_MV_COMPLETE_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_completeStatus(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvCompleteRsp::~SwAkeMvCompleteRsp()
{
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvCompleteRsp::build()
{
	int err;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_completeStatus;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCompleteRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 1 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[1];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 1);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvCompleteRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 1;
	return 0;
}

int SwAkeMvCompleteRsp::check(const SwAkeConfig *config,
		                   const SwAkeProcedureInfo *procedure,
		                   uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (m_akeLabel != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeMvCompleteRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 1);
		*size += 1;
	}
	return err;
}

int SwAkeMvCompleteRsp::getCompleteStatus(uint8_t *completeStatus) const
{
	if (m_body == NULL)
		return 4;
	*completeStatus = m_body[0];
	return 0;
}

SwString SwAkeMvCompleteRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeMvExchangeKeyRsp ---- */

SwAkeMvExchangeKeyRsp::SwAkeMvExchangeKeyRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_MV_EXCHANGE_KEY_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeMvExchangeKeyRsp::SwAkeMvExchangeKeyRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_MV_EXCHANGE_KEY_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeMvExchangeKeyRsp::~SwAkeMvExchangeKeyRsp()
{
	m_data = NULL;
}

int SwAkeMvExchangeKeyRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeMvExchangeKeyRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeMvExchangeKeyRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeMvExchangeKeyRsp::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if ((procedure->exchangeKeyType() & m_exchangeKey) != m_exchangeKey || !isSingleBit(m_exchangeKey))
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (procedure->akeLabel() != m_akeLabel)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeMvExchangeKeyRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeMvExchangeKeyRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeMvFinalizeRsp ---- */

SwAkeMvFinalizeRsp::SwAkeMvFinalizeRsp(uint8_t finalizeStatus,
	const uint8_t *contentNonce,
	const uint8_t *mac,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_MV_FINALIZE_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_finalizeStatus(finalizeStatus),
	  m_contentNonce(contentNonce),
	  m_mac(mac),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeMvFinalizeRsp::SwAkeMvFinalizeRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_MV_FINALIZE_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_finalizeStatus(0),
	  m_contentNonce(NULL),
	  m_mac(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeMvFinalizeRsp::~SwAkeMvFinalizeRsp()
{
	m_contentNonce = NULL;
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeMvFinalizeRsp::build()
{
	int err;

	if (m_contentNonce == NULL || m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[19];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			m_body[0] = m_finalizeStatus;
			memcpy(m_body + 1, m_contentNonce, 8);
			memcpy(m_body + 9, m_mac, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvFinalizeRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 19 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[19];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 19);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeMvFinalizeRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 19;
	return 0;
}

int SwAkeMvFinalizeRsp::check(const SwAkeConfig *config,
		                   const SwAkeProcedureInfo *procedure,
		                   uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (m_akeLabel != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeMvFinalizeRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 19);
		*size += 19;
	}
	return err;
}

int SwAkeMvFinalizeRsp::getFinalize(uint8_t *finalizeStatus, void *contentNonce, void *mac) const
{
	if (contentNonce == NULL || mac == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*finalizeStatus = m_body[0];
	memcpy(contentNonce, m_body + 1, 8);
	memcpy(mac, m_body + 9, 10);
	return 0;
}

SwString SwAkeMvFinalizeRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeMvInitiateRspRsp ---- */

SwAkeMvInitiateRspRsp::SwAkeMvInitiateRspRsp(uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_MV_INITIATE_RSP_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeMvInitiateRspRsp::SwAkeMvInitiateRspRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_MV_INITIATE_RSP_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeMvInitiateRspRsp::~SwAkeMvInitiateRspRsp()
{
	m_data = NULL;
}

int SwAkeMvInitiateRspRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeMvInitiateRspRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeMvInitiateRspRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeMvInitiateRspRsp::check(const SwAkeConfig *config,
		                      const SwAkeProcedureInfo *procedure,
		                      uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = true;

	if (m_akeProcedure != 0)
		valid = false;
	if (m_exchangeKey != 0)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeMvInitiateRspRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeMvInitiateRspRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeRejectedRsp ---- */

SwAkeRejectedRsp::SwAkeRejectedRsp(const SwAkePacket *command, uint8_t status)
	: SwAkePacket(SW_AKE_REJECTED_RSP, 8, SW_AKE_RESPONSE_REJECTED, command->subfunction(),
		      command->akeProcedure(), command->exchangeKey(),
		      command->dependent(), command->akeLabel(), command->number(),
		      status & 0xF, command->type(), command->reserved(),
		      command->category(), command->akeId()),
	  m_data(NULL), m_size(0), m_body(NULL)
{
}

SwAkeRejectedRsp::SwAkeRejectedRsp(const uint8_t *data, uint32_t size)
	: SwAkePacket(SW_AKE_REJECTED_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeRejectedRsp::~SwAkeRejectedRsp()
{
	m_data = NULL;
	delete[] m_body;
}

int SwAkeRejectedRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeRejectedRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeRejectedRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeRejectedRsp::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 1;
	return 0;
}

int SwAkeRejectedRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeRejectedRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeResponseRsp ---- */

SwAkeResponseRsp::SwAkeResponseRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_RESPONSE_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeResponseRsp::SwAkeResponseRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_RESPONSE_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeResponseRsp::~SwAkeResponseRsp()
{
	m_data = NULL;
}

int SwAkeResponseRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeResponseRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeResponseRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeResponseRsp::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (procedure->exchangeKeyType() != m_exchangeKey)
		valid = false;
	if ((m_dependent >> 1) & 0x7F)
		valid = false;
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) == 0)
			valid = false;
	} else if ((m_dependent & 1) != 0) {
		valid = false;
	}
	if (procedure->akeLabel() != m_akeLabel)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeResponseRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeResponseRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeResponse2Rsp ---- */

SwAkeResponse2Rsp::SwAkeResponse2Rsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_RESPONSE2_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeResponse2Rsp::SwAkeResponse2Rsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_RESPONSE2_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeResponse2Rsp::~SwAkeResponse2Rsp()
{
	m_data = NULL;
}

int SwAkeResponse2Rsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeResponse2Rsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeResponse2Rsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeResponse2Rsp::check(const SwAkeConfig *config,
		                  const SwAkeProcedureInfo *procedure,
		                  uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (procedure->exchangeKeyType() != m_exchangeKey)
		valid = false;
	if ((m_dependent >> 1) & 0x7F)
		valid = false;
	if ((m_dependent & 1) == 0)
		valid = false;
	if (procedure->akeLabel() != m_akeLabel)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeResponse2Rsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeResponse2Rsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeRttReadyRsp ---- */

SwAkeRttReadyRsp::SwAkeRttReadyRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t dependent,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_RTT_READY_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeRttReadyRsp::SwAkeRttReadyRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_RTT_READY_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeRttReadyRsp::~SwAkeRttReadyRsp()
{
	m_data = NULL;
}

int SwAkeRttReadyRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeRttReadyRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeRttReadyRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeRttReadyRsp::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (m_exchangeKey != 8)
		valid = false;
	if ((m_dependent >> 1) & 0x7F)
		valid = false;
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) == 0)
			valid = false;
	} else if ((m_dependent & 1) != 0) {
		valid = false;
	}
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeRttReadyRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeRttReadyRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeRttSetupRsp ---- */

SwAkeRttSetupRsp::SwAkeRttSetupRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	uint16_t trialCount,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_RTT_SETUP_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_trialCount(trialCount),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeRttSetupRsp::SwAkeRttSetupRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_RTT_SETUP_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_trialCount(0),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeRttSetupRsp::~SwAkeRttSetupRsp()
{
	m_data = NULL;
	delete[] m_body;
}

int SwAkeRttSetupRsp::build()
{
	int err;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[2];
	if (m_body == NULL) {
		err = 2;
	} else {
		uint16_t trialCount;
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			trialCount = swHtons(m_trialCount);
			memcpy(m_body, &trialCount, 2);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttSetupRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 2 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[2];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 2);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttSetupRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 2;
	return 0;
}

int SwAkeRttSetupRsp::getTrialCount(uint16_t *trialCount) const
{
	if (m_body == NULL)
		return 4;
	memcpy(trialCount, m_body, 2);
	*trialCount = swNtohs(*trialCount);
	return 0;
}

int SwAkeRttSetupRsp::check(const SwAkeConfig *config,
		                 const SwAkeProcedureInfo *procedure,
		                 uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (m_exchangeKey != 8)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeRttSetupRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 2);
		*size += 2;
	}
	return err;
}

SwString SwAkeRttSetupRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeRttTestRsp ---- */

SwAkeRttTestRsp::SwAkeRttTestRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	const uint8_t *mac,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_RTT_TEST_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_mac(mac),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeRttTestRsp::SwAkeRttTestRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_RTT_TEST_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_mac(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
	m_testResult = 0;
}

SwAkeRttTestRsp::~SwAkeRttTestRsp()
{
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeRttTestRsp::build()
{
	int err;

	if (m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[10];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_mac, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttTestRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[10];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 10);
			m_mac = m_body;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttTestRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 10;
	return 0;
}

int SwAkeRttTestRsp::check(const SwAkeConfig *config,
		                const SwAkeProcedureInfo *procedure,
		                uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (m_exchangeKey != 8)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

const uint8_t *SwAkeRttTestRsp::mac() const
{
	return m_mac;
}

uint32_t SwAkeRttTestRsp::testResult() const
{
	return m_testResult;
}

int SwAkeRttTestRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 10);
		*size += 10;
	}
	return err;
}

SwString SwAkeRttTestRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeRttVerifyRsp ---- */

SwAkeRttVerifyRsp::SwAkeRttVerifyRsp(uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t akeLabel,
	const uint8_t *mac,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t dependent,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_RTT_VERIFY_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_mac(mac),
	  m_data(NULL),
	  m_size(0),
	  m_body(NULL)
{
}

SwAkeRttVerifyRsp::SwAkeRttVerifyRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_RTT_VERIFY_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_mac(NULL),
	  m_data(data),
	  m_size(size),
	  m_body(NULL)
{
}

SwAkeRttVerifyRsp::~SwAkeRttVerifyRsp()
{
	m_mac = NULL;
	m_data = NULL;
	delete[] m_body;
}

int SwAkeRttVerifyRsp::build()
{
	int err;

	if (m_mac == NULL)
		return 1;
	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[10];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = buildFrameHeader();
		if (err == 0)
			err = buildAkeHeader();
		if (err == 0) {
			memcpy(m_body, m_mac, 10);
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttVerifyRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize + 10 != m_size)
		return 5;

	int err = 0;

	if (m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	m_body = new (std::nothrow) uint8_t[10];
	if (m_body == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
					     m_size - g_swAkeFrameHeaderSize);
		if (err == 0) {
			memcpy(m_body, m_data + g_swAkeFrameHeaderSize + g_swAkeAkeHeaderSize, 10);
			m_mac = m_body;
		}
	}
	if (err != 0 && m_body != NULL) {
		delete[] m_body;
		m_body = NULL;
	}
	return err;
}

int SwAkeRttVerifyRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	if (m_body == NULL)
		return 4;
	*body = m_body;
	*size = 10;
	return 0;
}

int SwAkeRttVerifyRsp::check(const SwAkeConfig *config,
		                  const SwAkeProcedureInfo *procedure,
		                  uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (procedure->akeProcedure() == m_akeProcedure);

	if (m_exchangeKey != 8)
		valid = false;
	if (m_dependent != 0)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

const uint8_t *SwAkeRttVerifyRsp::mac() const
{
	return m_mac;
}

int SwAkeRttVerifyRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;
	if (m_body == NULL)
		return 4;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	if (err == 0) {
		memcpy(out + *size, m_body, 10);
		*size += 10;
	}
	return err;
}

SwString SwAkeRttVerifyRsp::toString(uint8_t indent) const
{
	return SwString();
}

/* ---- SwAkeSrmRsp ---- */

SwAkeSrmRsp::SwAkeSrmRsp(uint8_t dependent,
	uint8_t akeLabel,
	uint8_t type,
	uint16_t length,
	uint8_t reserved,
	uint8_t ctype,
	uint8_t category,
	uint8_t akeId,
	uint8_t subfunction,
	uint8_t akeProcedure,
	uint8_t exchangeKey,
	uint8_t number,
	uint8_t status)
	: SwAkeResponse(SW_AKE_SRM_RSP, length, subfunction, akeProcedure, exchangeKey, dependent, akeLabel, type, reserved, ctype, category, akeId, number, status),
	  m_data(NULL),
	  m_size(0)
{
}

SwAkeSrmRsp::SwAkeSrmRsp(const uint8_t *data, uint32_t size)
	: SwAkeResponse(SW_AKE_SRM_RSP, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),
	  m_data(data),
	  m_size(size)
{
}

SwAkeSrmRsp::~SwAkeSrmRsp()
{
	m_data = NULL;
}

int SwAkeSrmRsp::build()
{
	int err = 0;

	err = buildFrameHeader();
	if (err == 0)
		err = buildAkeHeader();
	return err;
}

int SwAkeSrmRsp::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeAkeHeaderSize + g_swAkeFrameHeaderSize != m_size)
		return 5;

	int err = 0;

	err = parseFrameHeader(m_data, m_size);
	if (err == 0)
		err = parseAkeHeader(m_data + g_swAkeFrameHeaderSize,
				     m_size - g_swAkeFrameHeaderSize);
	return err;
}

int SwAkeSrmRsp::getBody(const uint8_t **body, uint32_t *size) const
{
	if (body == NULL)
		return 5;
	*body = NULL;
	*size = 0;
	return 0;
}

int SwAkeSrmRsp::check(const SwAkeConfig *config,
		            const SwAkeProcedureInfo *procedure,
		            uint8_t *accepted, uint32_t *error) const
{
	*accepted = 0;
	*error = 0;
	if (m_akeHeader == NULL)
		return 4;
	if (!isVersionSupported())
		return 0;
	if (!hasNoError())
		return 0;
	bool valid = (m_akeProcedure == 4);

	if (m_exchangeKey != 0)
		valid = false;
	if ((m_dependent >> 1) & 0x7F)
		valid = false;
	if (config->versionFlag() != 0) {
		if ((m_dependent & 1) == 0)
			valid = false;
	} else if ((m_dependent & 1) != 0) {
		valid = false;
	}
	if (procedure->akeLabel() != m_akeLabel)
		valid = false;
	if (valid || g_swAkeStrictCheck == 0)
		*accepted = 1;
	else
		*accepted = 0;
	return 0;
}

int SwAkeSrmRsp::serialize(uint8_t *out, uint32_t *size) const
{
	*size = 0;
	if (out == NULL)
		return 5;

	int err = 0;

	err = getFrameHeader(out, size);
	if (err == 0)
		err = getAkeHeader(out + *size, size);
	return err;
}

SwString SwAkeSrmRsp::toString(uint8_t indent) const
{
	return SwString();
}


/* ---- SwAkeControlFrame ---- */

/* the SRM body is variable: its length is checked when it is parsed */
enum {
	SW_AKE_SRM_FIXED_BODY = 0
};

SwAkeControlFrame::SwAkeControlFrame(const SwAkePacket *packet)
	: SwAkeFrameBase(1, packet->length(), 8, packet->type(),
			 packet->reserved()),
	  m_packet(packet),
	  m_data(NULL),
	  m_size(0),
	  m_payload(NULL),
	  m_payloadLength(0)
{
}

SwAkeControlFrame::SwAkeControlFrame(const uint8_t *data, uint32_t size)
	: SwAkeFrameBase(1, 0, 0, 0, 0),
	  m_packet(NULL),
	  m_data(data),
	  m_size(size),
	  m_payload(NULL),
	  m_payloadLength(0)
{
}

SwAkeControlFrame::~SwAkeControlFrame()
{
	m_data = NULL;
	delete[] m_payload;
}

int SwAkeControlFrame::build()
{
	if (m_packet == NULL)
		return 1;

	int err = 0;

	if (m_payload != NULL) {
		delete[] m_payload;
		m_payload = NULL;
	}

	SwScopedArray<uint8_t> buffer(1035);

	err = m_packet->serialize(buffer.get(), &m_payloadLength);
	if (err == 0) {
		m_payloadLength -= g_swAkeFrameHeaderSize;
		m_payload = new (std::nothrow) uint8_t[m_payloadLength];
		if (m_payload == NULL) {
			err = 2;
		} else {
			err = buildFrameHeader();
			if (err == 0)
				memcpy(m_payload,
				       buffer.get() + g_swAkeFrameHeaderSize,
				       m_payloadLength);
		}
	}
	if (err != 0) {
		if (m_payload != NULL) {
			delete[] m_payload;
			m_payload = NULL;
		}
		m_payloadLength = 0;
	}
	return err;
}

int SwAkeControlFrame::parse()
{
	if (m_data == NULL)
		return 5;
	if (g_swAkeFrameHeaderSize > m_size)
		return 5;

	int err = 0;

	if (m_payload != NULL) {
		delete[] m_payload;
		m_payload = NULL;
	}
	m_payloadLength = m_size - g_swAkeFrameHeaderSize;
	m_payload = new (std::nothrow) uint8_t[m_payloadLength];
	if (m_payload == NULL) {
		err = 2;
	} else {
		err = parseFrameHeader(m_data, m_size);
		if (err == 0)
			memcpy(m_payload, m_data + g_swAkeFrameHeaderSize,
			       m_payloadLength);
	}
	if (err != 0) {
		if (m_payload != NULL) {
			delete[] m_payload;
			m_payload = NULL;
		}
		m_payloadLength = 0;
	}
	return err;
}

/* the frame header followed by the payload */
int SwAkeControlFrame::serialize(uint8_t *out, uint32_t *size) const
{
	int err;

	*size = 0;
	if (out == NULL)
		return 5;
	if (m_payload == NULL)
		return 4;
	err = getFrameHeader(out, size);
	if (err == 0) {
		memcpy(out + *size, m_payload, m_payloadLength);
		*size += m_payloadLength;
	}
	return err;
}

bool SwAkeControlFrame::hasValidLength(uint8_t *subfunction) const
{
	*subfunction = 0;

	bool valid = false;

	if (hasFrameHeader() && m_payloadLength >= g_swAkeControlMinLength) {
		*subfunction = m_payload[1];

		uint16_t length = g_swAkeAkeHeaderSize;
		bool known = true;
		bool variable = false;

		if (SwAkeChallengeRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeChallengeCmd::BODY_LENGTH;
		} else if (SwAkeResponseRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeResponseCmd::BODY_LENGTH;
		} else if (SwAkeExchangeKeyRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeExchangeKeyCmd::BODY_LENGTH;
		} else if (SwAkeSrmRsp::SUBFUNCTION == *subfunction) {
			length += SW_AKE_SRM_FIXED_BODY;
			variable = true;
		} else if (SwAkeCancelRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeCancelCmd::BODY_LENGTH;
		} else if (SwAkeStatusRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeStatusCmd::BODY_LENGTH;
		} else if (SwAkeRttReadyRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeRttReadyCmd::BODY_LENGTH;
		} else if (SwAkeRttSetupRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeRttSetupCmd::BODY_LENGTH;
		} else if (SwAkeRttTestRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeRttTestCmd::BODY_LENGTH;
		} else if (SwAkeRttVerifyRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeRttVerifyCmd::BODY_LENGTH;
		} else if (SwAkeBgRttInitiateRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeBgRttInitiateCmd::BODY_LENGTH;
		} else if (SwAkeContKeyConfRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeContKeyConfCmd::BODY_LENGTH;
		} else if (SwAkeResponse2Rsp::SUBFUNCTION == *subfunction) {
			length += SwAkeResponse2Cmd::BODY_LENGTH;
		} else if (SwAkeCapabilityReqRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeCapabilityReqCmd::BODY_LENGTH;
		} else if (SwAkeMvInitiateRspRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeMvInitiateRspCmd::BODY_LENGTH;
		} else if (SwAkeMvExchangeKeyRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeMvExchangeKeyCmd::BODY_LENGTH;
		} else if (SwAkeMvContKeyConfRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeMvContKeyConfCmd::BODY_LENGTH;
		} else if (SwAkeMvCancelRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeMvCancelCmd::BODY_LENGTH;
		} else if (SwAkeMvFinalizeRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeMvFinalizeCmd::BODY_LENGTH;
		} else if (SwAkeMvCompleteRsp::SUBFUNCTION == *subfunction) {
			length += SwAkeMvCompleteCmd::BODY_LENGTH;
		} else {
			known = false;
		}
		if (known) {
			if (variable)
				valid = true;
			else if (length == m_payloadLength)
				valid = true;
		}
	}
	return valid;
}

SwString SwAkeControlFrame::toString(uint8_t indent) const
{
	return SwString();
}

extern "C" int swSessionPhaseReleaseCopy(void *self, int error);
extern "C" int swSessionProcessPacketVariantAndReleaseCopy(void *self,
							   void *source);
extern "C" int swSessionProcessPacketAndReleaseCopy(void *self, void *source);

/* route one received frame: commands the state expects are checked and
 * handed to the host, unexpected ones answered with a control frame or a
 * REJECTED response (0x81020D0E) */
__attribute__((used)) void SwAkeProtocolUnit::run(SwAkeFrameBase *frame)
{
	int err = 0;

	if (frame->isAkeFrame()) {
		uint8_t accepted = 0;
		uint32_t error = 0;
		SwAkeProcedureInfo procedure;
		SwAkePacket *packet = static_cast<SwAkePacket *>(frame);

		if (packet->isCommand()) {
			SwAkeCommand *command = static_cast<SwAkeCommand *>(packet);

			if (command->isAllowedFrom(m_config->versionFlag())) {
				if (m_tracker->allowsCommand(command,
							   m_config->versionFlag())) {
					err = command->check(m_config, &procedure,
							     &accepted, &error);
					if (err == 0) {
						if (accepted) {
							m_host->dispatchMovePacket(command);
						} else {
							if (error == 1)
								err = sendControlFrame(command);
							else if (error == 2)
								err = sendStatusResponse(command,
									SwAkeRejectedRsp::ANY_OTHER_ERROR);
							else
								err = 1;
							m_host->releasePacket(command);
						}
					} else {
						err = 1;
						m_host->releasePacket(command);
					}
				} else {
					uint8_t status = 0;

					if (command->dependentFlag() ||
					    command->isMoveInitiateResponse())
						status = SwAkeRejectedRsp::NO_MORE_AUTHENTICATION;
					else
						status = SwAkeRejectedRsp::ANY_OTHER_ERROR;
					err = sendStatusResponse(command, status);
					m_host->releasePacket(command);
				}
			} else {
				err = sendControlFrame(command);
				m_host->releasePacket(command);
			}
		} else if (packet->isStatusCommand()) {
			SwAkePacket *command = packet;

			if (m_tracker->allowsPacket(command)) {
				err = command->check(m_config, &procedure, &accepted,
						     &error);
				if (err == 0) {
					if (accepted) {
						m_host->dispatchStatusPacket(command);
					} else {
						if (error == 1)
							err = sendControlFrame(command);
						else
							err = 1;
						m_host->releasePacket(command);
					}
				} else {
					err = 1;
					m_host->releasePacket(packet);
				}
			} else {
				err = 1;
				m_host->releasePacket(packet);
			}
		} else if (packet->isResponse()) {
			SwAkePacket *response = packet;

			if (m_tracker->allowsPacket(response)) {
				if (packet->isContKeyConfResponse() ||
				    packet->isMvContKeyConfResponse()) {
					err = response->check(m_config, &procedure,
							      &accepted, &error);
					if (err == 0) {
						if (accepted) {
							if (packet->isMvContKeyConfResponse()) {
								SwAkePacket *move = response;

								swSessionProcessPacketVariantAndReleaseCopy(
									m_host, move);
							} else {
								SwAkePacket *confirm = response;

								swSessionProcessPacketAndReleaseCopy(
									m_host, confirm);
							}
						} else {
							m_host->dispatchPacketWithPhase(response);
						}
					} else {
						err = 1;
						m_host->releasePacket(response);
					}
				} else {
					m_host->dispatchPacketWithPhase(response);
				}
			} else {
				err = 1041;
				m_host->releasePacket(response);
			}
		} else if (packet->isRejectedResponse()) {
			SwAkePacket *rejected = packet;

			if (m_tracker->allowsRejected(rejected)) {
				m_host->dispatchPacketWithPhase(rejected);
			} else {
				err = 1042;
				m_host->releasePacket(rejected);
			}
		} else {
			err = 1;
			m_host->releasePacket(packet);
		}
	} else if (frame->isControlFrame()) {
		SwAkeFrameBase *control = frame;

		if (m_tracker->allowsControlFrame(control)) {
			m_host->dispatchPacketWithPhase(control);
		} else {
			err = 1043;
			m_host->releasePacket(control);
		}
	} else {
		err = 1;
		m_host->releasePacket(frame);
	}
	if (err != 0)
		swSessionPhaseReleaseCopy(m_host, err);
}

extern "C" int swTrackerMaskPredCopy02(void *self);
extern "C" int swTrackerMaskPredCopy03(void *self);
extern "C" int swSessionPhaseBeginOrReleaseCopy(void *self, int status);

/* a channel error ends the host's phase unless it is already over
 * (0x810210E2) */
void SwAkeProtocolUnit::onChannelError(int error)
{
	if (!swTrackerMaskPredCopy02(m_tracker) &&
	    !swTrackerMaskPredCopy03(m_tracker))
		swSessionPhaseReleaseCopy(m_host, error);
}

void SwAkeProtocolUnit::onTimeout(int error)
{
	swSessionPhaseBeginOrReleaseCopy(m_host, error);
}

/* route one received frame to the session: frames the state expects are
 * checked and handed over, the rest answered with a control frame or a
 * REJECTED response and discarded (0x81022360) */
void SwAkeProtocol::run(SwAkeFrameBase *frame)
{
	int err = 0;

	if (frame->isAkeFrame()) {
		uint8_t accepted = 0;
		uint32_t error = 0;
		SwAkePacket *packet = static_cast<SwAkePacket *>(frame);

		if (packet->isCommand()) {
			SwAkeCommand *command = static_cast<SwAkeCommand *>(packet);

			if (command->isAllowedFrom(m_config->versionFlag())) {
				if (m_tracker->allowsCommand(command,
							   m_config->versionFlag())) {
					err = command->check(m_config, m_procInfo,
							     &accepted, &error);
					if (err == 0) {
						if (accepted) {
							m_session->handleCommand(command);
						} else {
							if (error == 1)
								err = sendControlFrame(command);
							else if (error == 2)
								err = sendStatusResponse(command,
									SwAkeRejectedRsp::ANY_OTHER_ERROR);
							else
								err = 1;
							m_session->discardPacket(command);
						}
					} else {
						err = 1;
						m_session->discardPacket(command);
					}
				} else {
					uint8_t status = 0;

					if (command->dependentFlag() ||
					    command->isMoveInitiateResponse())
						status = SwAkeRejectedRsp::NO_MORE_AUTHENTICATION;
					else
						status = SwAkeRejectedRsp::ANY_OTHER_ERROR;
					err = sendStatusResponse(command, status);
					m_session->discardPacket(command);
				}
			} else {
				err = sendControlFrame(command);
				m_session->discardPacket(command);
			}
		} else if (packet->isStatusCommand()) {
			SwAkePacket *command = packet;

			if (m_tracker->allowsPacket(command)) {
				err = command->check(m_config, m_procInfo, &accepted,
						     &error);
				if (err == 0) {
					if (accepted) {
						m_session->handleStatusCommand(command);
					} else {
						if (error == 1)
							err = sendControlFrame(command);
						else
							err = 1;
						m_session->discardPacket(command);
					}
				} else {
					err = 1;
					m_session->discardPacket(packet);
				}
			} else {
				err = 1;
				m_session->discardPacket(packet);
			}
		} else if (packet->isResponse()) {
			SwAkePacket *response = packet;

			if (m_tracker->allowsPacket(response)) {
				err = response->check(m_config, m_procInfo, &accepted,
						      &error);
				if (err == 0) {
					if (accepted) {
						m_session->handleResponse(response);
					} else {
						err = 1040;
						m_session->discardPacket(response);
					}
				} else {
					err = 1;
					m_session->discardPacket(response);
				}
			} else {
				err = 1041;
				m_session->discardPacket(response);
			}
		} else if (packet->isRejectedResponse()) {
			SwAkePacket *rejected = packet;

			if (m_tracker->allowsRejected(rejected)) {
				m_session->handleRejectedResponse(rejected);
			} else {
				err = 1042;
				m_session->discardPacket(rejected);
			}
		} else {
			err = 1;
			m_session->discardPacket(packet);
		}
	} else if (frame->isControlFrame()) {
		SwAkeFrameBase *control = frame;

		if (m_tracker->allowsControlFrame(control)) {
			m_session->handleControlFrame(
				static_cast<SwAkeControlFrame *>(control));
		} else {
			err = 1043;
			m_session->discardPacket(control);
		}
	} else {
		err = 1;
		m_session->discardPacket(frame);
	}
	if (err != 0)
		m_session->dispatchError(err, 1);
}

extern "C" int swTrackerMaskPredCopy07(void *self);
extern "C" int swTrackerMaskPredCopy08(void *self);
extern "C" int swTrackerMaskPredCopy09(void *self);
extern "C" int swTrackerMaskPredCopy10(void *self);
extern "C" int swTrackerMaskPredCopy11(void *self);
extern "C" int swAkeMaskPredAuth(void *self);
extern "C" int swAkeMaskPredSrm(void *self);
extern "C" int swAkeMaskPredMove(void *self);

/* a channel error ends the session's running procedure; a move that is
 * already finalizing or completing is left alone (0x8102275C) */
void SwAkeProtocol::onChannelError(int error)
{
	if (!swTrackerMaskPredCopy10(m_tracker) &&
	    !swTrackerMaskPredCopy11(m_tracker) &&
	    !swTrackerMaskPredCopy09(m_tracker)) {
		if (swAkeMaskPredMove(m_tracker)) {
			if (!swTrackerMaskPredCopy07(m_tracker) &&
			    !swTrackerMaskPredCopy08(m_tracker))
				m_session->dispatchError(error, 0);
		} else if (swAkeMaskPredAuth(m_tracker) ||
			   swAkeMaskPredSrm(m_tracker)) {
			m_session->dispatchError(error, 0);
		} else {
			m_session->dispatchError(error, 0);
		}
	}
}

void SwAkeProtocol::onTimeout(int error)
{
	m_session->notifyState(error);
}


/* ---- SwAkeProtocol control-frame dispatcher (Sony 0x8102280E) ---- */

/* answer a received command with its response packet; commands without an
 * answer here get a REJECTED response */
int SwAkeProtocol::handlePacket(SwAkePacket *source, uint8_t dependentNone,
				uint8_t exchangeKeyNone)
{
	if (m_owner == NULL)
		return 4;

	int err = 0;
	uint64_t type = source->typeMask();
	uint8_t nonce[8];

	memset(nonce, 0, sizeof(nonce));
	bool responded = false;

	if (type == SW_AKE_CHALLENGE_CMD) {
		uint8_t akeProcedure = 0;
		uint8_t exchangeKey = 0;
		uint8_t dependent = 0;
		uint8_t akeLabel = 0;

		if (dependentNone) {
			akeProcedure = m_procInfo->akeProcedure();
			exchangeKey = m_procInfo->exchangeKeyType();
			dependent = SwAkeChallengeRsp::DEPENDENT_NONE;
			akeLabel = m_procInfo->akeLabel();
		} else {
			akeProcedure = source->akeProcedure();
			exchangeKey = source->exchangeKey();
			dependent = SwAkeChallengeRsp::DEPENDENT;
			akeLabel = source->akeLabel();
		}
		SwAkeChallengeRsp response(akeProcedure, exchangeKey, dependent,
					   akeLabel);

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_RESPONSE_CMD) {
		uint8_t dependent = 0;

		if (dependentNone)
			dependent = SwAkeResponseRsp::DEPENDENT_NONE;
		else
			dependent = SwAkeResponseRsp::DEPENDENT;
		SwAkeResponseRsp response(m_procInfo->akeProcedure(),
					  m_procInfo->exchangeKeyType(), dependent,
					  m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_EXCHANGE_KEY_CMD) {
		SwAkeExchangeKeyRsp response(m_procInfo->akeProcedure(),
					     source->exchangeKey(),
					     m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_SRM_CMD) {
		uint8_t dependent = 0;

		if (dependentNone)
			dependent = SwAkeSrmRsp::DEPENDENT_NONE;
		else
			dependent = SwAkeSrmRsp::DEPENDENT;
		SwAkeSrmRsp response(dependent, m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_AKE_CANCEL_CMD) {
		uint8_t dependent = 0;

		if (dependentNone)
			dependent = SwAkeCancelRsp::DEPENDENT_NONE;
		else
			dependent = SwAkeCancelRsp::DEPENDENT;
		SwAkeCancelRsp response(m_procInfo->akeProcedure(),
					m_procInfo->exchangeKeyType(), dependent,
					m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_CONTENT_KEY_REQ_CMD) {
		bool oddEven = false;
		uint8_t exchangeKeyLabel = 0;
		uint8_t reservedBits = 0;
		SdiDevice *device = SdiDevice::instance();

		if (device == NULL)
			err = 1;
		if (err == 0)
			err = device->getCkcInfo(nonce, &oddEven, &exchangeKeyLabel,
						 &reservedBits, m_sessionId);
		if (err == 0) {
			SwAkeContentKeyReqRsp response(exchangeKeyLabel,
						       reservedBits, oddEven,
						       nonce);

			responded = true;
			err = swSessionCheckAndSendCopy(this, &response, m_owner);
		}
	} else if (type == SW_AKE_RTT_READY_CMD) {
		uint8_t exchangeKey = 0;

		if (exchangeKeyNone)
			exchangeKey = SwAkeRttReadyRsp::EXCHANGE_KEY_NONE;
		else
			exchangeKey = SwAkeRttReadyRsp::EXCHANGE_KEY;
		uint8_t dependent = 0;

		if (dependentNone)
			dependent = SwAkeRttReadyRsp::DEPENDENT_NONE;
		else
			dependent = SwAkeRttReadyRsp::DEPENDENT;
		SwAkeRttReadyRsp response(m_procInfo->akeProcedure(),
					  exchangeKey, dependent,
					  m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_RTT_SETUP_CMD) {
		uint16_t trialCount = 0;

		err = static_cast<SwAkeRttSetupCmd *>(source)->getTrialCount(
			&trialCount);
		if (err == 0) {
			uint8_t exchangeKey = 0;

			if (exchangeKeyNone)
				exchangeKey = SwAkeRttSetupRsp::EXCHANGE_KEY_NONE;
			else
				exchangeKey = SwAkeRttSetupRsp::EXCHANGE_KEY;
			SwAkeRttSetupRsp response(m_procInfo->akeProcedure(),
						  exchangeKey,
						  m_procInfo->akeLabel(),
						  trialCount);

			responded = true;
			err = swSessionCheckAndSendCopy(this, &response, m_owner);
		}
	} else if (type == SW_AKE_RTT_TEST_CMD) {
		SwAkePacket *response = m_session->rttTestResponse();

		if (response == NULL) {
			uint8_t exchangeKey = 0;

			if (exchangeKeyNone)
				exchangeKey = SwAkeRttTestRsp::EXCHANGE_KEY_NONE;
			else
				exchangeKey = SwAkeRttTestRsp::EXCHANGE_KEY;
			err = m_session->createRttTestResponse(m_procInfo->akeProcedure(),
							       exchangeKey,
							       m_procInfo->akeLabel(),
							       m_session->rttMacB());
			if (err == 0) {
				response = m_session->rttTestResponse();
				if (response == NULL)
					err = 2;
			}
		}
		if (response != NULL) {
			responded = true;
			err = swSessionCheckAndSendCopy(this, response, m_owner);
		}
	} else if (type == SW_AKE_RTT_VERIFY_CMD) {
		uint8_t rttMac[10];

		err = m_session->getRttVerifyMac(rttMac);
		if (err == 0) {
			uint8_t exchangeKey = 0;

			if (exchangeKeyNone)
				exchangeKey = SwAkeRttVerifyRsp::EXCHANGE_KEY_NONE;
			else
				exchangeKey = SwAkeRttVerifyRsp::EXCHANGE_KEY;
			SwAkeRttVerifyRsp response(m_procInfo->akeProcedure(),
						   exchangeKey,
						   m_procInfo->akeLabel(), rttMac);

			responded = true;
			err = swSessionCheckAndSendCopy(this, &response, m_owner);
		}
	} else if (type == SW_AKE_BG_RTT_INITIATE_CMD) {
		uint8_t dependent = 0;

		if (dependentNone)
			dependent = SwAkeBgRttInitiateRsp::DEPENDENT_NONE;
		else
			dependent = SwAkeBgRttInitiateRsp::DEPENDENT;
		SwAkeBgRttInitiateRsp response(dependent, m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_CONT_KEY_CONF_CMD) {
		SwAkeContKeyConfCmd *command =
			static_cast<SwAkeContKeyConfCmd *>(source);
		uint8_t counter[8];
		uint8_t contentNonce[8];
		uint8_t commandMac[10];
		uint8_t responseMac[10];

		err = command->getConfirmation(counter, contentNonce, commandMac);
		if (err == 0) {
			SdiDevice *device = SdiDevice::instance();

			if (device == NULL)
				err = 1;
			if (err == 0)
				err = device->computeMoveCompleteMac(
					responseMac, m_sessionId, counter,
					contentNonce, commandMac);
			if (err == 0) {
				SwAkeContKeyConfRsp response(counter, contentNonce,
							     responseMac);

				responded = true;
				err = swSessionCheckAndSendCopy(this, &response,
								m_owner);
			}
		}
	} else if (type == SW_AKE_RESPONSE2_CMD) {
		SwAkeResponse2Rsp response(m_procInfo->akeProcedure(),
					   m_procInfo->exchangeKeyType(),
					   m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_CAPABILITY_REQ_CMD) {
		SwAkeCapabilityReqRsp response;

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_MV_INITIATE_CMD) {
		return 1;
	} else if (type == SW_AKE_MV_INITIATE_RSP_CMD) {
		SwAkeMvInitiateRspRsp response(source->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_MV_EXCHANGE_KEY_CMD) {
		SwAkeMvExchangeKeyRsp response(m_procInfo->akeProcedure(),
					       source->exchangeKey(),
					       m_procInfo->akeLabel());

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	} else if (type == SW_AKE_MV_CONT_KEY_CONF_CMD) {
		return 1;
	} else if (type == SW_AKE_MV_CANCEL_CMD) {
		SwAkeMvCancelCmd *command = static_cast<SwAkeMvCancelCmd *>(source);
		uint8_t cancelCode = 0;

		err = command->getCancelCode(&cancelCode);
		if (err == 0) {
			uint8_t dependent = 0;

			if (dependentNone)
				dependent = SwAkeMvCancelRsp::DEPENDENT_NONE;
			else
				dependent = SwAkeMvCancelRsp::DEPENDENT;
			SwAkeMvCancelRsp response(dependent, cancelCode);

			responded = true;
			err = swSessionCheckAndSendCopy(this, &response, m_owner);
		}
	} else if (type == SW_AKE_MV_FINALIZE_CMD) {
		return 1;
	} else if (type == SW_AKE_MV_COMPLETE_CMD) {
		SwAkeMvCompleteCmd *command =
			static_cast<SwAkeMvCompleteCmd *>(source);
		uint8_t completeStatus = 0;

		err = command->getCompleteStatus(&completeStatus);
		if (err == 0) {
			SwAkeMvCompleteRsp response(completeStatus);

			responded = true;
			err = swSessionCheckAndSendCopy(this, &response, m_owner);
		}
	} else {
		return 1;
	}

	if (!responded) {
		SwAkeRejectedRsp response(source, SwAkeRejectedRsp::ANY_OTHER_ERROR);

		responded = true;
		err = swSessionCheckAndSendCopy(this, &response, m_owner);
	}
	return err;
}
