#ifndef GAIKAI_TAKC_CONGESTION_CONTROL_H
#define GAIKAI_TAKC_CONGESTION_CONTROL_H

#include "CriticalSection.h"
#include "VideoHeader.h"
#include <bitset>
#include <stdint.h>
#include <vector>

struct CongestionPacketSample {
	uint32_t packetIndex;
	uint32_t serverTimestamp;
	uint32_t localTimestamp;
	bool valid;
};

struct CongestionFrameMask {
	uint32_t frameIndex;
	std::bitset<1024> receivedUnits;
};

struct CongestionStats {
	uint32_t videoSeqStart;
	uint32_t keySeqStart;
	uint32_t receivedCount;
	uint32_t lostCount;
	uint32_t avgDelay;
};

class CongestionControl {
public:
	CongestionControl();
	~CongestionControl();

	void recordPacket(const VideoPacketHeader *header, uint32_t serverTs, uint32_t localTs);
	CongestionStats computeStats();
	void reset();
	uint32_t getLastKeyFrameIndex();

private:
	void markLateUnit(CongestionFrameMask *mask, uint32_t frameIndex, uint16_t unitIndex);
	void updateExpected(CongestionFrameMask *mask, uint8_t isKeyFrame, uint32_t frameIndex, uint32_t packetIndex, uint16_t unitIndex);

	CriticalSection m_lock;
	std::vector<CongestionPacketSample> m_activeSamples;
	std::vector<CongestionPacketSample> m_swapSamples;
	uint32_t m_lostCount;
	uint32_t m_expectedVideoSeq;
	uint32_t m_expectedKeySeq;
	uint32_t m_lastVideoSeq;
	uint32_t m_lastKeySeq;
	CongestionFrameMask m_frameMasks[2];
};

#endif
