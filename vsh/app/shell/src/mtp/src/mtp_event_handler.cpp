/*
 * SceShell mtp: MTP event handler and account-link result job
 * (0x811C99E4 - 0x811CA094)
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <job/job.h>

#include "mtp_server_internal.h"
#include "../../../boot.h"
#include "../../../plugins.h"
#include "../../applauncher_plugin/src/applauncher.h"
#include "../../livespace_db/lsdb_keys.h"

extern "C" {
extern int sceAppMgrGetStatusByAppId(SceUID appId, void *status);
extern int sceUdcdGetDeviceInfo(void *info);
extern int sceClibPrintf(const char *fmt, ...);
extern int SceLibMtp_4C1B7DBB(void);
}

static inline int shellIsBooting(void)
{
	return shellBootIsLaunchRestricted() ? 1 : 0;
}
extern void mtpCloseUsbErrorDialogs(void);			/* 0x811CA094 */
extern int mtpShowUsbError1Dialog(void);			/* 0x811CA30E */
extern void mtpCloseBusyDialog(void);				/* 0x811CA37C */
extern void mtpOpenBusyDialog(void);				/* 0x811CA3A2 */
extern int mtpIsUsbError2Open(void);				/* 0x811CA570 */
extern int mtpIsUsbError1Open(void);				/* 0x811CA588 */
extern int mtpRegisterHandler(void *handler);			/* 0x812B1C22 */
extern int mtpIsDialogSuppressed(void);				/* 0x812B1C4A */
extern int mtpIsCmaActive(void);				/* 0x812B1C6A */
extern void mtpNotifyAccountLinkResult(const MtpAccountLinkInfo *linkInfo, int broadcastFlag); /* 0x812B1C8A */
struct AccountLinkCheckResult;
extern void mtpStartAccountLinkCheck(void (*cb)(const AccountLinkCheckResult *, void *), void *userData); /* 0x813BFDD4 */
extern void mtpJobQueueInit(paf::job::JobQueue::Option *opt);	/* 0x813C028C */
extern void mtpJobQueueFini(void);				/* 0x813C0322 */

class MtpEventHandler;

static MtpEventHandler *s_mtpEventHandler = NULL;		/* 0x81544E18 */
static SceUInt8 s_mtpDialogAllowed = 0;				/* 0x81544E1C */

class MtpNotifyAccountLinkJob : public paf::job::JobItem {
public:
	MtpNotifyAccountLinkJob(const void *info, int result)
		: paf::job::JobItem("SceMtpNotifyAccountLinkResult", NULL),
		  m_result(result)
	{
		sce_paf_memcpy(m_info, info, sizeof(m_info));
	}
	virtual ~MtpNotifyAccountLinkJob() {}
	virtual int Run()
	{
		mtpNotifyAccountLinkResult(reinterpret_cast<const MtpAccountLinkInfo *>(m_info),
					   m_result);
		return 0;
	}
	virtual void Finish(int result) { (void)result; }

	SceUInt8 m_info[208];					/* +32 */
	int m_result;						/* +240 */
};

class MtpEventHandler : public MtpEventListener {
public:
	MtpEventHandler();					/* 0x811C9A18 */
	virtual ~MtpEventHandler();				/* 0x811C9A6C / 0x811C9A92 */

	int SetCmaIconLock(SceUInt8 unlock);			/* 0x811C9ABE */
	virtual void onMtpAvailable();				/* 0x811C9B86 */
	virtual void onMtpConnectionTimeout();			/* 0x811C9C92 */
	virtual void onMtpConnected();				/* 0x814098DC */
	virtual void onMtpDisconnected();			/* 0x811C9CAC */
	virtual void onMtpBusy();				/* 0x814098DC */
	virtual void onUsbDetected();				/* 0x811C9E02 */
	virtual void onHostReady();				/* 0x811C9EFA */
	virtual void onCmaDeactivated();			/* 0x811C9EE8 */

	SceUInt8 m_isConnected;					/* +4 */
	SceUInt8 m_pendingClose;				/* +5 */
};

static bool isCurrentActiveApp(const char *titleId)
{
	SceUInt8 status[0x80];
	int ret = sceAppMgrGetStatusByAppId(-4, status);
	if (ret >= 0)
		return (sce_paf_strcmp((const char *)(status + 12), titleId) == 0);
	if (ret != (int)0x80802012)
		sceClibPrintf(
			"[MTP %s] Error %s(%u): sceAppMgrGetStatusByAppId failed: 0x%x\n",
			"", "isCurrentActiveApp", 239, ret);
	return false;
}

/* 0x811C99E4 */
int shellMtpWiFiCreate(void)
{
	if (s_mtpEventHandler == NULL) {
		s_mtpEventHandler = new MtpEventHandler();
		if (s_mtpEventHandler != NULL)
			return mtpRegisterHandler(s_mtpEventHandler);
	}
	return 0;
}

/* 0x811C9A18 */
MtpEventHandler::MtpEventHandler()
	: m_isConnected(1), m_pendingClose(0)
{
	paf::job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x1000010E;
	mtpJobQueueInit(&opt);
}

/* 0x811C9A6C / 0x811C9A92 */
MtpEventHandler::~MtpEventHandler()
{
	mtpJobQueueFini();
}

/* 0x811C9ABE */
__attribute__((noinline)) int MtpEventHandler::SetCmaIconLock(SceUInt8 unlock)
{
	paf::Plugin *plugin = paf::Plugin::Find("applauncher_plugin");
	if (plugin == NULL)
		return -1;
	ApplauncherInterface *iface = static_cast<ApplauncherInterface *>(plugin->GetInterface(1));
	if (iface == NULL)
		return -1;

	paf::string titleId("NPXS10026");
	if (unlock != 0) {
		typedef void (*UnlockFn)(const paf::string *, int);
		reinterpret_cast<UnlockFn>(iface->func[4])(&titleId, 1);
	} else {
		typedef void (*LockFn)(const paf::string *);
		reinterpret_cast<LockFn>(iface->func[5])(&titleId);
	}
	return 0;
}

/* 0x811C9B86 */
void MtpEventHandler::onMtpAvailable()
{
	if (m_pendingClose == 0 && m_isConnected == 0)
		return;

	m_pendingClose = 0;
	if (mtpIsUsbError2Open() != 0 || mtpIsUsbError1Open() != 0) {
		m_pendingClose = 1;
	} else {
		mtpCloseBusyDialog();
		mtpCloseUsbErrorDialogs();
	}

	if (isCurrentActiveApp("NPXS10026"))
		return;

	paf::Plugin *topmenu = paf::Plugin::Find("topmenu_plugin");
	if (topmenu != NULL) {
		ShellPluginInterface *iface = static_cast<ShellPluginInterface *>(topmenu->GetInterface(1));
		if (iface != NULL) {
			typedef const char *(*GetActiveTitleFn)(void);
			const char *active = reinterpret_cast<GetActiveTitleFn>(iface->func[46])();
			if (active != NULL && sce_paf_strcmp(active, "NPXS10026") == 0)
				return;
		}
	}

	if (s_mtpDialogAllowed != 0) {
		s_mtpDialogAllowed = 0;
		SetCmaIconLock(1);
	}
}

/* 0x811C9C92 */
void MtpEventHandler::onMtpConnectionTimeout()
{
	if (m_isConnected != 0 && shellIsBooting() == 0) {
		mtpCloseBusyDialog();
		mtpShowUsbError1Dialog();
	}
}

/* 0x814098DC */
void MtpEventHandler::onMtpConnected()
{
}

/* 0x811C9CAC */
void MtpEventHandler::onMtpDisconnected()
{
	mtpCloseBusyDialog();
	mtpCloseUsbErrorDialogs();
	SetCmaIconLock(0);
}

/* 0x814098DC */
void MtpEventHandler::onMtpBusy()
{
}

/* 0x811C9CC2 */
bool toSkipOpenDialog(void)
{
	if (SceLibMtp_4C1B7DBB() == 2)
		return true;
	if (s_mtpDialogAllowed == 0)
		return true;
	if (mtpIsDialogSuppressed() != 0)
		return true;
	if (isCurrentActiveApp("NPXS10026") && mtpIsCmaActive() == 0)
		return true;
	if (isCurrentActiveApp("NPXS10015"))
		return true;

	SceUInt32 devInfo[16];
	sce_paf_memset(devInfo, 0, sizeof(devInfo));
	int ret = sceUdcdGetDeviceInfo(devInfo);
	if (ret >= 0)
		return ((devInfo[0] & devInfo[1]) == 0);

	sceClibPrintf(
		"[MTP %s] Error %s(%u): sceUdcdGetDeviceInfo failed: 0x%x\n",
		"", "toSkipOpenDialog", 284, ret);
	return false;
}

/* 0x811C9E02 */
void MtpEventHandler::onUsbDetected()
{
	m_isConnected = 0;
	if (shellIsBooting() != 0 || toSkipOpenDialog())
		return;

	if (isCurrentActiveApp("NPXS10026")) {
		m_isConnected = 1;
		mtpOpenBusyDialog();
		return;
	}

	paf::Plugin *topmenu = paf::Plugin::Find("topmenu_plugin");
	if (topmenu != NULL) {
		ShellPluginInterface *iface = static_cast<ShellPluginInterface *>(topmenu->GetInterface(1));
		if (iface != NULL) {
			typedef const char *(*GetActiveTitleFn)(void);
			const char *active = reinterpret_cast<GetActiveTitleFn>(iface->func[46])();
			if (active != NULL && sce_paf_strcmp(active, "NPXS10026") == 0) {
				m_isConnected = 1;
				mtpOpenBusyDialog();
				return;
			}
			typedef int (*IsHomeFn)(void);
			if (reinterpret_cast<IsHomeFn>(iface->func[27])() != 0) {
				m_isConnected = 1;
				mtpOpenBusyDialog();
				return;
			}
		}
	}
}

/* 0x811C9EE8 */
void MtpEventHandler::onCmaDeactivated()
{
	mtpCloseBusyDialog();
	SetCmaIconLock(0);
}

/* 0x811C9F0A */
static void mtpOnAccountLinkResult(const void *info, int result)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new MtpNotifyAccountLinkJob(info, result));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

/* 0x811C9EFA */
void MtpEventHandler::onHostReady()
{
	mtpStartAccountLinkCheck(reinterpret_cast<void (*)(const AccountLinkCheckResult *, void *)>(mtpOnAccountLinkResult), NULL);
}
