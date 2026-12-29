/*
 * signup_event_manager.cpp: analytics event HTTP sender and barrier job
 * queue (SceSignupEventManager, 0x810337fa..0x81033c2c).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <std/stdio.h>
#include <std/string>
#include <std/string.h>
#include <thread/thread.h>
#include "signup_plugin.h"
#include "signup_http.h"
#include "signup_internal.h"
#include "signup_models.h"

extern "C" {
int32_t SceNpManager_CFAEB050(void *buf);
}

using namespace paf;
using namespace paf::common;
using namespace paf::job;
using namespace paf::thread;

class SignupEventCallbackJob : public JobItem {
public:
	explicit SignupEventCallbackJob(Callback0 *callback)
		: JobItem("SceSignupEventManager", NULL), m_callback(callback)
	{
	}

	virtual ~SignupEventCallbackJob()
	{
		if (m_callback != NULL)
			delete m_callback;
	}

	virtual int32_t Run()
	{
		return 0;
	}

	virtual void Finish(int32_t)
	{
		if (m_callback != NULL) {
			Callback0 *cb = m_callback;
			m_callback = NULL;
			cb->Invoke();
			delete cb;
		}
	}

private:
	Callback0 *m_callback;
};

class SignupEventManager {
public:
	SignupEventManager();
	virtual ~SignupEventManager();

	void SendEvent(int32_t eventId, const string &extraParams);
	void CancelAll();
	void EnqueueCallback(Callback0 *callback);
	void RefreshSessionId();
	bool IsBusy() const;

private:
	JobQueue *m_jobQueue;
	SignupHttpClient *m_httpClient;
	string m_sessionId;
	uint32_t m_reserved;
};

static SignupEventManager *s_eventManager = NULL;

SignupEventManager::SignupEventManager()
	: m_jobQueue(NULL), m_httpClient(NULL), m_sessionId(), m_reserved(0)
{
	JobQueue::Option opt;
	opt.priority = GetPriority()->normal + 2;
	m_jobQueue = new JobQueue("SceSignupEventManager", &opt);
	m_httpClient = new SignupHttpClient(m_jobQueue);
	m_httpClient->m_maxHttpConns = 1;
	m_httpClient->m_responseMode = 1;
	RefreshSessionId();
}

SignupEventManager::~SignupEventManager()
{
	if (m_httpClient != NULL) {
		delete m_httpClient;
		m_httpClient = NULL;
	}
	if (m_jobQueue != NULL) {
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
}

void SignupEventManager::RefreshSessionId()
{
	uint8_t rawId[32];
	if (SceNpManager_CFAEB050(rawId) >= 0) {
		char hexBuf[65];
		for (int i = 0; i < 32; ++i)
			sce_paf_snprintf(hexBuf + i * 2, 3, "%02X", rawId[i]);
		hexBuf[64] = '\0';
		m_sessionId.assign(hexBuf);
	}
}

void SignupEventManager::SendEvent(int32_t eventId, const string &extraParams)
{
	const char *country = NULL;
	int32_t langId = -1;
	if (g_signupRegion != NULL) {
		const SignupCountryEntry *entry =
			g_signupRegion->m_country.GetEntry(g_signupRegion->m_country.m_selectedIndex);
		country = reinterpret_cast<const char *>(entry);
		langId = g_signupRegion->m_language.GetLanguageId(
			g_signupRegion->m_language.m_selectedIndex);
	}
	const char *npEnv = SignupPlugin::s_instance != NULL ? SignupPlugin::s_instance->m_npEnv.c_str() : NULL;
	char urlBuf[256];

	if (country != NULL && langId != -1) {
		sce_paf_snprintf(
			urlBuf, sizeof(urlBuf),
			"http://psp2-e.%s.dl.playstation.net/nsx-e/psp2?e=%d&c=%s&l=%d&sid=%s%s",
			npEnv, eventId, country, langId, m_sessionId.c_str(), extraParams.c_str());
	} else {
		sce_paf_snprintf(
			urlBuf, sizeof(urlBuf),
			"http://psp2-e.%s.dl.playstation.net/nsx-e/psp2?e=%d&sid=%s%s",
			npEnv, eventId, m_sessionId.c_str(), extraParams.c_str());
	}

	m_httpClient->Enqueue(urlBuf, 1, NULL);
}

void SignupEventManager::CancelAll()
{
	m_httpClient->CancelAll();
}

void SignupEventManager::EnqueueCallback(Callback0 *callback)
{
	SharedPtr<JobItem> item(new SignupEventCallbackJob(callback));
	m_jobQueue->Enqueue(item);
}

bool SignupEventManager::IsBusy() const
{
	return m_jobQueue->NumItems() != 0;
}

void SignupEventManagerCreate()
{
	s_eventManager = new SignupEventManager();
}

void SignupEventManagerDestroy()
{
	if (s_eventManager != NULL) {
		delete s_eventManager;
		s_eventManager = NULL;
	}
}

void SignupEventSend(int32_t eventId, const string &extraParams)
{
	if (s_eventManager != NULL)
		s_eventManager->SendEvent(eventId, extraParams);
}

void SignupEventCancelAll()
{
	if (s_eventManager != NULL)
		s_eventManager->CancelAll();
}

void SignupEventEnqueueCallback(Callback0 *callback)
{
	if (s_eventManager != NULL)
		s_eventManager->EnqueueCallback(callback);
}

void SignupEventRefreshSessionId()
{
	if (s_eventManager != NULL)
		s_eventManager->RefreshSessionId();
}

bool SignupEventIsBusy()
{
	if (s_eventManager != NULL)
		return s_eventManager->IsBusy();
	return false;
}
