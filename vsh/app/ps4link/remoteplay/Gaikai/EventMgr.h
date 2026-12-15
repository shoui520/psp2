#ifndef GAIKAI_EVENT_MGR_H
#define GAIKAI_EVENT_MGR_H

#include "CriticalSection.h"
#include "GaikaiLog.h"
#include "GaikaiQueue.h"
#include "GaikaiTimer.h"
#include "Thread.h"
#include "cJSON.h"

#include <deque>
#include <string>

struct EventDesc {
	const char *name;
	const char *severity;
	bool flag;
};

struct EventItem {
	unsigned int eventCode;
	cJSON *data;
	double timestamp;
	std::string sessionId;
};

class EventMgrInterface {
public:
	virtual ~EventMgrInterface();
	virtual bool start() = 0;
	virtual bool sendEvent(unsigned int eventCode, cJSON *data, const std::string &sessionId) = 0;
};

class EventMgr : public GaikaiRunnable, public EventMgrInterface {
public:
	EventMgr(
		unsigned int tableCount,
		const unsigned int *tableStarts,
		const unsigned int *tableLengths,
		const EventDesc *const *tables,
		const std::string &appName,
		const std::string &componentVersion);
	virtual ~EventMgr();

	bool setEndpoints(const std::string &endpointsJson, bool useTimeSync);
	virtual bool start();
	void setFastTimeout();
	void setSessionId(const std::string &sessionId);
	void setSessionKey(const std::string &sessionKey);

	static std::string formatEventCode(unsigned int eventCode);
	const char *getEventName(unsigned int eventCode);
	virtual bool sendEvent(unsigned int eventCode, cJSON *data, const std::string &sessionId);
	bool sendEventString(unsigned int eventCode, const std::string &dataStr);
	std::string getEventCodeString(unsigned int eventCode);
	const char *getEventSeverity(unsigned int eventCode);
	bool getEventFlag(unsigned int eventCode);
	std::string getEventJson(unsigned int eventCode);
	cJSON *buildEventData(cJSON *root, EventItem item, const std::string &sessionId, const std::string &sessionKey);

	virtual void run();

private:
	unsigned int m_tableCount;
	const unsigned int *m_tableStarts;
	const unsigned int *m_tableLengths;
	const EventDesc *const *m_tables;
	GaikaiLog *m_log;
	CriticalSection m_sessionLock;
	CriticalSection m_lock;
	GaikaiThread m_thread;
	GaikaiQueue<EventItem> m_eventQueue;
	bool m_running;
	bool m_hasEndpoints;
	std::string m_sessionKey;
	std::string m_sessionId;
	GaikaiStopwatch m_stopTimer;
	GaikaiStopwatch m_baseTimer;
	GaikaiStopwatch m_retryTimer;
	std::string m_appName;
	std::string m_componentVersion;
	double m_sessionStartTime;
	double m_reservedTime;
	bool m_fastTimeout;
	std::deque<std::string> m_endpoints;
	bool m_useTimeSync;
};

#endif
