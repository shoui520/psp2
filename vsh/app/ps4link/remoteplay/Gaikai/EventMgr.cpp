#include "EventMgr.h"

#include "GaikaiHttp.h"
#include "GaikaiTimeSync.h"
#include "JsonUtil.h"

#include <kernel.h>
#include <string.h>
#include <iomanip>
#include <map>
#include <sstream>

EventMgrInterface::~EventMgrInterface()
{
}

EventMgr::EventMgr(
	unsigned int tableCount,
	const unsigned int *tableStarts,
	const unsigned int *tableLengths,
	const EventDesc *const *tables,
	const std::string &appName,
	const std::string &componentVersion)
	: m_tableCount(tableCount),
	  m_tableStarts(tableStarts),
	  m_tableLengths(tableLengths),
	  m_tables(tables),
	  m_log(GaikaiLog::getLogger(15)),
	  m_sessionLock(),
	  m_lock(),
	  m_thread("EventMgr", 0, 0, 0x8000),
	  m_eventQueue(0),
	  m_running(false),
	  m_hasEndpoints(false),
	  m_sessionKey(""),
	  m_sessionId(""),
	  m_stopTimer(GaikaiTimer::UNIT_MILLISECONDS),
	  m_baseTimer(GaikaiTimer::UNIT_SECONDS),
	  m_retryTimer(GaikaiTimer::UNIT_MILLISECONDS),
	  m_appName(appName),
	  m_componentVersion(componentVersion),
	  m_sessionStartTime(0.0),
	  m_reservedTime(0.0),
	  m_fastTimeout(false),
	  m_endpoints(),
	  m_useTimeSync(false)
{
}

EventMgr::~EventMgr()
{
	if (m_running) {
		m_running = false;
		m_eventQueue.close();
		m_thread.join();
	}
	while (!m_eventQueue.empty()) {
		EventItem item;
		if (m_eventQueue.pop(&item, 0)) {
			if (item.data != NULL) {
				cJSON_Delete(item.data);
			}
		}
	}
}

bool EventMgr::setEndpoints(const std::string &endpointsJson, bool useTimeSync)
{
	AutoLock lock(&m_lock);
	m_useTimeSync = useTimeSync;
	if (!m_running && !endpointsJson.empty()) {
		m_log->info("EventMgr endpoints set to: %s", endpointsJson.c_str());
		cJSON *root = cJSON_Parse(endpointsJson.c_str());
		ScopedJson scoped(root);
		if (root != NULL) {
			cJSON *endpoints = cJSON_GetObjectItem(root, "endpoints");
			if (endpoints != NULL && endpoints->type == cJSON_Array) {
				for (int i = 0; i < cJSON_GetArraySize(endpoints); ++i) {
					cJSON *entry = cJSON_GetArrayItem(endpoints, i);
					if (entry != NULL && entry->type == cJSON_String) {
						m_endpoints.push_back(std::string(entry->valuestring));
					}
				}
			}
		} else {
			m_endpoints.push_back(endpointsJson);
		}
		if (!m_endpoints.empty()) {
			m_hasEndpoints = true;
			m_baseTimer.m_timer.reset();
			return true;
		}
	}
	return false;
}

bool EventMgr::start()
{
	AutoLock lock(&m_lock);
	if (!m_running && !m_endpoints.empty()) {
		m_running = true;
		m_thread.start(this);
	}
	return m_running;
}

void EventMgr::setFastTimeout()
{
	m_fastTimeout = true;
}

void EventMgr::setSessionId(const std::string &sessionId)
{
	AutoLock lock(&m_sessionLock);
	m_sessionId = sessionId;
	m_sessionStartTime = m_baseTimer.elapsed();
}

void EventMgr::setSessionKey(const std::string &sessionKey)
{
	AutoLock lock(&m_sessionLock);
	m_sessionKey = sessionKey;
}

std::string EventMgr::formatEventCode(unsigned int eventCode)
{
	std::ostringstream oss;
	oss << std::setfill('0') << std::setw(3) << (eventCode >> 16) << "." << std::setw(4) << (eventCode & 0xFFFF);
	return oss.str();
}

const char *EventMgr::getEventName(unsigned int eventCode)
{
	for (unsigned int i = 0; i < m_tableCount; ++i) {
		if (m_tables[i] != NULL) {
			unsigned int start = m_tableStarts[i];
			if (eventCode >= start && eventCode < start + m_tableLengths[i]) {
				return m_tables[i][eventCode - start].name;
			}
		}
	}
	return NULL;
}

bool EventMgr::sendEvent(unsigned int eventCode, cJSON *data, const std::string &sessionId)
{
	AutoLock lock(&m_lock);
	bool queued = !m_endpoints.empty();
	if (getEventName(eventCode) == NULL || strlen(getEventName(eventCode)) == 0) {
		m_log->warn("Unknown event code: %s", formatEventCode(eventCode).c_str());
		queued = false;
	} else {
		m_log->info("%s (%s)", getEventName(eventCode), formatEventCode(eventCode).c_str());
		if (queued) {
			EventItem item;
			item.eventCode = eventCode;
			item.data = data;
			if (m_useTimeSync) {
				item.timestamp = GaikaiTimeSync::getInstance()->getServerTime();
			} else {
				item.timestamp = m_baseTimer.elapsed();
			}
			item.sessionId = sessionId;
			queued = m_eventQueue.push(item);
		}
	}
	if (!queued) {
		if (data != NULL) {
			cJSON_Delete(data);
		}
	}
	return queued;
}

bool EventMgr::sendEventString(unsigned int eventCode, const std::string &dataStr)
{
	cJSON *obj = NULL;
	if (!dataStr.empty()) {
		obj = cJSON_Parse(dataStr.c_str());
		if (obj == NULL) {
			obj = cJSON_CreateObject();
			if (obj == NULL) {
				return false;
			}
			cJSON_AddItemToObject(obj, "stringData", cJSON_CreateString(dataStr.c_str()));
		}
	}
	return sendEvent(eventCode, obj, "");
}

std::string EventMgr::getEventCodeString(unsigned int eventCode)
{
	return formatEventCode(eventCode);
}

const char *EventMgr::getEventSeverity(unsigned int eventCode)
{
	for (unsigned int i = 0; i < m_tableCount; ++i) {
		if (m_tables[i] != NULL) {
			unsigned int start = m_tableStarts[i];
			if (eventCode >= start && eventCode < start + m_tableLengths[i]) {
				return m_tables[i][eventCode - start].severity;
			}
		}
	}
	return "";
}

bool EventMgr::getEventFlag(unsigned int eventCode)
{
	for (unsigned int i = 0; i < m_tableCount; ++i) {
		if (m_tables[i] != NULL) {
			unsigned int start = m_tableStarts[i];
			if (eventCode >= start && eventCode < start + m_tableLengths[i]) {
				return m_tables[i][eventCode - start].flag;
			}
		}
	}
	return false;
}

std::string EventMgr::getEventJson(unsigned int eventCode)
{
	cJSON *obj = cJSON_CreateObject();
	ScopedJson scoped(obj);
	cJSON_AddItemToObject(obj, "eventCode", cJSON_CreateString(formatEventCode(eventCode).c_str()));
	cJSON_AddItemToObject(obj, "name", cJSON_CreateString(getEventName(eventCode)));
	return cJSON_ToString(obj, false);
}

cJSON *EventMgr::buildEventData(
	cJSON *root, EventItem item, const std::string &sessionId, const std::string &sessionKey)
{
	cJSON *dataObj = NULL;
	if (item.data != NULL && cJSON_GetObjectItem(item.data, "data") != NULL) {
		dataObj = cJSON_DetachItemFromObject(item.data, "data");
	} else {
		dataObj = cJSON_CreateObject();
	}

	cJSON *sessionObj = NULL;
	if (dataObj != NULL) {
		sessionObj = cJSON_GetObjectItem(dataObj, "session");
		if (sessionObj != NULL) {
			cJSON_DetachItemFromObject(dataObj, "session");
		}
	}
	if (sessionObj == NULL) {
		sessionObj = cJSON_CreateObject();
	}

	if (cJSON_GetObjectItem(sessionObj, "sessionId") != NULL) {
		if (!item.sessionId.empty()) {
			cJSON_DeleteItemFromObject(sessionObj, "sessionId");
			cJSON_AddItemToObject(sessionObj, "sessionId", cJSON_CreateString(item.sessionId.c_str()));
		}
	} else {
		if (!item.sessionId.empty()) {
			cJSON_AddItemToObject(sessionObj, "sessionId", cJSON_CreateString(item.sessionId.c_str()));
		} else if (!sessionId.empty()) {
			cJSON_AddItemToObject(sessionObj, "sessionId", cJSON_CreateString(sessionId.c_str()));
		}
	}

	if (cJSON_GetObjectItem(sessionObj, "sessionKey") == NULL && !sessionKey.empty()) {
		cJSON_AddItemToObject(sessionObj, "sessionKey", cJSON_CreateString(sessionKey.c_str()));
	}

	if (cJSON_GetArraySize(sessionObj) <= 0) {
		cJSON_Delete(sessionObj);
	} else {
		cJSON_AddItemToObject(dataObj, "session", sessionObj);
	}

	if (item.data != NULL && cJSON_GetArraySize(item.data) > 0) {
		cJSON_MergeObjects(dataObj, item.data, false);
	}

	if (cJSON_GetArraySize(dataObj) <= 0) {
		cJSON_Delete(dataObj);
	} else {
		cJSON_AddItemToObject(root, "data", dataObj);
	}

	return root;
}

void EventMgr::run()
{
	unsigned int retries = 0;
	bool stopTimerStarted = false;

	while (m_running || !m_eventQueue.empty()) {
		if (!m_running) {
			if (!stopTimerStarted) {
				m_stopTimer.m_timer.reset();
				stopTimerStarted = true;
			}
			if (m_stopTimer.elapsed() >= 4000.0) {
				m_log->warn("Sending Events taking too long. Aborting sending events.");
				break;
			}
		} else if (stopTimerStarted) {
			if (m_stopTimer.elapsed() >= 4000.0) {
				m_log->warn("Sending Events taking too long. Aborting sending events.");
				break;
			}
		}

		if (retries > 3) {
			std::string front = m_endpoints.front();
			m_endpoints.pop_front();
			m_endpoints.push_back(front);
			EventItem dropped;
			m_eventQueue.pop(&dropped, 0);
			cJSON_Delete(dropped.data);
			dropped.data = NULL;
			retries = 0;
			continue;
		}

		if (retries != 0 && m_retryTimer.elapsed() <= 4000.0) {
			sceKernelDelayThread(500000);
			continue;
		}

		while (m_eventQueue.size() > 30) {
			EventItem dropped;
			m_eventQueue.pop(&dropped, 0);
			cJSON_Delete(dropped.data);
			dropped.data = NULL;
		}

		EventItem item;
		if (!m_eventQueue.peek(&item, 500)) {
			continue;
		}

		std::string sessionKey;
		std::string sessionId;
		{
			AutoLock lock(&m_sessionLock);
			sessionId = m_sessionId;
			sessionKey = m_sessionKey;
		}

		const char *name = getEventName(item.eventCode);
		if (name == NULL) {
			m_log->warn("Unknown event: %s", formatEventCode(item.eventCode).c_str());
			if (item.data != NULL) {
				cJSON_Delete(item.data);
			}
			continue;
		}

		cJSON *root = cJSON_CreateObject();
		if (root == NULL) {
			m_log->error("Unable to allocate JSON object for event %u", item.eventCode);
			continue;
		}

		ScopedJson scoped(root);
		if (m_appName.empty()) {
			m_log->error("No appName set for eventMgr.  Not sending event");
		}
		cJSON_AddItemToObject(root, "appName", cJSON_CreateString(m_appName.c_str()));
		cJSON_AddItemToObject(root, "componentVersion", cJSON_CreateString(m_componentVersion.c_str()));
		cJSON_AddItemToObject(root, "eventCode", cJSON_CreateString(formatEventCode(item.eventCode).c_str()));
		cJSON_AddItemToObject(root, "name", cJSON_CreateString(name));
		cJSON_AddItemToObject(root, "severity", cJSON_CreateString(getEventSeverity(item.eventCode)));
		cJSON_AddItemToObject(root, "offset", cJSON_CreateNumber(item.timestamp - m_sessionStartTime));

		cJSON *payload = buildEventData(root, item, sessionId, sessionKey);
		std::string jsonStr = cJSON_ToString(payload, false);
		if (jsonStr.empty()) {
			m_log->error("Unable to serialize JSON event %s", formatEventCode(item.eventCode).c_str());
			continue;
		}

		GaikaiHttp http;
		if (!http.init()) {
			m_log->error("Unable to initialize the HTTPClient. Skipping message: %s", jsonStr.c_str());
			EventItem dropped;
			m_eventQueue.pop(&dropped, 0);
			cJSON_Delete(dropped.data);
			dropped.data = NULL;
			continue;
		}

		http.setHeader("Content-Type", "application/json");
		unsigned int timeout = (!m_running || m_fastTimeout) ? 2000000 : 5000000;
		http.setConnectTimeout(timeout);
		http.setSendTimeout(timeout);
		http.setRecvTimeout(timeout);

		if (!sessionId.empty()) {
			http.setHeader("X-Gaikai-SessionId", sessionId);
		}
		if (!sessionKey.empty()) {
			http.setHeader("X-Gaikai-Session", sessionKey);
		}

		std::string url("");
		if (!m_endpoints.empty()) {
			url = m_endpoints.front();
		}

		std::map<std::string, std::string> emptyParams;
		int status = http.post(url, jsonStr.c_str(), jsonStr.length(), emptyParams);
		if (!m_running && status == -1) {
			m_log->warn("Event Send Failure while stopping. Aborting event sending. Error: %s",
				http.getLastErrorString().c_str());
			break;
		}

		if (status / 100 == 2) {
			m_eventQueue.pop(&item, 0);
			cJSON_Delete(item.data);
			item.data = NULL;
			retries = 0;
		} else {
			m_retryTimer.m_timer.reset();
			++retries;
		}
	}
}

template std::deque<std::string>::~deque();
