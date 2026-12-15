#include "PacketCodec.h"
#include "ByteOrder.h"
#include <string.h>

PacketCodecV4::PacketCodecV4()
{
	m_version = 4;
}

PacketCodecV4::~PacketCodecV4()
{
}

void PacketCodecV4::init()
{
	m_inputCodec = new InputCodecV4();
}

VideoPacketHeader *PacketCodecV4::createVideoHeader()
{
	return new VideoHeaderV4();
}

AudioPacketHeader *PacketCodecV4::createAudioHeader()
{
	return new AudioHeaderV4();
}

RumbleFeedbackBase *PacketCodecV4::createRumbleFeedback()
{
	return new RumbleFeedbackV4();
}

int PacketCodecV4::decodeVideoHeader(const uint8_t *buf, unsigned int size, VideoPacketHeader *hdr)
{
	int type = getPacketType(buf);
	hdr->setExtended(hasExtendedFlag(buf));

	unsigned int wireSize;
	if (type == 2) {
		unsigned int kfSize = hdr->getKeyFrameHeaderSize();
		wireSize = kfSize + 1U;
		if (!hdr->isExtended())
			wireSize = kfSize - 2U;
		if (wireSize > size)
			return -1;
		hdr->setKeyFrame(true);
	} else if (type == 3) {
		if (size < hdr->getHeaderSize() + 1U)
			return -1;
		hdr->setKeyFrame(false);
		wireSize = hdr->getHeaderSize() + 1U;
	} else {
		return -1;
	}

	hdr->setPacketIndex(gk_readBE16(buf + 1));
	hdr->setFrameIndex(gk_readBE16(buf + 3));

	uint32_t unitWord = gk_readBE32(buf + 5);
	hdr->setUnitIndex((uint16_t)(unitWord >> 21));
	hdr->setTotalUnits((uint16_t)(((unitWord >> 10) & 0x7FFU) + 1U));
	hdr->setFecUnitCount((uint16_t)(unitWord & 0x3FFU));
	hdr->setFlags((int)(int8_t)buf[9]);
	hdr->setTimestamp(gk_readBE24(buf + 10));

	const uint8_t *cursor = buf + 13;
	if (hdr->getFecUnitCount() >= hdr->getTotalUnits())
		return -1;
	if (hdr->getUnitIndex() >= hdr->getTotalUnits())
		return -1;

	if (hdr->isKeyFrame()) {
		hdr->setKeyFrameId(gk_readBE16(buf + 13));
		hdr->setCodec((uint8_t)(buf[15] >> 5));
		cursor = buf + 16;
	}

	if (hdr->isExtended()) {
		uint32_t extWord = gk_readBE24(cursor);
		hdr->setSliceUnitIndex((uint16_t)((extWord >> 13) & 0x7FFU));
		hdr->setSliceTotalUnits((uint16_t)((extWord >> 2) & 0x7FFU));
		hdr->setFirstUnit((extWord & 2U) != 0);
		hdr->setLastUnit((extWord & 1U) != 0);
		if (hdr->getSliceTotalUnits() > hdr->getTotalUnits())
			return -1;
		if (hdr->getSliceUnitIndex() >= hdr->getSliceTotalUnits())
			return -1;
	}

	return (int)wireSize;
}

int PacketCodecV4::encodeVideoHeader(const VideoPacketHeader *hdr, uint8_t *buf, unsigned int size)
{
	int wireSize = getVideoHeaderWireSize(hdr);
	if (wireSize < 0 || size < (unsigned int)wireSize)
		return -1;

	uint8_t type = hdr->isKeyFrame() ? 2 : 3;
	writePacketTag(buf, type, hdr->isExtended());
	gk_writeBE16(buf + 1, hdr->getPacketIndex());
	gk_writeBE16(buf + 3, hdr->getFrameIndex());

	uint32_t unitWord = ((uint32_t)hdr->getUnitIndex() << 21)
		| (((uint32_t)(hdr->getTotalUnits() - 1U) & 0x7FFU) << 10)
		| ((uint32_t)hdr->getFecUnitCount() & 0x3FFU);
	gk_writeBE32(buf + 5, unitWord);
	buf[9] = (uint8_t)hdr->getFlags();
	gk_writeBE24(buf + 10, hdr->getTimestamp());

	uint8_t *cursor = buf + 13;
	if (hdr->isKeyFrame()) {
		gk_writeBE16(buf + 13, hdr->getKeyFrameId());
		buf[15] = (uint8_t)(hdr->getCodec() << 5);
		cursor = buf + 16;
	}

	if (hdr->isExtended()) {
		uint32_t extWord = (((uint32_t)hdr->getSliceUnitIndex() & 0x7FFU) << 13)
			| (((uint32_t)hdr->getSliceTotalUnits() & 0x7FFU) << 2)
			| ((hdr->isFirstUnit() ? 1U : 0U) << 1)
			| (hdr->isLastUnit() ? 1U : 0U);
		gk_writeBE24(cursor, extWord);
	}

	return wireSize;
}

int PacketCodecV4::getVideoHeaderWireSize(const VideoPacketHeader *hdr) const
{
	if (hdr->isKeyFrame()) {
		int wireSize = (int)hdr->getKeyFrameHeaderSize() + 1;
		if (!hdr->isExtended())
			wireSize -= (int)hdr->getExtendedHeaderSize();
		return wireSize;
	}
	if (!hdr->isExtended())
		return (int)hdr->getHeaderSize() + 1;
	return -1;
}

int PacketCodecV4::decodeAudioHeader(const uint8_t *buf, unsigned int size, AudioPacketHeader *hdr)
{
	unsigned int wireSize = hdr->getHeaderSize() + 1U;
	if (wireSize > size)
		return -1;
	hdr->setPacketIndex(gk_readBE16(buf + 1));
	hdr->setFrameCount((uint16_t)(buf[3] + 1U));
	return (int)wireSize;
}

int PacketCodecV4::encodeAudioHeader(const AudioPacketHeader *hdr, uint8_t *buf, unsigned int size, bool isAudio)
{
	unsigned int wireSize = hdr->getHeaderSize() + 1U;
	if (wireSize > size)
		return -1;
	writePacketTag(buf, isAudio ? 1 : 6, false);
	gk_writeBE16(buf + 1, hdr->getPacketIndex());
	buf[3] = (uint8_t)(hdr->getFrameCount() - 1U);
	return (int)wireSize;
}

int PacketCodecV4::decodeInputEvent(const uint8_t *buf, unsigned int size, InputEvent *ev)
{
	if (size == 0)
		return -1;
	int type = m_inputCodec->getEventType(buf);
	ev->type = type;
	switch (type) {
	case 0:
		return m_inputCodec->decodeKey(buf, size, &ev->data.key);
	case 1:
		return m_inputCodec->decodeMouseButton(buf, size, &ev->data.mouseButton);
	case 2:
		return m_inputCodec->decodeMouseMove(buf, size, &ev->data.mouseMove);
	case 3:
		return m_inputCodec->decodeMouseWheel(buf, size, &ev->data.mouseWheel);
	case 4:
		return m_inputCodec->decodeGamepad(buf, size, &ev->data.gamepad);
	case 5:
		return m_inputCodec->decodeMotion(buf, size, &ev->data.motion);
	case 6:
		return m_inputCodec->decodeTouch(buf, size, &ev->data.touch);
	default:
		return -1;
	}
}

int PacketCodecV4::encodeInputEvent(const InputEvent *ev, uint8_t *buf, unsigned int size)
{
	if (size == 0)
		return -1;
	switch (ev->type) {
	case 0:
		return m_inputCodec->encodeKey(buf, size, &ev->data.key);
	case 1:
		return m_inputCodec->encodeMouseButton(buf, size, &ev->data.mouseButton);
	case 2:
		return m_inputCodec->encodeMouseMove(buf, size, &ev->data.mouseMove);
	case 3:
		return m_inputCodec->encodeMouseWheel(buf, size, &ev->data.mouseWheel);
	case 4:
		return m_inputCodec->encodeGamepad(buf, size, &ev->data.gamepad);
	case 5:
		return m_inputCodec->encodeMotion(buf, size, &ev->data.motion);
	case 6:
		return m_inputCodec->encodeTouch(buf, size, &ev->data.touch);
	default:
		return -1;
	}
}

int PacketCodecV4::decodeRumbleFeedback(const uint8_t *buf, unsigned int size, RumbleFeedbackBase *fb)
{
	if (size < 10)
		return -1;
	RumbleFeedbackV4 *rumble = static_cast<RumbleFeedbackV4 *>(fb);
	rumble->m_rumbleData[0] = buf[1];
	rumble->m_rumbleData[1] = buf[2];
	rumble->m_rumbleData[2] = buf[3];
	rumble->m_rumbleData[3] = buf[4];
	rumble->m_rumbleData[4] = buf[5];
	rumble->m_rumbleData[5] = buf[6];
	rumble->m_rumbleData[6] = buf[7];
	rumble->m_rumbleData[7] = buf[8];
	rumble->m_rumbleData[8] = buf[9];
	return 10;
}

int PacketCodecV4::encodeRumbleFeedback(const RumbleFeedbackBase *fb, uint8_t *buf, unsigned int size)
{
	if (size < 10)
		return -1;
	const RumbleFeedbackV4 *rumble = static_cast<const RumbleFeedbackV4 *>(fb);
	writePacketTag(buf, 7, false);
	buf[1] = rumble->m_rumbleData[0];
	buf[2] = rumble->m_rumbleData[1];
	buf[3] = rumble->m_rumbleData[2];
	buf[4] = rumble->m_rumbleData[3];
	buf[5] = rumble->m_rumbleData[4];
	buf[6] = rumble->m_rumbleData[5];
	buf[7] = rumble->m_rumbleData[6];
	buf[8] = rumble->m_rumbleData[7];
	buf[9] = rumble->m_rumbleData[8];
	return 10;
}

int PacketCodecV4::encodeTextMessage(const std::string &msg, uint8_t *buf, unsigned int size)
{
	unsigned int wireSize = (unsigned int)msg.size() + 3U;
	if (wireSize > size)
		return -1;
	writePacketTag(buf, 4, false);
	gk_writeBE16(buf + 1, (uint16_t)msg.size());
	if (!msg.empty())
		memcpy(buf + 3, msg.data(), msg.size());
	return (int)wireSize;
}

int PacketCodecV4::decodeTextMessage(const uint8_t *buf, unsigned int size, std::string &msg)
{
	if (size < 3)
		return -1;
	uint16_t len = gk_readBE16(buf + 1);
	if (size - 3U < len)
		return -1;
	std::string tmp;
	tmp.reserve(len);
	const char *p = (const char *)(buf + 3);
	const char *end = p + len;
	for (; p != end; ++p)
		tmp.push_back(*p);
	msg = tmp;
	return (int)len + 3;
}

int PacketCodecV4::encodeCongestion(const CongestionPacket *pkt, uint8_t *buf, unsigned int size)
{
	if (size < 10)
		return -1;
	writePacketTag(buf, 5, false);
	gk_writeBE16(buf + 1, pkt->received);
	gk_writeBE16(buf + 3, pkt->lost);
	gk_writeBE16(buf + 5, pkt->delay);
	gk_writeBE24(buf + 7, pkt->timestamp);
	return 10;
}

int PacketCodecV4::decodeCongestion(const uint8_t *buf, unsigned int size, CongestionPacket *pkt)
{
	if (size < 10)
		return -1;
	pkt->received = gk_readBE16(buf + 1);
	pkt->lost = gk_readBE16(buf + 3);
	pkt->delay = gk_readBE16(buf + 5);
	pkt->timestamp = gk_readBE24(buf + 7);
	return 10;
}
