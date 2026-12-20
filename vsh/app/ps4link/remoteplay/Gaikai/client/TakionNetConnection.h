#ifndef GAIKAI_CLIENT_TAKION_NET_CONNECTION_H
#define GAIKAI_CLIENT_TAKION_NET_CONNECTION_H

#include "ClientConfig.h"
#include "CriticalSection.h"
#include "FrameProcessor.h"
#include "GaikaiEvent.h"
#include "GaikaiTimer.h"
#include "InputPacketHistory.h"
#include "MediaPacketQueue.h"
#include "StaticAudioHeader.h"
#include "TakionConnection.h"
#include "Thread.h"
#include "takion.pb.h"

#include <fstream>
#include <queue>
#include <stdint.h>
#include <string>

struct EcdhCrypto {
	void *context;
	bool (*hmac)(uint8_t *outDigest, const uint8_t *pubKey, size_t pubKeyLen,
		const uint8_t *handshakeKey, size_t keyLen);
	bool (*generateKeyPair)(uint8_t *privKey, uint8_t *pubKey);
	bool (*computeSecret)(void *outSecret, const uint8_t *privKey, const uint8_t *peerPubKey);
};

struct ClientMetricEntry {
	int category;
	int startFrame;
	int endFrame;
	int count;
	float average;
	float stdDev;
	float minVal;
	float maxVal;
};

class SensorFeedbackListener {
public:
	virtual ~SensorFeedbackListener() {}
	virtual void onRumbleFeedback(RumbleFeedbackBase *rumble) = 0;
	virtual void onLedFeedback(LedFeedbackV6 *led) = 0;
};

class TakionNetListener {
public:
	virtual ~TakionNetListener() {}
	virtual void onConnectionClosed(const std::string &reason, const std::string &eventJson) = 0;
	virtual void startDecodeThreads() = 0;
	virtual void onConnectionQuality(int targetBitrate, int quality) = 0;
	virtual void onPlayTimeLeft(int timeLeft, const std::string &reason) = 0;
	virtual void onServerMessage(const std::string &payload) = 0;
	virtual bool decryptMedia(void *payload, size_t size, uint32_t keyPos) = 0;
	virtual void encryptInput(void *payload, size_t size, int *outKeyPos) = 0;
	virtual void onQueueFlushed(const int *flushedCount) = 0;
	virtual void sendEventString(const std::string &msg) = 0;
	virtual void notifyClientReady() = 0;
	virtual void sendSocketErrorEvent(const std::string &err) = 0;
	virtual bool sendSocketSuspendEvent(const std::string &err) = 0;
	virtual void sendTagMismatchEvent(uint32_t mismatchCount) = 0;
	virtual void resetPlayback() = 0;
};

class TakionCaptureConnection : public TakionConnection {
public:
	TakionCaptureConnection(const std::string &remoteHost, uint16_t remotePort,
		uint8_t sctpPort, uint32_t muxId, const std::string &dumpPath);
	virtual ~TakionCaptureConnection();

	virtual bool decodePacket(uint8_t *data, int len, TakionMessagePacket *outPkt);

private:
	std::ofstream m_file;
	GaikaiStopwatch m_stopwatch;
};

class TakionPlaybackConnection : public TakionConnection, public GaikaiRunnable {
public:
	explicit TakionPlaybackConnection(const std::string &playbackPath);
	virtual ~TakionPlaybackConnection();

	virtual int connect(const std::string &sessionKey, const std::string &launchSpec,
		const std::string &encryptedKey, uint16_t localPort, void *ecdhData,
		GK::takion::proto::EventCode *outEventCode, bool useTrp,
		TakionErrorCallback recvErrorCb, void *userData,
		TakionErrorCallback sendErrorCb, TakionGmacErrorCallback gmacErrorCb);
	virtual void close();
	virtual int send(const TakionMessagePacket &pkt);

	virtual void run();

	void setPlaybackMode(int mode);

private:
	GaikaiThread m_playThread;
	bool m_playing;
	std::ifstream m_file;
	GaikaiEvent m_playEvent;
	bool m_stepOnce;
	void *m_callbackUserData;
	TakionGmacErrorCallback m_playbackGmacCb;
};

class TakionNetConnection {
public:
	TakionNetConnection(MediaPacketQueue *videoQueue, MediaPacketQueue *audioQueue,
		TakionNetListener *listener, FrameProcessor *audioProcessor,
		FrameProcessor *videoProcessor);
	virtual ~TakionNetConnection();

	virtual void close();

	int connect(const ClientConfig &config, const EcdhCrypto *ecdh,
		void *ecdhSecretOut, const uint8_t *handshakeKey);

	TakionMessagePacket *getBuffer();
	TakionMessagePacket *getCleanBuffer();
	void releaseBuffer(TakionMessagePacket *pkt);
	void enqueueSend(TakionMessagePacket *pkt);

	bool sendDisconnect();
	bool sendInputHistory();
	bool sendFeedback(const InputEvent *ev);
	bool sendControllerConnection(int controllerId, bool connected, int controllerType);
	bool sendPacketLoss(uint32_t startFrame, uint32_t endFrame, uint32_t packetsLost);
	bool sendCorruptFrame(uint32_t startFrame, uint32_t endFrame);
	bool sendLogs(const std::string &logData);
	bool sendMetrics(const ClientMetricEntry *entries);
	bool sendLogOverlayDebugMessage(bool enable, int level, uint8_t location);
	void sendBitrateDebugMessage(bool enable, float bitrate);
	bool sendXmbCommand(int command);
	bool sendClientInfoMsg();
	void setPlaybackMode(int mode);
	void resetAvTimers();
	void sendFpsChange(bool highFps);
	bool sendStreamStart();
	void setReady();
	bool sendPing();
	bool sendVideoCapture(int param, bool enable);
	bool sendAudioCapture(bool enable);

	bool setSendCrypt(Crypt *crypt);
	bool setRecvCrypt(Crypt *crypt);
	void setEncryptEnabled(bool enabled);
	void setGmacEnabled(bool enabled);
	void setPlaybackFlag();
	void setAvTimeoutMs(int ms);
	void setVideoDumpFlag(int flag);
	void setAudioDumpFlag(int flag);
	void setCryptParams(int a, int b);
	int16_t encryptLowByte(int16_t val);

	void setPort(uint16_t port) { m_port = port; }
	uint16_t getPort() const { return m_port; }
	void setSensorListener(SensorFeedbackListener *listener) { m_sensorListener = listener; }
	bool isDisconnected() const { return m_disconnected; }
	bool isStopRequested() const { return m_stopRequested; }
	const std::string &getDisconnectJson() const { return m_disconnectJson; }

private:
	void handleKeyFrameRequest(const GK::takion::proto::TakionMessage &msg);
	void handleCongestion(const GK::takion::proto::TakionMessage &msg);
	void handleFpsChange(const GK::takion::proto::TakionMessage &msg);
	void handleStreamInfo(const GK::takion::proto::TakionMessage &msg);
	void handleDisconnectMsg(const GK::takion::proto::TakionMessage &msg);
	void handleTakionMessage(const GK::takion::proto::TakionMessage &msg);
	bool handlePacket();
	void drainSendQueue(int queueIndex);

	static void *recvThreadEntry(void *arg);
	static void *sendThreadEntry(void *arg);
	static void onRecvErrorCallback(void *userData, const std::string &err);
	static void onSendErrorCallback(void *userData, const std::string &err);
	static void onGmacErrorCallback(void *userData, uint32_t mismatchCount);
	static void onAudioGmacErrorCallback(void *userData, uint32_t mismatchCount);

	bool m_isBigEndian;
	InputPacketHistory *m_inputHistory;
	StaticAudioHeader m_cipher;
	MediaPacketQueue *m_videoQueue;
	MediaPacketQueue *m_audioQueue;
	int m_poolCapacity;
	int m_poolAvailable;
	int m_poolInUse;
	CriticalSection m_poolLock;
	std::queue<TakionMessagePacket *> m_bufferPool;
	std::queue<TakionMessagePacket *> m_sendQueues[2];
	CriticalSection m_queueLock;
	int m_activeSendQueue;
	GaikaiEvent m_sendEvent;
	TakionConnection *m_connection;
	bool m_isPlayback;
	TakionNetListener *m_listener;
	GaikaiThread m_recvThread;
	GaikaiThread m_sendThread;
	bool m_stopRequested;
	bool m_disconnected;
	uint16_t m_port;
	SensorFeedbackListener *m_sensorListener;
	FrameProcessor *m_audioProcessor;
	FrameProcessor *m_videoProcessor;
	std::string m_disconnectJson;
	bool m_gotStreamInfo;
	GaikaiEvent m_readyEvent;
	uint32_t m_avTimeoutMs;
	GaikaiStopwatch m_videoTimer;
	GaikaiStopwatch m_audioTimer;
	bool m_noVideo;
	bool m_noAudio;
	bool m_fatalError;
	int m_cryptParamA;
	int m_cryptParamB;
	int m_videoDumpFlag;
	int m_audioDumpFlag;
};

#endif
