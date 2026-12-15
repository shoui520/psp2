#include "PacketCodec.h"

AudioHeaderV7::AudioHeaderV7()
	: m_keyPosV7(0),
	  m_timestamp(0)
{
}

AudioHeaderV7::~AudioHeaderV7()
{
}

unsigned int AudioHeaderV7::getHeaderSize() const { return PacketCodec::getAudioHeaderSize(7); }

uint32_t AudioHeaderV7::getKeyPos() const { return m_keyPosV7; }
void AudioHeaderV7::setKeyPos(uint32_t value) { m_keyPosV7 = value; }

uint32_t AudioHeaderV7::getTimestamp() const { return m_timestamp; }
void AudioHeaderV7::setTimestamp(uint32_t value) { m_timestamp = value; }
