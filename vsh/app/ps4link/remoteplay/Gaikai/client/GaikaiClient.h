#ifndef GAIKAI_CLIENT_GAIKAI_CLIENT_H
#define GAIKAI_CLIENT_GAIKAI_CLIENT_H

#include "ClientConfig.h"
#include "ClientConfigParser.h"
#include "ClientEventListener.h"
#include "ClientEventMgr.h"
#include "ClientFsmBase.h"
#include "CriticalSection.h"
#include "Crypt.h"
#include "FrameProcessor.h"
#include "GaikaiCondition.h"
#include "GaikaiEvent.h"
#include "GaikaiTimer.h"
#include "MediaPacketQueue.h"
#include "PerfStats.h"
#include "SenkushaClient.h"
#include "SessionInfo.h"
#include "TakionNetConnection.h"
#include "Thread.h"
#include "cJSON.h"

#include <deque>
#include <stdint.h>
#include <string>
#include <vector>

class SessionListenerBase;

struct DecodeThreads {
	DecodeThreads();
	~DecodeThreads();

	GaikaiThread videoThread;
	GaikaiThread audioThread;
	GaikaiThread audioFeedThread;
};

class GaikaiClient : public TakionNetListener {
public:
	GaikaiClient(const std::string &appName, const std::string &localIp);
	virtual ~GaikaiClient();

	virtual void onConnectionClosed(const std::string &reason, const std::string &eventJson);
	virtual void startDecodeThreads();
	virtual void onConnectionQuality(int targetBitrate, int quality);
	virtual void onPlayTimeLeft(int timeLeft, const std::string &reason);
	virtual void onServerMessage(const std::string &payload);
	virtual bool decryptMedia(void *payload, size_t size, uint32_t keyPos);
	virtual void encryptInput(void *payload, size_t size, int *outKeyPos);
	virtual void onQueueFlushed(const int *flushedCount);
	bool unwrapKeyPos(uint32_t keyPos, uint64_t *outKeyPos);
	virtual void sendEventString(const std::string &msg);
	virtual void notifyClientReady();
	virtual void sendSocketErrorEvent(const std::string &err);
	virtual bool sendSocketSuspendEvent(const std::string &err);
	virtual void sendTagMismatchEvent(uint32_t mismatchCount);
	virtual void resetPlayback();

	virtual bool initDecoders();
	virtual void waitForThreads();

	bool initQueues();
	bool initVideoProcessor();
	bool initAudioProcessor();
	void setAuthCodes(const std::string &cloudAuth, const std::string &ps3Auth);
	void sendEventJson(ClientEventListener *listener, uint32_t eventCode, cJSON *json);
	void sendErrorEmpty(ClientEventListener *listener, uint32_t errorCode);
	void closeConnection();
	void requestTermination(uint32_t eventCode, const std::string &reason);
	bool isShuttingDown() const;

	bool checkFsmAvailable();
	void requestClientId();
	void requestGame(bool forceLogout);
	void testConnection();
	void cancelFsm();

	bool startSenkusha(const SenkushaConfig &cfg);
	bool stopSenkusha();
	bool runSenkushaRtt(ClientEventListener *listener, int *outRtt);
	bool runSenkushaBandwidth(ClientEventListener *listener, int *outBw, float *outLoss, int *outMtu);

	void sendPerfMonitorEvent();
	void recordPerfSample();
	void updateConnectionQuality();
	void checkControllerChanges();
	void sendConnectError();

	bool initCrypt();
	bool connectTakion();
	bool parseLaunchSlot();
	bool startConnectInternal();
	bool startConnect();
	void run();
	void fatalError(const std::string &reason);

	void applyConfigSideEffects();
	bool parseConfigStrings(const char *const *items, int count, bool isFile);
	bool parseConfigKeyValue(const char *key, const char *value);
	void setListener(ClientEventListener *listener);
	void setSessionListener(SessionListenerBase *listener);

	void sendFpsChange(bool highFps);
	void sendLogOverlayDebug(bool enable, int level, uint8_t location);
	void sendBitrateDebug(bool enable, float bitrate);
	void sendXmbCommand(int cmd);
	void sendPlaybackMode(int mode);
	void resetAfkTimer(const InputEvent *ev);
	bool addFeedback(const InputEvent *ev);
	bool setControllerConnected(unsigned int controllerId, bool connected, void *userData);
	bool sendPacketLoss(uint32_t startFrame, uint32_t endFrame, uint32_t count);
	bool sendMetrics(const ClientMetricEntry *entries);
	void setCryptoCallbacks(void *ctx,
		bool (*aes)(unsigned char *, unsigned int, const unsigned char *),
		bool (*hmac)(unsigned char *, const unsigned char *, int, const void *, int),
		bool (*ecdhGen)(unsigned char *, unsigned char *),
		bool (*ecdhSecret)(unsigned char *, const unsigned char *, const unsigned char *));
	void setFsmActive(bool active);
	bool sendVideoCaptureMsg(int param, bool enable);
	bool sendAudioCaptureMsg(bool enable);
	void notifyStreamResumed();
	void startPerfMonitor(SystemInfoInterface *sysInfo);
	void sendPerfMonitorStart();
	void sendCorruptFrameRange(uint32_t startFrame, uint32_t endFrame);
	void checkCorruptFrame(bool isVideo);

	int feedNaluToProcessor(FrameProcessor *proc, VideoPacketHeader *hdr,
		const uint8_t *payload, size_t payloadSize,
		uint8_t *outBuf, int outCap, uint8_t *hdrBuf, int hdrCap, int *hdrSize,
		std::vector<int> &frameNos, std::vector<int> &frameSizes);
	void decodeVideoFrames();
	static void *decodeVideoThreadProc(void *arg);
	void onAudioDecoded(const void *data, size_t size, int frameNo);
	void decodeAudioFrames();
	static void *decodeAudioThreadProc(void *arg);
	void feedAudioFrames();
	static void *feedAudioThreadProc(void *arg);

	EventMgr *getEventMgr() { return &m_eventMgr; }
	ClientConfig *getConfig() { return m_config; }
	TakionNetConnection *getConnection() { return m_connection; }
	SessionListenerBase *getSessionListener() { return m_sessionListener; }

private:
	static void logCallbackForward(const char *cat, int level, const char *msg, void *userData);
	static void jsonMissingFieldLog(void *userData, const char *field);

	MediaPacketQueue m_audioQueue;
	MediaPacketQueue m_videoQueue;
	FrameProcessor *m_videoProcessor;
	FrameProcessor *m_audioProcessor;
	ClientConfig *m_config;
	ClientEventListener *m_listener;
	SessionListenerBase *m_sessionListener;
	TakionNetConnection *m_connection;
	GaikaiEvent m_initEvent;
	ClientEventMgr m_eventMgr;
	CriticalSection m_clientLock;
	GaikaiCondition m_clientCond;
	DecodeThreads m_decodeThreads;
	GaikaiEvent m_shutdownEvent;
	StreamData m_session;
	CriticalSection m_fsmLock;
	ClientFsmBase *m_currentFsm;
	GaikaiTimer m_afkTimer;
	int m_serverQuality;
	int m_reportedQuality;
	CriticalSection m_qualityLock;
	std::string m_fatalReason;
	bool m_encryptionEnabled;
	Crypt *m_sendCrypt;
	Crypt *m_recvCrypt;
	EcdhCrypto m_ecdhCrypto;
	uint8_t m_ecdhSecret[64];
	CriticalSection m_audioRingLock;
	std::deque<uint16_t> m_audioFrameIds;
	CriticalSection m_audioCondLock;
	GaikaiCondition m_audioCond;
	GaikaiCondition m_audioSpaceCond;
	bool m_controllerState[4];
	bool m_controllerPending[4];
	GaikaiTimer m_tagMismatchTimer;
	SystemInfoInterface *m_systemInfo;
	GaikaiTimer m_perfSampleTimer;
	PerfStats m_perfStats;
	SenkushaClient *m_senkushaClient;
	ClientConfigParser m_configParser;
	bool m_videoInitialized;
	bool m_audioInitialized;
};

#endif
