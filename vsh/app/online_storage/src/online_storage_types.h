/*
 * online_storage_types.h: Shared types and cross-TU helpers for SceOnlineStoragePlugin.
 */
#ifndef ONLINE_STORAGE_TYPES_H
#define ONLINE_STORAGE_TYPES_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <graphics/surface/surface.h>
#include <std/memory>
#include <widget/core/widget.h>
#include <plugin.h>
#include <job/job.h>

/* Savedata item metadata displayed in online storage list and passed to transfer jobs (0x68 bytes) */
struct OnlineStorageItemInfo {
	paf::intrusive_ptr<paf::graph::Surface> iconSurface;	/* +0x00 */
	paf::string titleId;					/* +0x04 */
	paf::string saveDataDirName;				/* +0x10 */
	paf::string titleName;					/* +0x1C */
	paf::string shortTitle;					/* +0x28 */
	paf::string subTitle;					/* +0x34 */
	paf::string detail;					/* +0x40 */
	SceInt64 fileSize;					/* +0x50 (8-byte aligned) */
	SceInt32 storageType;					/* +0x58 */
	bool autoUpload;					/* +0x5C */
	bool hasLocalData;					/* +0x5D */
	bool hasServerData;					/* +0x5E */
	bool isGameCard;					/* +0x5F */
	bool isDownloadable;					/* +0x60 */
	bool isUploadable;					/* +0x61 */
};

/* Server-side savedata item metadata loaded by Job_InitPrepare (0x58 bytes) */
struct OnlineStorageServerItemInfo {
	paf::intrusive_ptr<paf::graph::Surface> iconSurface;	/* +0x00 */
	paf::string titleId;					/* +0x04 */
	paf::string saveDataDirName;				/* +0x10 */
	paf::string titleName;					/* +0x1C */
	paf::string subTitle;					/* +0x28 */
	paf::string detail;					/* +0x34 */
	SceInt32 storageType;					/* +0x40 */
	SceInt64 fileSize;					/* +0x48 (8-byte aligned) */
	bool exists;						/* +0x50 */
};

/* Process entry queued for termination by Job_TermProcess (0x14 bytes) */
struct OnlineStorageTermProcessItem {
	paf::string titleId;					/* +0x00 */
	SceInt32 appId;						/* +0x0C */
	SceInt32 status;					/* +0x10 */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(OnlineStorageTermProcessItem, paf::allocator<OnlineStorageTermProcessItem>)

/* Related application entry collected by Job_InitPrepare (0x30 bytes) */
struct RelatedAppEntry {
	paf::string titleId;					/* +0x00 */
	paf::string parentId;					/* +0x0C */
	paf::string titleName;					/* +0x18 */
	SceInt64 mtime;						/* +0x28 */
};
PAF_VECTOR_NOINLINE_PUSH_BACK(RelatedAppEntry, paf::allocator<RelatedAppEntry>)
PAF_VECTOR_NOINLINE_DTOR_TYPE(RelatedAppEntry)
PAF_VECTOR_NOINLINE_COPY(RelatedAppEntry)

namespace paf {
template<> __attribute__((always_inline)) inline
vector<string, allocator<string> >::~vector()
{
	typedef string _Elem;
	PAF_VECTOR_DESTROY_ALL
}
}

/* Launch option struct for sceAppMgrLaunchAppByName2 (0x40 bytes) */
struct PlusLaunchAppOptParam {
	SceSize size;
	SceUInt32 flags;
	SceInt32 launchParam;
	SceUID launchCallbackId;
	SceUID paramGetCallbackId;
	SceInt32 appAttr;
	SceInt32 appMode;
	SceUInt32 extra[9];
};

/* Helpers defined in online_storage_ui.cpp */
void onlineStorageRequestUnload(void);
void onlineStorageReplaceNewlines(paf::string &str);
paf::wstring onlineStorageFormatTitleWithSize(const paf::string &title, SceInt64 size, bool multiline);
void onlineStorageNotifyTopmenuStart(const char *titleId);
void onlineStorageNotifyTopmenuEnd(const char *titleId);
paf::ui::Widget *onlineStorageGetDialogWidget(int dialogId, int partIndex);
int onlineStorageRenameFileIfExists(const char *srcPath, const char *dstPath);
int onlineStorageGetParentTitleId(const char *titleId, paf::string *outParentId);
int onlineStorageLockSaveData(const char *titleId);
int onlineStorageUnlockAndCleanBackup(const char *titleId);

/* Restore-mode entry points defined in job_restore_local_backup.cpp */
int onlineStorageInitRestoreTarget(const char *titleId);
int onlineStorageStartRestoreJob(paf::Plugin *plugin, paf::job::JobQueue *queue);

#endif /* ONLINE_STORAGE_TYPES_H */
