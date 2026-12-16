#include "CongestionControl.h"
#include "PacketCodec.h"
#include <iostream>
#include <map>

struct DelayBucket {
	uint32_t count;
	int64_t sum;
	DelayBucket() : count(0), sum(0) {}
};

CongestionControl::CongestionControl()
	: m_lostCount(0),
	  m_expectedVideoSeq(0),
	  m_expectedKeySeq(0),
	  m_lastVideoSeq(0),
	  m_lastKeySeq(0)
{
	for (int i = 0; i < 2; ++i) {
		m_frameMasks[i].frameIndex = 0;
		m_frameMasks[i].receivedUnits.reset();
	}
	m_activeSamples.reserve(120);
	m_swapSamples.reserve(120);
}

CongestionControl::~CongestionControl()
{
}

void CongestionControl::markLateUnit(CongestionFrameMask *mask, uint32_t frameIndex, uint16_t unitIndex)
{
	if (unitIndex >= 1024)
		return;
	if (frameIndex != mask->frameIndex)
		return;
	if (!mask->receivedUnits.test(unitIndex)) {
		mask->receivedUnits.set(unitIndex);
		if (m_lostCount != 0)
			--m_lostCount;
	}
}

void CongestionControl::updateExpected(CongestionFrameMask *mask, uint8_t isKeyFrame, uint32_t frameIndex, uint32_t packetIndex, uint16_t unitIndex)
{
	uint32_t nextSeq = packetIndex + 1;
	if (isKeyFrame == 1)
		m_expectedKeySeq = nextSeq;
	else
		m_expectedVideoSeq = nextSeq;

	if (mask->frameIndex == frameIndex) {
		if (unitIndex < 1024)
			mask->receivedUnits.set(unitIndex);
	} else {
		mask->frameIndex = frameIndex;
		mask->receivedUnits.reset();
	}
}

void CongestionControl::recordPacket(const VideoPacketHeader *header, uint32_t serverTs, uint32_t localTs)
{
	uint16_t frameIndex = header->getFrameIndex();
	uint32_t packetIndex = header->getPacketIndex();
	uint32_t unitIndex = header->getUnitIndex();
	CongestionFrameMask *mask = &m_frameMasks[header->isKeyFrame() ? 1 : 0];

	AutoLock lock(&m_lock);
	uint32_t expected = (header->isKeyFrame() == 1) ? m_expectedKeySeq : m_expectedVideoSeq;

	if (packetIndex == expected) {
		if (m_activeSamples.size() > 240)
			m_activeSamples.clear();
		CongestionPacketSample sample;
		sample.packetIndex = packetIndex;
		sample.serverTimestamp = serverTs;
		sample.localTimestamp = localTs;
		sample.valid = true;
		m_activeSamples.push_back(sample);
		updateExpected(mask, header->isKeyFrame() ? 1 : 0, frameIndex, packetIndex, static_cast<uint16_t>(unitIndex));
	} else if (expected < packetIndex) {
		uint32_t diff = packetIndex - expected;
		if (diff < 0x7FFF) {
			m_lostCount += diff;
			updateExpected(mask, header->isKeyFrame() ? 1 : 0, frameIndex, packetIndex, static_cast<uint16_t>(unitIndex));
		} else {
			markLateUnit(mask, frameIndex, static_cast<uint16_t>(unitIndex));
		}
	} else if (expected > packetIndex) {
		uint32_t diff = expected - packetIndex;
		if (diff <= 0x7FFF) {
			markLateUnit(mask, frameIndex, static_cast<uint16_t>(unitIndex));
		} else {
			uint32_t wrapDiff = (packetIndex - expected) + 0x10000;
			if (wrapDiff == 0) {
				CongestionPacketSample sample;
				sample.packetIndex = packetIndex;
				sample.serverTimestamp = serverTs;
				sample.localTimestamp = localTs;
				sample.valid = true;
				m_activeSamples.push_back(sample);
			} else {
				m_lostCount += wrapDiff;
			}
			updateExpected(mask, header->isKeyFrame() ? 1 : 0, frameIndex, packetIndex, static_cast<uint16_t>(unitIndex));
		}
	}
}

CongestionStats CongestionControl::computeStats()
{
	m_swapSamples.clear();
	uint32_t curVideoSeq;
	uint32_t curKeySeq;
	uint32_t startVideoSeq;
	uint32_t startKeySeq;
	uint32_t lostCount;
	{
		AutoLock lock(&m_lock);
		curVideoSeq = m_expectedVideoSeq;
		curKeySeq = m_expectedKeySeq;
		startVideoSeq = m_lastVideoSeq;
		startKeySeq = m_lastKeySeq;
		lostCount = m_lostCount;
		m_activeSamples.swap(m_swapSamples);
		m_lastVideoSeq = curVideoSeq;
		m_lastKeySeq = curKeySeq;
		m_lostCount = 0;
	}

	int bestBucketKey = 0;
	std::map<int, DelayBucket> buckets;
	uint32_t maxCount = 0;
	for (std::vector<CongestionPacketSample>::iterator it = m_swapSamples.begin();
	     it != m_swapSamples.end(); ++it) {
		if (it->serverTimestamp != 0) {
			int32_t diff = static_cast<int32_t>(it->localTimestamp - it->serverTimestamp);
			int key = static_cast<int>(it->serverTimestamp) / 25;
			DelayBucket &bucket = buckets[key];
			++bucket.count;
			bucket.sum += diff;
			if (bucket.count > maxCount) {
				maxCount = bucket.count;
				bestBucketKey = key;
			}
		}
	}

	int64_t totalSum = buckets[bestBucketKey].sum;
	int64_t totalCount = buckets[bestBucketKey].count;
	totalSum += buckets[bestBucketKey - 1].sum;
	totalCount += buckets[bestBucketKey - 1].count;
	totalSum += buckets[bestBucketKey + 1].sum;
	totalCount += buckets[bestBucketKey + 1].count;

	uint32_t videoDiff = curVideoSeq - startVideoSeq;
	if (curVideoSeq < startVideoSeq)
		videoDiff += 0x10000;
	uint32_t keyDiff = curKeySeq - startKeySeq;
	if (curKeySeq < startKeySeq)
		keyDiff += 0x10000;

	uint32_t avgDelay = 0;
	if (totalCount != 0)
		avgDelay = static_cast<uint32_t>(totalSum / totalCount);

	CongestionStats stats;
	stats.videoSeqStart = startVideoSeq;
	stats.keySeqStart = startKeySeq;
	stats.receivedCount = videoDiff + keyDiff;
	stats.lostCount = lostCount;
	stats.avgDelay = avgDelay;
	return stats;
}

void CongestionControl::reset()
{
	AutoLock lock(&m_lock);
	m_activeSamples.clear();
	m_lostCount = 0;
	m_lastVideoSeq = m_expectedVideoSeq;
	m_lastKeySeq = m_expectedKeySeq;
}

uint32_t CongestionControl::getLastKeyFrameIndex()
{
	AutoLock lock(&m_lock);
	return m_frameMasks[1].frameIndex;
}
