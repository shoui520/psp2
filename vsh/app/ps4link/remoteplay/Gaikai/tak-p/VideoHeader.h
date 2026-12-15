#ifndef GAIKAI_TAKP_VIDEO_HEADER_H
#define GAIKAI_TAKP_VIDEO_HEADER_H

#include <stdint.h>

class VideoPacketHeader {
public:
	virtual ~VideoPacketHeader() {}

	virtual unsigned int getHeaderSize() const { return 0; }
	virtual unsigned int getKeyFrameHeaderSize() const { return 0; }
	virtual unsigned int getExtendedHeaderSize() const { return 0; }
	virtual unsigned int getMaxPayloadSize() const { return 0; }

	virtual uint8_t getCodec() const { return 0; }
	virtual void setCodec(uint8_t) {}

	virtual int getFlags() const { return 255; }
	virtual void setFlags(int) {}

	virtual uint16_t getFecUnitCount() const { return 0; }
	virtual void setFecUnitCount(uint16_t) {}

	virtual uint16_t getFrameIndex() const { return 0; }
	virtual void setFrameIndex(uint16_t) {}

	virtual bool isExtended() const { return false; }
	virtual void setExtended(bool) {}

	virtual bool isLastUnit() const { return false; }
	virtual void setLastUnit(bool) {}

	virtual bool isFirstUnit() const { return false; }
	virtual void setFirstUnit(bool) {}

	virtual bool isKeyFrame() const { return false; }
	virtual void setKeyFrame(bool) {}

	virtual uint16_t getKeyFrameId() const { return 0; }
	virtual void setKeyFrameId(uint16_t) {}

	virtual uint16_t getTotalUnits() const { return 0; }
	virtual void setTotalUnits(uint16_t) {}

	virtual uint16_t getUnitIndex() const { return 0; }
	virtual void setUnitIndex(uint16_t) {}

	virtual uint32_t getTimestamp() const { return 0; }
	virtual void setTimestamp(uint32_t) {}

	virtual uint16_t getPacketIndex() const { return 0; }
	virtual void setPacketIndex(uint16_t) {}

	virtual uint16_t getSliceTotalUnits() const { return 0; }
	virtual void setSliceTotalUnits(uint16_t) {}

	virtual uint16_t getSliceUnitIndex() const { return 0; }
	virtual void setSliceUnitIndex(uint16_t) {}

	virtual uint32_t getKeyPos() const { return 0; }
	virtual void setKeyPos(uint32_t) {}

	virtual uint32_t getExtendedTimestamp() const { return 0; }
	virtual void setExtendedTimestamp(uint32_t) {}
};

class VideoHeaderV4 : public VideoPacketHeader {
public:
	VideoHeaderV4();
	virtual ~VideoHeaderV4();

	virtual unsigned int getHeaderSize() const;
	virtual unsigned int getKeyFrameHeaderSize() const;
	virtual unsigned int getExtendedHeaderSize() const;
	virtual unsigned int getMaxPayloadSize() const;

	virtual uint8_t getCodec() const;
	virtual void setCodec(uint8_t value);

	virtual int getFlags() const;
	virtual void setFlags(int value);

	virtual uint16_t getFecUnitCount() const;
	virtual void setFecUnitCount(uint16_t value);

	virtual uint16_t getFrameIndex() const;
	virtual void setFrameIndex(uint16_t value);

	virtual bool isExtended() const;
	virtual void setExtended(bool value);

	virtual bool isLastUnit() const;
	virtual void setLastUnit(bool value);

	virtual bool isFirstUnit() const;
	virtual void setFirstUnit(bool value);

	virtual bool isKeyFrame() const;
	virtual void setKeyFrame(bool value);

	virtual uint16_t getKeyFrameId() const;
	virtual void setKeyFrameId(uint16_t value);

	virtual uint16_t getTotalUnits() const;
	virtual void setTotalUnits(uint16_t value);

	virtual uint16_t getUnitIndex() const;
	virtual void setUnitIndex(uint16_t value);

	virtual uint32_t getTimestamp() const;
	virtual void setTimestamp(uint32_t value);

	virtual uint16_t getPacketIndex() const;
	virtual void setPacketIndex(uint16_t value);

	virtual uint16_t getSliceTotalUnits() const;
	virtual void setSliceTotalUnits(uint16_t value);

	virtual uint16_t getSliceUnitIndex() const;
	virtual void setSliceUnitIndex(uint16_t value);

protected:
	bool m_isKeyFrame;
	uint16_t m_packetIndex;
	uint16_t m_frameIndex;
	uint16_t m_unitIndex;
	uint16_t m_totalUnits;
	uint16_t m_fecUnitCount;
	int m_flags;
	uint32_t m_timestamp;
	uint16_t m_keyFrameId;
	bool m_isExtended;
	uint16_t m_sliceTotalUnits;
	uint16_t m_sliceUnitIndex;
	bool m_isFirstUnit;
	bool m_isLastUnit;
	uint8_t m_codec;
};

class VideoHeaderV5 : public VideoHeaderV4 {
public:
	VideoHeaderV5();
	virtual ~VideoHeaderV5();

	virtual unsigned int getHeaderSize() const;
	virtual unsigned int getKeyFrameHeaderSize() const;
	virtual unsigned int getExtendedHeaderSize() const;
	virtual unsigned int getMaxPayloadSize() const;

	virtual uint32_t getKeyPos() const;
	virtual void setKeyPos(uint32_t value);

protected:
	uint32_t m_keyPos;
};

class VideoHeaderV7 : public VideoHeaderV5 {
public:
	VideoHeaderV7();
	virtual ~VideoHeaderV7();

	virtual unsigned int getHeaderSize() const;
	virtual unsigned int getKeyFrameHeaderSize() const;
	virtual unsigned int getExtendedHeaderSize() const;
	virtual unsigned int getMaxPayloadSize() const;

	virtual uint32_t getKeyPos() const;
	virtual void setKeyPos(uint32_t value);

	virtual uint32_t getExtendedTimestamp() const;
	virtual void setExtendedTimestamp(uint32_t value);

protected:
	uint32_t m_keyPosV7;
	uint32_t m_extendedTimestamp;
};

#endif
