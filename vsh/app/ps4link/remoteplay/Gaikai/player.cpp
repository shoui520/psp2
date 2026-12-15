#include "gaikai-player.h"

extern "C" {

bool gaikai_player_2520A7EF;
bool gaikai_player_733A06B7;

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

}
