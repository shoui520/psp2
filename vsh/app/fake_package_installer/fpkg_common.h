/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): shared declarations,
 * error codes, job base class, and global state.
 */
#ifndef FPKG_COMMON_H
#define FPKG_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include <common/shared_ptr.h>

namespace paf { class Module; }
#include <widget/core/widget.h>
#include <furl_stack.h>

/* Application error codes observed in NPXS10031 */
#define FPKG_ERROR_INVALID_PATH			((int)0x80106B10)
#define FPKG_ERROR_DIR_NOT_FOUND		((int)0x80106B21)
#define FPKG_ERROR_FILE_NOT_FOUND		((int)0x80106B22)
#define FPKG_ERROR_INVALID_UID			((int)0x80106B23)
#define FPKG_ERROR_INVALID_TITLE_ID_SD		((int)0x80106B24)
#define FPKG_ERROR_SAVEDATA_NOT_FOUND		((int)0x80106B25)
#define FPKG_ERROR_NO_SPACE			((int)0x80106B26)
#define FPKG_ERROR_ABORTED			((int)0x80106B50)
#define FPKG_ERROR_RESTORE_UNSUPPORTED		((int)0x80106B51)
#define FPKG_ERROR_INVALID_PARAM		((int)0x80106B52)
#define FPKG_ERROR_NO_MEMORY			((int)0x80106B53)
#define FPKG_ERROR_IO_FAILED			((int)0x80106B54)
#define FPKG_ERROR_ALLOC_FAILED			((int)0x80106B55)
#define FPKG_ERROR_TOO_DEEP			((int)0x80106B56)
#define FPKG_ERROR_PATH_TOO_LONG		((int)0x80106B57)
#define FPKG_ERROR_INVALID_FORMAT		((int)0x80106B58)
#define FPKG_ERROR_INVALID_TITLE_ID		((int)0x80106B59)
#define FPKG_ERROR_DB_NOT_FOUND			((int)0x80106B5A)
#define FPKG_ERROR_COPY_FAILED			((int)0x80106B5B)
#define FPKG_ERROR_FILE_TOO_LARGE		((int)0x80106B5C)
#define FPKG_ERROR_DEPTH_EXCEEDED		((int)0x80106B5D)

enum FpkgLaunchMode {
	FPKG_LAUNCH_NONE = 0,
	FPKG_LAUNCH_BATCH = 1,
	FPKG_LAUNCH_LIST = 2,
	FPKG_LAUNCH_UNINST = 3,
	FPKG_LAUNCH_IMPS = 4,
	FPKG_LAUNCH_FMTS = 5,
	FPKG_LAUNCH_IMPR = 6,
	FPKG_LAUNCH_FMTR = 7
};

struct FpkgLaunchParam {
	int launchMode;
	paf::string pkgPath;
	int targetUid;
};

namespace filelist {
class NullVisualizerFactory;
}

/* Global UI state owned by sample_plugin.cpp */
struct FpkgViewStack {
	paf::Plugin *plugin;
	paf::ui::Widget *rootBg;
	FurlStack stack;

	FpkgViewStack(paf::Plugin *p, paf::ui::Widget *bg)
		: plugin(p), rootBg(bg), stack(false) {}
};

extern paf::Plugin *g_fpkgPlugin;
extern paf::ui::Widget *g_fpkgPageBg;
extern paf::ui::Widget *g_fpkgPageMain;
extern paf::ui::Widget *g_fpkgPageProgress;
extern paf::ui::Widget *g_fpkgPageGuide;
extern paf::ui::Widget *g_fpkgBackButton;
extern paf::ui::Widget *g_fpkgOptionButton;
extern paf::ui::Widget *g_fpkgTitleBar;
extern FpkgViewStack *g_fpkgViewStack;
extern bool g_fpkgStopping;
extern int g_fpkgQafAllowSystemAppDebug;
extern int g_fpkgDipsw159;

/* Common callback type for savedata jobs */
typedef void (*FpkgSavedataJobCallback)(int result, const char *path, const char *titleId, int *targetUid);

/* Common callback type for PromotePkg jobs */
typedef void (*FpkgPromoteCallback)(int result, paf::ui::Widget *page, void *userData, bool canceled);
typedef int (*FpkgPromoteReadCallback)(void *buf, uint32_t offsetLo, uint32_t offsetHi,
				       uint32_t size, uint64_t *outTotalSize);

extern "C" {
int sceAppMgrDestroyAppByAppId(int appId);
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrWorkDirMount(unsigned int mountId, void *mountPoint);
int sceAppMgrGetAppParam(char *param);
int sceAppMgrGetUserDirPath(int partitionId, char *path, SceSize size);
int scePromoterUtilityInit(void);
int scePromoterUtilityExit(void);
int scePromoterUtilityRemoveSavedata(const char *titleId, int target, unsigned int uid);
int sceShellUtilInitEvents(int mode);
int sceKernelPowerTick(int type);
int sceSblQafMgrIsAllowLimitedDebugMenuDisplay(void);
SceUInt32 vshSblQafMgrIsAllowSystemAppDebug(void);
int _vshAppMgrFakeSaveDataCreateMount(const char *dirPath, char *mountPoint, const void *opt);
int _vshSblAuthMgrVerifySpsfo(const char *path, const void *buf, uint32_t size, const void *opt);
int vshAppMgrFakeSaveDataCreateMount(const char *dirPath, char *mountPoint);
int vshSblAuthMgrVerifySpsfo(const char *path, const void *buf, uint32_t size);
int sceNpDrmPackageInstallStarted(int kind, SceUInt32 total, const char *msg, SceSize msgLen);
int sceNpDrmPackageInstallFinished(SceUInt32 result, const char *msg, SceSize msgLen);
int sceNpDrmPackageUninstallStarted(int kind, SceUInt32 total, const char *msg, SceSize msgLen);
int sceNpDrmPackageUninstallFinished(SceUInt32 result, const char *msg, SceSize msgLen);
int sceNpDrmSaveDataInstallStarted(int kind, SceUInt32 total, const char *msg, SceSize msgLen);
int sceNpDrmSaveDataInstallFinished(SceUInt32 result, const char *msg, SceSize msgLen);
int sceNpDrmSaveDataFormatStarted(int kind, SceUInt32 total, const char *msg, SceSize msgLen);
int sceNpDrmSaveDataFormatFinished(SceUInt32 result, const char *msg, SceSize msgLen);
}

/* Base class for savedata jobs (vtable 0x810A3784, 6 slots) */
class Psp2SavedataJob : public paf::job::JobItem {
public:
	Psp2SavedataJob(const char *name, const char *srcPath, const char *titleId,
			int targetUid, int type, FpkgSavedataJobCallback callback);
	virtual ~Psp2SavedataJob();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual void GetProgress(float *outProgress) = 0;

protected:
	void SetState(const int &state);
	int RemoveTempFolder(void);
	int CleanupTempFolder(void);

	paf::string m_srcPath;		/* +0x1C */
	paf::string m_titleId;		/* +0x28 */
	int m_targetUid;		/* +0x34 */
	float m_progress;		/* +0x38 */
	FpkgSavedataJobCallback m_callback; /* +0x3C */
	int m_type;		/* +0x40 */
	int m_state;			/* +0x44 */
};

class Job_RemovePsp2Savedata : public Psp2SavedataJob {
public:
	Job_RemovePsp2Savedata(const char *titleId, int targetUid, FpkgSavedataJobCallback callback);

	virtual ~Job_RemovePsp2Savedata();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual void GetProgress(float *outProgress);

private:
	int CheckUr0UserDirSingleUser(int *uid);
	int CheckTargetAppInstalled(const char *titleId);
	int CallRemoveUnit(const char *titleId, int uid);
	int RemovePsp2RawSavedata(void);
};

class Job_RestorePsp2Savedata : public Psp2SavedataJob {
public:
	Job_RestorePsp2Savedata(const char *srcPath, int targetUid, FpkgSavedataJobCallback callback);
	virtual ~Job_RestorePsp2Savedata();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual void GetProgress(float *outProgress);

private:
	int CheckTargetSavedataFormat(void);
#if FW_TYPE_TOOL
	int InitializeBackupRestore(void);
	int CheckStorageSpace(const char *srcPath);
	int GetTitleIdFromParamSfo(const char *sfoPath, paf::string *outTitleId,
				   bool verifySigned);
	int GetSavedataId(const char *sfoPath, paf::string *outTitleId);
	int FindFileRecursive(const char *dirPath, const char *targetName, paf::string *outPath);
	int MoveSaveData(void);
#endif

	paf::Module *m_bxceModule;
	paf::Module *m_brModule;
};

class Job_ImportPsp2RawSavedata : public Psp2SavedataJob {
public:
	Job_ImportPsp2RawSavedata(const char *srcPath, FpkgSavedataJobCallback callback);

	virtual ~Job_ImportPsp2RawSavedata() {}
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual void GetProgress(float *outProgress);

private:
	struct CopyFileParam;
	int CopyFile(const CopyFileParam &src, const CopyFileParam &dst, uint64_t *copiedBytes);
	int CopyFolderRecursive(const char *srcDir, const char *dstDir, uint64_t *copiedBytes,
				const CopyFileParam *options, paf::vector<paf::string> *excludes);
	int CheckFolderRecursive(const char *path, unsigned *depth, uint64_t *total,
				 uint64_t *allocated, const uint64_t &cluster);
	int ValidateRawSavedata(void);
	int CopyRawSavedata(void);
	int ReplaceRawSavedata(void);

	uint64_t m_totalBytes;
	uint64_t m_copiedBytes;
};

/* Selectable entry shared by fs_view and mtp_obj_view (0x20 bytes) */
struct FpkgListEntry {
	bool isDir;
	uint8_t selected;
	uint8_t pad[2];
	paf::string name;
	int64_t size;
	uint32_t objectHandle;
	int itemType;
};

/* Queued MTP install entry for paf::list (0x20 bytes, node size 0x28) */
struct FpkgMtpQueueEntry {
	uint32_t objectHandle;
	int itemType;
	uint64_t size;
	paf::string name;
};

/* fpkg_util.cpp */
void FpkgLockPsButton(void);
void FpkgUnlockPsButton(void);
int FpkgValidateTitleId(const char *titleId);
int FpkgMoveContent(const char *srcPath, const char *dstPath);
void FpkgPlayCommonSE(bool positive);
void FpkgMeasureTextLayout(const paf::wstring *text, float *outW, float *outH, bool *outWrap);

/* fpkg_view_stack.cpp */
void FpkgViewStackCreate(paf::Plugin *plugin, paf::ui::Widget *rootBg);
void FpkgViewStackDestroy(void);
void FpkgViewStackPush(FpkgViewStack *viewStack, paf::ui::Widget *widget);
void FpkgViewStackPop(FurlStack *stack, FpkgViewStack *viewStack);
void FpkgViewStackBack(FpkgViewStack *viewStack);
void FpkgViewStackPopToRoot(FpkgViewStack *viewStack);
paf::ui::Widget *FpkgViewStackTop(FpkgViewStack *viewStack);
paf::string FpkgViewStackMakeListId(FpkgViewStack *viewStack);

/* delete_util.cpp */
int FpkgDeleteDir(const char *path);

/* dialog_util.cpp */
int FpkgShowOkDialog(const paf::wstring &message);
int FpkgShowYesNoDialog(const paf::wstring &message);
int FpkgShowCancelOkDialog(const paf::wstring &message);
int FpkgShowErrorDialog(const paf::wstring &message);
int FpkgResolveErrorMessage(int errorCode, paf::wstring *outMsg, paf::wstring *outCode);
int FpkgShowConfirmDialog(const paf::wstring &message);
void FpkgCloseActiveDialog(void);

/* mtp_browse.cpp */
int FpkgMtpBrowseInit(void);
int FpkgMtpBrowseTerm(void);
void FpkgMtpStartBrowse(uint32_t storageId, uint32_t unused, void *callback, void *userData);
int FpkgMtpReadObjectPart(uint32_t objectHandle, uint64_t offset, uint32_t size, void *buf);
int FpkgMtpGetConnectionState(bool *connected, int *status, int *deviceType, int *param);

/* mtp_object.cpp */
struct MtpObjectInfo {
	uint32_t parentOhfi;
	uint32_t index;
	uint32_t ohfi;
	uint64_t size;
	const char *title;
	const char *dirPath;
	const char *filePath;
	uint64_t type;
};
struct MtpObjectEntry {
	int type;
	uint32_t ohfi;
	uint64_t size;
	paf::string name;
	paf::string title;
};
typedef void (*FpkgMtpObjectCallback)(const MtpObjectInfo *info, void *userData);
int FpkgMtpXmlInit(void **ctx, FpkgMtpObjectCallback cb, void *userData);
void FpkgMtpXmlTerm(void **ctx);
int FpkgMtpXmlParse(void **ctx, const void *buf, uint32_t size, bool isLast);
int FpkgMtpXmlFlush(void **ctx);

/* sample_plugin.cpp */
void SamplePluginSetParam(paf::Plugin::InitParam2 *param);
void SamplePluginInit(paf::Plugin *plugin);
void SamplePluginStart(paf::Plugin *plugin);
void SamplePluginStop(paf::Plugin *plugin);
void SamplePluginExit(paf::Plugin *plugin);
void FpkgInitRootView(void);

/* page_footer.cpp */
void FpkgFooterClose(float animTime);
paf::ui::Widget *FpkgFooterGetButton(int index);
void FpkgFooterEnableButton(int index);
void FpkgFooterDisableButton(int index);
paf::ui::Widget *FpkgFooterOpen(float animTime);
void FpkgFooterSetupSelectMode(paf::vector<FpkgListEntry> *entries,
			       void (*onOk)(int, paf::ui::Handler *, paf::ui::Event *, void *),
			       void (*onCancel)(int, paf::ui::Handler *, paf::ui::Event *, void *),
			       void (*onSelectAll)(int, paf::ui::Handler *, paf::ui::Event *, void *),
			       void *userData);
void FpkgFooterUpdateSelectAllLabel(void);
void FpkgFooterSetAllSelected(bool selectAll);
void FpkgFooterExitSelectMode(void);
bool FpkgFooterIsSelectMode(void);
bool FpkgFooterIsAllSelected(void);
bool FpkgFooterIsEntrySelected(int index);
void FpkgFooterSetEntrySelected(int index, bool selected);
void FpkgFooterClearAllSelected(void);
void FpkgFooterSetFocusLink(void);

/* progress_control.cpp */
paf::ui::Widget *FpkgGetProgressPage(void);
void FpkgProgressReset(void);
void FpkgProgressSetTitle(const paf::string &title);
void FpkgProgressSetState(int state);
int FpkgProgressStartTimer(const paf::common::SharedPtr<Psp2SavedataJob> &job);
void FpkgProgressStopTimer(void);
void FpkgProgressFinish(void);
void FpkgProgressSetResult(int result);
int FpkgProgressSetCounter(uint32_t current, uint32_t total);
int FpkgFormatSavedataResult(int result, const char *detail, void *userData,
			     paf::wstring *outMsg, int *outCode);
void FpkgFormatWideMessage(const wchar_t *fmt, const char *arg, paf::string *out);

/* promote_job.cpp */
void FpkgPromoteHideProgress(void);
void FpkgPromoteShowCancelDialog(void);
void FpkgPromoteRegisterMainThreadCall(void);
void FpkgPromotePrepareBusy(const uint32_t *msgId);
int FpkgPromoteExecuteDeleteApp(const char *titleId);

void GetTargetTopPath(const char *titleId, int *uid, paf::string *outPath);

/* fs_view.cpp */
void FpkgOpenFsRootView(const char *rootPath);
void FpkgOpenFsSubdirView(const paf::string *path);
void FpkgListItemSetup(paf::ui::Widget *item);
void FpkgAdjustLabelFontSize(paf::ui::Widget *label);

/* mtp_host_view.cpp */
void FpkgOpenMtpRootView(void);
void FpkgOpenMtpSubdirView(const paf::string *name, const paf::string *path,
			   uint32_t ohfi, int itemType);
void FpkgMtpQueuePromote(uint32_t ohfi, int itemType, const paf::string *name,
			 const paf::string *path, uint32_t sizeLo, uint32_t sizeHi,
			 FpkgPromoteCallback callback);

/* batch_util.cpp */
int BatchNotifyStarted(int kind, const char *message);
int FpkgBatchNotifyStartedContentId(int kind, const char *contentId);
int FpkgBatchNotifyOngoing(int percent);
int FpkgBatchInstallStart(const paf::string &listText, paf::ui::Widget *progressPage);
int FpkgBatchInstallListStart(const paf::string &listPath, paf::ui::Widget *progressPage);
int FpkgBatchUninstallStart(const paf::string &titleId, paf::ui::Widget *progressPage);
int FpkgBatchImportSaveStart(const paf::string &path, int *targetUid, paf::ui::Widget *progressPage);
int FpkgBatchFormatSaveStart(const paf::string &path, int *targetUid, paf::ui::Widget *progressPage);
int FpkgBatchImportRestoreStart(const paf::string &path, int *targetUid, paf::ui::Widget *progressPage);

#if FW_TYPE_TOOL
/* tool_paramsfo.cpp / tool_savedata_util.cpp */
int FpkgToolGetSaveDataSharingAppInfoFromDB(const char *titleId, void *outMapPtr);
#endif

#endif /* FPKG_COMMON_H */
