#include "PacketCodec.h"

AudioHeaderV4::AudioHeaderV4()
	: m_packetIndex(0),
	  m_frameCount(0)
{
}

AudioHeaderV4::~AudioHeaderV4()
{
}

unsigned int AudioHeaderV4::getHeaderSize() const { return PacketCodec::getAudioHeaderSize(4); }

uint16_t AudioHeaderV4::getPacketIndex() const { return m_packetIndex; }
void AudioHeaderV4::setPacketIndex(uint16_t value) { m_packetIndex = value; }

uint16_t AudioHeaderV4::getFrameCount() const { return m_frameCount; }
void AudioHeaderV4::setFrameCount(uint16_t value) { m_frameCount = value; }
