#ifndef GAIKAI_CLIENT_CLIENT_EVENT_MGR_H
#define GAIKAI_CLIENT_CLIENT_EVENT_MGR_H

#include "EventMgr.h"

#include <string>

class ClientEventMgr : public EventMgr {
public:
	ClientEventMgr();
	ClientEventMgr(const std::string &appName, const std::string &componentVersion);
};

#endif
