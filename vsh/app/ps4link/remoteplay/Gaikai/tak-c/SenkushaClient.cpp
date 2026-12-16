#include "SenkushaClient.h"
#include "ByteOrder.h"
#include "GaikaiLog.h"
#include "JsonUtil.h"
#include "PacketCodec.h"
#include "senkusha.pb.h"

#include <algorithm>
#include <deque>
#include <kernel/threadmgr.h>
#include <math.h>
#include <string.h>
#include <vector>

using namespace GK::takion::proto;
using namespace GK::takion::proto::senkusha;

namespace {

class EchoExecutor {
public:
	explicit EchoExecutor(SenkushaClient *client)
		: m_ok(false), m_msg(), m_client(client)
	{
		m_msg.set_type(TakionMessage::SENKUSHA);
		m_msg.mutable_senkushapayload()->set_command(SenkushaPayload::ECHO_COMMAND);
		m_msg.mutable_senkushapayload()->mutable_echocommand()->set_state(true);
		m_ok = m_client->sendControlMessage(m_msg);
	}

	~EchoExecutor()
	{
		if (m_ok) {
			m_msg.mutable_senkushapayload()->mutable_echocommand()->set_state(false);
			m_client->sendControlMessage(m_msg);
		}
	}

	bool isOk() const { return m_ok; }

private:
	bool m_ok;
	TakionMessage m_msg;
	SenkushaClient *m_client;
};

}

static GaikaiLog *g_senkushaLog = GaikaiLog::getLogger(13);
static uint32_t g_minMtuHeaderSize =
	PacketCodec::getVideoKeyFrameHeaderSize(7) - PacketCodec::getVideoExtendedHeaderSize(7) + 1;
static const uint32_t kMaxPollTimeoutMs = 100;

SenkushaClient::SenkushaClient(const SenkushaConfig &config)
	: m_connection(0),
	  m_config(config),
	  m_clock(),
	  m_pingTestId(0),
	  m_bwTestId(0),
	  m_minRtt(9999),
	  m_downMtu(config.maxMtu),
	  m_upMtu(config.maxMtu),
	  m_abortLock(),
	  m_aborted(false)
{
}

SenkushaClient::~SenkushaClient()
{
	close();
}

bool SenkushaClient::connect(const std::string &host, uint16_t port)
{
	std::string targetHost = m_config.overrideHost.empty() ? host : m_config.overrideHost;
	g_senkushaLog->info("SenkushaClient::connect - %s:%hu:%hu", targetHost.c_str(), port, m_config.localPort);

	TakionConnection *conn = new TakionConnection(targetHost, port, 11, 0, 0);
	conn->setLogCallback(logCallback);
	conn->setProtoVersion(7);
	conn->setMaxPacketSize(static_cast<uint16_t>(m_config.minMtu));

	std::string emptyKey("");
	std::string emptySpec("");
	int rc = conn->connect(m_config.host, emptyKey, emptySpec,
		m_config.localPort, 0, 0, m_config.useMux,
		0, 0, 0, 0);
	if (rc > 0) {
		if (rc <= 1)
			g_senkushaLog->info("Connect failed %s:%hu", targetHost.c_str(), port);
		else if (rc <= 2)
			g_senkushaLog->warn("Handshake failed %s:%hu", targetHost.c_str(), port);
	} else if (rc >= 0) {
		g_senkushaLog->debug("Connected to %s:%hu", targetHost.c_str(), port);
		m_connection = conn;
		conn = 0;
	}

	if (conn != 0) {
		conn->close();
		delete conn;
		return false;
	}

	if (m_connection != 0)
		m_connection->setStarted(true);
	return true;
}

void SenkushaClient::close()
{
	g_senkushaLog->debug("SenkushaClient::close");
	if (m_connection != 0) {
		TakionMessage msg;
		msg.set_type(TakionMessage::DISCONNECT);
		msg.mutable_disconnectpayload()->set_reason("Client Disconnecting");
		sendControlMessage(msg);
		m_connection->close();
		delete m_connection;
		m_connection = 0;
	}
}

int SenkushaClient::testRtt(std::vector<int> *outSamples)
{
	EchoExecutor echo(this);
	if (!echo.isOk()) {
		g_senkushaLog->error("testRtt() - returning because echoexecutor failed\n");
		return 9999;
	}

	int muxOverhead = m_connection->isMuxed() ? 4 : 0;
	size_t payloadSize = 547 - PacketCodec::getVideoHeaderSize(7) - muxOverhead;
	uint8_t *buf = new uint8_t[payloadSize];
	memset(buf, 0, payloadSize);

	m_minRtt = 9999;
	int received = 0;
	uint32_t timeoutMs = m_config.pingTimeoutMs;
	uint32_t pollMs = std::min(kMaxPollTimeoutMs, timeoutMs);
	uint16_t testId = static_cast<uint16_t>(m_pingTestId++);
	uint64_t startUs = m_clock.now();
	int expectedSeq = 0;
	int sentSeq = 0;
	int dropped = 0;

	while (!m_aborted) {
		uint64_t nowUs = m_clock.now();
		if (nowUs - startUs > static_cast<uint64_t>(m_config.pingTimeoutMs) * 1000) {
			g_senkushaLog->info("Ping test timed out");
			break;
		}
		int seq = sentSeq++;
		sendPingPacket(testId, seq, nowUs, buf, payloadSize);
		int recvSeq = 0;
		int rttMs = receivePongPacket(testId, sentSeq, static_cast<int>(payloadSize), static_cast<int>(pollMs), &recvSeq);
		if (rttMs >= 0) {
			if (expectedSeq <= recvSeq) {
				if (expectedSeq < recvSeq) {
					g_senkushaLog->warn("Dropped Ping detected: expectedId=%d recvdId=%d", expectedSeq, recvSeq);
					dropped += recvSeq - expectedSeq;
					expectedSeq = recvSeq;
				}
				++expectedSeq;
				++received;
				g_senkushaLog->trace("Ping took %d ms RTT", rttMs);
				if (static_cast<uint32_t>(rttMs) < m_minRtt)
					m_minRtt = static_cast<uint32_t>(rttMs);
				if (outSamples != 0)
					outSamples->push_back(rttMs);
				if (received >= m_config.pingCount)
					break;
			} else {
				g_senkushaLog->warn("Dropped late PING reply: expectedId=%d recvdId=%d", expectedSeq, recvSeq);
			}
		}
	}

	delete[] buf;
	return static_cast<int>(m_minRtt);
}

int SenkushaClient::testMtu(int rttMs)
{
	int curMtu = static_cast<int>(m_config.maxMtu);
	int minMtu = static_cast<int>(m_config.minMtu);
	int maxMtu = curMtu;
	int retries = m_config.mtuRetries;
	int timeoutCalc = 5 * rttMs;
	int minTimeout = 50;
	int timeoutMs = std::max(timeoutCalc, minTimeout);

	g_senkushaLog->debug("Starting MTU test, min=%u max=%u start=%d retry=%u timeoutms=%u",
		minMtu, curMtu, curMtu, retries, timeoutMs);

	int lastValidMtu = -1;
	uint32_t mtuId = 0;

	TakionMessage msg;
	msg.set_type(TakionMessage::SENKUSHA);
	SenkushaPayload *payload = msg.mutable_senkushapayload();
	payload->set_command(SenkushaPayload::MTU_COMMAND);
	MtuCommand *cmd = payload->mutable_mtucommand();

	bool firstProbe = true;
	while (!m_aborted) {
		cmd->set_mtureq(static_cast<uint32_t>(curMtu));
		cmd->set_num(1);

		int gotMtu = 0;
		for (int attempt = 0; attempt < retries; ++attempt) {
			gotMtu = 0;
			++mtuId;
			cmd->set_id(mtuId);
			if (!sendControlMessage(msg)) {
				g_senkushaLog->error("Send MTU control msg failed, mtuid=%u curmtu=%u lastvalidmtu=%d retry=%d",
					mtuId, curMtu, lastValidMtu, attempt);
				if (lastValidMtu > 0) {
					m_downMtu = static_cast<uint32_t>(lastValidMtu);
					m_connection->setMaxPacketSize(static_cast<uint16_t>(m_downMtu));
				}
				return lastValidMtu;
			}

			bool gotAv = false;
			bool gotCtrl = false;
			bool waiting = true;
			while (waiting && !m_aborted) {
				TakionMessagePacket pkt;
				int r = receiveMessage(&pkt, timeoutMs, SenkushaPayload::MTU_COMMAND);
				if (r < 0) {
					g_senkushaLog->error("MTU Recv msg failed, mtuid=%u curmtu=%u lastvalidmtu=%d retry=%d",
						mtuId, curMtu, lastValidMtu, attempt);
					break;
				}
				if (r != 0) {
					if (pkt.type != TakionMessagePacket::TYPE_CONTROL) {
						int pktSize = static_cast<int>(pkt.payloadSize) +
							static_cast<int>(m_connection->getCodec()->getVideoHeaderWireSize(pkt.videoHeader)) +
							m_connection->getHeaderOverhead();
						if (pkt.videoHeader->getFrameIndex() == mtuId && pktSize == curMtu) {
							gotMtu = pktSize;
							g_senkushaLog->debug("MTU recv av id=%d mtusize=%d", mtuId, pktSize);
							gotAv = true;
							if (gotCtrl)
								waiting = false;
						}
					} else {
						const SenkushaPayload &sp = pkt.controlMsg.senkushapayload();
						if (sp.has_mtucommand()) {
							const MtuCommand &mc = sp.mtucommand();
							if (mc.id() == mtuId) {
								gotCtrl = true;
								if (gotAv || (mc.has_mtusent() && mc.mtusent() == 0)) {
									g_senkushaLog->debug("MTU recv ctrl id=%d mtusent=%d", mc.id(), mc.mtusent());
									waiting = false;
								}
							}
						}
					}
					pkt.release();
				}
			}

			if (gotMtu != 0)
				break;
		}

		if (gotMtu <= 0) {
			if (firstProbe) {
				curMtu = minMtu;
			} else {
				if (curMtu == minMtu) {
					g_senkushaLog->debug("failed to receive min=%d", minMtu);
					break;
				}
				maxMtu = curMtu;
				curMtu = minMtu + (curMtu - minMtu) / 2;
				if (curMtu == maxMtu)
					break;
			}
		} else {
			if (firstProbe) {
				lastValidMtu = gotMtu;
				break;
			}
			lastValidMtu = gotMtu;
			minMtu = curMtu;
			curMtu += (maxMtu - curMtu) / 2;
			if (curMtu == minMtu)
				break;
		}

		firstProbe = false;
		g_senkushaLog->info("result: MTU=%d, min=%d, max=%d, cur=%d", gotMtu, minMtu, maxMtu, curMtu);
	}

	if (lastValidMtu >= minMtu)
		g_senkushaLog->info("mtu discovery success, mtu=%d", lastValidMtu);
	else
		g_senkushaLog->info("mtu discovery failed to receive minimum size %d", minMtu);

	m_downMtu = static_cast<uint32_t>(lastValidMtu);
	m_connection->setMaxPacketSize(static_cast<uint16_t>(m_downMtu));
	return lastValidMtu;
}

int SenkushaClient::testUpstreamMtu(int *outMtu, int rttMs)
{
	size_t curMtu = m_downMtu;
	int minMtu = static_cast<int>(m_config.minMtu);
	size_t maxMtu = m_config.maxMtu;
	int retries = m_config.mtuRetries;
	int timeoutCalc = 5 * rttMs;
	int minTimeout = 50;
	int timeoutMs = std::max(timeoutCalc, minTimeout);
	int muxOverhead = m_connection->isMuxed() ? 4 : 0;

	g_senkushaLog->debug("Starting Upstream MTU test, min=%u max=%u start=%d retry=%u timeoutms=%u",
		minMtu, maxMtu, curMtu, retries, timeoutMs);

	int lastValidMtu = -1;
	bool serverReady = false;
	int retCode = 0;

	TakionMessage startMsg;
	startMsg.set_type(TakionMessage::SENKUSHA);
	SenkushaPayload *startPayload = startMsg.mutable_senkushapayload();
	startPayload->set_command(SenkushaPayload::CLIENT_MTU_COMMAND);
	ClientMtuCommand *startCmd = startPayload->mutable_clientmtucommand();
	startCmd->set_mtureq(static_cast<uint32_t>(curMtu));
	startCmd->set_state(true);
	startCmd->set_mtudown(m_downMtu);
	startCmd->set_id(1);

	if (!sendControlMessage(startMsg)) {
		g_senkushaLog->error("testUpstreamMtu()::sendControlMessage() failed\n");
		return -1;
	}

	TakionMessagePacket replyPkt;
	if (receiveMessage(&replyPkt, timeoutMs, SenkushaPayload::CLIENT_MTU_COMMAND) <= 0) {
		g_senkushaLog->error("testUpstreamMtu()::MTU Recv msg failed, mtuid=%u curmtu=%u lastvalidmtu=%d",
			1, curMtu, -1);
	}
	if (replyPkt.type == TakionMessagePacket::TYPE_CONTROL) {
		const SenkushaPayload &sp = replyPkt.controlMsg.senkushapayload();
		if (sp.has_clientmtucommand()) {
			const ClientMtuCommand &cmc = sp.clientmtucommand();
			if (cmc.id() == 1)
				serverReady = true;
		}
	}

	if (serverReady) {
		int gotMtu = 0;
		bool firstProbe = true;
		while (!m_aborted) {
			int sentSeq = 0;
			int recvSeq = 0;
			for (int attempt = 0; attempt < retries; ++attempt) {
				gotMtu = 0;
				uint8_t *buf = new uint8_t[curMtu];
				memset(buf, 'G', curMtu);
				uint64_t nowUs = m_clock.now();
				size_t payloadSize = curMtu - 28 - PacketCodec::getVideoHeaderSize(7) - muxOverhead - 1;
				int seq = sentSeq++;
				if (sendPingPacket(0, seq, nowUs, buf, payloadSize)) {
					if (receivePongPacket(0, sentSeq, static_cast<int>(payloadSize), timeoutMs, &recvSeq) >= 0) {
						g_senkushaLog->debug("testUpstreamMtu()::Received packet's MTU = %d. SentId = %d, ReceivedId = %d\n",
							curMtu, sentSeq, recvSeq);
						gotMtu = static_cast<int>(curMtu);
					}
					delete[] buf;
					if (gotMtu != 0)
						break;
				} else {
					g_senkushaLog->debug("testUpstreamMtu()::Failed to send packet");
					delete[] buf;
				}
			}

			if (gotMtu <= 0) {
				if (firstProbe) {
					curMtu = static_cast<size_t>(minMtu);
				} else {
					if (static_cast<int>(curMtu) == minMtu) {
						g_senkushaLog->debug("testUpstreamMtu()::failed to receive min=%d", minMtu);
						break;
					}
					maxMtu = curMtu;
					curMtu = static_cast<size_t>(minMtu + static_cast<int>(curMtu - minMtu) / 2);
					if (curMtu == maxMtu)
						break;
				}
			} else {
				if (firstProbe) {
					lastValidMtu = gotMtu;
					break;
				}
				lastValidMtu = gotMtu;
				minMtu = static_cast<int>(curMtu);
				curMtu += static_cast<int>(maxMtu - curMtu) / 2;
				if (static_cast<int>(curMtu) == minMtu)
					break;
			}

			firstProbe = false;
			g_senkushaLog->info("testUpstreamMtu()::result:- MTU=%d, min=%d, max=%d, cur=%d",
				gotMtu, minMtu, maxMtu, curMtu);
		}

		if (lastValidMtu >= minMtu) {
			g_senkushaLog->info("testUpstreamMtu()::mtu discovery success, mtu=%d", lastValidMtu);
		} else {
			g_senkushaLog->info("testUpstreamMtu()::mtu discovery failed to receive minimum size %d, lastvalidmtu = %d",
				minMtu, lastValidMtu);
			retCode = -2;
			lastValidMtu = static_cast<int>(maxMtu) - 200;
		}
	} else {
		retCode = -2;
		lastValidMtu = static_cast<int>(maxMtu) - 200;
	}

	m_upMtu = static_cast<uint32_t>(lastValidMtu);
	*outMtu = lastValidMtu;

	TakionMessage endMsg;
	endMsg.set_type(TakionMessage::SENKUSHA);
	SenkushaPayload *endPayload = endMsg.mutable_senkushapayload();
	endPayload->set_command(SenkushaPayload::CLIENT_MTU_COMMAND);
	ClientMtuCommand *endCmd = endPayload->mutable_clientmtucommand();
	endCmd->set_mtureq(static_cast<uint32_t>(lastValidMtu));
	endCmd->set_state(false);
	endCmd->set_id(1);
	endCmd->set_mtudown(m_downMtu);
	if (!sendControlMessage(endMsg)) {
		g_senkushaLog->info("testUpstreamMtu()::sending final control message to record end of upstream test failed\n");
	}
	return retCode;
}

bool SenkushaClient::testBandwidth(int *inOutBwKbps, float *outLoss)
{
	*inOutBwKbps = m_config.bwMinKbps;
	if (!runBandwidthTest(inOutBwKbps, outLoss, m_config.bwPrelimDurationMs)) {
		g_senkushaLog->debug("bandwidth prelim test failed; bw=%d loss=%f", *inOutBwKbps, *outLoss);
		return false;
	}

	float lossThresh = *outLoss + m_config.bwLossStep;
	float maxLoss = std::max(lossThresh, m_config.bwMaxAvgLoss);
	*inOutBwKbps = m_config.bwMaxKbps;
	bool ok = runBandwidthTest(inOutBwKbps, outLoss, m_config.bwMainDurationMs);
	if (ok)
		return ok;

	g_senkushaLog->debug("bandwidth main test failed; bw=%d loss=%f", *inOutBwKbps, *outLoss);
	if (maxLoss < *outLoss) {
		int nextBw = static_cast<int>(m_config.bwScaleFactor * static_cast<float>(*inOutBwKbps));
		while (!m_aborted) {
			*inOutBwKbps = nextBw;
			ok = runBandwidthTest(inOutBwKbps, outLoss, m_config.bwMainDurationMs);
			if (!ok || *outLoss < m_config.bwMaxAvgLoss)
				break;
			float stepped = static_cast<float>(nextBw) - static_cast<float>(m_config.bwStepKbps);
			float scaled = m_config.bwScaleFactor * static_cast<float>(*inOutBwKbps);
			nextBw = static_cast<int>(std::max(stepped, scaled));
			if (nextBw < m_config.bwMinKbps)
				return false;
			sceKernelDelayThread(1000 * m_config.bwRetryDelayMs);
		}
	}
	return ok;
}

void SenkushaClient::abort()
{
	if (!m_aborted) {
		AutoLock lock(&m_abortLock);
		m_aborted = true;
	}
}

void SenkushaClient::resetAbort()
{
	if (m_aborted) {
		AutoLock lock(&m_abortLock);
		m_aborted = false;
	}
}

bool SenkushaClient::sendControlMessage(const TakionMessage &msg)
{
	TakionMessagePacket pkt;
	pkt.type = TakionMessagePacket::TYPE_CONTROL;
	pkt.controlMsg = msg;
	return m_connection->send(pkt) != 0;
}

int SenkushaClient::receiveMessage(TakionMessagePacket *outPkt, int timeoutMs, int expectedCmd)
{
	if (!m_connection->receive(outPkt, timeoutMs))
		return -1;
	if (outPkt->type == TakionMessagePacket::TYPE_VIDEO)
		return 1;
	if (outPkt->type == TakionMessagePacket::TYPE_AUDIO)
		return 1;
	if (outPkt->type == TakionMessagePacket::TYPE_CONTROL &&
		outPkt->controlMsg.type() == TakionMessage::SENKUSHA &&
		outPkt->controlMsg.has_senkushapayload()) {
		if (outPkt->controlMsg.senkushapayload().command() == expectedCmd)
			return 1;
	}
	outPkt->release();
	return 0;
}

bool SenkushaClient::sendPingPacket(uint16_t testId, int seqNum, int64_t timestampUs, void *payloadBuf, size_t payloadSize)
{
	TakionMessagePacket pkt;
	pkt.type = TakionMessagePacket::TYPE_VIDEO;
	pkt.videoHeader = m_connection->getCodec()->createVideoHeader();
	if (pkt.videoHeader == 0) {
		g_senkushaLog->error("Sending Ping Failed. No AVHeader returned");
		return false;
	}

	pkt.videoHeader->setFlags(255);
	pkt.videoHeader->setKeyFrameId(0);
	pkt.videoHeader->setFrameIndex(testId);
	pkt.videoHeader->setUnitIndex(static_cast<uint16_t>(seqNum));
	pkt.videoHeader->setTotalUnits(PacketCodec::getVideoMaxPayloadSize(m_connection->getCodec()->getVersion()));
	gk_writeBE64(static_cast<uint8_t *>(payloadBuf), static_cast<uint64_t>(timestampUs));
	pkt.payload = payloadBuf;
	pkt.payloadSize = payloadSize;

	g_senkushaLog->trace("Sending PING test %hd no %d", testId, seqNum);
	bool ok = m_connection->send(pkt) >= 0;
	delete pkt.videoHeader;
	return ok;
}

int SenkushaClient::receivePongPacket(uint16_t testId, int maxSeq, int expectedSize, int timeoutMs, int *outSeq)
{
	TakionMessagePacket pkt;
	if (receiveMessage(&pkt, timeoutMs, SenkushaPayload::ECHO_COMMAND) <= 0)
		return -1;

	if (pkt.type != TakionMessagePacket::TYPE_CONTROL &&
		(pkt.videoHeader == 0 ||
		 (pkt.videoHeader->getFrameIndex() == testId &&
		  pkt.videoHeader->getUnitIndex() < maxSeq)) &&
		static_cast<int>(pkt.payloadSize) == expectedSize) {
		int64_t sentUs = static_cast<int64_t>(gk_readBE64(static_cast<const uint8_t *>(pkt.payload)));
		*outSeq = pkt.videoHeader->getUnitIndex();
		g_senkushaLog->trace("Received PONG test %hx no %d", testId, *outSeq);
		pkt.release();
		return static_cast<int>((static_cast<int64_t>(m_clock.now()) - sentUs) / 1000);
	}

	pkt.release();
	return -1;
}

bool SenkushaClient::sendBandwidthStart(uint32_t testId, uint32_t durationMs, uint32_t bwKbps, uint32_t fps, uint32_t mtu)
{
	TakionMessage msg;
	msg.set_type(TakionMessage::SENKUSHA);
	msg.mutable_senkushapayload()->set_command(SenkushaPayload::BANDWIDTH_COMMAND);
	msg.mutable_senkushapayload()->mutable_bandwidthcommand()->set_id(testId);
	msg.mutable_senkushapayload()->mutable_bandwidthcommand()->set_time(durationMs);
	msg.mutable_senkushapayload()->mutable_bandwidthcommand()->set_bandwidth(bwKbps);
	msg.mutable_senkushapayload()->mutable_bandwidthcommand()->set_fps(fps);
	msg.mutable_senkushapayload()->mutable_bandwidthcommand()->set_mtu(mtu);
	return sendControlMessage(msg);
}

bool SenkushaClient::runBandwidthTest(int *inOutBwKbps, float *outLoss, uint32_t durationMs)
{
	if (m_aborted)
		return false;

	uint32_t testId = m_bwTestId++;
	uint32_t fps = m_config.bwFps;
	uint32_t mtu = m_downMtu;
	int targetBw = *inOutBwKbps;
	*outLoss = 1.0f;

	g_senkushaLog->debug("Starting Bandwidth test %u: duration=%u bw=%d fps=%u mtu=%u",
		testId, durationMs, *inOutBwKbps, fps, mtu);

	uint32_t naluCount = static_cast<uint32_t>(1000 * *inOutBwKbps) / 8 / (fps * mtu);
	if (naluCount == 0) {
		naluCount = 1;
		mtu = static_cast<uint32_t>(1000 * *inOutBwKbps) / 8 / fps;
	}

	if (mtu < g_minMtuHeaderSize + m_connection->getHeaderOverhead() + 4) {
		g_senkushaLog->info("Bandwidth too low for requested mtu/frame rate");
		*inOutBwKbps = 0;
		return false;
	}

	uint16_t curFrame = 0;
	uint32_t totalBytes = 0;
	uint32_t totalRecvd = 0;
	uint32_t totalSent = 0;
	uint32_t outOfOrder = 0;
	float totalLoss = 0.0f;
	std::vector<bool> receivedUnits(naluCount);
	uint32_t frameRecvd = 0;
	std::deque<int> lossHistory;
	int windowLost = 0;

	sendBandwidthStart(testId, durationMs, static_cast<uint32_t>(*inOutBwKbps), fps, mtu);

	uint32_t pollMs = std::min(kMaxPollTimeoutMs, durationMs);
	int64_t durationUs = 1000LL * durationMs;
	uint32_t bwTimeout = m_config.bwTimeoutMs;
	int64_t extraUs = static_cast<uint32_t>(2000 * std::min(m_minRtt, bwTimeout));
	uint64_t nowUs = m_clock.now();
	uint64_t endUs = nowUs + durationUs + extraUs;
	uint64_t firstPktUs = 0;
	bool running = true;
	bool terminatedEarly = false;

	do {
		TakionMessagePacket pkt;
		if (receiveMessage(&pkt, static_cast<int>(pollMs), SenkushaPayload::BANDWIDTH_COMMAND) > 0) {
			if (pkt.type != TakionMessagePacket::TYPE_CONTROL) {
				if (pkt.payloadSize >= 4) {
					uint32_t pktTestId = gk_readBE32(static_cast<const uint8_t *>(pkt.payload));
					if (pktTestId == testId) {
						if (firstPktUs == 0) {
							firstPktUs = m_clock.now();
							endUs = firstPktUs + durationUs + extraUs;
						}
						if (pkt.videoHeader->getFrameIndex() >= curFrame) {
							if (pkt.videoHeader->getFrameIndex() > curFrame) {
								int lostFrames = pkt.videoHeader->getFrameIndex() - curFrame - 1;
								for (int i = 0; i < lostFrames; ++i) {
									windowLost += static_cast<int>(naluCount);
									lossHistory.push_back(static_cast<int>(naluCount));
									if (lossHistory.size() > m_config.bwLossWindow) {
										windowLost -= lossHistory.front();
										lossHistory.pop_front();
									}
								}
								int lostNalus = static_cast<int>(receivedUnits.size()) - static_cast<int>(frameRecvd);
								windowLost += lostNalus;
								lossHistory.push_back(lostNalus);
								if (lossHistory.size() > m_config.bwLossWindow) {
									windowLost -= lossHistory.front();
									lossHistory.pop_front();
								}
								float frameLoss = static_cast<float>(windowLost) /
									static_cast<float>(lossHistory.size() * naluCount);
								totalLoss += frameLoss;

								if (m_config.bwMaxAvgLoss > 0.0f &&
									lossHistory.size() >= m_config.bwLossWindow &&
									frameLoss > m_config.bwMaxAvgLoss) {
									*outLoss = frameLoss;
									g_senkushaLog->info("Average receive loss is too great, stopping.  loss=%f, maxloss=%f, frame=%d",
										static_cast<double>(*outLoss), static_cast<double>(m_config.bwMaxAvgLoss),
										pkt.videoHeader->getFrameIndex());
									sendBandwidthStop(testId);
									terminatedEarly = true;
								}
								if (m_config.bwTotalLossThreshold > 0.0f && totalLoss > m_config.bwTotalLossThreshold) {
									*outLoss = frameLoss;
									g_senkushaLog->info("Loss Threshold exceeded, stopping.  loss=%f, totalLoss=%f, threshold=%f",
										static_cast<double>(*outLoss), static_cast<double>(totalLoss),
										static_cast<double>(m_config.bwTotalLossThreshold));
									sendBandwidthStop(testId);
									terminatedEarly = true;
								}

								g_senkushaLog->trace("Frame complete. lostFrames=%d lostNalus=%d frameLoss=%f",
									lostFrames, lostNalus, static_cast<double>(frameLoss));
								receivedUnits.clear();
								receivedUnits.resize(pkt.videoHeader->getTotalUnits(), false);
								frameRecvd = 0;
								curFrame = pkt.videoHeader->getFrameIndex();
							}

							uint32_t unitIdx = pkt.videoHeader->getUnitIndex();
							if (unitIdx < receivedUnits.size()) {
								if (!receivedUnits[unitIdx]) {
									receivedUnits[unitIdx] = true;
									++frameRecvd;
									++totalRecvd;
									totalBytes += static_cast<uint32_t>(pkt.payloadSize) +
										m_connection->getCodec()->getVideoHeaderWireSize(pkt.videoHeader) +
										m_connection->getHeaderOverhead();
								}
							}
							pkt.release();
							nowUs = m_clock.now();
						} else {
							++outOfOrder;
							g_senkushaLog->trace("Dropping out-of-order packet from frame %u",
								pkt.videoHeader->getFrameIndex());
							pkt.release();
						}
					} else {
						g_senkushaLog->info("Dropping packet from unrelated test: id=%u", pktTestId);
						pkt.release();
					}
				} else {
					g_senkushaLog->info("Dropping invalid bw test packet: size=%u", pkt.payloadSize);
					pkt.release();
				}
			} else {
				const SenkushaPayload &sp = pkt.controlMsg.senkushapayload();
				if (sp.has_bandwidthcommand()) {
					const BandwidthCommand &bc = sp.bandwidthcommand();
					if (bc.id() == testId) {
						g_senkushaLog->debug("Received reply from server, updating stream params");
						durationMs = bc.time();
						durationUs = 1000LL * durationMs;
						endUs = durationUs + (firstPktUs != 0 ? firstPktUs : nowUs) + extraUs;
						if (bc.has_bandwidth())
							bc.bandwidth();
						if (bc.has_fps())
							bc.fps();
						if (bc.has_nalucount())
							naluCount = bc.nalucount();
						if (bc.has_totalsent()) {
							totalSent = bc.totalsent();
							running = false;
						}
					}
				}
				pkt.release();
			}
		} else {
			nowUs = m_clock.now();
		}
	} while (running && !terminatedEarly && endUs > nowUs);

	g_senkushaLog->debug("Bandwidth test %s. packets recvd=%d, frames recvd=%hu, partial frame pkts=%d",
		terminatedEarly ? "terminated early" : "completed successfully",
		totalRecvd, curFrame, frameRecvd);

	if (totalSent != 0) {
		*outLoss = static_cast<float>(totalSent - totalRecvd) / static_cast<float>(totalSent);
	} else {
		uint64_t waitEndUs = m_clock.now() + 1000LL * m_config.bwTimeoutMs;
		while (running && !terminatedEarly) {
			if (m_clock.now() < waitEndUs) {
				TakionMessagePacket pkt;
				if (receiveMessage(&pkt, static_cast<int>(pollMs), SenkushaPayload::BANDWIDTH_COMMAND) > 0) {
					if (pkt.type == TakionMessagePacket::TYPE_CONTROL &&
						pkt.controlMsg.senkushapayload().has_bandwidthcommand()) {
						const BandwidthCommand &bc = pkt.controlMsg.senkushapayload().bandwidthcommand();
						if (bc.has_totalsent()) {
							uint32_t sent = bc.totalsent();
							g_senkushaLog->debug("Received end-of-stream from server. total sent=%u, total recvd=%u",
								sent, totalRecvd);
							*outLoss = static_cast<float>(sent - totalRecvd) / static_cast<float>(sent);
							running = false;
						}
					} else {
						g_senkushaLog->trace("Dropping extra packet");
					}
					pkt.release();
				}
			} else {
				terminatedEarly = true;
			}
		}
	}

	if (firstPktUs != 0) {
		double elapsedSec = static_cast<double>(nowUs - firstPktUs) / 1000000.0;
		*inOutBwKbps = static_cast<int>(static_cast<double>(totalBytes) / elapsedSec * 8.0 / 1000.0);
		g_senkushaLog->debug("Bandwidth test complete. Received %u bytes in %f seconds. BW=%d, loss=%f, totalLoss=%f",
			totalBytes, elapsedSec, *inOutBwKbps, static_cast<double>(*outLoss), static_cast<double>(totalLoss));
		if (*inOutBwKbps > targetBw) {
			g_senkushaLog->warn("Bandwidth greater than 12mbps. Capping");
			g_senkushaLog->info("Bandwidth test complete. Received %u bytes in %f seconds. BW=%d, loss=%f, totalLoss=%f",
				totalBytes, elapsedSec, *inOutBwKbps, static_cast<double>(*outLoss), static_cast<double>(totalLoss));
			*inOutBwKbps = targetBw;
		}
	} else {
		*inOutBwKbps = 0;
		g_senkushaLog->warn("Bandwidth test failed. Never got any packets. BW = 0");
	}

	int drainedPkts = 0;
	int drainedBytes = 0;
	while (true) {
		TakionMessagePacket drainPkt;
		if (receiveMessage(&drainPkt, static_cast<int>(pollMs), SenkushaPayload::BANDWIDTH_COMMAND) <= 0) {
			sceKernelDelayThread(50000);
			if (receiveMessage(&drainPkt, static_cast<int>(pollMs), SenkushaPayload::BANDWIDTH_COMMAND) <= 0)
				break;
		}
		drainPkt.release();
		++drainedPkts;
		drainedBytes += static_cast<int>(drainPkt.payloadSize);
	}
	g_senkushaLog->debug("udp channel drained=%d packets, %d bytes", drainedPkts, drainedBytes);
	return !terminatedEarly;
}

bool SenkushaClient::sendBandwidthStop(uint32_t testId)
{
	TakionMessage msg;
	msg.set_type(TakionMessage::SENKUSHA);
	msg.mutable_senkushapayload()->set_command(SenkushaPayload::BANDWIDTH_COMMAND);
	msg.mutable_senkushapayload()->mutable_bandwidthcommand()->set_id(testId);
	msg.mutable_senkushapayload()->mutable_bandwidthcommand()->set_time(0);
	return sendControlMessage(msg);
}

void SenkushaClient::logCallback(int level, const std::string &msg)
{
	GaikaiLog *log = GaikaiLog::getLogger(6);
	switch (level) {
	case 0:
		log->error("%s", msg.c_str());
		break;
	case 1:
		log->warn("%s", msg.c_str());
		break;
	case 2:
		log->info("%s", msg.c_str());
		break;
	case 3:
		log->debug("%s", msg.c_str());
		break;
	case 4:
		log->trace("%s", msg.c_str());
		break;
	default:
		break;
	}
}

SenkushaConfig::SenkushaConfig()
{
}

bool SenkushaConfig::parseJson(const std::string &json)
{
	cJSON *root = cJSON_Parse(json.c_str());
	if (!root) {
		const char *err = cJSON_GetErrorPtr();
		g_senkushaLog->info("Error parsing client config at position %u",
			static_cast<unsigned int>(err - json.c_str()));
		return false;
	}

	ScopedJson scoped(root);
	cJSON *senkusha = cJSON_GetObjectItem(root, "senkusha");
	if (senkusha) {
		cJSON *item = cJSON_GetObjectItem(senkusha, "server");
		if (item && item->type == cJSON_String)
			overrideHost = item->valuestring;
		item = cJSON_GetObjectItem(senkusha, "gc");
		if (item && item->type == cJSON_String)
			stunHost = item->valuestring;
		item = cJSON_GetObjectItem(senkusha, "key");
		if (item && item->type == cJSON_String)
			host = item->valuestring;
		item = cJSON_GetObjectItem(senkusha, "debug");
		if (item && cJSON_IsBool(item))
			useStun = cJSON_GetBool(item);
		cJSON *ports = cJSON_GetObjectItem(senkusha, "ports");
		if (ports) {
			for (cJSON *p = ports->child; p != 0; p = p->next) {
				if (p->type == cJSON_Number)
					localPort = static_cast<uint16_t>(p->valueint);
			}
		}
	}

	cJSON *tests = cJSON_GetObjectItem(root, "tests");
	if (tests) {
		cJSON *conn = cJSON_GetObjectItem(tests, "connect");
		if (conn) {
			cJSON *item = cJSON_GetObjectItem(conn, "rtt_timeout_ms");
			if (item && item->type == cJSON_Number)
				pingTimeoutMs = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(conn, "rtt_iterations");
			if (item && item->type == cJSON_Number)
				pingCount = item->valueint;
			item = cJSON_GetObjectItem(conn, "command_timeout_ms");
			if (item && item->type == cJSON_Number)
				bwTimeoutMs = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(conn, "socket_timeout_ms");
			if (item && item->type == cJSON_Number)
				bwInitBw = static_cast<uint32_t>(item->valueint);
		}
		cJSON *mtuObj = cJSON_GetObjectItem(tests, "mtu");
		if (mtuObj) {
			cJSON *item = cJSON_GetObjectItem(mtuObj, "mtu_size");
			if (item && item->type == cJSON_Number)
				maxMtu = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(mtuObj, "mtu_timeout_ms");
			if (item && item->type == cJSON_Number)
				initialMtu = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(mtuObj, "mtu_min");
			if (item && item->type == cJSON_Number)
				minMtu = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(mtuObj, "mtu_retry");
			if (item && item->type == cJSON_Number)
				mtuRetries = item->valueint;
		}
		cJSON *stream = cJSON_GetObjectItem(tests, "stream");
		if (stream) {
			cJSON *item = cJSON_GetObjectItem(stream, "bw_kbps");
			if (item && item->type == cJSON_Number)
				bwMaxKbps = item->valueint;
			item = cJSON_GetObjectItem(stream, "bw_fps");
			if (item && item->type == cJSON_Number)
				bwFps = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(stream, "bw_duration_ms");
			if (item && item->type == cJSON_Number)
				bwMainDurationMs = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(stream, "bw_loss_delta");
			if (item && item->type == cJSON_Number)
				bwLossStep = static_cast<float>(item->valuedouble);
			item = cJSON_GetObjectItem(stream, "bw_multiplier");
			if (item && item->type == cJSON_Number)
				bwScaleFactor = static_cast<float>(item->valuedouble);
			item = cJSON_GetObjectItem(stream, "bw_max_loss");
			if (item && item->type == cJSON_Number)
				bwMaxAvgLoss = static_cast<float>(item->valuedouble);
			item = cJSON_GetObjectItem(stream, "bw_loss_window");
			if (item && item->type == cJSON_Number)
				bwLossWindow = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(stream, "bw_loss_thresh");
			if (item && item->type == cJSON_Number)
				bwTotalLossThreshold = static_cast<float>(item->valuedouble);
			item = cJSON_GetObjectItem(stream, "bw_first_kbps");
			if (item && item->type == cJSON_Number)
				bwMinKbps = item->valueint;
			item = cJSON_GetObjectItem(stream, "bw_first_duration_ms");
			if (item && item->type == cJSON_Number)
				bwPrelimDurationMs = static_cast<uint32_t>(item->valueint);
			item = cJSON_GetObjectItem(stream, "bw_min_drop_kbps");
			if (item && item->type == cJSON_Number)
				bwStepKbps = item->valueint;
			item = cJSON_GetObjectItem(stream, "bw_delay_ms");
			if (item && item->type == cJSON_Number)
				bwRetryDelayMs = static_cast<uint32_t>(item->valueint);
		}
	}
	return true;
}
