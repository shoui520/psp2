#include "PacketCodec.h"

VideoHeaderV4::VideoHeaderV4()
	: m_isKeyFrame(false),
	  m_packetIndex(0),
	  m_frameIndex(0),
	  m_unitIndex(0),
	  m_totalUnits(0),
	  m_fecUnitCount(0),
	  m_flags(255),
	  m_timestamp(0),
	  m_keyFrameId(0),
	  m_isExtended(false),
	  m_sliceTotalUnits(0),
	  m_sliceUnitIndex(0),
	  m_isFirstUnit(false),
	  m_isLastUnit(false),
	  m_codec(0)
{
}

VideoHeaderV4::~VideoHeaderV4()
{
}

unsigned int VideoHeaderV4::getHeaderSize() const { return PacketCodec::getVideoHeaderSize(4); }
unsigned int VideoHeaderV4::getKeyFrameHeaderSize() const { return PacketCodec::getVideoKeyFrameHeaderSize(4); }
unsigned int VideoHeaderV4::getExtendedHeaderSize() const { return PacketCodec::getVideoExtendedHeaderSize(4); }
unsigned int VideoHeaderV4::getMaxPayloadSize() const { return PacketCodec::getVideoMaxPayloadSize(4); }

uint8_t VideoHeaderV4::getCodec() const { return m_codec; }
void VideoHeaderV4::setCodec(uint8_t value) { m_codec = value; }

int VideoHeaderV4::getFlags() const { return m_flags; }
void VideoHeaderV4::setFlags(int value) { m_flags = value; }

uint16_t VideoHeaderV4::getFecUnitCount() const { return m_fecUnitCount; }
void VideoHeaderV4::setFecUnitCount(uint16_t value) { m_fecUnitCount = value; }

uint16_t VideoHeaderV4::getFrameIndex() const { return m_frameIndex; }
void VideoHeaderV4::setFrameIndex(uint16_t value) { m_frameIndex = value; }

bool VideoHeaderV4::isExtended() const { return m_isExtended; }
void VideoHeaderV4::setExtended(bool value) { m_isExtended = value; }

bool VideoHeaderV4::isLastUnit() const { return m_isLastUnit; }
void VideoHeaderV4::setLastUnit(bool value) { m_isLastUnit = value; }

bool VideoHeaderV4::isFirstUnit() const { return m_isFirstUnit; }
void VideoHeaderV4::setFirstUnit(bool value) { m_isFirstUnit = value; }

bool VideoHeaderV4::isKeyFrame() const { return m_isKeyFrame; }
void VideoHeaderV4::setKeyFrame(bool value) { m_isKeyFrame = value; }

uint16_t VideoHeaderV4::getKeyFrameId() const { return m_keyFrameId; }
void VideoHeaderV4::setKeyFrameId(uint16_t value) { m_keyFrameId = value; }

uint16_t VideoHeaderV4::getTotalUnits() const { return m_totalUnits; }
void VideoHeaderV4::setTotalUnits(uint16_t value) { m_totalUnits = value; }

uint16_t VideoHeaderV4::getUnitIndex() const { return m_unitIndex; }
void VideoHeaderV4::setUnitIndex(uint16_t value) { m_unitIndex = value; }

uint32_t VideoHeaderV4::getTimestamp() const { return m_timestamp; }
void VideoHeaderV4::setTimestamp(uint32_t value) { m_timestamp = value; }

uint16_t VideoHeaderV4::getPacketIndex() const { return m_packetIndex; }
void VideoHeaderV4::setPacketIndex(uint16_t value) { m_packetIndex = value; }

uint16_t VideoHeaderV4::getSliceTotalUnits() const { return m_sliceTotalUnits; }
void VideoHeaderV4::setSliceTotalUnits(uint16_t value) { m_sliceTotalUnits = value; }

uint16_t VideoHeaderV4::getSliceUnitIndex() const { return m_sliceUnitIndex; }
void VideoHeaderV4::setSliceUnitIndex(uint16_t value) { m_sliceUnitIndex = value; }
