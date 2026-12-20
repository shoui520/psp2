#include "gaikai-player.h"
#include "Base64.h"
#include "ClientConfig.h"
#include "EventMgr.h"
#include "FileUtil.h"
#include "GaikaiTimeSync.h"
#include "PlayerImpl.h"
#include "SenkushaClient.h"
#include "heap.h"
#include <cJSON.h>
#include <openssl/rand.h>
#include <iostream>
#include <math.h>
#include <stdio.h>
#include <string>
#include <string.h>

unsigned char enabledFlags;

/* The four entry points share an empty implementation in the Vita player. */
static void PlayerHook(PlayerImpl *)
{
}

static void EnableFlag(unsigned char bit)
{
	enabledFlags |= 1U << bit;
}

struct GaikaiPlayerListener {
	virtual ~GaikaiPlayerListener() {}
	virtual void onStatus(int code, const char *name, const char *codeStr, const std::string &msg) = 0;
	virtual void onError(int code, const char *name, const char *codeStr, const std::string &msg) = 0;
	virtual void onVideoFrame(void *data, uint32_t size, int width, int height) = 0;
	virtual void onAudioFrame(const void *data, size_t size) = 0;
	virtual void onRumble(const void *rumble) = 0;
	virtual void onLed(const void *led) = 0;
	virtual void *allocVideoBuffers(size_t totalSize) = 0;
	virtual void freeVideoBuffers() = 0;
	virtual void onVideoFormat(int width, int height, int fps, int profile) = 0;
	virtual void onAudioFormat(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize) = 0;
};

struct RemotePlayListener {
	virtual ~RemotePlayListener() {}
	virtual void onStatus(int code, const char *msg) = 0;
	virtual void onError(int code, const char *msg) = 0;
	virtual void onVideoFrame(const VideoFrameOutput *frame) = 0;
	virtual void onAudioFrame(const void *data, size_t size) = 0;
	virtual void onRumble(const void *rumble) = 0;
	virtual void onLed(const void *led) = 0;
	virtual void *allocVideoBuffers(size_t totalSize) = 0;
	virtual void freeVideoBuffers() = 0;
};

extern "C" {
std::string gaikai_player_2AA01A02(GaikaiPlayer *player, unsigned int eventCode);
std::string gaikai_player_E78A95CC(GaikaiPlayer *player, unsigned int eventCode);
}

struct PlayerListenerAdapter : public PlayerListener {
	PlayerListenerAdapter(GaikaiPlayerListener *listener, GaikaiPlayer *player)
		: m_muted(false), m_listener(listener), m_player(player) {}
	virtual ~PlayerListenerAdapter() {}

	virtual void onVideoFrame(const VideoFrameOutput *frame)
	{
		if (m_listener)
			m_listener->onVideoFrame(frame->data, frame->size, frame->width, frame->height);
	}
	virtual void onAudioFrame(const void *data, size_t size)
	{
		if (m_listener)
			m_listener->onAudioFrame(data, size);
	}
	virtual void onRumble(const void *rumble)
	{
		if (!m_muted && m_listener)
			m_listener->onRumble(rumble);
	}
	virtual void onLed(const void *led)
	{
		if (m_listener)
			m_listener->onLed(led);
	}
	virtual void onError(int code, const std::string &msg)
	{
		std::string name = gaikai_player_2AA01A02(m_player, code);
		std::string codeStr = gaikai_player_E78A95CC(m_player, code);
		if (m_listener)
			m_listener->onError(code, name.c_str(), codeStr.c_str(), msg);
		if (msg.length() != 0 &&
			msg.find("privateIp") == std::string::npos &&
			msg.find("PrivateIp") == std::string::npos) {
			msg.find("AuthCode");
		}
	}
	virtual void onStatus(int code, const std::string &msg)
	{
		std::string name = gaikai_player_2AA01A02(m_player, code);
		std::string codeStr = gaikai_player_E78A95CC(m_player, code);
		if (m_listener)
			m_listener->onStatus(code, name.c_str(), codeStr.c_str(), msg);
		if (msg.length() != 0 &&
			msg.find("privateIp") == std::string::npos &&
			msg.find("PrivateIp") == std::string::npos) {
			msg.find("AuthCode");
		}
	}
	virtual void *allocVideoBuffers(size_t totalSize)
	{
		if (m_listener)
			return m_listener->allocVideoBuffers(totalSize);
		return 0;
	}
	virtual void freeVideoBuffers()
	{
		if (m_listener)
			m_listener->freeVideoBuffers();
	}
	virtual void onVideoFormat(int width, int height, int fps, int profile)
	{
		if (m_listener)
			m_listener->onVideoFormat(width, height, fps, profile);
	}
	virtual void onAudioFormat(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize)
	{
		if (m_listener)
			m_listener->onAudioFormat(sampleRate, bits, channels, isFloat, frameSize);
	}

	bool setMuted(bool muted)
	{
		m_muted = muted;
		return muted;
	}

	bool m_muted;
	GaikaiPlayerListener *m_listener;
	GaikaiPlayer *m_player;
};

struct RemotePlayListenerAdapter : public PlayerListener {
	explicit RemotePlayListenerAdapter(RemotePlayListener *listener)
		: m_listener(listener) {}
	virtual ~RemotePlayListenerAdapter() {}

	virtual void onVideoFrame(const VideoFrameOutput *frame)
	{
		if (m_listener)
			m_listener->onVideoFrame(frame);
	}
	virtual void onAudioFrame(const void *data, size_t size)
	{
		if (m_listener)
			m_listener->onAudioFrame(data, size);
	}
	virtual void onRumble(const void *rumble)
	{
		if (m_listener)
			m_listener->onRumble(rumble);
	}
	virtual void onLed(const void *led)
	{
		if (m_listener)
			m_listener->onLed(led);
	}
	virtual void onError(int code, const std::string &msg)
	{
		if (m_listener) {
			int err = 5;
			switch (code) {
			case 0x001607D2: err = 0; break;
			case 0x001607D8:
			case 0x001607DA:
			case 0x001607DB: err = 2; break;
			case 0x001607E0: err = 3; break;
			case 0x001607E1: err = 4; break;
			default: err = 5; break;
			}
			m_listener->onError(err, msg.c_str());
		}
	}
	virtual void onStatus(int code, const std::string &msg)
	{
		if (m_listener) {
			int st = 0;
			switch (code) {
			case 0x0016000F: st = 1; break;
			case 0x00160010: st = 2; break;
			case 0x00160011: st = 5; break;
			case 0x00160012: st = 6; break;
			case 0x00160013: st = 3; break;
			case 0x00160014: st = 4; break;
			case 0x00160018: st = 12; break;
			case 0x00160019: st = 9; break;
			case 0x0016001B: st = 7; break;
			case 0x0016001D: st = 8; break;
			case 0x00160021: st = 11; break;
			case 0x00160022: st = 10; break;
			case 0x00160023: st = 13; break;
			case 0x00160028: st = 14; break;
			case 0x00160029: st = 15; break;
			case 0x0016004E: st = 16; break;
			case 0x0016004F: st = 17; break;
			case 0x00160050: st = 18; break;
			default: return;
			}
			m_listener->onStatus(st, msg.c_str());
		}
	}
	virtual void *allocVideoBuffers(size_t totalSize)
	{
		if (m_listener)
			return m_listener->allocVideoBuffers(totalSize);
		return 0;
	}
	virtual void freeVideoBuffers()
	{
		if (m_listener)
			m_listener->freeVideoBuffers();
	}
	virtual void onVideoFormat(int width, int height, int fps, int profile)
	{
		(void)width; (void)height; (void)fps; (void)profile;
	}
	virtual void onAudioFormat(int sampleRate, int bits, int channels, bool isFloat, uint32_t frameSize)
	{
		(void)sampleRate; (void)bits; (void)channels; (void)isFloat; (void)frameSize;
	}

	RemotePlayListener *m_listener;
};

static PlayerImpl *CreatePlayerImpl(const std::string &appName, const std::string &localIp,
	bool usePlatformDecode, bool enableVideo, bool enableAudio)
{
	return new PlayerImpl(appName, localIp, usePlatformDecode, enableVideo, enableAudio);
}

static bool SetPlayerOption(PlayerImpl *impl, const char *key, const ConfigValueBase &value)
{
	return impl ? impl->setOption(key, value) : false;
}

static void SetBindPortInJson(cJSON *root, SenkushaConfig *cfg, unsigned short port, const char *key)
{
	if (port != 0) {
		if (cfg)
			cfg->localPort = port;
		cJSON *num = cJSON_CreateNumber(port);
		if (cJSON_GetObjectItem(root, key))
			cJSON_ReplaceItemInObject(root, key, num);
		else
			cJSON_AddItemToObject(root, key, num);
	}
}

extern "C" {

bool gaikai_player_2520A7EF;
bool gaikai_player_733A06B7;
bool gaikai_player_063C751F;
BindPorts gaikai_player_6FF5F99C;

unsigned int playerHeapSize = 12 * 1024 * 1024;
unsigned int threadAffinityMask = 0x70000;
bool nongameApp;

bool gaikai_player_3AA2CB50(const RemotePlayInitParam *param)
{
	if (!gaikai_player_733A06B7) {
		gaikai_player_063C751F = false;
		if (param) {
			playerHeapSize = param->useHeapSize ? param->heapSize : playerHeapSize;
			threadAffinityMask = param->useAffinityMask ? param->affinityMask : threadAffinityMask;
			nongameApp = param->nongameApp;
			SetBindPort(param->bindPort);
			gaikai_player_6FF5F99C = param->ports;
		}
		gaikai_player_733A06B7 = true;
	}
	return gaikai_player_733A06B7;
}

bool gaikai_player_971FB64B(unsigned char flags)
{
	RemotePlayInitParam param;
	memset(&param, 0, sizeof(param));
	param.flags = flags;
	return gaikai_player_3AA2CB50(&param);
}

void gaikai_player_051973D3(unsigned char bit)
{
	EnableFlag(bit);
}

bool gaikai_player_9F3DD0E3(unsigned char flags)
{
	if (!gaikai_player_2520A7EF)
		gaikai_player_2520A7EF = true;
	return gaikai_player_2520A7EF;
}

bool gaikai_player_64205845()
{
	if (gaikai_player_2520A7EF)
		gaikai_player_2520A7EF = false;
	return true;
}

bool gaikai_player_BB564106()
{
	if (gaikai_player_733A06B7)
		gaikai_player_733A06B7 = false;
	return true;
}

bool gaikai_player_260B82F5(RemotePlayPlayer *player, RemotePlayPlayer::LaunchCallback callback)
{
	player->launchCallback = callback;
	return true;
}

std::string gaikai_player_2676435F()
{
	return std::string("0.0.0.0");
}

bool gaikai_player_528E2ED8(RemotePlayPlayer *player, const char *configOrPath, bool isFile)
{
	bool ok = false;
	if (player->impl) {
		if (isFile) {
			void *buf = 0;
			FileUtil fileUtil;
			fileUtil.readFile(configOrPath, &buf);
			player->launchSlot = cJSON_Parse((const char *)buf);
			ok = player->launchSlot != 0;
			gk_free(buf);
		} else {
			player->launchSlot = cJSON_Parse(configOrPath);
			ok = player->launchSlot != 0;
		}
	}
	return ok;
}

GaikaiPlayerListener *gaikai_player_1E069760(const GaikaiPlayer *player)
{
	return player->listener;
}

GaikaiPlayer *gaikai_player_64B37B93(GaikaiPlayer *player, const GaikaiPlayer *source)
{
	player->impl = source->impl;
	player->listener = source->listener;
	player->adapter = source->adapter;
	return player;
}

GaikaiPlayer *gaikai_player_2C9B69BF(GaikaiPlayer *player, const GaikaiPlayer *source)
{
	gaikai_player_64B37B93(player, source);
	return player;
}

void gaikai_player_E5371B7D(GaikaiPlayer *player)
{
	if (player->impl)
		PlayerHook(player->impl);
}

void gaikai_player_712165AE(GaikaiPlayer *player)
{
	if (player->impl)
		PlayerHook(player->impl);
}

void gaikai_player_87436097(GaikaiPlayer *player)
{
	if (player->impl)
		PlayerHook(player->impl);
}

void gaikai_player_3D8BA574(GaikaiPlayer *player)
{
	if (player->impl)
		PlayerHook(player->impl);
}

bool gaikai_player_D72AB525(RemotePlayPlayer *player, const char *configuration)
{
	if (player->configuration)
		gk_free(player->configuration);
	size_t size = strlen(configuration) + 1;
	player->configuration = static_cast<char *>(gk_malloc(size));
	if (!player->configuration)
		return false;
	memcpy(player->configuration, configuration, size);
	return true;
}

/* Exported class vtables and state variable */
void *gaikai_player_4BF692A3[4];
void *gaikai_player_C1EBE1C8[4];
void *gaikai_player_DBE0A4B4[4];
unsigned int gaikai_player_E52FA813;

/* GaikaiPlayer lifecycle */
GaikaiPlayer *gaikai_player_7457FA29(GaikaiPlayer *player, unsigned char flags)
{
	player->listener = 0;
	player->adapter = 0;
	GaikaiTimeSync::getInstance();
	player->impl = CreatePlayerImpl("GaikaiPlayer", gaikai_player_2676435F(),
		false, (flags & 2) != 0, (flags & 1) != 0);
	return player;
}

GaikaiPlayer *gaikai_player_54EF48A1(GaikaiPlayer *player, unsigned char flags)
{
	return gaikai_player_7457FA29(player, flags);
}

GaikaiPlayer *gaikai_player_0DF5624D(GaikaiPlayer *player)
{
	if (player->impl) {
		delete player->impl;
		player->impl = 0;
	}
	player->listener = 0;
	if (player->adapter) {
		delete player->adapter;
		player->adapter = 0;
	}
	GaikaiTimeSync::destroyInstance();
	return player;
}

void gaikai_player_B77814F1(GaikaiPlayer *player)
{
	gaikai_player_0DF5624D(player);
	operator delete(player);
}

GaikaiPlayer *gaikai_player_78B13765(GaikaiPlayer *player)
{
	return gaikai_player_0DF5624D(player);
}

bool gaikai_player_4B8254A5(GaikaiPlayer *player, GaikaiPlayerListener *listener)
{
	player->listener = listener;
	if (player->adapter) {
		if (player->impl)
			player->impl->setListener(0);
		delete player->adapter;
		player->adapter = 0;
	}
	if (player->listener) {
		player->adapter = new PlayerListenerAdapter(player->listener, player);
		if (player->impl)
			player->impl->setListener(player->adapter);
	}
	return true;
}

bool gaikai_player_3180646F(GaikaiPlayer *player,
	PlayerImpl::AesEncryptFn aes, PlayerImpl::HmacSha256Fn hmac,
	PlayerImpl::EcdhGenFn ecdhGen, PlayerImpl::EcdhSecretFn ecdhSecret)
{
	return player->impl ? player->impl->setCryptoCallbacks(aes, hmac, ecdhGen, ecdhSecret) : false;
}

bool gaikai_player_DC859184(GaikaiPlayer *player, const char *config, bool isFile)
{
	if (!player->impl)
		return false;
	return isFile ? player->impl->parseConfigFile(config) : player->impl->parseConfigString(config);
}

bool gaikai_player_AF6B92DE(GaikaiPlayer *player, const char *key, const char *value)
{
	StringOption opt(std::string(value), "", 0);
	return SetPlayerOption(player->impl, key, opt);
}

bool gaikai_player_3988EBFE(GaikaiPlayer *player, const char *key, int value)
{
	IntOption opt(value, "", 0);
	return SetPlayerOption(player->impl, key, opt);
}

bool gaikai_player_AAA8C0C6(GaikaiPlayer *player, const char *key, bool value)
{
	BoolOption opt(value, "", 0);
	return SetPlayerOption(player->impl, key, opt);
}

bool gaikai_player_D38A6B13(GaikaiPlayer *player)
{
	if (!player->impl)
		return false;
	player->impl->testConnection();
	return true;
}

bool gaikai_player_8F45EE23(GaikaiPlayer *player)
{
	if (!player->impl)
		return false;
	player->impl->requestClientId();
	return true;
}

bool gaikai_player_485842EA(GaikaiPlayer *player, const std::string &cloudAuth, const std::string &ps3Auth)
{
	if (!player->impl)
		return false;
	player->impl->setAuthCodes(cloudAuth, ps3Auth);
	return true;
}

bool gaikai_player_3916D2D4(GaikaiPlayer *player, bool forceLogout)
{
	if (!player->impl)
		return false;
	player->impl->requestGame(forceLogout);
	return true;
}

bool gaikai_player_1570D3E6(GaikaiPlayer *player)
{
	if (!player->impl)
		return false;
	player->impl->stop();
	return true;
}

bool gaikai_player_80B81FE8(GaikaiPlayer *player)
{
	if (!player->impl)
		return false;
	player->impl->notifyResumed();
	return true;
}

void gaikai_player_CEB04111(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->resetSession("GaikaiPlayer", gaikai_player_2676435F());
}

std::string gaikai_player_2AA01A02(GaikaiPlayer *player, unsigned int eventCode)
{
	if (!player->impl)
		return "";
	EventMgr *mgr = player->impl->getEventMgr();
	if (!mgr)
		return "";
	const char *name = mgr->getEventName(eventCode);
	return name ? std::string(name) : "";
}

std::string gaikai_player_E78A95CC(GaikaiPlayer *player, unsigned int eventCode)
{
	if (!player->impl)
		return "";
	EventMgr *mgr = player->impl->getEventMgr();
	return mgr ? mgr->getEventCodeString(eventCode) : "";
}

bool gaikai_player_64CADF4A(GaikaiPlayer *player)
{
	if (!player->impl)
		return false;
	player->impl->cancelFsm();
	return player->impl->start();
}

bool gaikai_player_65D2327C(GaikaiPlayer *player)
{
	if (!player->impl)
		return false;
	player->impl->stop();
	return true;
}

bool gaikai_player_C1BC37B5(GaikaiPlayer *player, const InputEvent *ev)
{
	return player->impl ? player->impl->addFeedback(ev) : false;
}

bool gaikai_player_539B3C46(GaikaiPlayer *player, unsigned int id, bool connected, void *userData)
{
	return player->impl ? player->impl->setControllerConnected(id, connected, userData) : false;
}

bool gaikai_player_FCDE7B02(GaikaiPlayer *player, int timeoutMs)
{
	return player->impl ? player->impl->waitSessionDone(timeoutMs) : false;
}

bool gaikai_player_65C035D3(GaikaiPlayer *player, bool enable)
{
	if (player->adapter)
		return player->adapter->setMuted(enable);
	return false;
}

bool gaikai_player_82A541CC(GaikaiPlayer *player, const ClientMetricEntry *entries)
{
	return player->impl ? player->impl->sendMetrics(entries) : false;
}

void gaikai_player_83167053(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->sendLogOverlay();
}

void gaikai_player_664343A1(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->sendBitrateDebug();
}

void gaikai_player_BFBB9532(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->sendXmbCommand();
}

void gaikai_player_B11BB600(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->pauseStream();
}

void gaikai_player_723D76DE(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->resumeStream();
}

void gaikai_player_213D0AD4(GaikaiPlayer *player, bool active)
{
	if (player->impl)
		player->impl->setFsmActive(active);
}

bool gaikai_player_DACC8D1F(GaikaiPlayer *player, bool isServer, bool nonBlocking, int timeoutMs)
{
	return player->impl ? player->impl->openIpc(isServer, nonBlocking, timeoutMs) : false;
}

std::string gaikai_player_1FB3D729(GaikaiPlayer *player)
{
	return player->impl ? player->impl->readIpc() : std::string("{\"type\":\"none\"}");
}

bool gaikai_player_2802D60F(GaikaiPlayer *player, const std::string &msg)
{
	return player->impl ? player->impl->writeIpc(msg) : false;
}

bool gaikai_player_634A12E8(GaikaiPlayer *player)
{
	return player->impl ? player->impl->closeIpc() : false;
}

void gaikai_player_5FA57B46(GaikaiPlayer *player, SystemInfoInterface *sysInfo)
{
	if (player->impl)
		player->impl->startPerfMonitor(sysInfo);
}

/* GaikaiPlayerExt subclass */
GaikaiPlayer *gaikai_player_6481734C(GaikaiPlayer *player)
{
	return gaikai_player_54EF48A1(player, false);
}

GaikaiPlayer *gaikai_player_79E3A1B1(GaikaiPlayer *player)
{
	return gaikai_player_6481734C(player);
}

void gaikai_player_2B4F7970(GaikaiPlayer *player)
{
	gaikai_player_78B13765(player);
}

void gaikai_player_10CBED03(GaikaiPlayer *player)
{
	gaikai_player_2B4F7970(player);
	operator delete(player);
}

GaikaiPlayer *gaikai_player_77C904FD(GaikaiPlayer *player)
{
	return player;
}

void gaikai_player_557130B5(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->pauseStream();
}

void gaikai_player_16E64D6F(GaikaiPlayer *player)
{
	if (player->impl)
		player->impl->resumeStream();
}

/* RemotePlayPlayer lifecycle & methods */
RemotePlayPlayer *gaikai_player_FA974EFA(RemotePlayPlayer *player)
{
	player->configuration = 0;
	player->launchSlot = 0;
	player->listener = 0;
	player->adapter = 0;
	player->launchCallback = 0;
	GaikaiTimeSync::getInstance();
	player->impl = new PlayerImpl("GaikaiPlayer", "0.0.0.0", false, false, false);
	return player;
}

RemotePlayPlayer *gaikai_player_3CDDE5F0(RemotePlayPlayer *player)
{
	return gaikai_player_FA974EFA(player);
}

RemotePlayPlayer *gaikai_player_8EC50650(RemotePlayPlayer *player)
{
	if (player->configuration) {
		gk_free(player->configuration);
		player->configuration = 0;
	}
	if (player->impl) {
		delete player->impl;
		player->impl = 0;
	}
	if (player->adapter) {
		delete player->adapter;
		player->adapter = 0;
	}
	if (player->launchSlot) {
		cJSON_Delete(player->launchSlot);
		player->launchSlot = 0;
	}
	GaikaiTimeSync::destroyInstance();
	return player;
}

void gaikai_player_B6609C09(RemotePlayPlayer *player)
{
	gaikai_player_8EC50650(player);
	operator delete(player);
}

RemotePlayPlayer *gaikai_player_300630E0(RemotePlayPlayer *player)
{
	return gaikai_player_8EC50650(player);
}

bool gaikai_player_64955516(RemotePlayPlayer *player, RemotePlayListener *listener)
{
	player->listener = listener;
	if (player->adapter) {
		if (player->impl)
			player->impl->setListener(0);
		delete player->adapter;
		player->adapter = 0;
	}
	player->adapter = new RemotePlayListenerAdapter(player->listener);
	if (player->impl)
		player->impl->setListener(player->adapter);
	return true;
}

static void SetStreamBindPortInJson(RemotePlayPlayer *player, SenkushaConfig *cfg)
{
	SetBindPortInJson(player->launchSlot, cfg, gaikai_player_6FF5F99C.streamBindPort, "streamBindPort");
}

static void SetSenkushaBindPortInJson(RemotePlayPlayer *player, SenkushaConfig *cfg)
{
	SetBindPortInJson(player->launchSlot, cfg, gaikai_player_6FF5F99C.senkushaBindPort, "senkushaBindPort");
}

bool gaikai_player_5B953896(RemotePlayPlayer *player, const char *hostIp, int port)
{
	if (!player->impl) {
		player->impl = new PlayerImpl("GaikaiPlayer", "0.0.0.0", false, false, false);
		player->impl->setListener(player->adapter);
	}
	if (!player->launchSlot)
		return false;

	cJSON *slot = cJSON_GetObjectItem(player->launchSlot, "launchSlot");
	if (!slot)
		return false;

	cJSON_ReplaceItemInObject(slot, "publicIp", cJSON_CreateString(hostIp));
	cJSON_ReplaceItemInObject(slot, "port", cJSON_CreateNumber(static_cast<uint16_t>(port)));
	SetStreamBindPortInJson(player, 0);

	unsigned char randKey[16];
	memset(randKey, 0, sizeof(randKey));
	RAND_bytes(randKey, sizeof(randKey));
	std::string keyB64 = base64_encode(randKey, sizeof(randKey));

	cJSON *launchSpec = cJSON_GetObjectItem(player->launchSlot, "launchSpecification");
	cJSON *rootHandshakeKey = cJSON_CreateString(keyB64.c_str());
	cJSON *specHandshakeKey = cJSON_CreateString(keyB64.c_str());
	if (cJSON_GetObjectItem(player->launchSlot, "handshakeKey"))
		cJSON_ReplaceItemInObject(player->launchSlot, "handshakeKey", rootHandshakeKey);
	else
		cJSON_AddItemToObject(player->launchSlot, "handshakeKey", rootHandshakeKey);
	if (cJSON_GetObjectItem(launchSpec, "handshakeKey"))
		cJSON_ReplaceItemInObject(launchSpec, "handshakeKey", specHandshakeKey);
	else
		cJSON_AddItemToObject(launchSpec, "handshakeKey", specHandshakeKey);

	bool useEncryption = true;
	cJSON *disableEnc = cJSON_GetObjectItem(player->launchSlot, "disableRPEncryption");
	if (disableEnc)
		useEncryption = (disableEnc->valueint != 1);
	if (!useEncryption) {
		cJSON_ReplaceItemInObject(player->launchSlot, "handshakeKey", cJSON_CreateString(""));
		cJSON_ReplaceItemInObject(launchSpec, "handshakeKey", cJSON_CreateString(""));
	}

	char *specStr = cJSON_PrintUnformatted(launchSpec);
	size_t rawLen = strlen(specStr) + 1;
	unsigned int paddedLen = static_cast<unsigned int>((rawLen + 15) & ~15U);
	unsigned char *encBuf = new unsigned char[paddedLen];
	memset(encBuf, 0, paddedLen);
	unsigned char *plainBuf = new unsigned char[paddedLen];
	memset(plainBuf, 0, paddedLen);
	memcpy(plainBuf, specStr, rawLen);

	if (!player->launchCallback)
		return false;

	player->launchCallback(encBuf, paddedLen, 0);
	for (size_t i = 0; i < rawLen; ++i)
		encBuf[i] ^= plainBuf[i];

	std::string encB64 = base64_encode(encBuf, paddedLen);
	cJSON_ReplaceItemInObject(player->launchSlot, "launchSpecification", cJSON_CreateString(encB64.c_str()));
	delete[] plainBuf;
	delete[] encBuf;
	gk_free(specStr);

	char *cfgStr = cJSON_PrintUnformatted(player->launchSlot);
	bool ok = false;
	if (player->impl->parseConfigString(cfgStr))
		ok = player->impl->start();
	gk_free(cfgStr);
	return ok;
}

bool gaikai_player_0E746D31(RemotePlayPlayer *player)
{
	if (player->impl) {
		player->impl->setListener(0);
		player->impl->stop();
		player->impl->waitSessionDone(0);
		delete player->impl;
		player->impl = 0;
	}
	return true;
}

bool gaikai_player_56D01833(RemotePlayPlayer *player, const InputEvent *ev)
{
	if (!player->impl || gaikai_player_063C751F)
		return false;
	return player->impl->addFeedback(ev);
}

bool gaikai_player_F00C13A2(RemotePlayPlayer *player, unsigned int id, bool connected, void *userData)
{
	return player->impl ? player->impl->setControllerConnected(id, connected, userData) : false;
}

bool gaikai_player_D94682EF(RemotePlayPlayer *player, const char *hostIp, int port)
{
	if (!player->impl)
		return false;
	SenkushaConfig cfg;
	if (hostIp)
		cfg.host = hostIp;
	cfg.localPort = static_cast<uint16_t>(port);
	SetSenkushaBindPortInJson(player, &cfg);

	int rtt = 0;
	int bw = 0;
	float loss = 0.0f;
	int mtu = 0;
	bool ok = false;
	if (player->impl->startSenkusha(cfg)) {
		if (player->impl->runSenkushaRtt(&rtt) &&
			player->impl->runSenkushaBandwidth(&bw, &loss, &mtu)) {
			ok = true;
			if (player->launchSlot) {
				cJSON *spec = cJSON_GetObjectItem(player->launchSlot, "launchSpecification");
				cJSON *net = spec ? cJSON_GetObjectItem(spec, "network") : 0;
				if (net) {
					cJSON_ReplaceItemInObject(net, "rtt", cJSON_CreateNumber(rtt));
					cJSON_ReplaceItemInObject(net, "bwKbpsSent", cJSON_CreateNumber(bw));
					cJSON_ReplaceItemInObject(net, "bwLoss", cJSON_CreateNumber(loss));
					cJSON_ReplaceItemInObject(net, "mtu", cJSON_CreateNumber(mtu));
				}
			}
		}
		player->impl->stopSenkusha();
	}
	return ok;
}

void gaikai_player_87B6ACBA(RemotePlayPlayer *player)
{
	if (player->impl)
		player->impl->sendLogOverlay();
}

void gaikai_player_FF4FAC73(RemotePlayPlayer *player)
{
	if (player->impl)
		player->impl->sendBitrateDebug();
}

void gaikai_player_4AC89031(RemotePlayPlayer *player)
{
	if (player->impl)
		player->impl->sendXmbCommand();
}

bool gaikai_player_91E5230C(RemotePlayPlayer *player, const std::string &prefix, int param, int flags, bool enable)
{
	if (!player->impl)
		return false;
	player->impl->startVideoRecording(prefix, param, flags, enable);
	player->impl->startAudioRecording(prefix, flags, enable);
	return true;
}

bool gaikai_player_1112B9C8(RemotePlayPlayer *player)
{
	if (!player->impl)
		return false;
	player->impl->stopAudioRecording();
	player->impl->stopVideoRecording();
	return true;
}

bool gaikai_player_078F7CD2(GaikaiPlayer *player)
{
	return player->impl ? player->impl->isRunning() : false;
}

bool gaikai_player_906DD9CF(GaikaiPlayer *player)
{
	return player->impl ? player->impl->isRunning() : false;
}

bool gaikai_player_9CE9CD1E(GaikaiPlayer *player)
{
	return player->impl ? player->impl->isRunning() : false;
}

bool gaikai_player_A6CA8F42(GaikaiPlayer *player)
{
	return player->impl ? player->impl->isRunning() : false;
}

bool gaikai_player_A6CCC7DC(GaikaiPlayer *player)
{
	return player->impl ? player->impl->isRunning() : false;
}

bool gaikai_player_8E179DF5(GaikaiPlayer *player)
{
	return player->impl ? player->impl->isRunning() : false;
}

bool gaikai_player_EAB021CC(GaikaiPlayer *player)
{
	return player->impl ? player->impl->isRunning() : false;
}

}
