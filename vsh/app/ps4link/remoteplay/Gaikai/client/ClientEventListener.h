#ifndef GAIKAI_CLIENT_EVENT_LISTENER_H
#define GAIKAI_CLIENT_EVENT_LISTENER_H

#include <string>

class ClientEventListener {
public:
	virtual ~ClientEventListener() {}
	virtual void onConnectionClosed() {}
	virtual void onStreamInfo() {}
	virtual void onConnectionQuality() {}
	virtual void onPlayTimeLeft() {}
	virtual void onServerMessage() {}
	virtual void decryptMedia() {}
	virtual void onError(unsigned int eventCode, std::string payload) = 0;
	virtual void onEvent(unsigned int eventCode, std::string payload) = 0;
};

#endif
