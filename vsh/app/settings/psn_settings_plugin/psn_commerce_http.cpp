/*
 * SceSettings psn_settings_plugin — Commerce2, HttpXml, HTTP job client,
 * NetCtl callback, and signin_plugin launcher (0x8106ec4c..0x81072026 CEX).
 */
#include "psn_settings_internal.h"

namespace {

struct PsnCommerce2Ctx {
	SceUInt32 ctxId;
	SceUInt32 reqId;
	SceInt32 state;
	paf::common::SharedPtr<paf::job::JobItem> activeJob;
	paf::thread::Semaphore sema;
	void *recvBuf;
	SceInt32 flags;

	PsnCommerce2Ctx()
		: ctxId(0), reqId(0), state(1),
		  sema("SceVshSettingsPsnCommerce2JobSema", 1, 1, 0),
		  recvBuf(NULL), flags(0)
	{
		if (sceNpCommerce2Init() >= 0)
			recvBuf = sce_paf_malloc(0x10000u);
	}

	~PsnCommerce2Ctx()
	{
		sema.Acquire();
		sce_paf_free(recvBuf);
		recvBuf = NULL;
		sceNpCommerce2Term();
	}
};

struct PsnHttpXmlCtx {
	SceInt32 state;
	bool active;
	void *bufA;
	SceSize sizeA;
	void *bufB;
	SceSize sizeB;
	SceUInt8 pad[0x208 - 0x18];
	paf::common::SharedPtr<paf::job::JobItem> activeJob;
	paf::thread::Semaphore sema;

	PsnHttpXmlCtx()
		: state(3), active(false), bufA(NULL), sizeA(0), bufB(NULL), sizeB(0),
		  sema("SceVshSettingsPsnHttpxmlJobSema", 1, 1, 0)
	{
	}

	~PsnHttpXmlCtx()
	{
		sema.Acquire();
		delete[] static_cast<char *>(bufB);
		bufB = NULL;
		delete[] static_cast<char *>(bufA);
		bufA = NULL;
	}
};

class PsnHttpJobItem : public paf::job::JobItem {
public:
	PsnHttpJobItem(PsnHttpClient *owner, const char *url, SceInt32 flags, PsnHttpCallback *cb)
		: paf::job::JobItem("ScePSNSettingsHttp", NULL),
		  m_owner(owner),
		  m_alloc(owner ? owner->m_alloc : NULL),
		  m_url(url ? url : ""),
		  m_flags(flags),
		  m_cb(cb),
		  m_result(0),
		  m_data(NULL),
		  m_size(0),
		  m_aborted(0)
	{
	}

	virtual ~PsnHttpJobItem()
	{
		if (m_cb != NULL) {
			delete m_cb;
			m_cb = NULL;
		}
	}

	virtual SceInt32 Run()
	{
		return 0;
	}

	virtual void Finish(SceInt32 result)
	{
		PsnHttpCallback *cb = m_cb;
		if (cb != NULL) {
			m_cb = NULL;
			cb->onHttpComplete(result, m_data, m_size);
			delete cb;
		}
	}

	PsnHttpClient *m_owner;
	paf::memory::HeapAllocator *m_alloc;
	paf::string m_url;
	SceInt32 m_flags;
	PsnHttpCallback *m_cb;
	SceInt32 m_result;
	void *m_data;
	SceSize m_size;
	SceInt32 m_aborted;
};

static PsnCommerce2Ctx *s_commerce2Ctx = NULL;
static PsnHttpXmlCtx *s_httpXmlCtx = NULL;
static bool s_netCtlRegistered = false;
static SceInt32 s_netCtlCid = -1;
static SceInt32 s_netCtlInitResult = 0;
static SceInt32 s_busyDialogId = -1;
static SceInt32 s_waitDialogId = -1;
static bool s_showWaitDialog = false;
static SceInt32 s_initSeqStep = 0;
static PsnAsyncCallback *s_initSeqCb = NULL;

static void onNetCtlInetEvent(SceInt32 eventType, void *)
{
	SceInt32 state = 0;
	SceInt32 errCode = 0;
	if (sceNetCtlInetGetState(&state) >= 0 && eventType == 1)
		sceNetCtlInetGetResult(1, &errCode);
}

static void onSigninSetParam(paf::Plugin::InitParam2 *)
{
}

static void (*s_signinNotifyCb)(SceInt32, void *) = NULL;

static void onSigninLoaded(paf::Plugin *)
{
	paf::Plugin *p = paf::Plugin::Find("signin_plugin");
	if (p == NULL)
		return;
	struct SigninPluginIface {
		void *reserved;
		SceInt32 (*start)(void (*cb)(SceInt32, void *), void *user);
	};
	SigninPluginIface *iface = static_cast<SigninPluginIface *>(p->GetInterface(1));
	if (iface != NULL && iface->start != NULL) {
		if (iface->start(s_signinNotifyCb, NULL) != 0)
			paf::Plugin::UnloadAsync("signin_plugin", NULL, 0);
	}
}

} /* anonymous namespace */

PsnHttpClient::PsnHttpClient(paf::memory::HeapAllocator *alloc, paf::job::JobQueue *queue)
	: m_alloc(alloc), m_queue(queue)
{
	if (m_queue == NULL)
		m_queue = paf::job::JobQueue::default_queue;
}

PsnHttpClient::~PsnHttpClient()
{
}

void PsnHttpClient::request(const char *url, SceInt32 flags, PsnHttpCallback *cb)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new PsnHttpJobItem(this, url, flags, cb));
	m_jobs.push_back(job);
	m_queue->Enqueue(job);
}

void PsnHttpClient::cancelAll(void)
{
	for (paf::list<paf::common::SharedPtr<paf::job::JobItem> >::iterator it = m_jobs.begin();
	     it != m_jobs.end(); ++it) {
		(*it)->Cancel();
	}
}

void psnCommerce2Init(void)
{
	s_commerce2Ctx = new PsnCommerce2Ctx();
}

void psnCommerce2ResetState(void)
{
	if (s_commerce2Ctx != NULL && s_commerce2Ctx->state != 0)
		s_commerce2Ctx->state = 1;
}

void psnCommerce2Abort(void)
{
	if (s_commerce2Ctx == NULL)
		return;
	if (s_commerce2Ctx->state == 1 || s_commerce2Ctx->state == 3)
		return;
	if (s_commerce2Ctx->state == 2) {
		s_commerce2Ctx->state = 0;
		if (s_commerce2Ctx->activeJob.get() != NULL)
			s_commerce2Ctx->activeJob->Cancel();
		if (s_commerce2Ctx->reqId != 0)
			sceNpCommerce2AbortReq(s_commerce2Ctx->reqId);
	} else {
		s_commerce2Ctx->state = 3;
		if (s_commerce2Ctx->ctxId != 0) {
			SceNpCommerce2_1EC16D19(s_commerce2Ctx->ctxId);
			s_commerce2Ctx->ctxId = 0;
		}
	}
}

void psnCommerce2Term(void)
{
	PsnCommerce2Ctx *ctx = s_commerce2Ctx;
	s_commerce2Ctx = NULL;
	delete ctx;
}

bool psnCommerce2IsBusy(void)
{
	return s_commerce2Ctx != NULL && s_commerce2Ctx->state == 2;
}

void psnHttpXmlInit(void)
{
	s_httpXmlCtx = new PsnHttpXmlCtx();
}

void psnHttpXmlAbort(void)
{
	if (s_httpXmlCtx == NULL)
		return;
	if (s_httpXmlCtx->state == 1 || s_httpXmlCtx->state == 3)
		return;
	if (s_httpXmlCtx->state == 2) {
		s_httpXmlCtx->state = 0;
		if (s_httpXmlCtx->activeJob.get() != NULL)
			s_httpXmlCtx->activeJob->Cancel();
	} else {
		s_httpXmlCtx->state = 3;
		s_httpXmlCtx->active = false;
	}
}

void psnHttpXmlTerm(void)
{
	PsnHttpXmlCtx *ctx = s_httpXmlCtx;
	s_httpXmlCtx = NULL;
	delete ctx;
}

bool psnHttpXmlIsBusy(void)
{
	return s_httpXmlCtx != NULL && s_httpXmlCtx->state == 2;
}

void psnNetCtlInit(void)
{
	SceInt32 ret = sceNetCtlInetRegisterCallback(onNetCtlInetEvent, NULL, &s_netCtlCid);
	if (ret < 0) {
		if (s_netCtlRegistered) {
			sceNetCtlInetUnregisterCallback(s_netCtlCid);
			s_netCtlRegistered = false;
		}
	} else {
		s_netCtlRegistered = true;
		ret = 0;
	}
	s_netCtlInitResult = ret;
}

void psnNetCtlTerm(void)
{
	if (s_netCtlRegistered) {
		sceNetCtlInetUnregisterCallback(s_netCtlCid);
		s_netCtlRegistered = false;
	}
}

SceInt32 psnNetCtlGetInitResult(void)
{
	return s_netCtlInitResult;
}

void psnCloseBusyDialog(void)
{
	if (s_busyDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_busyDialogId);
		s_busyDialogId = -1;
	}
}

void psnLaunchSigninPlugin(void (*notifyCb)(SceInt32, void *))
{
	paf::Plugin::InitParam param;
	param.name = "signin_plugin";
	param.resource_file = "vs0:data/external/cdlg/signin_plugin.rco";
	param.caller_name = "psn_settings_plugin";
	param.set_param_func = onSigninSetParam;
	param.init_func = nc_dlg::SigninPluginInit;
	param.start_func = nc_dlg::SigninPluginStart;
	param.stop_func = nc_dlg::SigninPluginStop;
	param.exit_func = nc_dlg::SigninPluginExit;
	param.private_heap_size = 307200;
	s_signinNotifyCb = notifyCb;
	paf::Plugin::LoadAsync(param, onSigninLoaded, 0);
}

void psnBeginInitSequence(bool showWaitDialog, PsnAsyncCallback *cb)
{
	s_showWaitDialog = showWaitDialog;
	SceInt32 initRet = psnAccountManagerGetInitResult();
	if (initRet < 0) {
		if (cb != NULL) {
			cb->onComplete(initRet);
			delete cb;
		}
		return;
	}
	s_initSeqStep = 0;
	if (s_initSeqCb != NULL)
		delete s_initSeqCb;
	s_initSeqCb = cb;
	if (s_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(s_waitDialogId);
		s_waitDialogId = -1;
	}
}

void psnAbortAllJobs(void)
{
	psnCommerce2Abort();
	psnHttpXmlAbort();
}
