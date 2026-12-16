#ifndef GAIKAI_CLIENT_STREAM_CLIENT_H
#define GAIKAI_CLIENT_STREAM_CLIENT_H

#include "GaikaiClient.h"

#include <stdint.h>
#include <string>

struct StreamClient {
	StreamClient();

	GaikaiClient *client;
	bool logOverlayEnabled;
	int logOverlayLevel;
	int logOverlayLocation;
	bool active;
};

StreamClient *gk_client_create(const std::string &appName, const std::string &localIp);
void gk_client_destroy(StreamClient *sc);
bool gk_client_parse_config(StreamClient *sc, const char *configStr, bool isFile);
bool gk_client_set_option(StreamClient *sc, const char *key, const char *value);
bool gk_client_set_log_level(StreamClient *sc, const char *category, int level);
bool gk_client_set_listener(StreamClient *sc, SessionListenerBase *listener);
bool gk_client_set_crypto(StreamClient *sc,
	bool (*aes)(unsigned char *, unsigned int, const unsigned char *),
	bool (*hmac)(unsigned char *, const unsigned char *, int, const void *, int),
	bool (*ecdhGen)(unsigned char *, unsigned char *),
	bool (*ecdhSecret)(unsigned char *, const unsigned char *, const unsigned char *));
void gk_client_set_auth_codes(StreamClient *sc, const std::string &cloudAuth, const std::string &ps3Auth);
void gk_client_request_client_id(StreamClient *sc);
void gk_client_request_game(StreamClient *sc, bool forceLogout);
void gk_client_test_connection(StreamClient *sc);
bool gk_client_start_senkusha(StreamClient *sc, const SenkushaConfig &cfg);
bool gk_client_stop_senkusha(StreamClient *sc);
bool gk_client_run_senkusha_rtt(StreamClient *sc, ClientEventListener *listener, int *outRtt);
bool gk_client_run_senkusha_bw(StreamClient *sc, ClientEventListener *listener, int *outBw, float *outLoss, int *outMtu);
void gk_client_cancel_fsm(StreamClient *sc);
bool gk_client_run(StreamClient *sc);
void gk_client_stop(StreamClient *sc, const std::string &reason);
void gk_client_set_fps_high(StreamClient *sc, bool highFps);
void gk_client_send_log_overlay(StreamClient *sc, bool enable, int level, uint8_t location);
void gk_client_toggle_log_overlay(StreamClient *sc);
void gk_client_send_bitrate_debug(StreamClient *sc, bool enable, float bitrate);
void gk_client_send_xmb(StreamClient *sc, int cmd);
void gk_client_send_playback_mode(StreamClient *sc, int mode);
void gk_client_set_fsm_active(StreamClient *sc, bool active);
bool gk_client_add_feedback(StreamClient *sc, const InputEvent *ev);
bool gk_client_set_controller(StreamClient *sc, unsigned int id, bool connected, void *userData);
bool gk_client_send_packet_loss(StreamClient *sc, uint32_t startFrame, uint32_t endFrame, uint32_t count);
bool gk_client_send_metrics(StreamClient *sc, const ClientMetricEntry *entries);
EventMgr *gk_client_get_event_mgr(StreamClient *sc);
bool gk_client_send_video_capture(StreamClient *sc, int param, bool enable);
bool gk_client_send_audio_capture(StreamClient *sc, bool enable);
void gk_client_pause_stream(StreamClient *sc);
void gk_client_resume_stream(StreamClient *sc);
void gk_client_notify_resumed(StreamClient *sc);
void gk_client_start_perf_monitor(StreamClient *sc, SystemInfoInterface *sysInfo);
void gk_client_send_corrupt_frame(StreamClient *sc, uint32_t startFrame, uint32_t endFrame);

#endif
