#include "PacketCodec.h"

VideoHeaderV7::VideoHeaderV7()
	: m_keyPosV7(0),
	  m_extendedTimestamp(0)
{
}

VideoHeaderV7::~VideoHeaderV7()
{
}

unsigned int VideoHeaderV7::getHeaderSize() const { return PacketCodec::getVideoHeaderSize(7); }
unsigned int VideoHeaderV7::getKeyFrameHeaderSize() const { return PacketCodec::getVideoKeyFrameHeaderSize(7); }
unsigned int VideoHeaderV7::getExtendedHeaderSize() const { return PacketCodec::getVideoExtendedHeaderSize(7); }
unsigned int VideoHeaderV7::getMaxPayloadSize() const { return PacketCodec::getVideoMaxPayloadSize(7); }

uint32_t VideoHeaderV7::getKeyPos() const { return m_keyPosV7; }
void VideoHeaderV7::setKeyPos(uint32_t value) { m_keyPosV7 = value; }

uint32_t VideoHeaderV7::getExtendedTimestamp() const { return m_extendedTimestamp; }
void VideoHeaderV7::setExtendedTimestamp(uint32_t value) { m_extendedTimestamp = value; }
