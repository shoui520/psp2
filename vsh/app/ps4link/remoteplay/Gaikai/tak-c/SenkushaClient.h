#ifndef GAIKAI_TAKC_SENKUSHA_CLIENT_H
#define GAIKAI_TAKC_SENKUSHA_CLIENT_H

#include "CriticalSection.h"
#include "IpAddress.h"
#include "TakionClock.h"
#include "TakionConnection.h"
#include "takion.pb.h"

#include <stdint.h>
#include <string>
#include <vector>

struct SenkushaConfig {
	bool enabled;
	bool useTrp;
	std::string host;
	std::string stunHost;
	bool useStun;
	std::string overrideHost;
	std::vector<int> ports;
	IpAddress localIp;
	uint16_t localPort;
	uint32_t pingTimeoutMs;
	int pingCount;
	uint32_t maxMtu;
	uint32_t initialMtu;
	uint32_t minMtu;
	int mtuRetries;
	uint32_t bwTimeoutMs;
	uint32_t bwInitBw;
	int bwMaxKbps;
	uint32_t bwFps;
	uint32_t bwMainDurationMs;
	float bwLossStep;
	float bwScaleFactor;
	float bwMaxAvgLoss;
	uint32_t bwLossWindow;
	float bwTotalLossThreshold;
	int bwMinKbps;
	uint32_t bwPrelimDurationMs;
	int bwStepKbps;
	uint32_t bwRetryDelayMs;
	bool useMux;

	SenkushaConfig();
	bool parseJson(const std::string &json);
};

class SenkushaClient {
public:
	explicit SenkushaClient(const SenkushaConfig &config);
	~SenkushaClient();

	bool connect(const std::string &host, uint16_t port);
	void close();

	int testRtt(std::vector<int> *outSamples);
	int testMtu(int rttMs);
	int testUpstreamMtu(int *outMtu, int rttMs);
	bool testBandwidth(int *inOutBwKbps, float *outLoss);

	void abort();
	void resetAbort();

	bool sendControlMessage(const GK::takion::proto::TakionMessage &msg);
	int receiveMessage(TakionMessagePacket *outPkt, int timeoutMs, int expectedCmd);

private:
	bool sendPingPacket(uint16_t testId, int seqNum, int64_t timestampUs, void *payloadBuf, size_t payloadSize);
	int receivePongPacket(uint16_t testId, int maxSeq, int expectedSize, int timeoutMs, int *outSeq);
	bool sendBandwidthStart(uint32_t testId, uint32_t durationMs, uint32_t bwKbps, uint32_t fps, uint32_t mtu);
	bool runBandwidthTest(int *inOutBwKbps, float *outLoss, uint32_t durationMs);
	bool sendBandwidthStop(uint32_t testId);
	static void logCallback(int level, const std::string &msg);

	TakionConnection *m_connection;
	SenkushaConfig m_config;
	TakionClock m_clock;
	uint32_t m_pingTestId;
	uint32_t m_bwTestId;
	uint32_t m_minRtt;
	uint32_t m_downMtu;
	uint32_t m_upMtu;
	CriticalSection m_abortLock;
	bool m_aborted;
};

#endif
