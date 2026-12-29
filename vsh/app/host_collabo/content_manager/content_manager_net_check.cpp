/*
 * content_manager_net_check.cpp: Background network check job for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100d090..0x8100d1f6, 0x8109c270..0x8109c4f0).
 */
#include "content_manager_net_check.h"

#include <common_dialog.h>
#include <netcheck_dialog.h>
#include <libkernel/libkernel.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/thread.h>

#include "cdlg_mgr/common_dialog_init.h"

extern "C" {
SceInt32 SceCommonDialog_243D6A36(SceNetCheckDialogParam *param, NetCheckDialogInitArg *arg);
SceInt32 SceNpManager_BF8921C8(SceInt32 *outValue);
}

/* Forward declaration for the notice dialog helper in content_manager_main.cpp (0x81003f62). */
void cmOpenPsPlusDialog(void (*onClosed)(int));

static bool s_netCheckDone = false;
static int s_netCheckResult = 0;
static bool s_netCheckCanceled = false;
static CmNetCheckCallback s_psPlusCallback = NULL;

class CmNetCheckJob : public paf::common::SlotJobItem {
public:
	CmNetCheckJob(const char *name, CmNetCheckCallback cb, int flags)
		: paf::common::SlotJobItem(name, NULL),
		  m_cb(cb),
		  m_flags(flags)
	{
	}

	virtual ~CmNetCheckJob()
	{
		sceNetCheckDialogTerm();
	}

	virtual int32_t Run()
	{
		int result = paf::thread::SyncCall::main_thread_synccall.Call(initDialogCB, this);
		if (result != 0)
			return result;
		for (;;) {
			if (s_netCheckCanceled) {
				paf::thread::SyncCall::main_thread_synccall.Call(abortDialogCB, &result);
				s_netCheckCanceled = false;
			}
			if (paf::thread::SyncCall::main_thread_synccall.Call(pollDialogCB, &result) == SCE_COMMON_DIALOG_STATUS_FINISHED)
				return result;
			paf::thread::Sleep(600);
		}
	}

	virtual void Finish(int32_t result)
	{
		m_result = result;
		int finalResult = result;
		if (result == 0 && (m_flags & CM_NET_CHECK_FLAG_CHECK_PS_PLUS) != 0) {
			SceInt32 psPlusFlag = 0;
			int ret = SceNpManager_BF8921C8(&psPlusFlag);
			if (ret == 0 && psPlusFlag == 0) {
				s_psPlusCallback = m_cb;
				cmOpenPsPlusDialog(onPsPlusDialogClosed);
				return;
			}
			finalResult = m_result;
			if (ret != 0) {
				m_result = ret;
				finalResult = ret;
			}
		}
		s_netCheckResult = finalResult;
		s_netCheckDone = true;
		if (m_cb != NULL)
			m_cb(finalResult);
	}

private:
	static int32_t initDialogCB(void *arg)
	{
		CmNetCheckJob *self = static_cast<CmNetCheckJob *>(arg);
		SceNetCheckDialogParam param;
		sceClibMemset(&param, 0, sizeof(param));
		param.commonParam.magic = SCE_COMMON_DIALOG_MAGIC_NUMBER +
					  (SceUInt32)(uintptr_t)&param.commonParam;
		param.commonParam.infobarParam = NULL;
		param.sdkVersion = 0xFFFFFFFFu;
		param.mode = SCE_NETCHECK_DIALOG_MODE_PSN;

		NetCheckDialogInitArg initArg;
		sceClibMemset(&initArg, 0, sizeof(initArg));
		initArg.enabled[0] = (self->m_flags & CM_NET_CHECK_FLAG_NO_FLAG_0) == 0;
		initArg.enabled[1] = (self->m_flags & CM_NET_CHECK_FLAG_NO_FLAG_1) == 0;
		initArg.useAgeRestriction = 0;
		initArg.cleared[0] = 0;
		initArg.cleared[1] = 0;
		return SceCommonDialog_243D6A36(&param, &initArg);
	}

	static int32_t pollDialogCB(void *arg)
	{
		int *outResult = static_cast<int *>(arg);
		SceCommonDialogStatus status = sceNetCheckDialogGetStatus();
		if (status == SCE_COMMON_DIALOG_STATUS_FINISHED) {
			SceNetCheckDialogResult result;
			sceNetCheckDialogGetResult(&result);
			*outResult = result.result;
		}
		return status;
	}

	static int32_t abortDialogCB(void *arg)
	{
		(void)arg;
		return sceNetCheckDialogAbort();
	}

	static void onPsPlusDialogClosed(int buttonResult)
	{
		if (buttonResult == 0) {
			CmNetCheckCallback cb = s_psPlusCallback;
			s_netCheckResult = -1;
			s_netCheckDone = true;
			if (cb != NULL)
				cb(-1);
		}
	}

	CmNetCheckCallback m_cb;
	int m_result;
	int m_flags;
};

/* 0x8100d090 */
void cmStartNetCheck(CmNetCheckCallback cb, int flags)
{
	s_netCheckCanceled = false;
	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	s_netCheckDone = false;

	paf::job::JobQueue *queue = new paf::job::JobQueue("SceContentManagerNetChkJob", &opt);
	paf::common::SharedPtr<paf::job::JobItem> item(
		new CmNetCheckJob("SceContentManagerMain", cb, flags));
	queue->Enqueue(item);
}

/* 0x8100d1ca */
bool cmGetNetCheckResult(int *outResult)
{
	bool done = s_netCheckDone;
	if (done && outResult != NULL)
		*outResult = s_netCheckResult;
	return done;
}

/* 0x8100d1e8 */
void cmCancelNetCheck(void)
{
	s_netCheckCanceled = true;
}
