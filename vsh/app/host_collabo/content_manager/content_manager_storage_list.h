/*
 * content_manager_storage_list.h: Storage usage bar & category list view for
 * SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81004142, 0x8100535a..0x81006496, 0x8100696a..0x81006d40, 0x81099868..0x8109a524).
 */
#ifndef CONTENT_MANAGER_STORAGE_LIST_H
#define CONTENT_MANAGER_STORAGE_LIST_H

#include <scetypes.h>
#include <plugin.h>
#include <widget/core/widget.h>

typedef void (*CmStorageItemCallback)(int32_t eventType, paf::ui::Handler *handler,
				      paf::ui::Event *event, unsigned int index);

struct CmStorageListContext {
	paf::Plugin *plugin;
	paf::ui::Widget *parent;
};

void cmComputeStorageBarWidths(SceUInt64 totalSize, const SceUInt64 sizes[9],
			       float outWidths[9], bool applyFreeFlag);
void cmCreateStorageList(CmStorageListContext *ctx);
void cmDestroyStorageList(void);
void cmUpdateStorageBars(void);
void cmSetStorageTotalSize(SceUInt64 totalSize);
void cmSetStorageCategorySize(unsigned int category, SceUInt64 size);
void cmInsertExtraStorageRows(SceUInt64 tvRecSize, SceUInt64 ebookSize);
void cmSetStorageCategoryCallback(CmStorageItemCallback cb, unsigned int index);
void cmMarkStorageBarsReady(void);
float cmGetStorageListScrollY(void);
void cmRestoreStorageListFocus(int cellIndex, float scrollY);

/* Backup / restore / delete file list helpers (0x810040f8..0x8100535a) */
typedef void (*CmRestoreSelectionChangedCB)(int index, int flag);
typedef void (*CmDeleteSelectionChangedCB)(int selectedCount);

struct SfoHandle;
struct CmSfoFile {
	void *buffer;
	SceUInt32 size;
	SfoHandle *handle;
};

int cmGetSelectedBackupFlags(SceUInt8 *outFlags, int count);
void cmReplaceNewlinesWithSpace(paf::string *str);
const char *cmGetTitleKeyName(const int *index, const char **outName);
int cmLoadSfoFile(const char *path, CmSfoFile *outSfo);
void cmCreateRestoreFileList(CmRestoreSelectionChangedCB cb);
void cmDestroyRestoreFileList(void);
int cmGetFirstSelectedBackup(char *outName, int bufSize);
void cmSetBackupSlot(int index, const char *path, SceDateTime updated, int count);
void cmSetDeleteBackupSlot(int index, const char *path, SceDateTime updated, int count);
void cmCreateDeleteFileList(CmDeleteSelectionChangedCB cb);
void cmDestroyDeleteFileList(void);
int cmSetAllDeleteChecked(bool checked);
void cmCreateRestoreErrorFileList(const paf::vector<paf::string> *titleIds);
void cmDestroyBackupFileList(void);

#endif /* CONTENT_MANAGER_STORAGE_LIST_H */
