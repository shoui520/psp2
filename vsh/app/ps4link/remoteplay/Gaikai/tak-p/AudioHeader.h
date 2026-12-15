#ifndef GAIKAI_TAKP_AUDIO_HEADER_H
#define GAIKAI_TAKP_AUDIO_HEADER_H

#include <stdint.h>

class AudioPacketHeader {
public:
	virtual ~AudioPacketHeader() {}

	virtual unsigned int getHeaderSize() const { return 0; }

	virtual uint16_t getPacketIndex() const { return 0; }
	virtual void setPacketIndex(uint16_t) {}

	virtual uint16_t getFrameCount() const { return 0; }
	virtual void setFrameCount(uint16_t) {}

	virtual uint32_t getKeyPos() const { return 0; }
	virtual void setKeyPos(uint32_t) {}

	virtual uint32_t getTimestamp() const { return 0; }
	virtual void setTimestamp(uint32_t) {}
};

class AudioHeaderV4 : public AudioPacketHeader {
public:
	AudioHeaderV4();
	virtual ~AudioHeaderV4();

	virtual unsigned int getHeaderSize() const;

	virtual uint16_t getPacketIndex() const;
	virtual void setPacketIndex(uint16_t value);

	virtual uint16_t getFrameCount() const;
	virtual void setFrameCount(uint16_t value);

protected:
	uint16_t m_packetIndex;
	uint16_t m_frameCount;
};

class AudioHeaderV5 : public AudioHeaderV4 {
public:
	AudioHeaderV5();
	virtual ~AudioHeaderV5();

	virtual unsigned int getHeaderSize() const;

	virtual uint32_t getKeyPos() const;
	virtual void setKeyPos(uint32_t value);

protected:
	uint32_t m_keyPos;
};

class AudioHeaderV7 : public AudioHeaderV5 {
public:
	AudioHeaderV7();
	virtual ~AudioHeaderV7();

	virtual unsigned int getHeaderSize() const;

	virtual uint32_t getKeyPos() const;
	virtual void setKeyPos(uint32_t value);

	virtual uint32_t getTimestamp() const;
	virtual void setTimestamp(uint32_t value);

protected:
	uint32_t m_keyPosV7;
	uint32_t m_timestamp;
};

#endif
