#include "gaikai-player.h"
#include "FileUtil.h"
#include "heap.h"
#include <cJSON.h>
#include <iostream>
#include <math.h>
#include <string>
#include <string.h>

class Quantizer {
public:
	Quantizer(float minimum, float maximum, unsigned char bits)
		: m_minimum(minimum), m_maximum(maximum),
		  m_scale(((1 << bits) - 1) / (maximum - minimum)) {}

private:
	float m_minimum;
	float m_maximum;
	float m_scale;
};

static Quantizer quantizer(-1.0f / sqrtf(2.0f), 1.0f / sqrtf(2.0f), 9);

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

}
