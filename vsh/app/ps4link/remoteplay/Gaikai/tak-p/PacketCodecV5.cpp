#include "PacketCodec.h"
#include "ByteOrder.h"

PacketCodecV5::PacketCodecV5()
{
	m_version = 5;
}

PacketCodecV5::~PacketCodecV5()
{
}

void PacketCodecV5::init()
{
	m_inputCodec = new InputCodecV4();
}

VideoPacketHeader *PacketCodecV5::createVideoHeader()
{
	return new VideoHeaderV5();
}

AudioPacketHeader *PacketCodecV5::createAudioHeader()
{
	return new AudioHeaderV5();
}

bool PacketCodecV5::supportsCryptoTag(int flag) const
{
	return flag == 0;
}

int PacketCodecV5::decodeVideoHeader(const uint8_t *buf, unsigned int size, VideoPacketHeader *hdr)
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
	hdr->setKeyPos(gk_readBE32(buf + 13));

	const uint8_t *cursor = buf + 17;
	if (hdr->getFecUnitCount() >= hdr->getTotalUnits())
		return -1;
	if (hdr->getUnitIndex() >= hdr->getTotalUnits())
		return -1;

	if (hdr->isKeyFrame()) {
		hdr->setKeyFrameId(gk_readBE16(buf + 17));
		hdr->setCodec((uint8_t)(buf[19] >> 5));
		cursor = buf + 20;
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

int PacketCodecV5::encodeVideoHeader(const VideoPacketHeader *hdr, uint8_t *buf, unsigned int size)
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
	gk_writeBE32(buf + 13, hdr->getKeyPos());

	uint8_t *cursor = buf + 17;
	if (hdr->isKeyFrame()) {
		gk_writeBE16(buf + 17, hdr->getKeyFrameId());
		buf[19] = (uint8_t)(hdr->getCodec() << 5);
		cursor = buf + 20;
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

int PacketCodecV5::getVideoHeaderWireSize(const VideoPacketHeader *hdr) const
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

int PacketCodecV5::decodeAudioHeader(const uint8_t *buf, unsigned int size, AudioPacketHeader *hdr)
{
	unsigned int wireSize = hdr->getHeaderSize() + 1U;
	if (wireSize > size)
		return -1;
	hdr->setPacketIndex(gk_readBE16(buf + 1));
	hdr->setFrameCount((uint16_t)(buf[3] + 1U));
	hdr->setKeyPos(gk_readBE32(buf + 4));
	return (int)wireSize;
}

int PacketCodecV5::encodeAudioHeader(const AudioPacketHeader *hdr, uint8_t *buf, unsigned int size, bool isAudio)
{
	unsigned int wireSize = hdr->getHeaderSize() + 1U;
	if (wireSize > size)
		return -1;
	writePacketTag(buf, isAudio ? 1 : 6, false);
	gk_writeBE16(buf + 1, hdr->getPacketIndex());
	buf[3] = (uint8_t)(hdr->getFrameCount() - 1U);
	gk_writeBE32(buf + 4, hdr->getKeyPos());
	return (int)wireSize;
}

class PacketCodecBaseV5 {
public:
	virtual ~PacketCodecBaseV5();
	virtual int encodeHeader() = 0;
};

PacketCodecBaseV5::~PacketCodecBaseV5()
{
}
