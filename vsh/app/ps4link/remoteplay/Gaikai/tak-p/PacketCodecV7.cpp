#include "PacketCodec.h"
#include "ByteOrder.h"

PacketCodecV7::PacketCodecV7()
{
	m_version = 7;
}

PacketCodecV7::~PacketCodecV7()
{
}

void PacketCodecV7::init()
{
	m_inputCodec = new InputCodecV6();
}

VideoPacketHeader *PacketCodecV7::createVideoHeader()
{
	return new VideoHeaderV7();
}

AudioPacketHeader *PacketCodecV7::createAudioHeader()
{
	return new AudioHeaderV7();
}

int PacketCodecV7::decodeVideoHeader(const uint8_t *buf, unsigned int size, VideoPacketHeader *hdr)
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
	hdr->setExtendedTimestamp(0);
	hdr->setKeyPos(gk_readBE32(buf + 14));

	const uint8_t *cursor = buf + 18;
	if (hdr->getFecUnitCount() >= hdr->getTotalUnits())
		return -1;
	if (hdr->getUnitIndex() >= hdr->getTotalUnits())
		return -1;

	if (hdr->isKeyFrame()) {
		hdr->setKeyFrameId(gk_readBE16(buf + 18));
		hdr->setCodec((uint8_t)(buf[20] >> 5));
		cursor = buf + 21;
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

int PacketCodecV7::encodeVideoHeader(const VideoPacketHeader *hdr, uint8_t *buf, unsigned int size)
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
	gk_writeBE32(buf + 10, hdr->getExtendedTimestamp());
	gk_writeBE32(buf + 14, hdr->getKeyPos());

	uint8_t *cursor = buf + 18;
	if (hdr->isKeyFrame()) {
		gk_writeBE16(buf + 18, hdr->getKeyFrameId());
		buf[20] = (uint8_t)(hdr->getCodec() << 5);
		cursor = buf + 21;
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

int PacketCodecV7::getVideoHeaderWireSize(const VideoPacketHeader *hdr) const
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

int PacketCodecV7::encodeCongestion(const CongestionPacket *pkt, uint8_t *buf, unsigned int size)
{
	if (size < 15)
		return -1;
	writePacketTag(buf, 5, false);
	gk_writeBE16(buf + 1, pkt->received);
	gk_writeBE16(buf + 3, pkt->lost);
	gk_writeBE16(buf + 5, pkt->delay);
	gk_writeBE32(buf + 7, 0);
	gk_writeBE32(buf + 11, 0);
	return 15;
}

int PacketCodecV7::decodeCongestion(const uint8_t *buf, unsigned int size, CongestionPacket *pkt)
{
	if (size < 15)
		return -1;
	pkt->received = gk_readBE16(buf + 1);
	pkt->lost = gk_readBE16(buf + 3);
	pkt->delay = gk_readBE16(buf + 5);
	pkt->timestamp = 0;
	return 15;
}

int PacketCodecV7::decodeAudioHeader(const uint8_t *buf, unsigned int size, AudioPacketHeader *hdr)
{
	unsigned int wireSize = hdr->getHeaderSize() + 1U;
	if (wireSize > size)
		return -1;
	hdr->setPacketIndex(gk_readBE16(buf + 1));
	hdr->setFrameCount((uint16_t)(buf[3] + 1U));
	hdr->setKeyPos(gk_readBE32(buf + 4));
	hdr->setTimestamp(0);
	return (int)wireSize;
}

int PacketCodecV7::encodeAudioHeader(const AudioPacketHeader *hdr, uint8_t *buf, unsigned int size, bool isAudio)
{
	unsigned int wireSize = hdr->getHeaderSize() + 1U;
	if (wireSize > size)
		return -1;
	writePacketTag(buf, isAudio ? 1 : 6, false);
	gk_writeBE16(buf + 1, hdr->getPacketIndex());
	buf[3] = (uint8_t)(hdr->getFrameCount() - 1U);
	gk_writeBE32(buf + 4, hdr->getKeyPos());
	buf[8] = 0;
	buf[9] = 0;
	buf[10] = 0;
	buf[11] = 0;
	return (int)wireSize;
}
