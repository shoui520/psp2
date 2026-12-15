#ifndef GAIKAI_UTILS_FEC_FRAME_CODEC_H
#define GAIKAI_UTILS_FEC_FRAME_CODEC_H

#include "FecCodec.h"
#include "PredecErc.h"

#include <stddef.h>
#include <stdint.h>
#include <vector>

struct FecSliceInfo {
	uint16_t sliceCount;
	uint16_t sliceIndex;
	uint8_t isStart;
	uint8_t isEnd;

	FecSliceInfo()
		: sliceCount(0), sliceIndex(0), isStart(0), isEnd(0)
	{
	}
};

class FecFrameCodec {
public:
	enum ErrorResult {
		Error_BadHeader = -1,
		Error_None = 0,
		Error_CorrectFailed = 1,
		Error_PreDecFailed = 2,
		Error_PreDecSuccess = 3
	};

	FecFrameCodec();
	virtual ~FecFrameCodec();

	void ensureBuffer(size_t size, bool preserveData);
	void freePredecErc();
	static const char *errorToString(ErrorResult err);

	void reset(uint32_t packetSize, uint32_t dataPacketCount, uint32_t fecPacketCount, bool multiSlice);
	void addPacket(const void *data, size_t size, uint32_t index, int mbCount, const FecSliceInfo *sliceInfo);
	void setEncodePacket(const void *data, size_t size, uint32_t index);
	ErrorResult assembleFrame(bool readLengthHeader, size_t *outSize);
	bool collectPackets(std::vector<uint8_t *> &packets, std::vector<int> &sizes, std::vector<uint32_t> &missingIndices);
	bool collectMultiSlicePackets(std::vector<uint8_t *> &packets, std::vector<int> &sizes,
		std::vector<uint32_t> &missingIndices, uint32_t sliceCount);
	ErrorResult decodeFec();
	ErrorResult decodeFrame(size_t *outSize);
	ErrorResult concealMissingFrames(size_t *inOutSize, int frameIndex,
		std::vector<uint32_t> &outFrameIndices, std::vector<size_t> &outFrameSizes);
	bool encodeFrame();
	size_t getBufferCapacity() const;
	static size_t align4Pad(size_t size);
	bool initPredecErc(uint8_t *spsPpsData, int dataSize);
	bool appendConcealedFrame(size_t *inOutSize, std::vector<size_t> &frameSizes);

	uint32_t m_packetSize;
	uint32_t m_dataPacketCount;
	uint32_t m_fecPacketCount;
	uint32_t m_receivedDataCount;
	uint32_t m_receivedFecCount;
	uint32_t m_sliceCount;
	size_t m_bufferCapacity;
	uint8_t *m_buffer;
	std::vector<size_t> m_packetSizes;
	std::vector<int> m_mbCounts;
	std::vector<FecSliceInfo> m_sliceInfos;
	FecCodec m_fecCodec;
	PredecErc *m_predecErc;
	int m_maxFrameNum;
	int m_lastFrameNum;
	bool m_multiSlice;
};

#endif
