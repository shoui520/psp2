#include "gaikai-player.h"
#include "EventMgr.h"
#include "FileUtil.h"
#include "GaikaiTimeSync.h"
#include "PlayerImpl.h"
#include "SenkushaClient.h"
#include "heap.h"
#include <cJSON.h>
#include <iostream>
#include <math.h>
#include <stdio.h>
#include <string>
#include <string.h>

static unsigned char enabledFlags;

/* The four entry points share an empty implementation in the Vita player. */
static void PlayerHook(PlayerImpl *)
{
}

static void EnableFlag(unsigned char bit)
{
	enabledFlags |= 1U << bit;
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

PlayerListener *gaikai_player_1E069760(const GaikaiPlayer *player)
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
GaikaiPlayer *gaikai_player_7457FA29(GaikaiPlayer *player, bool enableAudio)
{
	player->listener = 0;
	player->adapter = 0;
	GaikaiTimeSync::getInstance();
	player->impl = new PlayerImpl("GaikaiPlayer", "0.0.0.0", false, true, enableAudio);
	return player;
}

GaikaiPlayer *gaikai_player_54EF48A1(GaikaiPlayer *player, bool enableAudio)
{
	return gaikai_player_7457FA29(player, enableAudio);
}

GaikaiPlayer *gaikai_player_0DF5624D(GaikaiPlayer *player)
{
	if (player->impl) {
		delete player->impl;
		player->impl = 0;
	}
	player->listener = 0;
	if (player->adapter) {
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

bool gaikai_player_4B8254A5(GaikaiPlayer *player, PlayerListener *listener)
{
	player->listener = listener;
	if (player->impl)
		player->impl->setListener(listener);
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
	return player->impl ? player->impl->setOption(key, value) : false;
}

bool gaikai_player_3988EBFE(GaikaiPlayer *player, const char *key, int value)
{
	if (!player->impl)
		return false;
	char buf[32];
	snprintf(buf, sizeof(buf), "%d", value);
	return player->impl->setOption(key, buf);
}

bool gaikai_player_AAA8C0C6(GaikaiPlayer *player, const char *key, bool value)
{
	if (!player->impl)
		return false;
	return player->impl->setOption(key, value ? "true" : "false");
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
	(void)enable;
	return player->adapter != 0;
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

bool gaikai_player_64955516(RemotePlayPlayer *player, PlayerListener *listener)
{
	player->listener = listener;
	if (player->impl)
		player->impl->setListener(listener);
	return true;
}

bool gaikai_player_5B953896(RemotePlayPlayer *player, const char *hostIp, int port)
{
	if (!player->impl) {
		player->impl = new PlayerImpl("GaikaiPlayer", "0.0.0.0", false, false, false);
		player->impl->setListener(player->listener);
	}
	if (!player->launchSlot)
		return false;

	cJSON *slot = cJSON_GetObjectItem(player->launchSlot, "launchSlot");
	if (slot) {
		if (hostIp)
			cJSON_ReplaceItemInObject(slot, "publicIp", cJSON_CreateString(hostIp));
		cJSON_ReplaceItemInObject(slot, "port", cJSON_CreateNumber(port));
	}

	char *cfgStr = cJSON_PrintUnformatted(player->launchSlot);
	bool ok = false;
	if (cfgStr) {
		if (player->impl->parseConfigString(cfgStr))
			ok = player->impl->start();
		gk_free(cfgStr);
	}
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
	memset(&cfg, 0, sizeof(cfg));
	if (hostIp)
		cfg.host = hostIp;
	cfg.localPort = static_cast<uint16_t>(port);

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
