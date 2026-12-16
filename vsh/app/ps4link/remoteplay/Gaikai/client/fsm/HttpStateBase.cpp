#include "HttpStateBase.h"

#include "JsonUtil.h"
#include "LogSender.h"
#include "cJSON.h"

#include <iostream>
#include <kernel/threadmgr.h>

HttpStateBase::HttpStateBase(std::string name, ClientFsmBase *fsm, bool isTerminal)
	: ClientFsmState(name, fsm, isTerminal)
	, m_http()
	, m_statusCode(0)
	, m_requestSucceeded(false)
{
}

HttpStateBase::~HttpStateBase()
{
	if (m_thread != 0) {
		m_abortRequested = true;
		m_thread->join();
		if (m_thread != 0)
			delete m_thread;
		m_thread = 0;
	}
}

void HttpStateBase::abort()
{
	FsmState::abort();
	m_http.abort();
}

std::string HttpStateBase::formatErrorJson(
	const std::string &eventHeader,
	const std::string &url,
	int returnCode,
	const std::string &httpError)
{
	cJSON *json = cJSON_Parse(eventHeader.c_str());
	ScopedJson scopedParsed(json);
	std::string result;
	if (json != 0) {
		cJSON_AddItemToObject(json, "url", cJSON_CreateString(url.c_str()));
		cJSON_AddItemToObject(json, "returnCode", cJSON_CreateNumber(returnCode));
		cJSON_AddItemToObject(json, "httpError", cJSON_CreateString(httpError.c_str()));
		cJSON_AddItemToObject(json, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
		result = cJSON_ToString(json, false);
	} else {
		cJSON *obj = cJSON_CreateObject();
		ScopedJson scopedObj(obj);
		cJSON_AddItemToObject(obj, "url", cJSON_CreateString(url.c_str()));
		cJSON_AddItemToObject(obj, "returnCode", cJSON_CreateNumber(returnCode));
		cJSON_AddItemToObject(obj, "httpError", cJSON_CreateString(httpError.c_str()));
		cJSON_AddItemToObject(obj, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
		result = cJSON_ToString(obj, false);
	}
	return result;
}

std::string HttpStateBase::httpGet(const std::string &url, const GaikaiHttp::StringMap &params)
{
	if (m_abortRequested)
		return "";

	int retries = 5;
	for (;;) {
		getFsm()->m_stopwatch.reset();
		m_statusCode = m_http.get(url, params);
		m_requestSucceeded = (m_statusCode != -1);
		m_executionTime = getFsm()->m_stopwatch.elapsed();
		if (m_statusCode != 503)
			break;
		sceKernelDelayThread(1000000);
		if (--retries == 0)
			break;
	}

	std::string result;
	if (m_requestSucceeded && m_statusCode >= 200 && m_statusCode <= 299) {
		getClientFsm()->m_session->gaikaiSessionKey = m_http.getResponseHeader("X-Gaikai-Session");
		getClientFsm()->m_eventMgr->setSessionKey(getClientFsm()->m_session->gaikaiSessionKey);
		getClientFsm()->m_config->sessionKey.set(getClientFsm()->m_session->gaikaiSessionKey);
		LogSender::getInstance()->m_sessionKey = getClientFsm()->m_session->gaikaiSessionKey;

		cJSON *obj = cJSON_CreateObject();
		ScopedJson scopedObj(obj);
		cJSON_AddItemToObject(obj, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
		result = cJSON_ToString(obj, false);
	} else {
		std::string eventHeader = m_http.getResponseHeader("X-Gaikai-Event");
		std::string lastErr = m_http.getLastErrorString();
		result = formatErrorJson(eventHeader, url, m_statusCode, lastErr);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
	}
	return result;
}

std::string HttpStateBase::httpPost(
	const std::string &url,
	const void *body,
	size_t bodySize,
	const GaikaiHttp::StringMap &params,
	const char *certFile,
	const char *keyFile,
	const char *password)
{
	(void)certFile;
	(void)keyFile;
	(void)password;
	if (m_abortRequested)
		return "";

	int retries = 5;
	for (;;) {
		getFsm()->m_stopwatch.reset();
		m_http.isReady();
		m_statusCode = m_http.post(url, body, bodySize, params);
		m_http.isReady();
		m_requestSucceeded = (m_statusCode != -1);
		m_executionTime = getFsm()->m_stopwatch.elapsed();
		if (m_statusCode != 503)
			break;
		sceKernelDelayThread(1000000);
		if (--retries == 0)
			break;
	}

	std::string result;
	if (m_requestSucceeded && m_statusCode >= 200 && m_statusCode <= 299) {
		getClientFsm()->m_session->gaikaiSessionKey = m_http.getResponseHeader("X-Gaikai-Session");
		getClientFsm()->m_eventMgr->setSessionKey(getClientFsm()->m_session->gaikaiSessionKey);
		getClientFsm()->m_config->sessionKey.set(getClientFsm()->m_session->gaikaiSessionKey);
		LogSender::getInstance()->m_sessionKey = getClientFsm()->m_session->gaikaiSessionKey;

		cJSON *obj = cJSON_CreateObject();
		ScopedJson scopedObj(obj);
		cJSON_AddItemToObject(obj, "stateExecutionTime", cJSON_CreateNumber(m_executionTime));
		result = cJSON_ToString(obj, false);
	} else {
		std::string eventHeader = m_http.getResponseHeader("X-Gaikai-Event");
		std::string lastErr = m_http.getLastErrorString();
		result = formatErrorJson(eventHeader, url, m_statusCode, lastErr);
		getFsm()->pushEvent(new FsmEvent(std::string("error")));
	}
	return result;
}
