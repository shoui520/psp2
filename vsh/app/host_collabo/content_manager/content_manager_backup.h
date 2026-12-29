/*
 * content_manager_backup.h: Backup, restore, and delete backup flow controller
 * and worker jobs for SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81000000..0x81002dea, 0x81093298..0x8109385c, 0x81096738..0x81096d50, 0x81097328..0x810978f4).
 */
#ifndef CONTENT_MANAGER_BACKUP_H
#define CONTENT_MANAGER_BACKUP_H

#include <scetypes.h>
#include <rtc.h>
#include <plugin.h>
#include <widget/w_scene.h>

#define CM_BACKUP_MAX_ENTRIES	10

struct CmBackupEntry {
	char id[0x40];
	SceUInt64 fwVersion;
	SceUInt64 storageSize;
	SceUInt64 imageSize;
	char name[0xC4];
	SceDateTime dateTime;
};

struct CmBackupList {
	int count;
	int selectedIndex;
	CmBackupEntry entries[CM_BACKUP_MAX_ENTRIES];
};

extern CmBackupList g_cmBackupList;
extern bool g_cmBackupActive;

void cmShowBackupRestartPage(void);
int cmStartBackupRestore(paf::Plugin *plugin, paf::ui::Scene *page,
			 int mode, int hostType, void (*onFinish)(int));
int cmCancelBackupRestore(void);
bool cmIsBackupActive(void);
int cmBackupParseList(CmBackupList *outList);
void cmBackupSortList(CmBackupList *list);
void cmBackupParseUint64(const char *str, SceUInt64 *outValue);
void cmBackupUpdateProgress(paf::ui::Scene *page, float progress, int remainMs);
int cmBackupCalcRemainingMs(float progress, bool reset);

#endif /* CONTENT_MANAGER_BACKUP_H */
