#include "PacketCodec.h"

VideoHeaderV5::VideoHeaderV5()
	: m_keyPos(0)
{
}

VideoHeaderV5::~VideoHeaderV5()
{
}

unsigned int VideoHeaderV5::getHeaderSize() const { return PacketCodec::getVideoHeaderSize(5); }
unsigned int VideoHeaderV5::getKeyFrameHeaderSize() const { return PacketCodec::getVideoKeyFrameHeaderSize(5); }
unsigned int VideoHeaderV5::getExtendedHeaderSize() const { return PacketCodec::getVideoExtendedHeaderSize(5); }
unsigned int VideoHeaderV5::getMaxPayloadSize() const { return PacketCodec::getVideoMaxPayloadSize(5); }

uint32_t VideoHeaderV5::getKeyPos() const { return m_keyPos; }
void VideoHeaderV5::setKeyPos(uint32_t value) { m_keyPos = value; }
