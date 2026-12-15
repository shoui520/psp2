#ifndef GAIKAI_PLAYER_H
#define GAIKAI_PLAYER_H

struct PlayerImpl;
struct PlayerListener;
struct PlayerListenerAdapter;
struct cJSON;

class GaikaiPlayer {
public:
	virtual ~GaikaiPlayer();

	PlayerImpl *impl;
	PlayerListener *listener;
	PlayerListenerAdapter *adapter;
};

class RemotePlayPlayer {
public:
	typedef void (*LaunchCallback)(void *buffer, unsigned int size, int flags);

	virtual ~RemotePlayPlayer();

	PlayerImpl *impl;
	char *configuration;
	cJSON *launchSlot;
	PlayerListener *listener;
	PlayerListenerAdapter *adapter;
	LaunchCallback launchCallback;
};

#endif
