#include "PacketCodec.h"

static const uint32_t kSupportedVersions[4] = { 4, 5, 6, 7 };

PacketCodec::PacketCodec()
	: m_version(0),
	  m_inputCodec(0)
{
}

PacketCodec::~PacketCodec()
{
	if (m_inputCodec)
		delete m_inputCodec;
	m_inputCodec = 0;
}

void PacketCodec::init()
{
}

int PacketCodec::getPacketType(const uint8_t *buf)
{
	if (!buf)
		return 15;
	unsigned int type = *buf & 0xFU;
	if (type < 15U)
		return (int)type;
	return 15;
}

bool PacketCodec::isVersionSupported(uint32_t version)
{
	for (int i = 0; i < 4; ++i) {
		if (kSupportedVersions[i] == version)
			return true;
	}
	return false;
}

PacketCodec *PacketCodec::create(uint32_t version)
{
	PacketCodec *codec = 0;
	switch (version) {
	case 4:
		codec = new PacketCodecV4();
		break;
	case 5:
		codec = new PacketCodecV5();
		break;
	case 6:
		codec = new PacketCodecV6();
		break;
	case 7:
		codec = new PacketCodecV7();
		break;
	default:
		codec = new PacketCodec();
		break;
	}
	if (codec)
		codec->init();
	return codec;
}

unsigned int PacketCodec::getVideoHeaderSize(uint32_t version)
{
	switch (version) {
	case 4:
		return 12;
	case 5:
	case 6:
		return 16;
	case 7:
		return 17;
	default:
		return 0;
	}
}

unsigned int PacketCodec::getVideoKeyFrameHeaderSize(uint32_t version)
{
	switch (version) {
	case 4:
		return 18;
	case 5:
	case 6:
		return 22;
	case 7:
		return 23;
	default:
		return 0;
	}
}

unsigned int PacketCodec::getVideoExtendedHeaderSize(uint32_t version)
{
	switch (version) {
	case 4:
	case 5:
	case 6:
	case 7:
		return 3;
	default:
		return 0;
	}
}

unsigned int PacketCodec::getVideoMaxPayloadSize(uint32_t version)
{
	switch (version) {
	case 4:
	case 5:
	case 6:
	case 7:
		return 2048;
	default:
		return 0;
	}
}

unsigned int PacketCodec::getAudioHeaderSize(uint32_t version)
{
	switch (version) {
	case 4:
		return 3;
	case 5:
	case 6:
		return 7;
	case 7:
		return 11;
	default:
		return 0;
	}
}

uint32_t PacketCodec::getVersion() const
{
	return m_version;
}

bool PacketCodec::decodeControlMessage(const uint8_t *buf, unsigned int size, google::protobuf::MessageLite *msg)
{
	if (size == 0)
		return false;
	return msg->ParseFromArray(buf + 1, (int)(size - 1));
}

void PacketCodec::writePacketTag(uint8_t *buf, uint8_t type, bool extended)
{
	*buf = type;
	if (extended)
		*buf = (uint8_t)(type | 0x10U);
}

unsigned int PacketCodec::getControlMessageWireSize(const google::protobuf::MessageLite *msg)
{
	return (unsigned int)msg->ByteSize() + 1U;
}

int PacketCodec::encodeControlMessage(const google::protobuf::MessageLite *msg, uint8_t *buf, unsigned int size, unsigned int wireSize)
{
	unsigned int needed = wireSize;
	if (needed == 0)
		needed = (unsigned int)msg->ByteSize() + 1U;
	if (size < needed)
		return -1;
	*buf = 0;
	msg->SerializeWithCachedSizesToArray(buf + 1);
	return (int)needed;
}

bool PacketCodec::decodeSenkushaMessage(const uint8_t *buf, unsigned int size, google::protobuf::MessageLite *msg)
{
	if (size == 0)
		return false;
	return msg->ParseFromArray(buf + 1, (int)(size - 1));
}

int PacketCodec::encodeSenkushaMessage(const google::protobuf::MessageLite *msg, uint8_t *buf, unsigned int size, unsigned int wireSize)
{
	unsigned int needed = wireSize;
	if (needed == 0)
		needed = (unsigned int)msg->ByteSize() + 1U;
	if (size < needed)
		return -1;
	*buf = 8;
	msg->SerializeWithCachedSizesToArray(buf + 1);
	return (int)needed;
}

unsigned int PacketCodec::getSenkushaMessageWireSize(const google::protobuf::MessageLite *msg)
{
	return (unsigned int)msg->ByteSize() + 1U;
}

bool PacketCodec::supportsCryptoTag(int) const
{
	return false;
}

bool PacketCodec::hasExtendedFlag(const uint8_t *buf)
{
	return (*buf & 0x10U) != 0;
}
