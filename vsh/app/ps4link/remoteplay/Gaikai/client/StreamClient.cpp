#include "StreamClient.h"
#include "PlayerImpl.h"

#include "GaikaiLog.h"
#include "LogSender.h"

static GaikaiLog g_senkushaConfigLogger("SenkushaClientConfigLogger", 3, false);

StreamClient::StreamClient()
{
	logOverlayEnabled = false;
	client = 0;
	logOverlayLevel = 0;
	logOverlayLocation = 0;
	active = true;
}

StreamClient *gk_client_create(const std::string &appName, const std::string &localIp)
{
	StreamClient *sc = new StreamClient();
	sc->client = new GaikaiClient(std::string(appName), std::string(localIp));
	sc->logOverlayEnabled = false;
	sc->logOverlayLevel = 0;
	sc->logOverlayLocation = 0;
	sc->active = false;
	LogSender::getInstance()->m_client = sc->client;
	return sc;
}

void gk_client_destroy(StreamClient *sc)
{
	if (!sc)
		return;
	LogSender::getInstance()->shutdown();
	if (sc->client) {
		delete sc->client;
		sc->client = 0;
	}
	delete sc;
}

bool gk_client_parse_config(StreamClient *sc, const char *configStr, bool isFile)
{
	if (!sc || !sc->client)
		return false;
	const char *arr[1] = { configStr };
	return sc->client->parseConfigStrings(arr, 1, isFile);
}

bool gk_client_set_option(StreamClient *sc, const char *key, const char *value)
{
	if (!sc || !sc->client)
		return false;
	return sc->client->parseConfigKeyValue(key, value);
}

bool gk_client_set_log_level(StreamClient *sc, const char *category, int level)
{
	(void)sc;
	if (!category)
		return false;
	GaikaiLog::setLevelByName(category, level);
	return true;
}

bool gk_client_set_listener(StreamClient *sc, SessionListenerBase *listener)
{
	if (!sc || !sc->client)
		return false;
	sc->client->setSessionListener(listener);
	return true;
}

bool gk_client_set_crypto(StreamClient *sc,
	bool (*aes)(unsigned char *, unsigned int, const unsigned char *),
	bool (*hmac)(unsigned char *, const unsigned char *, int, const void *, int),
	bool (*ecdhGen)(unsigned char *, unsigned char *),
	bool (*ecdhSecret)(unsigned char *, const unsigned char *, const unsigned char *))
{
	if (!sc || !sc->client)
		return false;
	sc->client->setCryptoCallbacks(0, aes, hmac, ecdhGen, ecdhSecret);
	return true;
}

void gk_client_set_auth_codes(StreamClient *sc, const std::string &cloudAuth, const std::string &ps3Auth)
{
	if (sc && sc->client)
		sc->client->setAuthCodes(cloudAuth, ps3Auth);
}

void gk_client_request_client_id(StreamClient *sc)
{
	if (sc && sc->client)
		sc->client->requestClientId();
}

void gk_client_request_game(StreamClient *sc, bool forceLogout)
{
	if (sc && sc->client) {
		sc->client->requestGame(forceLogout);
		sc->client->setFsmActive(sc->active);
	}
}

void gk_client_test_connection(StreamClient *sc)
{
	if (sc && sc->client)
		sc->client->testConnection();
}

bool gk_client_start_senkusha(StreamClient *sc, const SenkushaConfig &cfg)
{
	return (sc && sc->client) ? sc->client->startSenkusha(cfg) : false;
}

bool gk_client_stop_senkusha(StreamClient *sc)
{
	return (sc && sc->client) ? sc->client->stopSenkusha() : false;
}

bool gk_client_run_senkusha_rtt(StreamClient *sc, ClientEventListener *listener, int *outRtt)
{
	return (sc && sc->client) ? sc->client->runSenkushaRtt(listener, outRtt) : false;
}

bool gk_client_run_senkusha_bw(StreamClient *sc, ClientEventListener *listener, int *outBw, float *outLoss, int *outMtu)
{
	return (sc && sc->client) ? sc->client->runSenkushaBandwidth(listener, outBw, outLoss, outMtu) : false;
}

void gk_client_cancel_fsm(StreamClient *sc)
{
	if (sc && sc->client)
		sc->client->cancelFsm();
}

bool gk_client_run(StreamClient *sc)
{
	if (!sc || !sc->client)
		return false;
	if (!sc->client->initDecoders())
		return false;
	sc->client->run();
	return true;
}

void gk_client_stop(StreamClient *sc, const std::string &reason)
{
	(void)reason;
	if (sc && sc->client)
		sc->client->requestTermination(0x00160034u, std::string(""));
}

void gk_client_set_fps_high(StreamClient *sc, bool highFps)
{
	if (sc && sc->client)
		sc->client->sendFpsChange(highFps);
}

void gk_client_send_log_overlay(StreamClient *sc, bool enable, int level, uint8_t location)
{
	if (sc && sc->client)
		sc->client->sendLogOverlayDebug(enable, level, location);
}

void gk_client_toggle_log_overlay(StreamClient *sc)
{
	sc->logOverlayEnabled = !sc->logOverlayEnabled;
	sc->client->sendLogOverlayDebug(sc->logOverlayEnabled, sc->logOverlayLevel,
		static_cast<uint8_t>(sc->logOverlayLocation));
}

void gk_client_send_bitrate_debug(StreamClient *sc, bool enable, float bitrate)
{
	if (sc && sc->client)
		sc->client->sendBitrateDebug(enable, bitrate);
}

void gk_client_send_xmb(StreamClient *sc, int cmd)
{
	if (sc && sc->client)
		sc->client->sendXmbCommand(cmd);
}

void gk_client_send_playback_mode(StreamClient *sc, int mode)
{
	if (sc && sc->client)
		sc->client->sendPlaybackMode(mode);
}

void gk_client_set_fsm_active(StreamClient *sc, bool active)
{
	if (sc) {
		sc->active = active;
		if (sc->client)
			sc->client->setFsmActive(active);
	}
}

bool gk_client_add_feedback(StreamClient *sc, const InputEvent *ev)
{
	return (sc && sc->client) ? sc->client->addFeedback(ev) : false;
}

bool gk_client_set_controller(StreamClient *sc, unsigned int id, bool connected, void *userData)
{
	return (sc && sc->client) ? sc->client->setControllerConnected(id, connected, userData) : false;
}

bool gk_client_send_packet_loss(StreamClient *sc, uint32_t startFrame, uint32_t endFrame, uint32_t count)
{
	return (sc && sc->client) ? sc->client->sendPacketLoss(startFrame, endFrame, count) : false;
}

bool gk_client_send_metrics(StreamClient *sc, const ClientMetricEntry *entries)
{
	return (sc && sc->client) ? sc->client->sendMetrics(entries) : false;
}

EventMgr *gk_client_get_event_mgr(StreamClient *sc)
{
	return (sc && sc->client) ? sc->client->getEventMgr() : 0;
}

bool gk_client_send_video_capture(StreamClient *sc, int param, bool enable)
{
	return (sc && sc->client) ? sc->client->sendVideoCaptureMsg(param, enable) : false;
}

bool gk_client_send_audio_capture(StreamClient *sc, bool enable)
{
	return (sc && sc->client) ? sc->client->sendAudioCaptureMsg(enable) : false;
}

void gk_client_pause_stream(StreamClient *sc)
{
	if (sc && sc->client)
		sc->client->sendFpsChange(false);
}

void gk_client_resume_stream(StreamClient *sc)
{
	if (sc && sc->client)
		sc->client->sendFpsChange(true);
}

void gk_client_notify_resumed(StreamClient *sc)
{
	if (sc && sc->client)
		sc->client->notifyStreamResumed();
}

void gk_client_start_perf_monitor(StreamClient *sc, SystemInfoInterface *sysInfo)
{
	if (sc && sc->client)
		sc->client->startPerfMonitor(sysInfo);
}

void gk_client_send_corrupt_frame(StreamClient *sc, uint32_t startFrame, uint32_t endFrame)
{
	if (sc && sc->client)
		sc->client->sendCorruptFrameRange(startFrame, endFrame);
}

void SessionListenerBase::onVideoFormat(int, int, int, int) {}
void SessionListenerBase::onAudioFormat(int, int, int, bool, uint32_t) {}
void SessionListenerBase::onVideoConfig(const StreamVideoPacket *) {}
void SessionListenerBase::onVideoFrame(const StreamVideoPacket *) {}
void SessionListenerBase::onAudioFrame(const StreamAudioPacket *) {}
void SessionListenerBase::onPerfStats(const void *) {}
void SessionListenerBase::onError(int, const std::string &) {}
void SessionListenerBase::onStatus(int, const std::string &) {}
void SessionListenerBase::onStreamEvent(const void *) {}
void SessionListenerBase::onLog(int, int, const char *) {}
