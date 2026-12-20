#ifndef GAIKAI_PLAYER_IMPL_H
#define GAIKAI_PLAYER_IMPL_H

#include "BufferedFileWriter.h"
#include "CriticalSection.h"
#include "GaikaiEvent.h"
#include "GaikaiQueue.h"
#include "IpcChannel.h"
#include "MediaFrame.h"
#include "WorkerThread.h"
#include "heap.h"

#include <stddef.h>
#include <stdint.h>
#include <string>

class DebugManager;
class EventMgr;
class ConfigValueBase;
struct StreamClient;
struct PlayerImpl;
struct SenkushaConfig;
struct InputEvent;
struct ClientMetricEntry;
class SystemInfoInterface;
class ClientEventListener;

struct VideoFrameOutput {
	void *data;
	uint32_t size;
	int width;
	int height;
	int cropWidth;
	int cropHeight;
	int format;
};

struct StreamVideoPacket {
	void *data;
	uint32_t size;
	int width;
	int height;
	int frameId;
};

struct StreamAudioPacket {
	void *data;
	uint32_t size;
	int frameId;
};

struct PlayerListener {
	PlayerListener() : m_videoBuf(0) {}
	virtual ~PlayerListener() {}
	virtual void onVideoFrame(const VideoFrameOutput *frame) = 0;
	virtual void onAudioFrame(const void *data, size_t size) = 0;
	virtual void onRumble(const void *rumble) = 0;
	virtual void onLed(const void *led) = 0;
	virtual void onError(int code, const std::string &msg) = 0;
	virtual void onStatus(int code, const std::string &msg) = 0;
	virtual void *allocVideoBuffers(size_t totalSize)
	{
		m_videoBuf = gk_malloc(totalSize);
		return m_videoBuf;
	}
	virtual void freeVideoBuffers()
	{
		if (m_videoBuf)
			gk_free(m_videoBuf);
		m_videoBuf = 0;
	}
	virtual void onVideoFormat(int width, int height, int fps, int profile) = 0;
	virtual void onAudioFormat(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize) = 0;

	void *m_videoBuf;
};

class SessionListenerBase {
public:
	virtual ~SessionListenerBase() {}
	virtual void onVideoFormat(int width, int height, int fps, int profile);
	virtual void onAudioFormat(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize);
	virtual void onVideoConfig(const StreamVideoPacket *pkt);
	virtual void onVideoFrame(const StreamVideoPacket *pkt);
	virtual void onAudioFrame(const StreamAudioPacket *pkt);
	virtual void onPerfStats(const void *stats);
	virtual void onError(int code, const std::string &msg);
	virtual void onStatus(int code, const std::string &msg);
	virtual void onStreamEvent(const void *data);
	virtual void onLog(int level, int cat, const char *msg);
	virtual void onRumble(const void *rumble) = 0;
	virtual void onLed(const void *led) = 0;
	virtual void onProfilerSummary(const void *summary) = 0;
};

struct PictureDecodeContext {
	explicit PictureDecodeContext(PlayerImpl *owner);
	~PictureDecodeContext();

	bool allocBuffers(int width, int height);
	void freeBuffers();
	static void decodeThreadFunc(void *arg);

	PlayerImpl *m_player;
	uint32_t m_frameSize;
	int m_bufIndex;
	void *m_frameBuffers[4];
	bool m_stop;
	GaikaiQueue<int> m_frameIdQueue;
	GaikaiEvent m_decodeEvent;
	WorkerThread *m_decodeThread;
};

struct PlayerImpl {
	typedef bool (*AesEncryptFn)(unsigned char *, unsigned int, const unsigned char *);
	typedef bool (*HmacSha256Fn)(unsigned char *, const unsigned char *, int, const void *, int);
	typedef bool (*EcdhGenFn)(unsigned char *, unsigned char *);
	typedef bool (*EcdhSecretFn)(unsigned char *, const unsigned char *, const unsigned char *);

	PlayerImpl(const std::string &appName, const std::string &localIp, bool usePlatformDecode, bool enableVideo, bool enableAudio);
	~PlayerImpl();

	bool parseConfigFile(const char *path);
	bool parseConfigString(const char *json);
	bool setOption(const char *key, const ConfigValueBase &value);
	bool isRunning() const;
	bool setListener(PlayerListener *listener);
	bool setCryptoCallbacks(AesEncryptFn aes, HmacSha256Fn hmac, EcdhGenFn ecdhGen, EcdhSecretFn ecdhSecret);
	void setAuthCodes(const std::string &cloudAuth, const std::string &ps3Auth);
	void requestClientId();
	void requestGame(bool forceLogout);
	bool start();
	void stop();
	void testConnection();
	void cancelFsm();
	void resetSession(const std::string &appName, const std::string &localIp);

	bool startSenkusha(const SenkushaConfig &cfg);
	bool stopSenkusha();
	bool runSenkushaRtt(int *outRtt);
	bool runSenkushaBandwidth(int *outBw, float *outLoss, int *outMtu);
	bool waitSessionDone(int timeoutMs);
	bool addFeedback(const InputEvent *ev);
	bool setControllerConnected(unsigned int id, bool connected, void *userData);
	bool sendMetrics(const ClientMetricEntry *entries);
	void sendLogOverlay();
	void sendBitrateDebug();
	void sendXmbCommand();

	bool openIpc(bool isServer, bool nonBlocking, int timeoutMs);
	std::string readIpc();
	bool writeIpc(const std::string &msg);
	bool closeIpc();
	void startPerfMonitor(SystemInfoInterface *sysInfo);

	void pauseStream();
	void resumeStream();
	void setFsmActive(bool active);
	EventMgr *getEventMgr();
	void notifyResumed();

	bool startVideoRecording(const std::string &prefix, int param, int flags, bool enable);
	bool stopVideoRecording();
	bool startAudioRecording(const std::string &prefix, int flags, bool enable);
	bool stopAudioRecording();

	void cleanupSession();
	void destroyClient();
	static void sessionThreadProc(void *arg);
	static void videoPumpThreadProc(void *arg);
	void updateTargetFps();
	void initClient(const std::string &appName, const std::string &localIp, bool createDebug);

	bool platformInit();
	int platformTerm();
	void platformUpdate();
	void platformInitVideo(int width, int height, int fps);
	int platformInitAudio(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize);
	int platformDecodeVideo(MediaFrame *frame, bool *shouldDelete);
	int platformDecodeAudio(MediaFrame *frame);

	PictureDecodeContext *m_platformCtx;    /* +0 */
	PlayerListener *m_listener;             /* +4 */
	bool m_videoInitialized;                /* +8 */
	bool m_audioInitialized;                /* +9 */
	DebugManager *m_debugManager;           /* +12 */
	bool m_stopping;                        /* +16 */
	bool m_enableVideo;                     /* +17 */
	bool m_enableAudio;                     /* +18 */
	bool m_running;                         /* +19 */
	GaikaiEvent m_sessionDoneEvent;         /* +20 (12B) */
	StreamClient *m_client;                 /* +32 */
	SessionListenerBase *m_sessionListener; /* +36 */
	WorkerThread *m_sessionThread;          /* +40 */
	CriticalSection m_lock;                 /* +44 (8B) */
	CriticalSection m_clientLock;           /* +52 (8B) */
	double m_targetFps;                     /* +64 */
	double m_audioFps;                      /* +72 */
	double m_audioFrameMs;                  /* +80 */
	int m_videoWidth;                       /* +88 */
	int m_videoHeight;                      /* +92 */
	bool m_usePlatformDecode;               /* +96 */
	bool m_hasVideoFormat;                  /* +97 */
	GaikaiQueue<MediaFrame *> m_videoQueue; /* +100 (48B) */
	volatile int m_videoQueueDepth;         /* +148 */
	WorkerThread *m_videoPumpThread;        /* +152 */
	bool m_muted;                           /* +156 */
	int m_minQueueDepth;                    /* +160 */
	int m_maxQueueDepth;                    /* +164 */
	bool m_queueFlushing;                   /* +168 */
	IpcChannel *m_ipcChannel;               /* +172 */
	bool m_recordingAudio;                  /* +176 */
	bool m_recordingVideo;                  /* +177 */
	bool m_videoRecordStarted;              /* +178 */
	uint8_t m_spsPpsBuf[1024];              /* +179 */
	uint32_t m_spsPpsSize;                  /* +1204 */
	BufferedFileWriter *m_recVideoWriter;   /* +1208 */
	BufferedFileWriter *m_recAudioWriter;   /* +1212 */
	BufferedFileWriter *m_recTsWriter;      /* +1216 */
	BufferedFileWriter *m_recSizeWriter;    /* +1220 */
};

#endif
