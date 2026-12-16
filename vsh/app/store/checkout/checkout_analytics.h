/*
 * SceStoreCheckoutPlugin: Omniture analytics manager and background reporter job
 * (0x81039778..0x8103C9BF, vtables 0x810A8BD0 / 0x810A8BEC).
 */
#ifndef STORE_CHECKOUT_ANALYTICS_H
#define STORE_CHECKOUT_ANALYTICS_H

#include <stddef.h>
#include <stdint.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>

class CheckoutManager;

class CheckoutAnalyticsManager {
public:
	static CheckoutAnalyticsManager *GetInstance();
	static void DestroyInstance();

	void SetManager(CheckoutManager *manager);
	void ClearQueue();
	void Dispatch(paf::common::SharedPtr<paf::job::JobItem> job);
	void PostJob(const paf::common::SharedPtr<paf::job::JobItem> &job);
	void ProcessNext();
	void OnJobFinished();

	CheckoutManager *m_manager;
	bool m_busy;
	paf::vector<paf::common::SharedPtr<paf::job::JobItem> > m_queue;
};

typedef char CheckoutAnalyticsManagerSizeCheck[sizeof(CheckoutAnalyticsManager) == 0x18 ? 1 : -1];

class CheckoutAnalyticsJobBase : public paf::job::JobItem {
public:
	CheckoutAnalyticsJobBase(const char *name)
		: paf::job::JobItem(name, NULL)
	{
	}
	virtual ~CheckoutAnalyticsJobBase() {}
	virtual void Cancel() {}
	virtual int Run() = 0;
	virtual void Finish(int result);
};

class CheckoutAnalyticsJob : public CheckoutAnalyticsJobBase {
public:
	CheckoutAnalyticsJob(int32_t pageType, int32_t eventType);
	explicit CheckoutAnalyticsJob(int32_t errorCode);
	virtual ~CheckoutAnalyticsJob() {}

	virtual void Cancel();
	virtual int Run();

	void FormatDecimalPrice(paf::string &outPrice, uint32_t price,
		uint32_t decimals, const paf::string &decimalSep);
	void BuildProductsString(paf::string &outProducts);
	void BuildRegionString(paf::string &outRegion);
	void ExtractChannel(const paf::string &pageName, paf::string &outChannel);
	void BuildEventsString(paf::string &outEvents);
	void BuildReportSuiteId(paf::string &outSuiteId);
	void BuildVisitorId(paf::string &outVisitorId);
	bool BuildRequestXml(paf::string &outXml);
	int32_t FetchAccountId();

	int32_t m_npAuthReqId;			/* +0x01C */
	char m_accessToken[0x108];		/* +0x020 */
	paf::string m_pageName;			/* +0x128 */
	int32_t m_eventType;			/* +0x134 */
	int32_t m_pageType;			/* +0x138 */
	uint64_t m_transactionId;		/* +0x140 */
	paf::string m_currencyCode;		/* +0x148 */
	paf::string m_products;			/* +0x154 */
	int32_t m_errorCode;			/* +0x160 */
};

typedef char CheckoutAnalyticsJobSizeCheck[sizeof(CheckoutAnalyticsJob) == 0x168 ? 1 : -1];

extern uint64_t g_checkoutTransactionId;

#endif
