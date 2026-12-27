/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): PromotePkg job
 * (PROMOT, 0x81011DC8..0x81015D04).
 */
#include <scetypes.h>
#include <appmgr.h>
#include <common/char_encoding.h>
#include <common/main_thread_call_list.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <inputdevice/inputdevice.h>
#include <job/job.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <kernel/processmgr.h>
#include <thread/thread.h>
#include <plugin.h>
#include <rtc.h>
#include <std/math.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <timer/timer.h>
#include <widget/w_busyindicator.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text.h>
#include "npdrm_package/npdrm_package_internal.h"
#include <livespace_db/appinfo_sclient_g.h>
#include "fpkg_common.h"
#include "promote_job.h"

extern "C" {
int scePromoterUtilityDeletePkg(const char *titleId);
int scePromoterUtilityPromotePkg(const char *path, int sync);
int scePromoterUtilityUpdateLiveArea(const void *args);
int scePromoterUtilityGetState(int *state);
int scePromoterUtilityGetResult(int *result);
int ScePromoterUtil_395739DF(float *progress);
int ScePromoterUtil_D4E87DCB(const char *path);
int sceNpDrmInstallSetDefaultSlot(int slot);
int sceNpDrmInstallOpenDefault(const char *dirPath, uint32_t flags, int mode);
int sceNpDrmInstallSetThreadModeAlloc(int handle, void *workMem, uint32_t workSize,
				      uint32_t chunkSize, uint32_t numJobs, uint32_t flags);
}

#define FPKG_WID_TITLE				0xB9446302U
#define FPKG_WID_RESULT_TITLE			0x3014F891U
#define FPKG_WID_DETAIL_1			0x152FD145U
#define FPKG_WID_DETAIL_2			0x43032685U
#define FPKG_WID_DETAIL_3			0x45F554B5U
#define FPKG_WID_TEXT_STATE			0x161ED653U
#define FPKG_WID_PROGRESS_BAR			0x026B1BB7U
#define FPKG_WID_BUSY_INDICATOR			0xFE1DAB09U

#define FPKG_STR_SUCCEEDED			0x1A12CE52U
#define FPKG_STR_MSG_EXECUTING			0x25C494F5U
#define FPKG_STR_MSG_EXEC_PROMOTE		0x6A2BD2E3U
#define FPKG_STR_MSG_EXEC_EXPAND		0xDB4875D5U
#define FPKG_STR_MSG_CONF_CANCEL_INSTALL	0x8B1B18E9U

#define FPKG_EVENT_TEXT_READY			0x00100004
#define FPKG_EVENT_DECIDE			0x10000008

#define FPKG_PKG_HDR_BUF_SIZE			0x8000
#define FPKG_PKG_COPY_BUF_SIZE			0x10000
#define FPKG_PKG_WORK_BUF_SIZE			264704
#define FPKG_PKG_DATA_CHUNK_SIZE		0x40000
#define FPKG_PKG_WORK_MEM_SIZE			2560
#define FPKG_PKG_EXPAND_FLAGS_DEFAULT		75554U
#define FPKG_PKG_EXPAND_FLAGS_ALT		79650U
#define FPKG_APPMGR_WORKDIR_ID			202

#define FPKG_CONTENT_TYPE_PSP_START		6
#define FPKG_CONTENT_TYPE_PSX			7
#define FPKG_CONTENT_TYPE_PSP_EXTRA_START	14
#define FPKG_CONTENT_TYPE_PSP_EXTRA_END		17
#define FPKG_CONTENT_TYPE_VITA_APP		21
#define FPKG_CONTENT_TYPE_VITA_DLC		22
#define FPKG_CONTENT_TYPE_VITA_PATCH		23
#define FPKG_CONTENT_TYPE_VITA_PSM		24
#define FPKG_CONTENT_TYPE_VITA_THEME		31

static const uint32_t s_hideWidgetIds[5] = {
	FPKG_WID_TEXT_STATE,
	FPKG_WID_RESULT_TITLE,
	FPKG_WID_DETAIL_2,
	FPKG_WID_DETAIL_1,
	FPKG_WID_DETAIL_3
};

static int s_promoteProgress = -1;
static bool s_promoteCanceled = false;
static uint32_t s_mainThreadTick = 0;
static int s_batchNotifyTick = 0;

struct FpkgUpdateLiveAreaParam {
	char titleid[0x0C];
	char path[0x80];
};

static void OnMainThreadCall(void *userData);
static void CbBusyTextReady(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnOkButtonClose(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);
static void OnOkButtonNoop(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data);

struct GameUpdateCacheEntry {
	SceUInt64 networkTick;
	SceInt32 status;
	SceUInt32 flags;
};

int shellGameUpdateEnqueueCacheWrite(const char *titleId, const GameUpdateCacheEntry *entry,
				     int updateMask);

/* Records a patch availability status into the shell's update cache (0x81075018). */
int sceGameUpdateRecordCacheStatus(const char *titleId, SceInt32 status)
{
	GameUpdateCacheEntry entry;
	sceClibMemset(&entry, 0, sizeof(entry));

	if (status == 1) {
		entry.networkTick = 0;
	} else {
		SceRtcTick tick;
		sceRtcGetCurrentNetworkTick(&tick);
		entry.networkTick = tick.tick;
	}
	entry.status = status;
	return shellGameUpdateEnqueueCacheWrite(titleId, &entry, 3);
}

static paf::ui::BusyIndicator *FindBusyIndicator(paf::ui::Widget *root)
{
	if (root == NULL)
		return NULL;
	paf::ui::Widget *w = root->FindChild(paf::IDParam(FPKG_WID_BUSY_INDICATOR), 0);
	if (w != NULL && w->IsInherit(paf::ui::BusyIndicator::TypeName()))
		return static_cast<paf::ui::BusyIndicator *>(w);
	return NULL;
}

static paf::ui::ProgressBar *FindProgressBar(paf::ui::Widget *root)
{
	if (root == NULL)
		return NULL;
	paf::ui::Widget *w = root->FindChild(paf::IDParam(FPKG_WID_PROGRESS_BAR), 0);
	if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName()))
		return static_cast<paf::ui::ProgressBar *>(w);
	return NULL;
}

static void OnOkButtonNoop(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	(void)data;
}

static void OnOkButtonClose(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)self;
	(void)ev;
	(void)data;
	FpkgPromoteHideProgress();
}

void FpkgPromoteShowCancelDialog(void)
{
	if (g_fpkgPageProgress == NULL)
		return;
	const wchar_t *msg = g_fpkgPlugin->GetString(
		paf::IDParam(FPKG_STR_MSG_CONF_CANCEL_INSTALL));
	paf::wstring wmsg(msg != NULL ? msg : L"");
	if (FpkgShowCancelOkDialog(wmsg) == 4) {
		s_promoteCanceled = true;
		FpkgFooterEnableButton(2);
	}
}

void FpkgPromoteHideProgress(void)
{
	if (g_fpkgPageProgress != NULL) {
		paf::Timer *timer = new paf::Timer(350.0f, 0, 0, -1, NULL);
		g_fpkgPageProgress->Hide(0xff, timer, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		for (int i = 0; i < 5; i++) {
			paf::ui::Widget *w = g_fpkgPageProgress->FindChild(
				paf::IDParam(s_hideWidgetIds[i]), 0);
			if (w != NULL) {
				paf::Timer *t = new paf::Timer(350.0f, 0, 0, -1, NULL);
				w->Hide(0xff, t, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
			}
		}
		FpkgFooterClose(0.0f);
	}
	if (g_fpkgPageMain != NULL) {
		ScePafMisc_CAABF0B0(127, 350.0f);
		paf::Timer *timer = new paf::Timer(350.0f, 0, 0, -1, NULL);
		g_fpkgPageMain->Show(0xff, timer, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		paf::ui::Widget *top = FpkgViewStackTop(g_fpkgViewStack);
		if (top != NULL)
			ScePafWidget_A96A0B4A(top, -1);
	}
}

static void OnMainThreadCall(void *userData)
{
	(void)userData;
	if (++s_mainThreadTick % 60 == 0) {
		s_mainThreadTick = 0;
		int ret = sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
		if (ret < 0)
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceKernelPowerTick fialed:%x\n",
				      "FPKG", "PROMOT", "OnMainThreadCall", 85, ret);
	}
	if (++s_batchNotifyTick % 300 == 0) {
		s_batchNotifyTick = 0;
		FpkgBatchNotifyOngoing(s_promoteProgress);
	}
	paf::thread::Sleep(16);
}

static void CbBusyTextReady(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	paf::ui::BusyIndicator *busy = static_cast<paf::ui::BusyIndicator *>(data);
	if (busy != NULL) {
		paf::ui::Widget *text = static_cast<paf::ui::Widget *>(self);
		float width = text->GetSize(0)->extract_x();
		paf::math::v4 pos(width * -0.5f - 24.0f, 0.0f, 0.0f, 0.0f);
		busy->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		busy->Show(0xff, static_cast<paf::Timer *>(NULL), static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		busy->Start();
	}
	self->DeleteEventCallback(FPKG_EVENT_TEXT_READY, NULL, NULL);
}

void FpkgPromotePrepareBusy(const uint32_t *msgId)
{
	if (g_fpkgPageProgress == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sSceContent is NULL\n",
			      "FPKG", "PROMOT", "PrepareShowBusyIndicator", 332);
		return;
	}

	paf::thread::RMutex::main_thread_mutex.Lock();
	paf::ui::BusyIndicator *busy = g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_BUSY_INDICATOR), 0) != NULL &&
		g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_BUSY_INDICATOR), 0)->IsInherit(paf::ui::BusyIndicator::TypeName())
		? static_cast<paf::ui::BusyIndicator *>(g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_BUSY_INDICATOR), 0)) : NULL;
	paf::ui::Text *text = g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_TEXT_STATE), 0) != NULL &&
		g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_TEXT_STATE), 0)->IsInherit(paf::ui::Text::TypeName())
		? static_cast<paf::ui::Text *>(g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_TEXT_STATE), 0)) : NULL;
	if (text != NULL) {
		float width = 0.0f, height = 0.0f;
		bool wrap = false;
		text->SetEventCallback(FPKG_EVENT_TEXT_READY, CbBusyTextReady, busy);
		{
			paf::wstring reference(g_fpkgPlugin->GetString(paf::IDParam(FPKG_STR_MSG_EXEC_PROMOTE)));
			FpkgMeasureTextLayout(&reference, &width, &height, &wrap);
		}
		text->ChangeState(1, -1);
		text->SetSize(paf::math::v4(width, height, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
		text->SetLayoutAttribute(static_cast<paf::graph::TextLayoutAttribute>(13), wrap);
		text->SetString(paf::wstring(g_fpkgPlugin->GetString(paf::IDParam(*msgId))));
		text->Show(0xff, new paf::Timer(350.0f), static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	}
	paf::thread::RMutex::main_thread_mutex.Unlock();
}

int FpkgPromoteExecuteDeleteApp(const char *titleId)
{
	uint32_t msgId = FPKG_STR_MSG_EXECUTING;
	FpkgPromotePrepareBusy(&msgId);
	BatchNotifyStarted(0, titleId);
	s_promoteProgress = 1;
	FpkgBatchNotifyOngoing(1);

	int ret = scePromoterUtilityDeletePkg(titleId);
	if (ret != 0)
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) scePromoterUtilityDeletePkg failed (0x%08x)\n",
			      "FPKG", "PROMOT", "ExecuteDeleteApp", 275, ret);
	s_promoteProgress = 100;
	FpkgBatchNotifyOngoing(100);

	if (g_fpkgPageProgress != NULL) {
		paf::thread::RMutex::main_thread_mutex.Lock();
		paf::ui::BusyIndicator *busy = FindBusyIndicator(g_fpkgPageProgress);
		if (busy != NULL) {
			busy->Hide(0xff, static_cast<paf::Timer *>(NULL), static_cast<paf::ui::AnimCB>(NULL), 0.0f);
			busy->Stop();
		}

		paf::ui::Text *text = g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_TEXT_STATE), 0) != NULL &&
			g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_TEXT_STATE), 0)->IsInherit(paf::ui::Text::TypeName())
			? static_cast<paf::ui::Text *>(g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_TEXT_STATE), 0)) : NULL;
		if (text != NULL) {
			paf::wstring out;
			if (ret >= 0) {
				out = g_fpkgPlugin->GetString(paf::IDParam(FPKG_STR_SUCCEEDED));
			} else {
				paf::wstring msg, code;
				FpkgResolveErrorMessage(ret, &msg, &code);
				out = msg + L"\n" + code;
			}
			float width = 0.0f, height = 0.0f;
			bool wrap = false;
			FpkgMeasureTextLayout(&out, &width, &height, &wrap);
			text->SetSize(paf::math::v4(width, height, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
			text->SetLayoutAttribute(static_cast<paf::graph::TextLayoutAttribute>(13), wrap);
			text->SetString(out);
			text->Show(0xff, new paf::Timer(350.0f), static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		}
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
	sceKernelDelayThread(1000000);
	return ret;
}

static inline void UpdateStateText(paf::ui::Widget *textW, const uint32_t &msgId);

PromotePkg::PromotePkg(const paf::string &name, const paf::string &filePath,
		       bool isInstall, FpkgPromoteCallback callback,
		       FpkgPromoteReadCallback readCb)
	: paf::job::JobItem("PromotePkg", NULL),
	  m_result(0),
	  m_name(name),
	  m_filePath(filePath),
	  m_workDir("ux0:temp/fakepkg/expand"),
	  m_isInstall(isInstall),
	  m_workDirMounted(false),
	  m_removeWorkDir(false),
	  m_callback(callback),
	  m_readCb(readCb)
{
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));

	if (g_fpkgPageProgress != NULL) {
		paf::ui::Widget *stateW = g_fpkgPageProgress->FindChild(
			paf::IDParam(FPKG_WID_TEXT_STATE), 0);
		if (stateW != NULL)
			stateW->Hide(0.0f, 0.0f);

		paf::ui::Widget *titleW = g_fpkgPageProgress->FindChild(
			paf::IDParam(FPKG_WID_TITLE), 0);
		if (titleW != NULL) {
			paf::wstring wname;
			paf::common::Utf8ToUtf16(name, &wname, 0);
			titleW->SetString(wname);
		}

		paf::Timer *timer = new paf::Timer(350.0f, 0, 0, -1, NULL);
		g_fpkgPageProgress->Show(timer, static_cast<paf::ui::AnimCB>(NULL), 0.0f);

		paf::ui::Widget *btnCancel = FpkgFooterGetButton(2);
		if (btnCancel != NULL) {
			btnCancel->AddEventCallback(
				FPKG_EVENT_DECIDE,
				reinterpret_cast<paf::ui::HandlerCB>(FpkgPromoteShowCancelDialog),
				NULL);
			btnCancel->SetFocus(static_cast<paf::ui::Widget::SetFocusInfo *>(NULL));
			if (m_callback == NULL)
				FpkgFooterDisableButton(2);
		}
		paf::ui::Widget *btnOk = FpkgFooterGetButton(1);
		if (btnOk != NULL) {
			btnOk->AddEventCallback(FPKG_EVENT_DECIDE, OnOkButtonNoop, NULL);
			FpkgFooterEnableButton(1);
		}
	}

	if (g_fpkgPageMain != NULL && g_fpkgPageMain->m_meta_alpha >= 0.02f) {
		ScePafMisc_CAABF0B0(127, 350.0f);
		paf::Timer *timer = new paf::Timer(350.0f, 0, 0, -1, NULL);
		g_fpkgPageMain->Hide(0xff, timer, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		s_promoteCanceled = false;
	}

	s_promoteProgress = 0;
	paf::common::MainThreadCallList::Register(OnMainThreadCall, this);
	FpkgLockPsButton();
}

PromotePkg::~PromotePkg()
{
	paf::common::MainThreadCallList::Unregister(OnMainThreadCall, this);
	s_promoteProgress = -1;
	if (m_callback != NULL)
		m_callback(m_result, g_fpkgPageProgress, NULL, s_promoteCanceled);
	s_promoteCanceled = false;
}

static bool IsPspContentType(uint32_t type)
{
	return type == FPKG_CONTENT_TYPE_PSP_START ||
	       type == FPKG_CONTENT_TYPE_PSX ||
	       (type >= FPKG_CONTENT_TYPE_PSP_EXTRA_START &&
		type <= FPKG_CONTENT_TYPE_PSP_EXTRA_END);
}

static inline void UpdateStateText(paf::ui::Widget *textW, const uint32_t &msgId)
{
	const wchar_t *str = g_fpkgPlugin->GetString(paf::IDParam(msgId));
	paf::wstring msg(str != NULL ? str : L"");
	float w = 0.0f, h = 0.0f;
	bool wrap = false;
	FpkgMeasureTextLayout(&msg, &w, &h, &wrap);
	paf::math::v4 size(w, h, 0.0f, 0.0f);
	textW->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	static_cast<paf::ui::Text *>(textW)->SetLayoutAttribute(
		static_cast<paf::graph::TextLayoutAttribute>(13), wrap);
	textW->SetString(msg);
}

int32_t PromotePkg::Run()
{
	m_result = -1;
	if (m_filePath.empty()) {
		m_result = FpkgPromoteExecuteDeleteApp(m_name.c_str());
		return m_result;
	}

	uint8_t *hdrBuf = new uint8_t[FPKG_PKG_HDR_BUF_SIZE];
	if (hdrBuf == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) allocate failed\n",
			      "FPKG", "PROMOT", "Run", 386);
		return FPKG_ERROR_NO_MEMORY;
	}
	sce_paf_memset(hdrBuf, 0, FPKG_PKG_HDR_BUF_SIZE);

	paf::string filePath = m_filePath;
	uint64_t totalSize = 0;
	if (m_readCb != NULL) {
		int readRet = m_readCb(hdrBuf, 0, 0, FPKG_PKG_HDR_BUF_SIZE, &totalSize);
		if (readRet < 0) {
			delete[] hdrBuf;
			return readRet;
		}
	} else {
		SceUID fd = sceIoOpen(filePath.c_str(), SCE_O_RDONLY, 0);
		if (fd < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ****** sceIoOpen \"%s\" 0x%08x\n",
				      "FPKG", "PROMOT", "Run", 407, filePath.c_str(), fd);
			delete[] hdrBuf;
			return SCE_ERROR_ERRNO_ENOENT;
		}
		int readRet = sceIoRead(fd, hdrBuf, FPKG_PKG_HDR_BUF_SIZE);
		sceIoClose(fd);
		if (readRet < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoRead\n",
				      "FPKG", "PROMOT", "Run", 415);
			delete[] hdrBuf;
			return readRet;
		}
	}

	SceNpDrmPkgInfo pkgInfo;
	sce_paf_memset(&pkgInfo, 0, sizeof(pkgInfo));
	int ret = sceNpDrmInstallGetPkgInfo(&pkgInfo, hdrBuf, FPKG_PKG_HDR_BUF_SIZE);
	delete[] hdrBuf;
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmGetPackageInfo failed: 0x%08x\n",
			      "FPKG", "PROMOT", "Run", 427, ret);
		return ret;
	}

	FpkgBatchNotifyStartedContentId(static_cast<int>(pkgInfo.totalSize), pkgInfo.contentId);
	s_promoteProgress = 0;

	paf::string baseDir;
	bool needsMount = false;
	switch (pkgInfo.contentType) {
	case FPKG_CONTENT_TYPE_PSP_START:
	case FPKG_CONTENT_TYPE_PSX:
	case 14:
	case 15:
	case 16:
	case 17:
		baseDir = "ux0:pspemu/temp/fakepkg";
		needsMount = true;
		break;
	case FPKG_CONTENT_TYPE_VITA_APP:
	case FPKG_CONTENT_TYPE_VITA_DLC:
	case FPKG_CONTENT_TYPE_VITA_PATCH:
	case FPKG_CONTENT_TYPE_VITA_PSM:
	case FPKG_CONTENT_TYPE_VITA_THEME:
		baseDir = "ux0:temp/fakepkg/expand";
		break;
	default:
		baseDir = "ux0:temp/fakepkg/expand";
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) unknown content type\n",
			      "FPKG", "PROMOT", "Run", 471);
		break;
	}

	m_removeWorkDir = true;
	m_workDir = baseDir;
	if (needsMount) {
		sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
		int mret = sceAppMgrWorkDirMount(FPKG_APPMGR_WORKDIR_ID, m_mountPoint);
		if (mret != 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrWorkDirMount = 0x%08x(%d)\n",
				      "FPKG", "PROMOT", "Run", 491, mret, mret);
		} else {
			m_workDirMounted = true;
		}
	}

	paf::ui::ProgressBar *bar = NULL;
	if (pkgInfo.contentType == FPKG_CONTENT_TYPE_VITA_PATCH && m_readCb != NULL) {
		m_isInstall = true;
		paf::string pkgDir("ux0:/temp/fakepkg/pkg/");
		if (!paf::LocalFile::Exists(pkgDir.c_str())) {
			int cret = paf::Dir::CreateRecursive(pkgDir.c_str(), 6);
			if (cret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CresteRecursive(%s) = 0x%08x",
					      "FPKG", "PROMOT", "Run", 506, pkgDir.c_str(), cret);
				return cret;
			}
		}
		SceUID outFd = sceIoOpen(filePath.c_str(),
					 SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 6);
		if (outFd < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoOpen(%s) = 0x%08x",
				      "FPKG", "PROMOT", "Run", 514, filePath.c_str(), outFd);
			return outFd;
		}
		uint8_t *copyBuf = new uint8_t[FPKG_PKG_COPY_BUF_SIZE];
		if (copyBuf == NULL) {
			sceIoClose(outFd);
			return FPKG_ERROR_NO_MEMORY;
		}
		uint64_t remaining = totalSize;
		uint64_t offset = 0;
		while (remaining != 0) {
			if (s_promoteCanceled) {
				sceIoClose(outFd);
				delete[] copyBuf;
				return -2;
			}
			uint32_t chunk = (remaining >= FPKG_PKG_COPY_BUF_SIZE)
				? FPKG_PKG_COPY_BUF_SIZE
				: static_cast<uint32_t>(remaining);
			ret = m_readCb(copyBuf, static_cast<uint32_t>(offset),
				       static_cast<uint32_t>(offset >> 32), chunk, &totalSize);
			if (ret < 0) {
				sceIoClose(outFd);
				delete[] copyBuf;
				return ret;
			}
			int wret = sceIoWrite(outFd, copyBuf, chunk);
			if (wret < 0 || static_cast<uint32_t>(wret) != chunk) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoWrite = 0x%08x(%d)\n",
					      "FPKG", "PROMOT", "Run", 545, wret, wret);
				sceIoClose(outFd);
				delete[] copyBuf;
				return wret;
			}
			remaining -= chunk;
			offset += chunk;
		}
		sceIoClose(outFd);
		delete[] copyBuf;
	} else {
		if (g_fpkgPageProgress != NULL) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::ui::Widget *w = g_fpkgPageProgress->FindChild(
				paf::IDParam(FPKG_WID_TEXT_STATE), 0);
			if (w != NULL && w->IsInherit(paf::ui::Text::TypeName())) {
				UpdateStateText(w, FPKG_STR_MSG_EXEC_EXPAND);
				paf::Timer *t = new paf::Timer(350.0f, 0, 0, -1, NULL);
				w->Show(0xff, t, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
			}
			paf::ui::BusyIndicator *busy = FindBusyIndicator(g_fpkgPageProgress);
			if (busy != NULL) {
				busy->Hide(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
				busy->Stop();
			}
			paf::thread::RMutex::main_thread_mutex.Unlock();

			paf::thread::RMutex::main_thread_mutex.Lock();
			bar = FindProgressBar(g_fpkgPageProgress);
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}

		paf::string expandDir = baseDir + "/" + pkgInfo.titleId + "/";
		int rmRet = paf::Dir::RemoveRecursive(expandDir.c_str());
		if (rmRet < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive 0x%08x\n",
				      "FPKG", "PROMOT", "Run", 615, rmRet);
		}

		uint32_t openFlags = (g_fpkgDipsw159 != 0)
			? FPKG_PKG_EXPAND_FLAGS_ALT
			: FPKG_PKG_EXPAND_FLAGS_DEFAULT;
		sceNpDrmInstallSetDefaultSlot(2);
		int instFd = sceNpDrmInstallOpenDefault(expandDir.c_str(), openFlags, 6);
		if (instFd < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmInstallOpen = 0x%08x(%d)\n",
				      "FPKG", "PROMOT", "Run", 632, instFd, instFd);
			return instFd;
		}

		SceUID inFd = -1;
		uint64_t remaining = totalSize;
		if (m_readCb == NULL) {
			inFd = sceIoOpen(filePath.c_str(), SCE_O_RDONLY, 0);
			if (inFd < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoOpen = 0x%08x\n",
					      "FPKG", "PROMOT", "Run", 646, inFd);
				int cret = sceNpDrmInstallClose(instFd);
				if (cret < 0)
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmInstallClose = 0x%08x\n",
						      "FPKG", "PROMOT", "Run", 650, cret);
				return inFd;
			}
			SceOff endPos = sceIoLseek(inFd, 0, SCE_SEEK_END);
			SceOff startPos = sceIoLseek(inFd, 0, SCE_SEEK_SET);
			if (endPos < 0 || startPos < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoLseek = 0x%016llx, 0x%016llx\n",
					      "FPKG", "PROMOT", "Run", 662, endPos, startPos);
				int cret = sceNpDrmInstallClose(instFd);
				if (cret < 0)
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmInstallClose = 0x%08x\n",
						      "FPKG", "PROMOT", "Run", 666, cret);
				int clRet = sceIoClose(inFd);
				if (clRet < 0)
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoClose = 0x%08x\n",
						      "FPKG", "PROMOT", "Run", 672, clRet);
				return (endPos < 0) ? static_cast<int>(endPos) : static_cast<int>(startPos);
			}
			remaining = static_cast<uint64_t>(endPos);
		}

		float totalF = static_cast<float>(static_cast<double>(remaining));
		uint8_t *workBuf = new uint8_t[FPKG_PKG_WORK_BUF_SIZE];
		if (workBuf == NULL) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) memory alloc failed.\n",
				      "FPKG", "PROMOT", "Run", 691);
			int cret = sceNpDrmInstallClose(instFd);
			if (cret < 0)
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmInstallClose = 0x%08x\n",
					      "FPKG", "PROMOT", "Run", 695, cret);
			if (inFd >= 0) {
				int clRet = sceIoClose(inFd);
				if (clRet < 0)
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoClose = 0x%08x\n",
						      "FPKG", "PROMOT", "Run", 701, clRet);
			}
			return FPKG_ERROR_NO_MEMORY;
		}

		ret = sceNpDrmInstallSetThreadModeAlloc(
			instFd, workBuf + FPKG_PKG_DATA_CHUNK_SIZE,
			FPKG_PKG_WORK_MEM_SIZE, FPKG_PKG_DATA_CHUNK_SIZE, 5, NULL);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmInstallSetThreadMode = 0x%08x(%d)\n",
				      "FPKG", "PROMOT", "Run", 709, ret, ret);
			sceNpDrmInstallClose(instFd);
			if (m_readCb == NULL)
				sceIoClose(inFd);
			delete[] workBuf;
			return ret;
		}

		if (bar != NULL) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			bar->Show(350.0f, 0.0f);
			bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}

		uint64_t written = 0;
		int ioErr = rmRet;
		while (remaining != 0) {
			if (s_promoteCanceled) {
				sceNpDrmInstallClose(instFd);
				delete[] workBuf;
				if (m_readCb == NULL)
					sceIoClose(inFd);
				return -2;
			}
			uint32_t chunk = (remaining >= FPKG_PKG_DATA_CHUNK_SIZE)
				? FPKG_PKG_DATA_CHUNK_SIZE
				: static_cast<uint32_t>(remaining);
			if (m_readCb != NULL) {
				ioErr = m_readCb(workBuf, static_cast<uint32_t>(written),
						 static_cast<uint32_t>(written >> 32), chunk, &totalSize);
				if (ioErr < 0) {
					sceNpDrmInstallClose(instFd);
					delete[] workBuf;
					return ioErr;
				}
			} else {
				int rret = sceIoRead(inFd, workBuf, chunk);
				if (rret < 0 || static_cast<uint32_t>(rret) != chunk) {
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoRead = 0x%08x, size = %u\n",
						      "FPKG", "PROMOT", "Run", 755, rret, chunk);
					sceIoClose(inFd);
					sceNpDrmInstallClose(instFd);
					delete[] workBuf;
					return rret;
				}
				ioErr = rret;
			}

			s_promoteProgress = static_cast<int>(sce_paf_ceilf(
				static_cast<float>(static_cast<double>(written * 80)) / totalF));
			FpkgBatchNotifyOngoing(s_promoteProgress);

			uint32_t left = chunk;
			uint32_t off = 0;
			do {
				int wret = sceNpDrmInstallWrite(instFd, workBuf + off, left);
				if (wret < 0) {
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmInstallWrite = 0x%08x(%d)\n",
						      "FPKG", "PROMOT", "Run", 785, wret, wret);
					sceNpDrmInstallClose(instFd);
					if (m_readCb == NULL)
						sceIoClose(inFd);
					delete[] workBuf;
					return wret;
				}
				off += static_cast<uint32_t>(wret);
				left -= static_cast<uint32_t>(wret);
				s_promoteProgress = static_cast<int>(sce_paf_ceilf(
					static_cast<float>(static_cast<double>((written + off) * 80)) / totalF));
			} while (off < chunk);

			remaining -= chunk;
			written += chunk;
			if (bar != NULL) {
				paf::thread::RMutex::main_thread_mutex.Lock();
				bar->SetValue(static_cast<float>(s_promoteProgress), true,
					      paf::ui::ProgressBar::BAR_FORE);
				paf::thread::RMutex::main_thread_mutex.Unlock();
			}
			s_promoteProgress = static_cast<int>(sce_paf_ceilf(
				static_cast<float>(static_cast<double>(written * 80)) / totalF));
			FpkgBatchNotifyOngoing(s_promoteProgress);
		}

		if (m_readCb == NULL) {
			int clRet = sceIoClose(inFd);
			if (clRet < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoClose = 0x%08x(%d)\n",
					      "FPKG", "PROMOT", "Run", 832, clRet, clRet);
				if (ioErr >= 0)
					ioErr = clRet;
			}
		}
		int cret = sceNpDrmInstallClose(instFd);
		if (cret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmInstallClose = 0x%08x(%d)\n",
				      "FPKG", "PROMOT", "Run", 841, cret, cret);
			if (ioErr >= 0)
				ioErr = cret;
		}
		delete[] workBuf;
		if (ioErr < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) close = 0x%08x(%d)\n",
				      "FPKG", "PROMOT", "Run", 853, ioErr, ioErr);
			return ioErr;
		}
		if (bar != NULL) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::Timer *t = new paf::Timer(350.0f, 0, 0, -1, NULL);
			bar->Hide(0xff, t, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
	}

	if (m_workDirMounted) {
		int uret = sceAppMgrUmount(m_mountPoint);
		if (uret != 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrUmount = 0x%08x(%d)\n",
				      "FPKG", "PROMOT", "Run", 871, uret, uret);
		} else {
			m_workDirMounted = false;
		}
	}

	if (g_fpkgPageProgress != NULL) {
		uint32_t promoteMsg = FPKG_STR_MSG_EXEC_PROMOTE;
		FpkgPromotePrepareBusy(&promoteMsg);
	}

	if (pkgInfo.contentType == FPKG_CONTENT_TYPE_VITA_PATCH) {
		FpkgUpdateLiveAreaParam param;
		sce_paf_memset(&param, 0, sizeof(param));
		sce_paf_strncpy(param.titleid, pkgInfo.titleId, sizeof(param.titleid));
		sce_paf_strncpy(param.path, filePath.c_str(), sizeof(param.path));
		ret = scePromoterUtilityUpdateLiveArea(&param);
		if (ret != 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) scePromoterUtilityUpdateLiveArea failed (0x%08x) - %s\n",
				      "FPKG", "PROMOT", "Run", 900, ret, filePath.c_str());
			return ret;
		}
	} else {
		sceGameUpdateRecordCacheStatus(pkgInfo.titleId, 1);
		paf::string promotePath = baseDir + "/" + pkgInfo.titleId;
		if (pkgInfo.contentType == FPKG_CONTENT_TYPE_VITA_THEME)
			ret = ScePromoterUtil_D4E87DCB(promotePath.c_str());
		else
			ret = scePromoterUtilityPromotePkg(promotePath.c_str(), 0);
		if (ret != 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) scePromoterUtilityPromotePkg failed (0x%08x) - %s(0x%04x)\n",
				      "FPKG", "PROMOT", "Run", 921, ret,
				      promotePath.c_str(), pkgInfo.contentType);
			return ret;
		}

		if (bar != NULL) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			bar->Show(350.0f, 0.0f);
			bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}

		int state = 1;
		int waitSecs = 0;
		do {
			ret = scePromoterUtilityGetState(&state);
			if (ret != 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) scePromoterUtilityGetState failed (0x%08x)\n",
					      "FPKG", "PROMOT", "Run", 944, ret);
				return ret;
			}
			waitSecs++;
			if (waitSecs >= 180) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) WARRING: Promote is no progress for a log time.\n",
					      "FPKG", "PROMOT", "Run", 949);
			}
			sceKernelDelayThread(1000000);
			float pval = 0.0f;
			if (state != 0 && ScePromoterUtil_395739DF(&pval) == 0) {
				if (pval != 0.0f)
					waitSecs = 0;
				if (bar != NULL) {
					paf::thread::RMutex::main_thread_mutex.Lock();
					bar->SetValue(pval, true, paf::ui::ProgressBar::BAR_FORE);
					paf::thread::RMutex::main_thread_mutex.Unlock();
				}
				s_promoteProgress = (20 * static_cast<int>(pval)) / 100 + 80;
				FpkgBatchNotifyOngoing(s_promoteProgress);
			}
		} while (state != 0);

		if (bar != NULL) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			bar->SetValue(100.0f, true, paf::ui::ProgressBar::BAR_FORE);
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
		sceKernelDelayThread(1000000);
		if (bar != NULL) {
			paf::thread::RMutex::main_thread_mutex.Lock();
			paf::Timer *t = new paf::Timer(350.0f, 0, 0, -1, NULL);
			bar->Hide(0xff, t, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
			paf::thread::RMutex::main_thread_mutex.Unlock();
		}
	}

	s_promoteProgress = 100;
	FpkgBatchNotifyOngoing(100);
	int finalRes = 0;
	ret = scePromoterUtilityGetResult(&finalRes);
	if (ret != 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) scePromoterUtilityGetResult failed (0x%08x)\n",
			      "FPKG", "PROMOT", "Run", 1006, ret);
		return ret;
	}
	m_result = finalRes;
	return finalRes;
}

void PromotePkg::Finish(int32_t result)
{
	sceClibPrintf("[%4s/%6s: %-26s] result = 0x%08x\n",
		      "FPKG", "PROMOT", "Finish", result);
	m_result = result;
	if (m_removeWorkDir) {
		if (!m_workDirMounted) {
			sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
			int mret = sceAppMgrWorkDirMount(FPKG_APPMGR_WORKDIR_ID, m_mountPoint);
			if (mret != 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrWorkDirMount = 0x%08x(%d)\n",
					      "FPKG", "PROMOT", "Finish", 1033, mret, mret);
			} else {
				m_workDirMounted = true;
			}
		}
		int rret = paf::Dir::RemoveRecursive(m_workDir.c_str());
		if (rret < 0)
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive 0x%08x, path = %s\n",
				      "FPKG", "PROMOT", "Finish", 1037, rret, m_workDir.c_str());
		if (paf::Dir::IsDirectory("ux0:temp/fakepkg")) {
			rret = paf::Dir::RemoveRecursive("ux0:temp/fakepkg");
			if (rret < 0)
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive 0x%08x, path = %s\n",
					      "FPKG", "PROMOT", "Finish", 1042, rret, "ux0:temp/fakepkg");
		}
	}
	if (m_workDirMounted) {
		int uret = sceAppMgrUmount(m_mountPoint);
		if (uret != 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceAppMgrUmount = 0x%08x(%d)\n",
				      "FPKG", "PROMOT", "Finish", 1052, uret, uret);
		} else {
			m_workDirMounted = false;
		}
	}
	if (m_isInstall) {
		int rret = paf::Dir::RemoveRecursive(m_filePath.c_str());
		if (rret < 0)
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive 0x%08x\n",
				      "FPKG", "PROMOT", "Finish", 1061, rret);
	}
	FpkgUnlockPsButton();

	if (g_fpkgPageProgress == NULL)
		return;

	paf::ui::BusyIndicator *busy = FindBusyIndicator(g_fpkgPageProgress);
	if (busy != NULL) {
		busy->Hide(0xff, NULL, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		busy->Stop();
	}
	paf::ui::ProgressBar *bar = FindProgressBar(g_fpkgPageProgress);
	if (bar != NULL) {
		paf::Timer *t = new paf::Timer(350.0f, 0, 0, -1, NULL);
		bar->Hide(0xff, t, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	}

	paf::ui::Widget *textW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_TEXT_STATE), 0);
	if (textW != NULL) {
		if (result == 0) {
			UpdateStateText(textW, FPKG_STR_SUCCEEDED);
		} else if (result == -2) {
			if (m_callback == NULL) {
				FpkgPromoteHideProgress();
				return;
			}
		} else {
			paf::wstring msg, code;
			FpkgResolveErrorMessage(result, &msg, &code);
			paf::wstring out = msg + L"\n" + code;
			float w = 0.0f, h = 0.0f;
			bool wrap = false;
			FpkgMeasureTextLayout(&out, &w, &h, &wrap);
			paf::math::v4 size(w, h, 0.0f, 0.0f);
			textW->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			static_cast<paf::ui::Text *>(textW)->SetLayoutAttribute(
				static_cast<paf::graph::TextLayoutAttribute>(13), wrap);
			textW->SetString(out);
		}
		if (result != -2) {
			paf::Timer *t = new paf::Timer(350.0f, 0, 0, -1, NULL);
			textW->Show(0xff, t, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
		}
	}

	paf::ui::Widget *btnOk = FpkgFooterGetButton(1);
	if (btnOk != NULL) {
		btnOk->DeleteEventCallback(FPKG_EVENT_DECIDE, NULL, NULL);
		btnOk->AddEventCallback(FPKG_EVENT_DECIDE, OnOkButtonClose, NULL);
		if (m_callback == NULL) {
			FpkgFooterEnableButton(1);
			FpkgFooterDisableButton(2);
		}
	}
}
