#ifndef GAIKAI_PLAYER_H
#define GAIKAI_PLAYER_H

struct PlayerImpl;
struct PlayerListener;
struct GaikaiPlayerListener;
struct RemotePlayListener;
struct PlayerListenerAdapter;
struct RemotePlayListenerAdapter;
struct cJSON;
struct BindPorts {
	BindPorts() : streamBindPort(0), senkushaBindPort(0) {}

	unsigned short streamBindPort;
	unsigned short senkushaBindPort;
};

struct RemotePlayInitParam {
	unsigned int heapSize;
	unsigned int affinityMask;
	unsigned short bindPort;
	BindPorts ports;
	unsigned char flags;
	bool nongameApp;
	unsigned char reserved;
	bool useHeapSize;
	bool useAffinityMask;
};

void SetBindPort(unsigned short port);
extern const char *gk_name_prefix;


class GaikaiPlayer {
public:
	virtual ~GaikaiPlayer();

	PlayerImpl *impl;
	GaikaiPlayerListener *listener;
	PlayerListenerAdapter *adapter;
};

class RemotePlayPlayer {
public:
	typedef void (*LaunchCallback)(void *buffer, unsigned int size, int flags);

	virtual ~RemotePlayPlayer();

	PlayerImpl *impl;
	char *configuration;
	cJSON *launchSlot;
	RemotePlayListener *listener;
	RemotePlayListenerAdapter *adapter;
	LaunchCallback launchCallback;
};

#endif
