#include "TakionNetConnection.h"
#include "ByteOrder.h"
#include "ClientEventMgr.h"
#include "GaikaiLog.h"
#include "JsonUtil.h"
#include "cJSON.h"

#include <kernel.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static GaikaiLog *s_netLog = GaikaiLog::getLogger(4);

static void takionLogCallback(int level, const std::string &msg)
{
	switch (level) {
	case 0:
		s_netLog->error("%s", msg.c_str());
		break;
	case 1:
		s_netLog->warn("%s", msg.c_str());
		break;
	case 2:
		s_netLog->info("%s", msg.c_str());
		break;
	case 3:
		s_netLog->debug("%s", msg.c_str());
		break;
	case 4:
		s_netLog->trace("%s", msg.c_str());
		break;
	default:
		break;
	}
}

TakionCaptureConnection::TakionCaptureConnection(const std::string &remoteHost, uint16_t remotePort,
	uint8_t sctpPort, uint32_t muxId, const std::string &dumpPath)
	: TakionConnection(remoteHost, remotePort, sctpPort, muxId, 0)
	, m_file(dumpPath.c_str(), std::ios::out | std::ios::binary | std::ios::trunc)
	, m_stopwatch(GaikaiTimer::UNIT_MICROSECONDS)
{
	if (!m_file.is_open())
		s_netLog->warn("Unable to open file for saving stream: %s", dumpPath.c_str());
	m_file.flush();
}

TakionCaptureConnection::~TakionCaptureConnection()
{
	if (m_file.is_open())
		m_file.close();
}

bool TakionCaptureConnection::decodePacket(uint8_t *data, int len, TakionMessagePacket *outPkt)
{
	bool ok = TakionConnection::decodePacket(data, len, outPkt);
	if (ok && m_file.is_open()) {
		uint64_t ts = gk_hton64((uint64_t)m_stopwatch.elapsed());
		uint32_t netLen = gk_hton32((uint32_t)len);
		m_file.write(reinterpret_cast<const char *>(&ts), sizeof(ts));
		if (!m_file.good()) {
			s_netLog->warn("Error saving stream to file!");
			return ok;
		}
		m_file.write(reinterpret_cast<const char *>(&netLen), sizeof(netLen));
		if (!m_file.good()) {
			s_netLog->warn("Error saving stream to file!");
			return ok;
		}
		m_file.write(reinterpret_cast<const char *>(data), len);
		if (!m_file.good())
			s_netLog->warn("Error saving stream to file!");
	}
	return ok;
}

TakionPlaybackConnection::TakionPlaybackConnection(const std::string &playbackPath)
	: TakionConnection(std::string(), 0, 0, 0, 0)
	, m_playThread(std::string(), 0, 0, 0x8000)
	, m_playing(false)
	, m_file(playbackPath.c_str(), std::ios::in | std::ios::binary)
	, m_playEvent(true, "Play")
	, m_stepOnce(false)
	, m_callbackUserData(0)
	, m_playbackGmacCb(0)
{
	if (!m_file.is_open())
		s_netLog->error("Unable to open saved stream file %s", playbackPath.c_str());
}

TakionPlaybackConnection::~TakionPlaybackConnection()
{
	m_playing = false;
	m_playEvent.set();
	m_playThread.join();
	if (m_file.is_open())
		m_file.close();
}

int TakionPlaybackConnection::connect(const std::string &, const std::string &,
	const std::string &, uint16_t, void *, GK::takion::proto::EventCode *, bool,
	TakionErrorCallback, void *userData, TakionErrorCallback, TakionGmacErrorCallback gmacErrorCb)
{
	if (!m_file.is_open())
		return 2;
	m_callbackUserData = userData;
	m_playing = true;
	m_playbackGmacCb = gmacErrorCb;
	m_playThread.start(this);
	return 0;
}

void TakionPlaybackConnection::close()
{
	m_playing = false;
	m_playThread.join();
	TakionConnection::close();
}

int TakionPlaybackConnection::send(const TakionMessagePacket &pkt)
{
	return pkt.type != TakionMessagePacket::TYPE_NONE;
}

void TakionPlaybackConnection::setPlaybackMode(int mode)
{
	s_netLog->debug("Setting Playback mode to %d", mode);
	if (mode == 0) {
		m_stepOnce = false;
		m_playEvent.set();
	} else if (mode == 1) {
		m_stepOnce = false;
		m_playEvent.reset();
	} else if (mode == 2) {
		m_stepOnce = true;
		m_playEvent.set();
	}
}

void TakionPlaybackConnection::run()
{
	GaikaiStopwatch timer(GaikaiTimer::UNIT_MICROSECONDS);
	uint8_t *buf = new uint8_t[0x10000];
	while (m_playing && m_file.is_open() && !m_file.eof()) {
		m_playEvent.wait();
		if (m_stepOnce)
			m_playEvent.reset();
		if (!m_playing)
			break;
		uint64_t netTs = 0;
		uint32_t netLen = 0;
		m_file.read(reinterpret_cast<char *>(&netTs), sizeof(netTs));
		if (!m_file.good())
			break;
		m_file.read(reinterpret_cast<char *>(&netLen), sizeof(netLen));
		if (!m_file.good())
			break;
		uint64_t ts = gk_hton64(netTs);
		uint32_t len = gk_hton32(netLen);
		if (len > 0x10000)
			break;
		m_file.read(reinterpret_cast<char *>(buf), len);
		if (!m_file.good())
			break;
		while (m_playing && timer.elapsed() < (double)ts)
			sceKernelDelayThread(1000);
		TakionMessagePacket *pkt = new TakionMessagePacket();
		if (TakionConnection::decodePacket(buf, (int)len, pkt))
			m_recvQueue.push(pkt);
		else
			delete pkt;
	}
	delete[] buf;
}

TakionNetConnection::TakionNetConnection(MediaPacketQueue *videoQueue, MediaPacketQueue *audioQueue,
	TakionNetListener *listener, FrameProcessor *audioProcessor, FrameProcessor *videoProcessor)
	: m_isBigEndian(gk_isBigEndian())
	, m_inputHistory(0)
	, m_cipher()
	, m_videoQueue(videoQueue)
	, m_audioQueue(audioQueue)
	, m_poolCapacity(100)
	, m_poolAvailable(0)
	, m_poolInUse(0)
	, m_poolLock()
	, m_bufferPool()
	, m_queueLock()
	, m_activeSendQueue(0)
	, m_sendEvent(false, "NetConnSendEvent")
	, m_connection(0)
	, m_isPlayback(false)
	, m_listener(listener)
	, m_recvThread("NetConnRecv", 0, 0, 0x8000)
	, m_sendThread("NetConnSend", 0, 0, 0x8000)
	, m_stopRequested(false)
	, m_disconnected(false)
	, m_port(0)
	, m_sensorListener(0)
	, m_audioProcessor(audioProcessor)
	, m_videoProcessor(videoProcessor)
	, m_disconnectJson()
	, m_gotStreamInfo(false)
	, m_readyEvent(true, "NetConnReady")
	, m_avTimeoutMs(60000)
	, m_videoTimer(GaikaiTimer::UNIT_MILLISECONDS)
	, m_audioTimer(GaikaiTimer::UNIT_MILLISECONDS)
	, m_noVideo(false)
	, m_noAudio(false)
	, m_fatalError(false)
{
	AutoLock lock(&m_poolLock);
	for (int i = 0; i < m_poolCapacity; ++i) {
		m_bufferPool.push(new TakionMessagePacket());
		++m_poolAvailable;
	}
}

TakionNetConnection::~TakionNetConnection()
{
	s_netLog->info("Closing TakionNetConnection");
	m_stopRequested = true;
	m_sendEvent.set();
	m_sendThread.join();
	m_recvThread.join();
	if (m_connection != 0) {
		m_connection->close();
		delete m_connection;
		m_connection = 0;
	}
	if (m_listener != 0) {
		std::string empty;
		m_listener->onConnectionClosed(empty, m_disconnectJson);
		m_listener = 0;
	}
	m_videoQueue = 0;
	m_audioQueue = 0;
	if (m_inputHistory != 0) {
		delete m_inputHistory;
		m_inputHistory = 0;
	}
	{
		AutoLock lock(&m_poolLock);
		if (m_poolInUse > 0 || m_bufferPool.size() != static_cast<size_t>(m_poolCapacity)) {
			s_netLog->warn("WARNING! memory leak detected!!!");
			s_netLog->warn("Not all buffers have been returned to bufferpool");
			s_netLog->warn("UsedBuffers:%d, BufferPoolSize:%d", m_poolInUse, static_cast<int>(m_bufferPool.size()));
		}
		while (!m_bufferPool.empty()) {
			TakionMessagePacket *pkt = m_bufferPool.front();
			m_bufferPool.pop();
			delete pkt;
		}
	}
	{
		AutoLock lock(&m_queueLock);
		for (int i = 0; i < 2; ++i) {
			while (!m_sendQueues[i].empty()) {
				TakionMessagePacket *pkt = m_sendQueues[i].front();
				m_sendQueues[i].pop();
				if (pkt != 0) {
					pkt->release();
					delete pkt;
				}
			}
		}
	}
}

TakionMessagePacket *TakionNetConnection::getBuffer()
{
	AutoLock lock(&m_poolLock);
	if (m_bufferPool.empty()) {
		s_netLog->warn("TakionNetConnection::getBuffer - buffer pool empty (inUse=%d, cap=%d)",
			m_poolInUse, m_poolCapacity);
		return 0;
	}
	TakionMessagePacket *pkt = m_bufferPool.front();
	m_bufferPool.pop();
	--m_poolAvailable;
	++m_poolInUse;
	return pkt;
}

TakionMessagePacket *TakionNetConnection::getCleanBuffer()
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt) {
		pkt->type = TakionMessagePacket::TYPE_CONTROL;
		pkt->controlMsg.Clear();
	}
	return pkt;
}

void TakionNetConnection::releaseBuffer(TakionMessagePacket *pkt)
{
	if (pkt == 0)
		return;
	if (pkt->type == TakionMessagePacket::TYPE_CONTROL &&
		pkt->controlMsg.type() == GK::takion::proto::TakionMessage::DISCONNECT) {
		s_netLog->info("Failed to send disconnect packet");
	}
	pkt->release();
	AutoLock lock(&m_poolLock);
	m_bufferPool.push(pkt);
	++m_poolAvailable;
	--m_poolInUse;
}

void TakionNetConnection::enqueueSend(TakionMessagePacket *pkt)
{
	AutoLock lock(&m_queueLock);
	m_sendQueues[m_activeSendQueue].push(pkt);
	m_sendEvent.set();
}

void TakionNetConnection::close()
{
	m_stopRequested = true;
	m_sendEvent.set();
	m_sendThread.join();
	m_recvThread.join();
	if (m_connection != 0) {
		m_connection->close();
		delete m_connection;
		m_connection = 0;
	}
	if (m_listener != 0) {
		std::string empty;
		m_listener->onConnectionClosed(empty, m_disconnectJson);
		m_listener = 0;
	}
	m_videoQueue = 0;
	m_audioQueue = 0;
}

int TakionNetConnection::connect(const ClientConfig &config, const EcdhCrypto *ecdh,
	void *ecdhSecretOut, const uint8_t *handshakeKey)
{
	std::string vip = config.privateIp.get();
	std::string host = config.publicIp.get();
	uint16_t port = (uint16_t)config.publicPort.get();
	uint32_t bindPort = (uint32_t)config.streamBindPort.get();

	s_netLog->info("TakionNetConnection::connect - %s:%i:%u", host.c_str(), port, bindPort);

	std::string vipCopy = config.privateIp.get();
	size_t dotPos = vipCopy.find_last_of('.');
	size_t start = (dotPos != std::string::npos) ? (dotPos + 1) : 0;
	std::string lastOctet = vipCopy.substr(start);
	uint32_t muxId = (uint32_t)strtoul(lastOctet.c_str(), 0, 10);

	m_noAudio = config.dropAudio.get();
	m_noVideo = config.dropVideo.get();
	m_isPlayback = false;

	if (!config.playbackFile.get().empty()) {
		m_connection = new TakionPlaybackConnection(config.playbackFile.get());
		m_connection->setProtoVersion(7);
		m_isPlayback = true;
	} else {
		if (!config.dumpFile.get().empty()) {
			m_connection = new TakionCaptureConnection(host, port, 10, muxId, config.dumpFile.get());
		} else {
			m_connection = new TakionConnection(host, port, 10, muxId, 0);
		}
		m_connection->setProtoVersion(7);
	}

	m_inputHistory = new InputPacketHistory(20, m_connection);
	m_connection->setLogCallback(takionLogCallback);
	m_connection->setAudioGmacCallback(this, onAudioGmacErrorCallback);
	s_netLog->trace("TakionNetConnection::connect - created conn");

	if (!m_cipher.init()) {
		s_netLog->warn("Failed to generate encryption key");
		return 3;
	}

	std::string encKey(reinterpret_cast<const char *>(m_cipher.getData()), m_cipher.getSize());
	uint8_t privKey[32];
	uint8_t hmacDigest[32];
	uint8_t pubKey[65];
	uint8_t ecdhPayload[35];
	if (ecdh != 0) {
		if (!ecdh->generateKeyPair(privKey, pubKey)
			|| !ecdh->hmac(ecdhPayload, pubKey, sizeof(pubKey), handshakeKey, 16)) {
			s_netLog->warn("ECDH key generation failed");
			return 3;
		}
	}

	GK::takion::proto::EventCode eventCode;
	int connRes = m_connection->connect(config.sessionKey.get(), config.launchSpecification.get(),
		encKey, m_port, (ecdh != 0) ? (void *)pubKey : 0, &eventCode, config.trpEnabled.get(),
		onRecvErrorCallback, this, onSendErrorCallback, onGmacErrorCallback);

	if (connRes == 1) {
		s_netLog->warn("Connect failed %s:%d vip:%s\n", host.c_str(), port, vip.c_str());
		return 1;
	}
	if (connRes == 2) {
		s_netLog->warn("Takion Handshake Failed");
		if (eventCode.IsInitialized()) {
			s_netLog->warn("{ eventCode = %s, name = %s, description = %s }",
				eventCode.eventcode().c_str(), eventCode.name().c_str(), eventCode.description().c_str());
			cJSON *obj = cJSON_CreateObject();
			ScopedJson guard(obj);
			cJSON_AddItemToObject(obj, "eventCode", cJSON_CreateString(eventCode.eventcode().c_str()));
			cJSON_AddItemToObject(obj, "eventName", cJSON_CreateString(eventCode.name().c_str()));
			cJSON_AddItemToObject(obj, "description", cJSON_CreateString(eventCode.description().c_str()));
			m_disconnectJson = cJSON_ToString(obj, false);
		}
		return 2;
	}
	if (connRes == 3) {
		s_netLog->warn("Reliable socket initialization failed");
		return 3;
	}
	if (connRes == 0)
		s_netLog->debug("Connected to %s:%d vip:%s\n", host.c_str(), port, vip.c_str());

	if (ecdh != 0) {
		if (!ecdh->hmac(hmacDigest, pubKey, sizeof(pubKey), handshakeKey, 16)
			|| memcmp(hmacDigest, ecdhPayload, 32) != 0) {
			s_netLog->warn("ECDH key verification failed");
			return 2;
		}
		if (!ecdh->computeSecret(ecdhSecretOut, privKey, pubKey)) {
			s_netLog->warn("ECDH secret generation failed");
			return 2;
		}
	}

	s_netLog->trace("TakionNetConnection::connect - connected!");
	m_stopRequested = false;
	m_avTimeoutMs = (uint32_t)config.AVTimeoutThreshold.get();

	s_netLog->debug("Start receive thread");
	m_recvThread.start(recvThreadEntry, this);
	s_netLog->debug("Start send thread");
	m_sendThread.start(sendThreadEntry, this);
	return 0;
}

bool TakionNetConnection::sendDisconnect()
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::DISCONNECT);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendInputHistory()
{
	if (m_inputHistory == 0)
		return false;
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_AUDIO;
	pkt->controlMsg.Clear();
	PacketCodec *codec = m_connection->getCodec();
	pkt->audioHeader = codec->createAudioHeader();
	uint8_t *buf = new uint8_t[1024];
	int len = m_inputHistory->serialize(reinterpret_cast<InputHeader *>(pkt->audioHeader), buf, 1024);
	if (len <= 0) {
		s_netLog->error("encoding feedback history failed!");
		delete[] buf;
		pkt->release();
		AutoLock lock(&m_poolLock);
		m_bufferPool.push(pkt);
		++m_poolAvailable;
		--m_poolInUse;
		return false;
	}
	int keyPos = 0;
	if (m_listener != 0)
		m_listener->encryptInput(buf, (size_t)len, &keyPos);
	pkt->payload = buf;
	pkt->payloadSize = (size_t)len;
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendFeedback(const InputEvent *ev)
{
	if (m_inputHistory == 0 || ev == 0)
		return false;
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = (ev->type == 5) ? TakionMessagePacket::TYPE_AUDIO_FEC : TakionMessagePacket::TYPE_AUDIO;
	pkt->controlMsg.Clear();
	PacketCodec *codec = m_connection->getCodec();
	pkt->audioHeader = codec->createAudioHeader();
	uint8_t *buf = new uint8_t[1024];
	if (ev->type == 0)
		s_netLog->trace("EncryptLowByte val %x : %x", ev->type, ev->type);
	int len = m_inputHistory->encodeInput(ev, reinterpret_cast<InputHeader *>(pkt->audioHeader), buf, 1024);
	if (len <= 0) {
		s_netLog->error("error in writing feedback event");
		delete[] buf;
		pkt->release();
		AutoLock lock(&m_poolLock);
		m_bufferPool.push(pkt);
		++m_poolAvailable;
		--m_poolInUse;
		return false;
	}
	int keyPos = 0;
	if (m_listener != 0)
		m_listener->encryptInput(buf, (size_t)len, &keyPos);
	pkt->payload = buf;
	pkt->payloadSize = (size_t)len;
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendControllerConnection(int controllerId, bool connected, int controllerType)
{
	TakionMessagePacket *pkt = getCleanBuffer();
	if (pkt == 0)
		return false;
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::CONTROLLERCONNECTION);
	pkt->controlMsg.mutable_controllerconnectionpayload()->set_controllerid(controllerId);
	pkt->controlMsg.mutable_controllerconnectionpayload()->set_connected(connected);
	switch (controllerType) {
	case 0:
		pkt->controlMsg.mutable_controllerconnectionpayload()->set_controllertype(
			GK::takion::proto::ControllerConnectionPayload::NOTSET);
		break;
	case 1:
		pkt->controlMsg.mutable_controllerconnectionpayload()->set_controllertype(
			GK::takion::proto::ControllerConnectionPayload::DUALSHOCK3);
		break;
	case 2:
		pkt->controlMsg.mutable_controllerconnectionpayload()->set_controllertype(
			GK::takion::proto::ControllerConnectionPayload::DUALSHOCK4);
		break;
	case 3:
		pkt->controlMsg.mutable_controllerconnectionpayload()->set_controllertype(
			GK::takion::proto::ControllerConnectionPayload::VITA);
		break;
	case 4:
		pkt->controlMsg.mutable_controllerconnectionpayload()->set_controllertype(
			GK::takion::proto::ControllerConnectionPayload::XINPUT);
		break;
	default:
		break;
	}
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendPacketLoss(uint32_t startFrame, uint32_t endFrame, uint32_t packetsLost)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::PACKETLOSS);
	GK::takion::proto::PacketLossPayload *payload = pkt->controlMsg.mutable_losspayload();
	payload->set_start(startFrame);
	payload->set_end(endFrame);
	payload->set_packetsreceived(packetsLost);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendCorruptFrame(uint32_t startFrame, uint32_t endFrame)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::CORRUPTFRAME);
	GK::takion::proto::CorruptFramePayload *payload = pkt->controlMsg.mutable_corruptpayload();
	payload->set_start(startFrame);
	payload->set_end(endFrame);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendLogs(const std::string &logData)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::LOG);
	GK::takion::proto::LogPayload *payload = pkt->controlMsg.mutable_logpayload();
	GK::takion::proto::LogMessage *msg = payload->add_messages();
	msg->set_message(logData);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendMetrics(const ClientMetricEntry *entries)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::CLIENTMETRIC);
	GK::takion::proto::ClientMetricPayload *payload = pkt->controlMsg.mutable_clientmetricpayload();
	for (int i = 0; i < 26; ++i) {
		int protoType = -1;
		switch (entries[i].category) {
		case 0: protoType = 0; break;
		case 2: protoType = 1; break;
		case 3: protoType = 2; break;
		case 5: protoType = 3; break;
		case 6: protoType = 4; break;
		case 7: protoType = 5; break;
		case 8: protoType = 6; break;
		case 9: protoType = 7; break;
		case 10: protoType = 8; break;
		case 11: protoType = 9; break;
		case 12: protoType = 10; break;
		case 13: protoType = 11; break;
		case 14: protoType = 12; break;
		case 15: protoType = 13; break;
		case 17: protoType = 14; break;
		case 18: protoType = 15; break;
		case 20: protoType = 16; break;
		case 22: protoType = 17; break;
		case 23: protoType = 18; break;
		case 24: protoType = 19; break;
		case 25: protoType = 20; break;
		default: break;
		}
		if (protoType >= 0) {
			GK::takion::proto::ClientMetric *m = payload->add_messages();
			m->set_category((GK::takion::proto::ClientMetric_Category)protoType);
			m->set_startframe(entries[i].startFrame);
			m->set_endframe(entries[i].endFrame);
			m->set_count(entries[i].count);
			m->set_average(entries[i].average);
			m->set_stddev(entries[i].stdDev);
			m->set_minval(entries[i].minVal);
			m->set_maxval(entries[i].maxVal);
		}
	}
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendLogOverlayDebugMessage(bool enable, int level, uint8_t location)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::DEBUG);
	pkt->controlMsg.mutable_debugpayload()->set_type(GK::takion::proto::DebugOption::OVERLAY);
	pkt->controlMsg.mutable_debugpayload()->mutable_overlay()->set_enable(enable);
	pkt->controlMsg.mutable_debugpayload()->mutable_overlay()->set_level(level);
	switch (location & 3) {
	case 0:
		pkt->controlMsg.mutable_debugpayload()->mutable_overlay()->set_location(
			GK::takion::proto::OverlayPayload::TOP_LEFT);
		break;
	case 1:
		pkt->controlMsg.mutable_debugpayload()->mutable_overlay()->set_location(
			GK::takion::proto::OverlayPayload::TOP_RIGHT);
		break;
	case 2:
		pkt->controlMsg.mutable_debugpayload()->mutable_overlay()->set_location(
			GK::takion::proto::OverlayPayload::BOTTOM_LEFT);
		break;
	case 3:
		pkt->controlMsg.mutable_debugpayload()->mutable_overlay()->set_location(
			GK::takion::proto::OverlayPayload::BOTTOM_RIGHT);
		break;
	default:
		s_netLog->warn("sendLogOverlayDebugMessage: LogLocation number does not map to location %d", location);
		break;
	}
	enqueueSend(pkt);
	return true;
}

void TakionNetConnection::sendBitrateDebugMessage(bool enable, float bitrate)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::DEBUG);
	pkt->controlMsg.mutable_debugpayload()->set_type(GK::takion::proto::DebugOption::BITRATE);
	pkt->controlMsg.mutable_debugpayload()->mutable_bitrate()->set_toggle(enable);
	pkt->controlMsg.mutable_debugpayload()->mutable_bitrate()->set_bitratechange(bitrate);
	enqueueSend(pkt);
}

bool TakionNetConnection::sendXmbCommand(int command)
{
	TakionMessagePacket *pkt = getCleanBuffer();
	if (pkt == 0)
		return false;
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::XMBCOMMAND);
	pkt->controlMsg.mutable_xmbcommandpayload()->set_command(
		(GK::takion::proto::XmbCommandPayload_XmbCommand)command);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendClientInfoMsg()
{
	if (m_connection == 0)
		return false;
	std::string sessionKey = m_connection->getHostName();
	s_netLog->trace("TakionNetConnection::sendClientInfoMsg - sending client info. session key = %s",
		sessionKey.c_str());
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_SENKUSHA;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::CLIENTINFO);
	pkt->controlMsg.mutable_clientinfopayload()->set_sessionkey(sessionKey);
	enqueueSend(pkt);
	return true;
}

void TakionNetConnection::setPlaybackMode(int mode)
{
	if (m_isPlayback && m_connection != 0)
		static_cast<TakionPlaybackConnection *>(m_connection)->setPlaybackMode(mode);
}

void TakionNetConnection::resetAvTimers()
{
	if (!m_noAudio)
		m_audioTimer.reset();
	if (!m_noVideo)
		m_videoTimer.reset();
}

void TakionNetConnection::sendFpsChange(bool highFps)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::FPSCHANGE);
	pkt->controlMsg.mutable_fpschangepayload()->set_fps(highFps ? 1 : 0);
	enqueueSend(pkt);
}

bool TakionNetConnection::sendStreamStart()
{
	if (!m_readyEvent)
		return false;
	if (!m_gotStreamInfo)
		return false;
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::STREAMINFOACK);
	enqueueSend(pkt);
	if (!m_noAudio)
		m_videoTimer.reset();
	if (!m_noVideo)
		m_audioTimer.reset();
	return true;
}

void TakionNetConnection::setReady()
{
	m_readyEvent.set();
}

bool TakionNetConnection::sendPing()
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::IDRREQUEST);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendVideoCapture(int param, bool enable)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::VIDEOCAPTURE);
	pkt->controlMsg.mutable_videocapturepayload()->set_idrperiod(param);
	pkt->controlMsg.mutable_videocapturepayload()->set_serverside(enable);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::sendAudioCapture(bool enable)
{
	TakionMessagePacket *pkt = getBuffer();
	if (pkt == 0)
		return false;
	pkt->type = TakionMessagePacket::TYPE_CONTROL;
	pkt->controlMsg.Clear();
	pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::AUDIOCAPTURE);
	pkt->controlMsg.mutable_audiocapturepayload()->set_serverside(enable);
	enqueueSend(pkt);
	return true;
}

bool TakionNetConnection::setSendCrypt(Crypt *crypt)
{
	if (m_connection != 0)
		return m_connection->setSendCrypt(crypt);
	return false;
}

bool TakionNetConnection::setRecvCrypt(Crypt *crypt)
{
	if (m_connection != 0)
		return m_connection->setRecvCrypt(crypt);
	return false;
}

void TakionNetConnection::setEncryptEnabled(bool enabled)
{
	if (m_connection != 0)
		m_connection->setStarted(enabled);
}

void TakionNetConnection::setGmacEnabled(bool enabled)
{
	if (m_connection != 0)
		m_connection->setStarted(enabled);
}

void TakionNetConnection::handleKeyFrameRequest(const GK::takion::proto::TakionMessage &msg)
{
	if (m_listener != 0)
		m_listener->onServerMessage(msg.servermessagepayload().payload());
}

void TakionNetConnection::handleCongestion(const GK::takion::proto::TakionMessage &msg)
{
	if (m_listener != 0) {
		int param = (int)msg.playtimeleftpayload().timeleft();
		m_listener->onPlayTimeLeft(param, msg.playtimeleftpayload().reason());
	}
}

void TakionNetConnection::handleFpsChange(const GK::takion::proto::TakionMessage &msg)
{
	if (m_listener != 0) {
		int bitrate = (int)msg.connectionqualitypayload().targetbitrate();
		m_listener->onConnectionQuality(bitrate, 0);
	}
}

void TakionNetConnection::handleStreamInfo(const GK::takion::proto::TakionMessage &msg)
{
	const GK::takion::proto::StreamInfoPayload &info = msg.streaminfopayload();
	if (m_videoProcessor != 0)
		m_videoProcessor->setVideoHeaders(info);
	else
		s_netLog->error("Video frame processor not set!");
	if (m_audioProcessor != 0)
		m_audioProcessor->initAudioDecoder(info);
	else
		s_netLog->error("Audio frame processor not set!");
	m_gotStreamInfo = true;
	if (m_listener != 0)
		m_listener->startDecodeThreads();
}

void TakionNetConnection::handleDisconnectMsg(const GK::takion::proto::TakionMessage &msg)
{
	if (msg.has_disconnectpayload())
		m_disconnectJson = msg.disconnectpayload().reason();
	m_disconnected = true;
	m_stopRequested = true;
}

void TakionNetConnection::handleTakionMessage(const GK::takion::proto::TakionMessage &msg)
{
	switch (msg.type()) {
	case 1:
		s_netLog->debug("bang packet received: ignoring\n");
		break;
	case 3: {
		TakionMessagePacket *pkt = getBuffer();
		if (pkt != 0) {
			pkt->type = TakionMessagePacket::TYPE_CONTROL;
			pkt->controlMsg.Clear();
			pkt->controlMsg.set_type(GK::takion::proto::TakionMessage::HEARTBEAT);
			enqueueSend(pkt);
		}
		break;
	}
	case GK::takion::proto::TakionMessage::DISCONNECT: {
		const GK::takion::proto::DisconnectPayload &disc = msg.disconnectpayload();
		s_netLog->warn("received disconnect message from server: %s", disc.reason().c_str());
		if (disc.has_extendedinfo()) {
			const GK::takion::proto::EventCode &ev = disc.extendedinfo();
			s_netLog->warn("{ eventCode = %s, name = %s, description = %s }",
				ev.eventcode().c_str(), ev.name().c_str(), ev.description().c_str());
			cJSON *obj = cJSON_CreateObject();
			ScopedJson scoped(obj);
			cJSON_AddItemToObject(obj, "eventCode", cJSON_CreateString(ev.eventcode().c_str()));
			cJSON_AddItemToObject(obj, "eventName", cJSON_CreateString(ev.name().c_str()));
			cJSON_AddItemToObject(obj, "description", cJSON_CreateString(ev.description().c_str()));
			m_disconnectJson = cJSON_ToString(obj, false);
		}
		m_disconnected = true;
		m_stopRequested = true;
		break;
	}
	case GK::takion::proto::TakionMessage::STREAMINFO:
		s_netLog->info("received streaminfo message from server");
		handleStreamInfo(msg);
		break;
	case GK::takion::proto::TakionMessage::CONNECTIONQUALITY:
		s_netLog->debug("received connectionquality message from server");
		handleFpsChange(msg);
		break;
	case GK::takion::proto::TakionMessage::PLAYTIMELEFT:
		s_netLog->debug("received playtimeleft message from server");
		handleCongestion(msg);
		break;
	case GK::takion::proto::TakionMessage::SERVERMESSAGE:
		handleKeyFrameRequest(msg);
		break;
	default:
		s_netLog->warn("cannot handle case for control type: %d", static_cast<int>(msg.type()));
		break;
	}
}

bool TakionNetConnection::handlePacket()
{
	TakionMessagePacket pkt;
	if (m_connection == 0 || !m_connection->receive(&pkt, 500))
		return false;

	switch (pkt.type) {
	case TakionMessagePacket::TYPE_CONTROL:
		handleTakionMessage(pkt.controlMsg);
		break;
	case TakionMessagePacket::TYPE_VIDEO:
	case TakionMessagePacket::TYPE_VIDEO_FEC:
		if (m_videoQueue != 0 && !m_noVideo) {
			bool ok = true;
			if (m_listener != 0 && pkt.videoHeader != 0)
				ok = m_listener->decryptMedia(pkt.payload, pkt.payloadSize, pkt.videoHeader->getKeyPos());
			if (ok) {
				int flushed = 0;
				m_videoQueue->add(reinterpret_cast<MediaHeader *>(pkt.videoHeader),
					static_cast<uint8_t *>(pkt.payload), (uint32_t)pkt.payloadSize, &flushed);
				pkt.videoHeader = 0;
				pkt.payload = 0;
				if (flushed > 0 && m_listener != 0)
					m_listener->onQueueFlushed(&flushed);
			}
			m_videoTimer.reset();
		}
		break;
	case TakionMessagePacket::TYPE_AUDIO:
	case TakionMessagePacket::TYPE_AUDIO_FEC:
		if (m_audioQueue != 0 && !m_noAudio) {
			bool ok = true;
			if (m_listener != 0 && pkt.audioHeader != 0)
				ok = m_listener->decryptMedia(pkt.payload, pkt.payloadSize, pkt.audioHeader->getKeyPos());
			if (ok) {
				int flushed = 0;
				m_audioQueue->add(reinterpret_cast<MediaHeader *>(pkt.audioHeader),
					static_cast<uint8_t *>(pkt.payload), (uint32_t)pkt.payloadSize, &flushed);
				pkt.audioHeader = 0;
				pkt.payload = 0;
				if (flushed > 0 && m_listener != 0)
					m_listener->onQueueFlushed(&flushed);
			}
			m_audioTimer.reset();
		}
		break;
	case TakionMessagePacket::TYPE_RUMBLE:
		if (m_sensorListener != 0 && pkt.rumbleFeedback != 0)
			m_sensorListener->onRumbleFeedback(pkt.rumbleFeedback);
		break;
	case TakionMessagePacket::TYPE_LED:
		if (m_sensorListener != 0 && pkt.ledFeedback != 0)
			m_sensorListener->onLedFeedback(pkt.ledFeedback);
		break;
	default:
		break;
	}
	pkt.release();
	return true;
}

void TakionNetConnection::drainSendQueue(int queueIndex)
{
	std::queue<TakionMessagePacket *> &q = m_sendQueues[queueIndex];
	while (!q.empty() && !m_stopRequested) {
		TakionMessagePacket *pkt = q.front();
		q.pop();
		if (pkt != 0 && m_connection != 0) {
			int sent = m_connection->send(*pkt);
			if (sent <= 0 && sent != -6) {
				if (sent == -10)
					m_fatalError = true;
				ClientEventMgr eventMgr;
				m_disconnectJson = eventMgr.getEventJson(0x16003a);
				m_stopRequested = true;
				s_netLog->warn("TakionNetConnection: Send Error %d", sent);
				std::string errPrefix("TakionNetConnection: Send Error ");
			}
			releaseBuffer(pkt);
		}
	}
}

void *TakionNetConnection::recvThreadEntry(void *arg)
{
	TakionNetConnection *self = static_cast<TakionNetConnection *>(arg);
	if (self == 0) {
		s_netLog->warn("Update - invalid pointer for netConnection!");
		return 0;
	}
	GaikaiTimer heartbeatTimer(GaikaiTimer::UNIT_MILLISECONDS, 0.0);
	bool timingOut = false;
	while (!self->m_stopRequested) {
		if (self->handlePacket()) {
			timingOut = false;
		} else if (!timingOut) {
			timingOut = !self->m_isPlayback;
			heartbeatTimer.reset();
		} else if (heartbeatTimer.elapsed() > 15000.0) {
			if (self->m_listener != 0)
				self->m_listener->notifyClientReady();
			ClientEventMgr eventMgr;
			s_netLog->warn("heartbeat not received from server, shutting down");
			self->m_disconnectJson = eventMgr.getEventJson(0x160029);
			self->m_stopRequested = true;
			std::string host;
			if (self->m_connection != 0)
				host = self->m_connection->getHostName();
			if (self->m_listener != 0)
				self->m_listener->sendEventString(host);
			break;
		}

		if (self->m_gotStreamInfo) {
			if (self->m_videoTimer.elapsed() > (double)self->m_avTimeoutMs) {
				ClientEventMgr eventMgr;
				s_netLog->warn("exceeded video timeout, shutting down");
				self->m_disconnectJson = eventMgr.getEventJson(0x160031);
				self->m_stopRequested = true;
				break;
			}
			if (self->m_audioTimer.elapsed() > (double)self->m_avTimeoutMs) {
				ClientEventMgr eventMgr;
				s_netLog->warn("exceeded audio timeout, shutting down");
				self->m_disconnectJson = eventMgr.getEventJson(0x160030);
				self->m_stopRequested = true;
				break;
			}
		}
	}
	s_netLog->debug("TakionNetConnection - Receive thread exited!!");
	return 0;
}

void *TakionNetConnection::sendThreadEntry(void *arg)
{
	TakionNetConnection *self = static_cast<TakionNetConnection *>(arg);
	if (self == 0) {
		s_netLog->error("Send - invalid pointer for netConnection!");
		return 0;
	}
	double elapsedMs = 0.0;
	GaikaiStopwatch keepAliveTimer(GaikaiTimer::UNIT_MILLISECONDS);
	while (!self->m_stopRequested) {
		if (self->m_sendEvent.timedWait(500)) {
			int idx;
			{
				AutoLock lock(&self->m_queueLock);
				idx = self->m_activeSendQueue;
				self->m_activeSendQueue = (idx == 0) ? 1 : 0;
				self->m_sendEvent.reset();
			}
			elapsedMs += keepAliveTimer.elapsed();
			keepAliveTimer.reset();
			if (elapsedMs > 1000.0) {
				self->sendClientInfoMsg();
				elapsedMs = 0.0;
			}
			self->drainSendQueue(idx);
		}
	}
	if (!self->m_fatalError) {
		AutoLock lock(&self->m_queueLock);
		self->drainSendQueue(self->m_activeSendQueue);
	}
	s_netLog->debug("TakionNetConnection - Send thread exited!!");
	return 0;
}

void TakionNetConnection::onRecvErrorCallback(void *userData, const std::string &err)
{
	TakionNetConnection *self = static_cast<TakionNetConnection *>(userData);
	if (self != 0 && self->m_listener != 0)
		self->m_listener->sendSocketErrorEvent(std::string(err));
}

void TakionNetConnection::onSendErrorCallback(void *userData, const std::string &err)
{
	TakionNetConnection *self = static_cast<TakionNetConnection *>(userData);
	if (self != 0 && self->m_listener != 0)
		self->m_listener->sendSocketSuspendEvent(std::string(err));
}

void TakionNetConnection::onGmacErrorCallback(void *userData, uint32_t mismatchCount)
{
	TakionNetConnection *self = static_cast<TakionNetConnection *>(userData);
	if (self != 0 && self->m_listener != 0)
		self->m_listener->sendTagMismatchEvent(mismatchCount);
}

void TakionNetConnection::onAudioGmacErrorCallback(void *userData, uint32_t mismatchCount)
{
	TakionNetConnection *self = static_cast<TakionNetConnection *>(userData);
	if (self != 0 && self->m_listener != 0)
		self->m_listener->resetPlayback();
}

void TakionNetConnection::setPlaybackFlag()
{
	m_isPlayback = true;
}

void TakionNetConnection::setAvTimeoutMs(int ms)
{
	m_avTimeoutMs = static_cast<uint32_t>(ms);
}

void TakionNetConnection::setVideoDumpFlag(int flag)
{
	m_videoDumpFlag = flag;
}

void TakionNetConnection::setAudioDumpFlag(int flag)
{
	m_audioDumpFlag = flag;
}

void TakionNetConnection::setCryptParams(int a, int b)
{
	m_cryptParamA = a;
	m_cryptParamB = b;
}

int16_t TakionNetConnection::encryptLowByte(int16_t val)
{
	uint8_t srcBytes[2];
	uint8_t dstBytes[2] = { 0, 0 };
	memcpy(srcBytes, &val, sizeof(srcBytes));
	int offset = m_isBigEndian ? 1 : 0;
	if (m_cipher.encrypt(&srcBytes[offset], 1, &dstBytes[offset])) {
		int16_t dstVal = 0;
		memcpy(&dstVal, dstBytes, sizeof(dstVal));
		s_netLog->trace("EncryptLowByte val %x : %x", val, dstVal);
		return dstVal;
	}
	int16_t dstVal = 0;
	memcpy(&dstVal, dstBytes, sizeof(dstVal));
	return dstVal;
}
