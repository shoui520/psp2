/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): batch package
 * install / uninstall and savedata import / format / restore orchestration.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common/char_encoding.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
extern "C" {
#include <sbl/npdrmpackage.h>
}
#include <std/list>
#include <std/string>
#include <framework.h>
#include <timer/timer.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_file_list.h>
#include "fpkg_common.h"
#include "promote_job.h"

#define FPKG_ERROR_INVALID_LIST_FILE		((int)0x80106B01)
#define FPKG_ERROR_EMPTY_LIST_FILE		((int)0x80106B02)
#define FPKG_ERROR_LIST_NOT_IN_HOST0		((int)0x80106B03)
#define FPKG_ERROR_ALLOC_FAILED			((int)0x80106B55)
#define FPKG_ERROR_ERRNO_EPERM			((int)0x80010001)
#define FPKG_ERROR_ERRNO_ENOENT			((int)0x80010002)
#define FPKG_ERROR_ERRNO_ENOMEM			((int)0x8001000C)
#define FPKG_ERROR_TITLE_NOT_FOUND_LSDB		((int)0x80103A07)
#define FPKG_ERROR_TITLE_NOT_FOUND_APPDB	((int)0x80101005)
#define FPKG_ERROR_INVALID_PACKAGE_FILE		((int)0x80871003)
#define FPKG_ERROR_TITLE_RUNNING		((int)0x80AF5041)

#define FPKG_TIMER_BATCH_STEP			0x01000000
#define RCO_STR_PROGRESS_COUNTER		0xE42D506FU

#define FPKG_LIST_READ_CHUNK			0x80000
#define FPKG_MAX_STATUS_TEXT_LEN		63
#define FPKG_TRUNCATE_KEEP_LEN			60

enum FpkgBatchMode {
	FPKG_BATCH_MODE_NONE = -1,
	FPKG_BATCH_MODE_PKG_INSTALL = 0,
	FPKG_BATCH_MODE_PKG_UNINSTALL = 1,
	FPKG_BATCH_MODE_SAVEDATA_INSTALL = 2,
	FPKG_BATCH_MODE_SAVEDATA_FORMAT = 3
};

struct FpkgBatchErrorEntry {
	int code;
	const char *message;
};

struct FpkgBatchResultEntry {
	paf::string path;
	int result;

	FpkgBatchResultEntry(const paf::string &p, int r) : path(p), result(r) {}
};

static const FpkgBatchErrorEntry s_batchErrorTable[] = {
	{ FPKG_ERROR_ERRNO_EPERM, "Permission denied." },
	{ FPKG_ERROR_ERRNO_ENOENT, "File not found." },
	{ FPKG_ERROR_TITLE_NOT_FOUND_LSDB, "Title ID is not found." },
	{ FPKG_ERROR_TITLE_NOT_FOUND_APPDB, "Title ID is not found." },
	{ FPKG_ERROR_INVALID_PACKAGE_FILE, "Invalid package file." },
	{ FPKG_ERROR_TITLE_RUNNING, "This title is running." },
	{ 0, "terminate." }
};

static bool s_batchPrepared = false;
static int s_batchTotal = 0;
static int s_batchIndex = 0;
static bool s_batchStarted = false;
static int s_batchMode = FPKG_BATCH_MODE_NONE;

static paf::string s_currentPath;
static paf::list<paf::string> s_pendingPaths;
static paf::list<FpkgBatchResultEntry> s_succeededList;
static paf::list<FpkgBatchResultEntry> s_failedList;
static paf::string s_uninstallTitleId;

static int BatchPromoteCurrentRead(paf::ui::Widget *progressPage);
static int BatchUninstallCurrent(void);

static void TruncateStatusText(paf::string *text)
{
	if (text != NULL && text->size() > FPKG_MAX_STATUS_TEXT_LEN) {
		text->erase(FPKG_TRUNCATE_KEEP_LEN, paf::string::npos);
		text->append("...");
	}
}

static int BatchNotifyFinished(int errCode, const char *message)
{
	if (!s_batchPrepared) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** not prepared *****\n",
			      "FPKG", "BATUTL", "Finished", 368);
		return 0;
	}

	paf::string text;
	if (message != NULL)
		text = message;
	else if (errCode != 0)
		text = "Failed!";
	else
		text = "Succeeded!";

	for (int i = 0; s_batchErrorTable[i].code != 0; i++) {
		if (s_batchErrorTable[i].code == errCode) {
			if (s_batchErrorTable[i].message != NULL)
				text = s_batchErrorTable[i].message;
			break;
		}
	}

	TruncateStatusText(&text);

	int ret;
	switch (s_batchMode) {
	case FPKG_BATCH_MODE_PKG_INSTALL:
		ret = sceNpDrmPackageInstallFinished(errCode, text.c_str(), text.size());
		break;
	case FPKG_BATCH_MODE_PKG_UNINSTALL:
		ret = sceNpDrmPackageUninstallFinished(errCode, text.c_str(), text.size());
		break;
	case FPKG_BATCH_MODE_SAVEDATA_INSTALL:
		ret = sceNpDrmSaveDataInstallFinished(errCode, text.c_str(), text.size());
		break;
	case FPKG_BATCH_MODE_SAVEDATA_FORMAT:
		ret = sceNpDrmSaveDataFormatFinished(errCode, text.c_str(), text.size());
		break;
	default:
		ret = sceNpDrmPackageInstallFinished(errCode, text.c_str(), text.size());
		break;
	}

	if (ret != 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmXxxFinished = 0x%08x(%d), mode = %d\n",
			      "FPKG", "BATUTL", "Finished", 411, ret, ret, s_batchMode);
	} else {
		s_batchStarted = false;
	}
	sce_paf_printf_dummy();
	return ret;
}

int BatchNotifyStarted(int kind, const char *message)
{
	(void)kind;
	if (!s_batchPrepared) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** not prepared *****\n",
			      "FPKG", "BATUTL", "Started", 251);
		return 0;
	}

	paf::string text;
	if (message != NULL)
		text = message;
	else
		text = "";

	unsigned int index = (unsigned int)s_batchIndex | 0x80000000U;
	TruncateStatusText(&text);

	int ret;
	switch (s_batchMode) {
	case FPKG_BATCH_MODE_PKG_INSTALL:
		ret = sceNpDrmPackageInstallStarted(index, 0, text.c_str(), text.size());
		break;
	case FPKG_BATCH_MODE_PKG_UNINSTALL:
		ret = sceNpDrmPackageUninstallStarted(index, 0, text.c_str(), text.size());
		break;
	case FPKG_BATCH_MODE_SAVEDATA_INSTALL:
		ret = sceNpDrmSaveDataInstallStarted(index, 0, text.c_str(), text.size());
		break;
	case FPKG_BATCH_MODE_SAVEDATA_FORMAT:
		ret = sceNpDrmSaveDataFormatStarted(index, 0, text.c_str(), text.size());
		break;
	default:
		ret = sceNpDrmPackageInstallStarted(index, 0, text.c_str(), text.size());
		break;
	}

	if (ret != 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmXxxStarted = 0x%08x(%d), mode = %d\n",
			      "FPKG", "BATUTL", "Started", 295, ret, ret, s_batchMode);
	} else {
		s_batchStarted = true;
	}
	sce_paf_printf_dummy();
	return ret;
}

static void BatchClear(void)
{
	s_batchMode = FPKG_BATCH_MODE_NONE;
	s_batchPrepared = false;
	s_batchIndex = 0;
	s_currentPath.assign(NULL, 0);
	s_pendingPaths.clear();
	s_succeededList.clear();
	s_failedList.clear();
	s_uninstallTitleId.assign(NULL, 0);
	s_batchTotal = 0;
}

int FpkgBatchNotifyStartedContentId(int kind, const char *contentId)
{
	if (!s_batchPrepared) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** not prepared *****\n",
			      "FPKG", "BATUTL", "Started", 311);
		return 0;
	}

	char buf[0x31];
	sce_paf_memset(buf, 0, sizeof(buf));
	for (int i = 0; i < 0x30; i++)
		buf[i] = contentId[i];
	return BatchNotifyStarted(kind, buf);
}

int FpkgBatchNotifyOngoing(int percent)
{
	if (!s_batchPrepared) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** not prepared *****\n",
			      "FPKG", "BATUTL", "Ongoing", 332);
		return 0;
	}
	if (percent < 0 || percent > 100)
		return 0;

	int ret;
	switch (s_batchMode) {
	case FPKG_BATCH_MODE_PKG_INSTALL:
		ret = sceNpDrmPackageInstallOngoing(s_batchIndex, percent);
		break;
	case FPKG_BATCH_MODE_PKG_UNINSTALL:
		ret = sceNpDrmPackageUninstallOngoing(s_batchIndex, percent);
		break;
	case FPKG_BATCH_MODE_SAVEDATA_INSTALL:
		ret = sceNpDrmSaveDataInstallOngoing(s_batchIndex, percent);
		break;
	case FPKG_BATCH_MODE_SAVEDATA_FORMAT:
		ret = sceNpDrmSaveDataFormatOngoing(s_batchIndex, percent);
		break;
	default:
		ret = sceNpDrmPackageInstallOngoing(s_batchIndex, percent);
		break;
	}

	if (ret != 0)
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceNpDrmXxxOngoing = 0x%08x(%d), mode = %d\n",
			      "FPKG", "BATUTL", "Ongoing", 352, ret, ret, s_batchMode);
	sce_paf_printf_dummy();
	return ret;
}

static void BatchPromotePrintDebug(void)
{
	paf::string path("");

	sceClibPrintf("[%4s/%6s: %-26s] **************** PKG INSTALLER ****************\n",
		      "FPKG", "BATUTL", "BatchPromotePrintDebug");
	sceClibPrintf("[%4s/%6s: %-26s] SUCCESSFUL : %d\n",
		      "FPKG", "BATUTL", "BatchPromotePrintDebug", (int)s_succeededList.size());
	for (paf::list<FpkgBatchResultEntry>::iterator it = s_succeededList.begin();
	     it != s_succeededList.end(); ++it) {
		path = it->path;
		sceClibPrintf("[%4s/%6s: %-26s]     0x%08x [%s]\n",
			      "FPKG", "BATUTL", "BatchPromotePrintDebug",
			      it->result, path.c_str());
	}

	sceClibPrintf("[%4s/%6s: %-26s] FAILED     : %d\n",
		      "FPKG", "BATUTL", "BatchPromotePrintDebug", (int)s_failedList.size());
	for (paf::list<FpkgBatchResultEntry>::iterator it = s_failedList.begin();
	     it != s_failedList.end(); ++it) {
		path = it->path;
		sceClibPrintf("[%4s/%6s: %-26s]     0x%08x [%s]\n",
			      "FPKG", "BATUTL", "BatchPromotePrintDebug",
			      it->result, path.c_str());
	}

	if (s_pendingPaths.size() != 0) {
		sceClibPrintf("[%4s/%6s: %-26s] INCOMPLETE : %d\n",
			      "FPKG", "BATUTL", "BatchPromotePrintDebug",
			      (int)s_pendingPaths.size());
		for (paf::list<paf::string>::iterator it = s_pendingPaths.begin();
		     it != s_pendingPaths.end(); ++it) {
			path = *it;
			sceClibPrintf("[%4s/%6s: %-26s]     ---------- [%s]\n",
				      "FPKG", "BATUTL", "BatchPromotePrintDebug",
				      path.c_str());
		}
	}

	sceClibPrintf("[%4s/%6s: %-26s] ***********************************************\n",
		      "FPKG", "BATUTL", "BatchPromotePrintDebug");
}

static void BatchAllFinished(void)
{
	if (!s_batchPrepared) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ***** not prepared *****\n",
			      "FPKG", "BATUTL", "AllFinished", 427);
		return;
	}

	char buf[0x40];
	int errCode = 0;
	if (s_failedList.size() != 0) {
		errCode = s_failedList.front().result;
		sce_paf_snprintf(buf, sizeof(buf), "%d files failed!", (int)s_failedList.size());
	} else {
		sce_paf_snprintf(buf, sizeof(buf), "%d files suceeded!", (int)s_succeededList.size());
	}
	BatchNotifyFinished(errCode, buf);
}

static void OnBatchNextTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	BatchPromoteCurrentRead(static_cast<paf::ui::Widget *>(userdata));
}

static void OnBatchUninstallTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	BatchUninstallCurrent();
}

static void OnBatchSavedataFinishTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	BatchPromotePrintDebug();
	BatchClear();
	paf::Framework::Instance()->RequestShutdown();
}

static void OnBatchPromoteDone(int errCode, paf::ui::Widget *progressPage, int unused, void *userdata)
{
	(void)unused;
	if (errCode != 0)
		s_failedList.push_back(FpkgBatchResultEntry(s_currentPath, errCode));
	else
		s_succeededList.push_back(FpkgBatchResultEntry(s_currentPath, 0));

	if (!s_batchStarted)
		BatchNotifyStarted(0, NULL);

	s_batchIndex++;
	s_batchStarted = false;

	if (progressPage != NULL) {
		progressPage->SetTimerListener(
			FPKG_TIMER_BATCH_STEP,
			1000.0f,
			new paf::ui::EventCBListener(OnBatchNextTimer, userdata));
	} else {
		BatchPromoteCurrentRead(NULL);
	}
}

static void OnBatchUninstallDone(int errCode, void *userData)
{
	(void)userData;
	if (errCode != 0)
		s_failedList.push_back(FpkgBatchResultEntry(s_currentPath, errCode));
	else
		s_succeededList.push_back(FpkgBatchResultEntry(s_currentPath, 0));

	BatchAllFinished();
	paf::Framework::Instance()->RequestShutdown();
}

static void OnBatchSavedataDone(int errCode, const char *path, const char *titleId, int *targetUid)
{
	int finalErr = errCode;
	FpkgProgressStopTimer();
	FpkgProgressSetResult(finalErr);

	paf::wstring detailMsg;
	FpkgFormatSavedataResult(finalErr, titleId, targetUid, &detailMsg, &finalErr);
	paf::string detail;
	paf::common::Utf16ToUtf8(detailMsg, &detail);
	BatchNotifyFinished(finalErr, detail.size() == 0 ? NULL : detail.c_str());

	if (finalErr < 0)
		s_failedList.push_back(FpkgBatchResultEntry(s_currentPath, finalErr));
	else
		s_succeededList.push_back(FpkgBatchResultEntry(s_currentPath, finalErr));

	FpkgUnlockPsButton();
	paf::ui::Widget *progressPage = FpkgGetProgressPage();
	if (progressPage != NULL) {
		progressPage->SetTimerListener(
			FPKG_TIMER_BATCH_STEP,
			1000.0f,
			new paf::ui::EventCBListener(OnBatchSavedataFinishTimer, NULL));
	} else {
		paf::thread::Sleep(1000);
		BatchPromotePrintDebug();
		BatchClear();
		paf::Framework::Instance()->RequestShutdown();
	}
}

static int BatchPromoteCurrentRead(paf::ui::Widget *progressPage)
{
	if (s_pendingPaths.size() == 0) {
		BatchAllFinished();
		BatchPromotePrintDebug();
		s_pendingPaths.clear();
		s_succeededList.clear();
		s_failedList.clear();
		paf::Framework::Instance()->RequestShutdown();
		return 0;
	}

	s_currentPath = s_pendingPaths.front();
	s_pendingPaths.pop_front();

	paf::string prefix = s_currentPath.substr(0, 6);
	if (prefix != "host0:") {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid package path : [%s]\n",
			      "FPKG", "BATUTL", "BatchPromoteCurrentRead",
			      976, s_currentPath.c_str());
		s_failedList.push_back(
			FpkgBatchResultEntry(s_currentPath, FPKG_ERROR_INVALID_PATH));
		if (!s_batchStarted)
			BatchNotifyStarted(0, NULL);
		s_batchIndex++;
		s_batchStarted = false;
		if (progressPage != NULL) {
			progressPage->SetTimerListener(
				FPKG_TIMER_BATCH_STEP,
				1000.0f,
				new paf::ui::EventCBListener(OnBatchNextTimer, NULL));
		} else {
			BatchPromoteCurrentRead(NULL);
		}
		return 0;
	}

	paf::string fileName("");
	const char *sep = sce_paf_strrchr(s_currentPath.c_str(), '/');
	if (sep == NULL)
		sep = sce_paf_strrchr(s_currentPath.c_str(), '\\');
	if (sep != NULL)
		fileName = sep + 1;
	else
		fileName = s_currentPath;

	if (progressPage != NULL) {
		paf::ui::Widget *counter = progressPage->FindChild(
			paf::IDParam(RCO_STR_PROGRESS_COUNTER), 0);
		if (counter != NULL) {
			wchar_t textBuf[64];
			sce_paf_swprintf(textBuf, 63, L"(%d/%d)", s_batchIndex + 1, s_batchTotal);
			paf::wstring wtext(textBuf);
			counter->SetString(wtext);
			if (s_batchIndex == 0) {
				paf::Timer *timer = new paf::Timer();
				timer->InitTimer(350.0f, 0, 0, -1, NULL);
				counter->Show(timer, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
			}
		}
	}

	paf::common::SharedPtr<paf::job::JobItem> job(
		static_cast<paf::job::JobItem *>(
			new PromotePkg(fileName, s_currentPath, false,
				       reinterpret_cast<FpkgPromoteCallback>(OnBatchPromoteDone),
				       NULL)));
	paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST)->Enqueue(job);
	return 0;
}

static int BatchPromoteReadList(const paf::string &listPath)
{
	paf::string prefix = listPath.substr(0, 6);
	if (prefix != "host0:") {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid package list file : [%s]\n",
			      "FPKG", "BATUTL", "BatchPromoteReadList", 712, listPath.c_str());
		BatchNotifyStarted(0, NULL);
		BatchNotifyFinished(FPKG_ERROR_LIST_NOT_IN_HOST0,
				    "The package list file must be placed in host0!");
		return FPKG_ERROR_ERRNO_ENOENT;
	}

	char *buf = new char[FPKG_LIST_READ_CHUNK + 1];
	if (buf == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Allocate failed size:[%d]\n",
			      "FPKG", "BATUTL", "BatchPromoteReadList", 725, FPKG_LIST_READ_CHUNK);
		BatchNotifyStarted(0, NULL);
		BatchNotifyFinished(FPKG_ERROR_ERRNO_ENOMEM, "Out of memory!");
		return FPKG_ERROR_ERRNO_ENOMEM;
	}

	SceUID fd = sceIoOpen(listPath.c_str(), SCE_O_RDONLY, 0);
	if (fd < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoOpen \"%s\" 0x%x\n",
			      "FPKG", "BATUTL", "BatchPromoteReadList", 737, listPath.c_str(), fd);
		BatchNotifyStarted(0, NULL);
		BatchNotifyFinished(FPKG_ERROR_INVALID_LIST_FILE,
				    "The package list file is invalid!");
		delete[] buf;
		return fd;
	}

	SceSSize bytesRead = sceIoRead(fd, buf, FPKG_LIST_READ_CHUNK);
	if (bytesRead < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoRead(%s) = 0x%08x\n",
			      "FPKG", "BATUTL", "BatchPromoteReadList", 751,
			      listPath.c_str(), bytesRead);
		BatchNotifyStarted(0, NULL);
		BatchNotifyFinished(FPKG_ERROR_INVALID_LIST_FILE,
				    "The package list file is invalid!");
		sceIoClose(fd);
		delete[] buf;
		return bytesRead;
	}

	buf[bytesRead] = '\0';
	paf::string pending("");
	while (bytesRead > 0) {
		pending.append(buf);
		for (;;) {
			size_t nl = pending.find("\n");
			if (nl == paf::string::npos)
				break;
			paf::string line = pending.substr(0, nl);
			pending.erase(0, nl + 1);
			for (;;) {
				size_t cr = line.find("\r");
				if (cr == paf::string::npos)
					break;
				line.erase(cr, 1);
			}
			if (line.size() != 0 && line[0] != '#')
				s_pendingPaths.push_back(line);
		}
		bytesRead = sceIoRead(fd, buf, FPKG_LIST_READ_CHUNK);
		if (bytesRead < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoRead(%s) = 0x%08x\n",
				      "FPKG", "BATUTL", "BatchPromoteReadList", 795,
				      listPath.c_str(), bytesRead);
			BatchNotifyStarted(0, NULL);
			BatchNotifyFinished(FPKG_ERROR_INVALID_LIST_FILE,
					    "The package list file is invalid!");
			sceIoClose(fd);
			delete[] buf;
			return bytesRead;
		}
		buf[bytesRead] = '\0';
	}

	if (pending.size() != 0 && pending[0] != '#')
		s_pendingPaths.push_back(pending);

	sceIoClose(fd);
	delete[] buf;

	if (s_pendingPaths.size() == 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) No package!!\n",
			      "FPKG", "BATUTL", "BatchPromoteReadList", 824);
		BatchNotifyStarted(0, NULL);
		BatchNotifyFinished(FPKG_ERROR_EMPTY_LIST_FILE,
				    "The package list file is invalid!");
		return FPKG_ERROR_EMPTY_LIST_FILE;
	}

	return 0;
}

int FpkgBatchInstallStart(const paf::string &listText, paf::ui::Widget *progressPage)
{
	s_batchMode = FPKG_BATCH_MODE_PKG_INSTALL;
	s_batchPrepared = true;
	s_batchIndex = 0;
	s_pendingPaths.clear();
	s_succeededList.clear();
	s_failedList.clear();

	paf::string remaining = listText;
	for (;;) {
		size_t nl = remaining.find("\n");
		if (nl == paf::string::npos)
			break;
		paf::string line = remaining.substr(0, nl);
		remaining.erase(0, nl + 1);
		s_pendingPaths.push_back(line);
	}
	if (remaining.size() != 0)
		s_pendingPaths.push_back(remaining);

	s_batchTotal = (int)s_pendingPaths.size();
	if (progressPage != NULL) {
		progressPage->SetTimerListener(
			FPKG_TIMER_BATCH_STEP,
			1000.0f,
			new paf::ui::EventCBListener(OnBatchNextTimer, NULL));
		return 0;
	}
	return BatchPromoteCurrentRead(NULL);
}

int FpkgBatchInstallListStart(const paf::string &listPath, paf::ui::Widget *progressPage)
{
	s_batchMode = FPKG_BATCH_MODE_PKG_INSTALL;
	s_batchPrepared = true;
	s_batchIndex = 0;
	s_pendingPaths.clear();
	s_succeededList.clear();
	s_failedList.clear();

	int ret = BatchPromoteReadList(listPath);
	if (ret != 0) {
		paf::Framework::Instance()->RequestShutdown();
		return ret;
	}

	s_batchTotal = (int)s_pendingPaths.size();
	if (progressPage != NULL) {
		progressPage->SetTimerListener(
			FPKG_TIMER_BATCH_STEP,
			1000.0f,
			new paf::ui::EventCBListener(OnBatchNextTimer, NULL));
		return 0;
	}
	return BatchPromoteCurrentRead(NULL);
}

static int BatchUninstallCurrent(void)
{
	s_currentPath.assign(NULL, 0);
	paf::common::SharedPtr<paf::job::JobItem> job(
		static_cast<paf::job::JobItem *>(
			new PromotePkg(s_uninstallTitleId, s_currentPath, false,
				       reinterpret_cast<FpkgPromoteCallback>(OnBatchUninstallDone),
				       NULL)));
	paf::ui::filelist::Manager::GetJobQueue(paf::ui::filelist::Manager::QUEUE_TYPE_FAST)->Enqueue(job);
	return 0;
}

int FpkgBatchUninstallStart(const paf::string &titleId, paf::ui::Widget *progressPage)
{
	s_batchMode = FPKG_BATCH_MODE_PKG_UNINSTALL;
	s_batchPrepared = true;
	s_batchIndex = 0;
	s_pendingPaths.clear();
	s_succeededList.clear();
	s_failedList.clear();
	s_uninstallTitleId = titleId;

	if (progressPage != NULL) {
		progressPage->SetTimerListener(
			FPKG_TIMER_BATCH_STEP,
			1000.0f,
			new paf::ui::EventCBListener(OnBatchUninstallTimer, NULL));
		return 0;
	}
	return BatchUninstallCurrent();
}

static int ExecuteManagePsp2Savedata(int type, const char *path, const char *titleId, int *targetUid)
{
	bool valid = false;
	if (type == 0 || type == 2)
		valid = (path != NULL);
	else if (type == 1)
		valid = (titleId != NULL);

	if (!valid) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) type = %d, ret = 0x%08x\n",
			      "FPKG", "BATUTL", "ExecuteManagePsp2Savedata",
			      1077, type, FPKG_ERROR_INVALID_PARAM);
		return FPKG_ERROR_INVALID_PARAM;
	}

	if (type == 1) {
		paf::string label;
		if (sce_paf_strcmp("RAWDELETE", titleId) == 0)
			GetTargetTopPath("RAWDELETE", targetUid, &label);
		else
			label = titleId;
		FpkgProgressSetTitle(label);
	} else {
		FpkgProgressSetTitle(paf::string(path));
	}

	paf::common::SharedPtr<Psp2SavedataJob> job;
	if (type == 0)
		job = paf::common::SharedPtr<Psp2SavedataJob>(new Job_RestorePsp2Savedata(path, *targetUid, OnBatchSavedataDone));
	else if (type == 1)
		job = paf::common::SharedPtr<Psp2SavedataJob>(new Job_RemovePsp2Savedata(titleId, *targetUid, OnBatchSavedataDone));
	else if (type == 2)
		job = paf::common::SharedPtr<Psp2SavedataJob>(new Job_ImportPsp2RawSavedata(path, OnBatchSavedataDone));

	if (job.get() == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Memory acclocate failed.\n",
			      "FPKG", "BATUTL", "ExecuteManagePsp2Savedata", 1111);
		return FPKG_ERROR_ALLOC_FAILED;
	}

	FpkgProgressSetState(type == 1 ? 1 : 0);
	FpkgProgressStartTimer(job);
	FpkgProgressSetCounter(static_cast<uint32_t>(s_batchIndex),
			       static_cast<uint32_t>(s_batchTotal));

	paf::job::JobQueue *queue = paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_FAST);
	if (queue == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Can't get jobqueue.\n",
			      "FPKG", "BATUTL", "ExecuteManagePsp2Savedata", 1136);
		return FPKG_ERROR_NO_MEMORY;
	}
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	return queue->Enqueue(item);
}

int FpkgBatchImportSaveStart(const paf::string &path, int *targetUid, paf::ui::Widget *progressPage)
{
	(void)progressPage;
	BatchClear();
	FpkgProgressReset();

	paf::string msg;
	FpkgFormatWideMessage(L"Installing %1", path.c_str(), &msg);
	s_batchMode = FPKG_BATCH_MODE_SAVEDATA_INSTALL;
	s_batchPrepared = true;
	BatchNotifyStarted(0, msg.c_str());

	s_batchTotal = 1;
	s_batchIndex = 1;
	s_currentPath = path;
	FpkgLockPsButton();

	int ret = ExecuteManagePsp2Savedata(0, path.c_str(), NULL, targetUid);
	if (ret < 0) {
		FpkgUnlockPsButton();
		BatchNotifyFinished(ret, NULL);
	}
	return ret;
}

int FpkgBatchFormatSaveStart(const paf::string &path, int *targetUid, paf::ui::Widget *progressPage)
{
	(void)progressPage;
	BatchClear();
	FpkgProgressReset();

	paf::string msg;
	if (path == "RAWDELETE") {
		paf::string label("RAWDELETE");
		FpkgFormatWideMessage(L"Deleting %1", label.c_str(), &msg);
	} else {
		FpkgFormatWideMessage(L"Deleting savedata of application %1", path.c_str(), &msg);
	}

	s_batchMode = FPKG_BATCH_MODE_SAVEDATA_FORMAT;
	s_batchPrepared = true;
	BatchNotifyStarted(0, msg.c_str());

	paf::string upper = path;
	for (size_t i = 0; i < upper.size(); i++) {
		char c = upper[i];
		if (c >= 'a' && c <= 'z')
			upper[i] = (char)(c - ('a' - 'A'));
	}

	s_batchTotal = 1;
	s_batchIndex = 1;
	s_currentPath = upper;
	FpkgLockPsButton();

	int ret = ExecuteManagePsp2Savedata(1, NULL, upper.c_str(), targetUid);
	if (ret < 0) {
		FpkgUnlockPsButton();
		BatchNotifyFinished(ret, NULL);
	}
	return ret;
}

int FpkgBatchImportRestoreStart(const paf::string &path, int *targetUid, paf::ui::Widget *progressPage)
{
	(void)progressPage;
	BatchClear();
	FpkgProgressReset();

	paf::string msg;
	FpkgFormatWideMessage(L"Installing %1", path.c_str(), &msg);
	s_batchMode = FPKG_BATCH_MODE_SAVEDATA_INSTALL;
	s_batchPrepared = true;
	BatchNotifyStarted(0, msg.c_str());

	s_batchTotal = 1;
	s_batchIndex = 1;
	s_currentPath = path;
	FpkgLockPsButton();

	int ret = ExecuteManagePsp2Savedata(2, path.c_str(), NULL, targetUid);
	if (ret < 0) {
		FpkgUnlockPsButton();
		BatchNotifyFinished(ret, NULL);
	}
	return ret;
}
