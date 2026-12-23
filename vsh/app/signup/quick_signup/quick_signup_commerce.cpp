#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include "quick_signup_task.h"
#include "quick_signup_model.h"

extern "C" int sceNpCommerce2Init();
extern "C" int sceNpCommerce2Term();

namespace QuickSignupCommerce {
bool initialized;
bool sysmoduleLoaded;
bool commerce2Inited;
uint32_t contextId;
void *recvBuffer;
}

QuickSignupCommerceTermTask::QuickSignupCommerceTermTask(Callback1<int32_t> *callback)
	: JobTask(QuickSignupGetJobQueue(), callback, "SceQuickSignupCommerce2")
{
}

static inline int32_t QuickSignupCommerceTerm()
{
	using namespace QuickSignupCommerce;
	if (!initialized)
		return 0;
	if (contextId != 0) {
		SceNpCommerce2_1EC16D19(contextId);
		contextId = 0;
	}
	if (recvBuffer != NULL) {
		QuickSignupFree(recvBuffer);
		recvBuffer = NULL;
	}
	if (commerce2Inited) {
		sceNpCommerce2Term();
		commerce2Inited = false;
	}
	if (sysmoduleLoaded) {
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2);
		sysmoduleLoaded = false;
	}
	initialized = false;
	return 0;
}

int32_t QuickSignupCommerceTermTask::Run()
{
	return QuickSignupCommerceTerm();
}

int32_t QuickSignupCommerceInit()
{
	using namespace QuickSignupCommerce;
	if (initialized)
		return 0;

	int32_t result = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2);
	if (result >= 0) {
		sysmoduleLoaded = true;
		if (SceNpCommerce2_25C58D33() == 0) {
			result = sceNpCommerce2Init();
			if (result >= 0)
				commerce2Inited = true;
		}
	}
	if (result >= 0) {
		recvBuffer = QuickSignupAlloc(0x10000);
		if (recvBuffer == NULL)
			result = SIGNIN_EXT_ERROR_NOMEM;
		else
			result = SceNpCommerce2_AA090F5E(2, &contextId);
	}
	if (result >= 0) {
		result = SceNpCommerce2_8ECAE666(contextId, 5);
		initialized = true;
	}
	if (result < 0)
		QuickSignupCommerceTerm();
	return result;
}

QuickSignupCommerceInitTask::QuickSignupCommerceInitTask(Callback1<int32_t> *callback)
	: JobTask(QuickSignupGetJobQueue(), callback, "SceQuickSignupCommerce2")
{
}

int32_t QuickSignupCommerceInitTask::Run()
{
	return QuickSignupCommerceInit();
}

extern "C" int sceNpCommerce2DestroyReq(uint32_t reqId);
extern "C" int sceNpCommerce2AbortReq(uint32_t reqId);


Commerce2RequestTask::Commerce2RequestTask(Callback1<int32_t> *callback)
	: JobTask(QuickSignupGetJobQueue(), callback, "SceQuickSignupCommerce2"),
	  m_reqId(0), m_recvSize(0)
{
}

Commerce2RequestTask::~Commerce2RequestTask()
{
}

int32_t Commerce2RequestTask::Run(void)
{
	int32_t ret = CreateReq();
	if (ret >= 0) {
		if (IsCanceled()) {
			ret = -1;
		} else {
			ret = SendReq();
			if (ret >= 0)
				ret = RecvResp();
		}
	}
	if (m_reqId != 0) {
		sceNpCommerce2DestroyReq(m_reqId);
		m_reqId = 0;
	}
	return ret;
}

void Commerce2RequestTask::Finish(int32_t result)
{
	JobTask::Finish(result);
}

void Commerce2RequestTask::Cancel(void)
{
	if (m_reqId != 0)
		sceNpCommerce2AbortReq(m_reqId);
	JobItem::Cancel();
}

int32_t Commerce2GetCountryListTask::CreateReq(void)
{
	return SceNpCommerce2_749C8571(QuickSignupCommerce::contextId, &m_reqId);
}

int32_t Commerce2GetCountryListTask::SendReq(void)
{
	return SceNpCommerce2_D09A38DA(m_reqId);
}

int32_t Commerce2GetCountryListTask::RecvResp(void)
{
	return SceNpCommerce2_45ACE466(m_reqId, QuickSignupCommerce::recvBuffer,
				       0x10000, &m_recvSize);
}

void Commerce2GetCountryListTask::OnComplete(int32_t result)
{
	if (result >= 0)
		result = QuickSignupCountryTableParse(QuickSignupCommerce::recvBuffer, m_recvSize);
	TaskBase::OnComplete(result);
}
