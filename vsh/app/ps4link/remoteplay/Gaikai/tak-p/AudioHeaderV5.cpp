#include "PacketCodec.h"

AudioHeaderV5::AudioHeaderV5()
	: m_keyPos(0)
{
}

AudioHeaderV5::~AudioHeaderV5()
{
}

unsigned int AudioHeaderV5::getHeaderSize() const { return PacketCodec::getAudioHeaderSize(5); }

uint32_t AudioHeaderV5::getKeyPos() const { return m_keyPos; }
void AudioHeaderV5::setKeyPos(uint32_t value) { m_keyPos = value; }
