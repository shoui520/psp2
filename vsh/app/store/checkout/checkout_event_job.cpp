/*
 * SceStoreCheckoutPlugin: NSX-E event telemetry job manager
 * (0x8100FA20..0x8100FB94, vtable 0x810A7CC0).
 */
#include "checkout_job_manager.h"
#include "checkout_manager.h"
#include "checkout_commerce.h"
#include "checkout_http.h"
#include "checkout_util.h"

#include <std/stdio.h>

CheckoutEventJobManager::CheckoutEventJobManager(CheckoutManager *manager)
	: CheckoutJobManagerBase(manager)
{
}

void CheckoutEventJobManager::SendEvent(int32_t eventId, const char *querySuffix)
{
	CheckoutEventTask *task = new CheckoutEventTask(eventId, querySuffix);
	if (task != NULL)
		Enqueue(task);
}

void CheckoutEventJobManager::OnRun()
{
	CheckoutEventTask *task = static_cast<CheckoutEventTask *>(m_currentTask);
	size_t bufSize = task->m_querySuffix.length() + 256;
	char *urlBuf = new char[bufSize];
	if (urlBuf != NULL) {
		sce_paf_snprintf(urlBuf, bufSize,
			"http://psp2-e.%s.dl.playstation.net/nsx-e/psp2?e=%d&c=%s&l=%d&sid=%s%s",
			g_checkoutNpEnv,
			task->m_eventId,
			g_checkoutSessionCountry,
			CheckoutGetLanguageIndex(),
			m_manager->m_commerceClient->m_psidHex,
			task->m_querySuffix.c_str());

		void *respBuf;
		uint32_t respSize;
		if (m_httpClient->Get(urlBuf, &respBuf, &respSize, 1, true) == 0)
			CheckoutFree(respBuf);
		delete[] urlBuf;
	}
}

void CheckoutEventJobManager::OnFinish()
{
	if (m_currentTask != NULL)
		delete m_currentTask;
	CheckoutJobManagerBase::OnFinish();
}
