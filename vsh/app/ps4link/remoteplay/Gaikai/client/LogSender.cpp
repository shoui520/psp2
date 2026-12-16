#include "LogSender.h"

#include "GaikaiHttp.h"
#include "GaikaiLog.h"
#include "GaikaiTimer.h"
#include "JsonUtil.h"
#include "cJSON.h"

#include <iomanip>
#include <iostream>
#include <kernel/threadmgr.h>
#include <map>
#include <sstream>

static const char *s_logLevels[6] = {
	"Fatal",
	"Error",
	"Warn",
	"Info",
	"Debug",
	"Trace",
};

CriticalSection LogSender::s_lock;
LogSender *LogSender::s_instance = 0;

LogSender::LogSender()
	: m_client(0)
	, m_thread(std::string("LogSendThread"), 0, 0, 0x8000)
	, m_startEvent(false, false)
	, m_stopEvent(false, false)
	, m_queue(0)
	, m_sent(false)
	, m_shuttingDown(false)
	, m_sessionKey("")
	, m_sessionId("")
	, m_endpointUrl("")
	, m_useFastTimeout(false)
{
}

LogSender *LogSender::getInstance()
{
	AutoLock lock(&s_lock);
	if (s_instance == 0)
		s_instance = new LogSender();
	return s_instance;
}

LogSender::~LogSender()
{
	while (!m_queue.empty()) {
		LogEntry *entry = 0;
		if (m_queue.pop(&entry, 0) && entry != 0)
			delete entry;
	}
}

bool LogSender::sendPost(const std::string &body, bool useFastTimeout)
{
	GaikaiHttp http;
	if (!http.init())
		return false;

	if (useFastTimeout) {
		http.setConnectTimeout(2000000);
		http.setSendTimeout(2000000);
		http.setRecvTimeout(2000000);
	}

	if (m_endpointUrl.empty() || m_sessionId.empty() || m_sessionKey.empty())
		return false;

	http.setHeader("Content-Type", "application/json");
	http.setHeader("X-Gaikai-SessionId", m_sessionId);
	http.setHeader("X-Gaikai-Session", m_sessionKey);

	std::map<std::string, std::string> queryParams;
	int status = http.post(m_endpointUrl, body.data(), body.size(), queryParams);
	return (status / 100) == 2;
}

void LogSender::flush()
{
	if (m_queue.empty())
		return;

	int remaining = static_cast<int>(m_queue.size());
	GaikaiTimer timer(1, 0.0);

	do {
		cJSON *arr = cJSON_CreateArray();
		ScopedJson scopedArr(arr);
		size_t batchBytes = 0;

		while (remaining > 0 && batchBytes < 32000) {
			--remaining;
			LogEntry *entry = 0;
			if (!m_queue.pop(&entry, 1) || entry == 0)
				continue;

			cJSON *obj = cJSON_CreateObject();
			cJSON_AddItemToObject(obj, "lvl", cJSON_CreateString(s_logLevels[entry->level]));
			cJSON_AddItemToObject(obj, "msg", cJSON_CreateString(entry->msg.c_str()));
			cJSON_AddItemToObject(obj, "src", cJSON_CreateString(entry->src.c_str()));

			std::ostringstream oss;
			oss << std::setiosflags(std::ios_base::fixed) << std::setprecision(3) << entry->timestamp;
			std::string timeStr = oss.str();
			cJSON_AddItemToObject(obj, "time", cJSON_CreateString(timeStr.c_str()));

			cJSON_AddItemToArray(arr, obj);
			batchBytes += entry->msg.size() + entry->src.size() + timeStr.size() + 48;
			delete entry;
		}

		std::string body = cJSON_ToString(arr, false);
		sendPost(body, m_useFastTimeout);
	} while (remaining > 0 && timer.elapsed() < 4000.0);
}

void LogSender::shutdown()
{
	getInstance()->m_shuttingDown = true;
	if (getInstance() != 0 && !getInstance()->m_sent)
		getInstance()->flush();

	AutoLock lock(&s_lock);
	if (s_instance != 0) {
		delete s_instance;
		s_instance = 0;
	}
}

void LogSender::onLog(int /*level*/, const std::string &/*msg*/)
{
}

void LogSender::onStart()
{
}

void LogSender::onStop()
{
}

void LogSender::setSessionInfo(const std::string &/*sessionId*/, const std::string &/*sessionKey*/, const std::string &/*endpointUrl*/)
{
}

int LogSender::waitReady()
{
	while (m_startEvent.isNotSet())
		sceKernelDelayThread(1);
	return 0;
}
