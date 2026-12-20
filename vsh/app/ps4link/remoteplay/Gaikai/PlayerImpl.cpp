#include "PlayerImpl.h"

#include "DebugManager.h"
#include "GaikaiProfiler.h"
#include "GaikaiTimer.h"
#include "JsonUtil.h"
#include "StreamClient.h"
#include "VideoFileIo.h"
#include "cJSON.h"

#include <algorithm>
#include <cstring>

static CriticalSection g_ipcLock;

class PlayerSessionListener : public SessionListenerBase {
public:
	explicit PlayerSessionListener(PlayerImpl *owner) : m_player(owner) {}
	virtual ~PlayerSessionListener() {}

	virtual void onVideoFormat(int width, int height, int fps, int profile)
	{
		if (m_player->m_debugManager && (m_player->m_debugManager->getFlags() & 1))
			m_player->m_debugManager->openVideoWriter(width, height, 60);
		m_player->m_videoWidth = width;
		m_player->m_videoHeight = height;
		m_player->m_hasVideoFormat = true;
		m_player->updateTargetFps();
		m_player->platformInitVideo(width, height, 60);
		if (m_player->m_debugManager && (m_player->m_debugManager->getFlags() & 4)) {
			VideoFileWriter *w = m_player->m_debugManager->getVideoWriter();
			if (w)
				w->setFormat(width, height, 60);
		}
		if (m_player->m_debugManager && (m_player->m_debugManager->getFlags() & 0x400))
			m_player->m_debugManager->fadeOutLoading();
		if (m_player->m_listener)
			m_player->m_listener->onVideoFormat(width, height, fps, profile);
	}

	virtual void onAudioFormat(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize)
	{
		m_player->m_audioFrameMs = static_cast<double>(frameSize) / ((static_cast<double>(sampleRate) / 1000.0) * 4.0);
		m_player->m_audioFps = 1000.0 / m_player->m_audioFrameMs;
		if (m_player->m_debugManager && (m_player->m_debugManager->getFlags() & 2))
			m_player->m_debugManager->openAudioWriter(sampleRate, frameSize, channels, isFloat, static_cast<unsigned int>(m_player->m_audioFps));
		m_player->platformInitAudio(sampleRate, bits, channels, isFloat, frameSize);
		if (m_player->m_listener)
			m_player->m_listener->onAudioFormat(sampleRate, bits, channels, isFloat, frameSize);
	}

	virtual void onVideoConfig(const StreamVideoPacket *pkt)
	{
		MediaFrame *frame = new MediaFrame(pkt->data, pkt->size, -1, 0.0, true, pkt->width, pkt->height, true);
		if (pkt->size <= sizeof(m_player->m_spsPpsBuf)) {
			std::memcpy(m_player->m_spsPpsBuf, pkt->data, pkt->size);
			m_player->m_spsPpsSize = pkt->size;
		}
		++m_player->m_videoQueueDepth;
		m_player->m_videoQueue.push(frame);
	}

	virtual void onVideoFrame(const StreamVideoPacket *pkt)
	{
		if (m_player->m_debugManager && (m_player->m_debugManager->getFlags() & 0x10)) {
			VideoFileWriter *w = m_player->m_debugManager->getVideoWriter();
			if (w)
				w->openYuv();
		}
		if (pkt->width != m_player->m_videoWidth || pkt->height != m_player->m_videoHeight) {
			m_player->m_videoWidth = pkt->width;
			m_player->m_videoHeight = pkt->height;
		}
		MediaFrame *frame = new MediaFrame(pkt->data, pkt->size, pkt->frameId, 0.0, false, m_player->m_videoWidth, m_player->m_videoHeight, false);
		++m_player->m_videoQueueDepth;
		m_player->m_videoQueue.push(frame);
	}

	virtual void onAudioFrame(const StreamAudioPacket *pkt)
	{
		if (!m_player->m_audioInitialized)
			return;
		MediaFrame frame(pkt->data, pkt->size, pkt->frameId, 0.0, false, 0, 0, false);
		if (m_player->m_debugManager && (m_player->m_debugManager->getFlags() & 8))
			m_player->m_debugManager->writeAudioFrame(frame);
		if (m_player->m_recordingAudio && m_player->m_recAudioWriter)
			m_player->m_recAudioWriter->write(frame.getData(), frame.getSize());
		while (m_player->platformDecodeAudio(&frame) != 0 && !m_player->m_stopping) {
		}
	}

	virtual void onPerfStats(const void *stats)
	{
		(void)stats;
	}

	virtual void onError(int code, const std::string &msg)
	{
		if (m_player->m_listener)
			m_player->m_listener->onError(code, msg);
	}

	virtual void onStatus(int code, const std::string &msg)
	{
		std::string text = msg;
		switch (code) {
		case 0x00160001:
			text = "Init completed successfully.";
			break;
		case 0x0016000D:
			text = "Stream test started.";
			break;
		case 0x0016000E:
			text = "Stream test ended.";
			break;
		case 0x00160017:
			text = "Client has finished shutting down.";
			break;
		case 0x00160018:
			text = "Client is shutting down.";
			break;
		case 0x00160019:
			text = "DC full, queued.";
			break;
		case 0x0016001B:
			text = "Connected to data center successfully.";
			if (m_player->m_debugManager &&
				((m_player->m_debugManager->getFlags() & 2) || (m_player->m_debugManager->getFlags() & 1)))
				m_player->m_debugManager->resetPlaybackClock();
			if (m_player->m_videoPumpThread)
				m_player->m_videoPumpThread->start();
			break;
		case 0x0016001D:
			text = "Connection closed.";
			break;
		case 0x0016001F:
			text = "Client has entered into AFK mode. " + msg;
			break;
		case 0x00160020:
			text = "Client has exited AFK mode.";
			break;
		case 0x0016004E:
			text = "VideoQueueFlushed. " + msg;
			break;
		default:
			break;
		}
		if (m_player->m_listener)
			m_player->m_listener->onStatus(code, text);
	}

	virtual void onStreamEvent(const void *data)
	{
		(void)data;
	}

	virtual void onLog(int level, int cat, const char *msg)
	{
		(void)level;
		(void)cat;
		(void)msg;
	}

	virtual void onRumble(const void *rumble)
	{
		if (m_player->m_listener)
			m_player->m_listener->onRumble(rumble);
	}

	virtual void onLed(const void *led)
	{
		if (m_player->m_listener)
			m_player->m_listener->onLed(led);
	}

	virtual void onProfilerSummary(const void *summary)
	{
		if (m_player->m_debugManager)
			m_player->m_debugManager->dumpProfilerSummary(static_cast<const GaikaiProfilerSummary *>(summary));
	}

	virtual void onPerfStatsReport(const void *data)
	{
		(void)data;
	}

private:
	PlayerImpl *m_player;
};

PlayerImpl::PlayerImpl(const std::string &appName, const std::string &localIp,
	bool usePlatformDecode, bool enableVideo, bool enableAudio)
	: m_platformCtx(0)
	, m_listener(0)
	, m_videoInitialized(false)
	, m_audioInitialized(false)
	, m_debugManager(0)
	, m_stopping(false)
	, m_enableVideo(enableVideo)
	, m_enableAudio(enableAudio)
	, m_running(false)
	, m_sessionDoneEvent(false, 0)
	, m_client(0)
	, m_sessionListener(0)
	, m_sessionThread(0)
	, m_lock()
	, m_clientLock()
	, m_targetFps(0.0)
	, m_audioFps(0.0)
	, m_audioFrameMs(0.0)
	, m_videoWidth(0)
	, m_videoHeight(0)
	, m_usePlatformDecode(usePlatformDecode)
	, m_hasVideoFormat(false)
	, m_videoQueue(0)
	, m_videoQueueDepth(0)
	, m_videoPumpThread(0)
	, m_muted(false)
	, m_minQueueDepth(1)
	, m_maxQueueDepth(5)
	, m_queueFlushing(false)
	, m_ipcChannel(0)
	, m_recordingAudio(false)
	, m_recordingVideo(false)
	, m_videoRecordStarted(false)
	, m_spsPpsSize(0)
	, m_recVideoWriter(0)
	, m_recAudioWriter(0)
	, m_recTsWriter(0)
	, m_recSizeWriter(0)
{
	initClient(appName, localIp, true);
}

PlayerImpl::~PlayerImpl()
{
	cleanupSession();
	platformTerm();
	destroyClient();
}

bool PlayerImpl::parseConfigFile(const char *path)
{
	return gk_client_parse_config(m_client, path, false);
}

bool PlayerImpl::parseConfigString(const char *json)
{
	return gk_client_parse_config(m_client, json, true);
}

bool PlayerImpl::setOption(const char *key, const ConfigValueBase &value)
{
	return gk_client_set_option(m_client, key, reinterpret_cast<const char *>(&value));
}

bool PlayerImpl::isRunning() const
{
	return m_running;
}

bool PlayerImpl::setListener(PlayerListener *listener)
{
	m_listener = listener;
	return true;
}

bool PlayerImpl::setCryptoCallbacks(AesEncryptFn aes, HmacSha256Fn hmac, EcdhGenFn ecdhGen, EcdhSecretFn ecdhSecret)
{
	return gk_client_set_crypto(m_client, aes, hmac, ecdhGen, ecdhSecret);
}

void PlayerImpl::setAuthCodes(const std::string &cloudAuth, const std::string &ps3Auth)
{
	gk_client_set_auth_codes(m_client, cloudAuth, ps3Auth);
}

void PlayerImpl::requestClientId()
{
	AutoLock lock(&m_lock);
	if (!m_stopping)
		gk_client_request_client_id(m_client);
}

void PlayerImpl::requestGame(bool forceLogout)
{
	AutoLock lock(&m_lock);
	if (!m_stopping) {
		m_muted = forceLogout;
		gk_client_request_game(m_client, m_muted);
	}
}

bool PlayerImpl::start()
{
	AutoLock lock(&m_lock);
	if (m_running || !m_client)
		return false;
	m_running = true;
	m_sessionDoneEvent.reset();
	if (!m_sessionThread)
		m_sessionThread = new WorkerThread("Gaikai Player Session Run", 5, 0, sessionThreadProc, this, false, 0x8000);
	m_sessionThread->start();
	return true;
}

void PlayerImpl::stop()
{
	AutoLock lock(&m_clientLock);
	if (m_client)
		gk_client_stop(m_client, "");
	if (m_debugManager)
		m_debugManager->stopPlayback();
}

void PlayerImpl::testConnection()
{
	AutoLock lock(&m_lock);
	if (!m_stopping)
		gk_client_test_connection(m_client);
}

void PlayerImpl::cancelFsm()
{
	if (m_client)
		gk_client_cancel_fsm(m_client);
}

void PlayerImpl::resetSession(const std::string &appName, const std::string &localIp)
{
	AutoLock lock(&m_lock);
	cleanupSession();
	destroyClient();
	initClient(appName, localIp, false);
}

bool PlayerImpl::startSenkusha(const SenkushaConfig &cfg)
{
	AutoLock lock(&m_lock);
	return gk_client_start_senkusha(m_client, cfg);
}

bool PlayerImpl::stopSenkusha()
{
	AutoLock lock(&m_lock);
	return gk_client_stop_senkusha(m_client);
}

bool PlayerImpl::runSenkushaRtt(int *outRtt)
{
	AutoLock lock(&m_lock);
	return gk_client_run_senkusha_rtt(m_client, 0, outRtt);
}

bool PlayerImpl::runSenkushaBandwidth(int *outBw, float *outLoss, int *outMtu)
{
	AutoLock lock(&m_lock);
	return gk_client_run_senkusha_bw(m_client, 0, outBw, outLoss, outMtu);
}

bool PlayerImpl::waitSessionDone(int timeoutMs)
{
	if (timeoutMs > 0)
		return m_sessionDoneEvent.timedWait(timeoutMs);
	m_sessionDoneEvent.wait();
	return true;
}

bool PlayerImpl::addFeedback(const InputEvent *ev)
{
	AutoLock lock(&m_lock);
	if (!m_client)
		return false;
	return gk_client_add_feedback(m_client, ev);
}

bool PlayerImpl::setControllerConnected(unsigned int id, bool connected, void *userData)
{
	AutoLock lock(&m_lock);
	if (!m_client)
		return false;
	return gk_client_set_controller(m_client, id, connected, userData);
}

bool PlayerImpl::sendMetrics(const ClientMetricEntry *entries)
{
	AutoLock lock(&m_lock);
	if (!m_client)
		return false;
	return gk_client_send_metrics(m_client, entries);
}

void PlayerImpl::sendLogOverlay()
{
	if (m_client)
		gk_client_send_log_overlay(m_client, true, 0, 0);
}

void PlayerImpl::sendBitrateDebug()
{
	if (m_client)
		gk_client_send_bitrate_debug(m_client, true, 0.0f);
}

void PlayerImpl::sendXmbCommand()
{
	if (m_client)
		gk_client_send_xmb(m_client, 0);
}

bool PlayerImpl::openIpc(bool isServer, bool nonBlocking, int timeoutMs)
{
	AutoLock lock(&g_ipcLock);
	if (m_ipcChannel)
		return false;
	m_ipcChannel = new IpcChannel("player-ipc-4324", isServer, nonBlocking);
	if (!m_ipcChannel)
		return false;
	int err = 0;
	if (m_ipcChannel->open(&err) && m_ipcChannel->connect(timeoutMs))
		return true;
	delete m_ipcChannel;
	m_ipcChannel = 0;
	return false;
}

std::string PlayerImpl::readIpc()
{
	if (!m_ipcChannel)
		return "";
	std::string msg;
	int err = 0;
	if (m_ipcChannel->read(msg, &err))
		return msg;
	return "";
}

bool PlayerImpl::writeIpc(const std::string &msg)
{
	if (!m_ipcChannel)
		return false;
	int err = 0;
	return m_ipcChannel->write(msg.c_str(), msg.size() + 1, &err);
}

bool PlayerImpl::closeIpc()
{
	AutoLock lock(&g_ipcLock);
	if (!m_ipcChannel)
		return false;
	bool ok = m_ipcChannel->close();
	delete m_ipcChannel;
	m_ipcChannel = 0;
	return ok;
}

void PlayerImpl::startPerfMonitor(SystemInfoInterface *sysInfo)
{
	if (m_client)
		gk_client_start_perf_monitor(m_client, sysInfo);
}

void PlayerImpl::pauseStream()
{
	AutoLock lock(&m_lock);
	if (m_client)
		gk_client_pause_stream(m_client);
}

void PlayerImpl::resumeStream()
{
	AutoLock lock(&m_lock);
	if (m_client)
		gk_client_resume_stream(m_client);
}

void PlayerImpl::setFsmActive(bool active)
{
	if (m_client)
		gk_client_set_fsm_active(m_client, active);
}

EventMgr *PlayerImpl::getEventMgr()
{
	return m_client ? gk_client_get_event_mgr(m_client) : 0;
}

void PlayerImpl::notifyResumed()
{
	if (m_client)
		gk_client_notify_resumed(m_client);
}

bool PlayerImpl::startVideoRecording(const std::string &prefix, int param, int flags, bool enable)
{
	(void)flags;
	AutoLock lock(&m_lock);
	if (!m_client)
		return false;
	stopVideoRecording();

	std::string h264Path = prefix + ".h264";
	std::string tsPath = prefix + ".timestamp";
	std::string sizePath = prefix + ".framesize";

	m_recTsWriter = new BufferedFileWriter(tsPath, 20480);
	m_recTsWriter->open();
	m_recSizeWriter = new BufferedFileWriter(sizePath, 2048);
	m_recSizeWriter->open();
	m_recVideoWriter = new BufferedFileWriter(h264Path, 2048);
	m_recVideoWriter->open();
	m_recordingVideo = true;
	gk_client_send_video_capture(m_client, param, enable);
	return true;
}

bool PlayerImpl::stopVideoRecording()
{
	AutoLock lock(&m_lock);
	if (m_client)
		gk_client_send_video_capture(m_client, 0, false);
	m_recordingVideo = false;
	if (m_recVideoWriter) {
		m_recVideoWriter->close();
		delete m_recVideoWriter;
		m_recVideoWriter = 0;
	}
	if (m_recTsWriter) {
		m_recTsWriter->close();
		delete m_recTsWriter;
		m_recTsWriter = 0;
	}
	if (m_recSizeWriter) {
		m_recSizeWriter->close();
		delete m_recSizeWriter;
		m_recSizeWriter = 0;
	}
	m_videoRecordStarted = false;
	return true;
}

bool PlayerImpl::startAudioRecording(const std::string &prefix, int flags, bool enable)
{
	(void)flags;
	AutoLock lock(&m_lock);
	if (!m_client)
		return false;
	gk_client_send_audio_capture(m_client, enable);
	if (m_recAudioWriter) {
		m_recAudioWriter->close();
		delete m_recAudioWriter;
		m_recAudioWriter = 0;
	}
	std::string pcmPath = prefix + ".pcm";
	m_recAudioWriter = new BufferedFileWriter(pcmPath, 5120);
	m_recAudioWriter->open();
	m_recordingAudio = true;
	return true;
}

bool PlayerImpl::stopAudioRecording()
{
	AutoLock lock(&m_lock);
	if (m_client)
		gk_client_send_audio_capture(m_client, false);
	m_recordingAudio = false;
	if (m_recAudioWriter) {
		m_recAudioWriter->close();
		delete m_recAudioWriter;
		m_recAudioWriter = 0;
	}
	return true;
}

void PlayerImpl::cleanupSession()
{
	m_stopping = true;
	if (m_sessionThread) {
		stop();
		m_sessionThread->stop();
		m_sessionDoneEvent.set();
	}
	if (m_videoPumpThread) {
		m_videoPumpThread->stop();
		delete m_videoPumpThread;
		m_videoPumpThread = 0;
	}
	MediaFrame *frame = 0;
	while (!m_videoQueue.empty()) {
		if (m_videoQueue.pop(&frame, 1))
			delete frame;
	}
	if (m_debugManager) {
		delete m_debugManager;
		m_debugManager = 0;
	}
	stopVideoRecording();
	stopAudioRecording();
	m_spsPpsSize = 0;
}

void PlayerImpl::destroyClient()
{
	if (m_sessionThread) {
		delete m_sessionThread;
		m_sessionThread = 0;
	}
	{
		AutoLock lock(&m_clientLock);
		if (m_client) {
			gk_client_destroy(m_client);
			m_client = 0;
		}
		m_running = false;
	}
	if (m_sessionListener) {
		delete m_sessionListener;
		m_sessionListener = 0;
	}
	closeIpc();
}

void PlayerImpl::sessionThreadProc(void *arg)
{
	PlayerImpl *self = static_cast<PlayerImpl *>(arg);
	if (self->m_debugManager &&
		((self->m_debugManager->getFlags() & 1) || (self->m_debugManager->getFlags() & 2)))
		self->m_debugManager->runPlayback();
	gk_client_run(self->m_client);
	self->m_sessionDoneEvent.set();
}

void PlayerImpl::videoPumpThreadProc(void *arg)
{
	PlayerImpl *self = static_cast<PlayerImpl *>(arg);
	MediaFrame *frame = 0;
	if (!self->m_videoQueue.pop(&frame, 250))
		return;
	--self->m_videoQueueDepth;

	if (self->m_videoQueueDepth <= self->m_maxQueueDepth) {
		if (self->m_videoQueueDepth < self->m_minQueueDepth && self->m_queueFlushing) {
			gk_client_set_fps_high(self->m_client, false);
			self->m_queueFlushing = false;
		}
	} else {
		cJSON *obj = cJSON_CreateObject();
		ScopedJson scoped(obj);
		cJSON_AddItemToObject(obj, "min", cJSON_CreateNumber(self->m_minQueueDepth));
		cJSON_AddItemToObject(obj, "max", cJSON_CreateNumber(self->m_maxQueueDepth));
		if (self->m_sessionListener)
			self->m_sessionListener->onStatus(0x0016004E, cJSON_ToString(obj, false));
		gk_client_set_fps_high(self->m_client, true);
		self->m_queueFlushing = true;
	}

	if (self->m_debugManager) {
		self->m_debugManager->setCurrentFrame(frame->getFrameId());
		if ((self->m_debugManager->getFlags() & 4) && (self->m_debugManager->getFlags() & 0x40))
			self->m_debugManager->writeVideoFrame(*frame);
	}

	if (self->m_recordingVideo && !self->m_videoRecordStarted && self->m_spsPpsSize > 0) {
		uint64_t ts = GaikaiStopwatch::getSystemTimeUs();
		self->m_videoRecordStarted = true;
		self->m_recVideoWriter->write(self->m_spsPpsBuf, self->m_spsPpsSize);
		self->m_recSizeWriter->write(&self->m_spsPpsSize, 4);
		self->m_recTsWriter->write(&ts, 8);
	}
	if (self->m_recordingVideo && self->m_videoRecordStarted) {
		uint64_t ts = GaikaiStopwatch::getSystemTimeUs();
		uint32_t sz = frame->getSize();
		self->m_recVideoWriter->write(frame->getData(), sz);
		self->m_recSizeWriter->write(&sz, 4);
		self->m_recTsWriter->write(&ts, 8);
	}

	bool shouldDelete = true;
	self->platformDecodeVideo(frame, &shouldDelete);
	if (shouldDelete)
		delete frame;
}

void PlayerImpl::updateTargetFps()
{
	float a = 60.0f;
	float b = 60.0f;
	m_targetFps = std::min(a, b);
}

void PlayerImpl::initClient(const std::string &appName, const std::string &localIp, bool createDebug)
{
	m_client = gk_client_create(appName, localIp);
	if (!m_client)
		return;
	m_sessionListener = new PlayerSessionListener(this);
	gk_client_set_listener(m_client, m_sessionListener);
	m_sessionDoneEvent.reset();

	static const char *const kCategories[] = {
		"Stream", "RTMP", "AMF", "Socket", "Queue", "Http",
		"Connection", "FEC", "Client", "UI", "Profiler", "H264",
		"SharedObj", "Senkusha", "Crypto", "SenkushaClientConfigLogger", "Event"
	};
	for (size_t i = 0; i < sizeof(kCategories) / sizeof(kCategories[0]); ++i)
		gk_client_set_log_level(m_client, kCategories[i], 3);

	platformInit();
	if (createDebug)
		m_debugManager = new DebugManager(this);
	else
		m_debugManager = 0;
	m_videoPumpThread = new WorkerThread("VideoPump Thread", 5, 0, videoPumpThreadProc, this, false, 0x8000);
	std::memset(m_spsPpsBuf, 0, sizeof(m_spsPpsBuf));
}

bool gaikaiIsDebugFlagDisabled(uint8_t bit)
{
	extern unsigned char enabledFlags;
	return (enabledFlags & (1u << bit)) == 0;
}

unsigned int gk_atomic_inc(volatile unsigned int *counter)
{
	unsigned int previous;
	do {
		previous = __builtin_ldrex(counter);
	} while (__builtin_strex(previous + 1u, counter));
	return previous;
}

unsigned int gk_atomic_dec(volatile unsigned int *counter)
{
	unsigned int previous;
	do {
		previous = __builtin_ldrex(counter);
	} while (__builtin_strex(previous - 1u, counter));
	return previous;
}

template <typename T>
struct OwnedPtr {
	T *ptr;
	~OwnedPtr()
	{
		T *p = ptr;
		ptr = 0;
		delete p;
	}
};

template OwnedPtr<WorkerThread>::~OwnedPtr();
template OwnedPtr<SessionListenerBase>::~OwnedPtr();
