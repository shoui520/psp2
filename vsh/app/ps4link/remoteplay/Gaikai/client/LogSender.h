#ifndef GAIKAI_CLIENT_LOG_SENDER_H
#define GAIKAI_CLIENT_LOG_SENDER_H

#include "CriticalSection.h"
#include "GaikaiEvent.h"
#include "GaikaiQueue.h"
#include "Thread.h"

#include <string>

struct LogEntry {
	std::string src;
	int level;
	std::string msg;
	double timestamp;
};

class LogSender {
public:
	static LogSender *getInstance();
	static void shutdown();

	bool sendPost(const std::string &body, bool useFastTimeout);
	void flush();

	void onLog(int level, const std::string &msg);
	void onStart();
	void onStop();
	void setSessionInfo(const std::string &sessionId, const std::string &sessionKey, const std::string &endpointUrl);
	int waitReady();

	void *m_client;
	GaikaiThread m_thread;
	GaikaiEvent m_startEvent;
	GaikaiEvent m_stopEvent;
	GaikaiQueue<LogEntry *> m_queue;
	bool m_sent;
	bool m_shuttingDown;
	std::string m_sessionKey;
	std::string m_sessionId;
	std::string m_endpointUrl;
	bool m_useFastTimeout;

private:
	LogSender();
	~LogSender();

	static CriticalSection s_lock;
	static LogSender *s_instance;
};

#endif
