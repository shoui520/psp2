/*
 * content_manager_pages.h: Page navigation callbacks, storage category click
 * handlers, gamedata_plugin loader, and FurlStack helper for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81006d40..0x81006f86, 0x81007240..0x8100858c, 0x81009186..0x81009906, 0x81013bb8..0x81013cc2).
 */
#ifndef CONTENT_MANAGER_PAGES_H
#define CONTENT_MANAGER_PAGES_H

#include <scetypes.h>
#include <plugin.h>
#include <widget/w_scene.h>
#include <widget/core/handler.h>
#include <std/string>

#include "content_manager_storage_list.h"

struct CmPageEventEntry {
	uint32_t widgetHash;
	paf::ui::HandlerCB callback;
};

struct CmStorageClickEntry {
	unsigned int categoryIndex;
	CmStorageItemCallback callback;
};

extern const CmPageEventEntry g_cmInitEventTable[];
extern const CmStorageClickEntry g_cmStorageClickTable[11];
void cmOnBackButtonCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmShowAutoUploadHelp(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnOpenStorageMgmtCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnHostConnectCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnSelectAppsCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnSelectVideoCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnSelectMusicCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnSelectPhotoCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnPsPlusExportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnPsPlusImportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnPsPlusAutoUploadCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnPsPlusErrorHistoryCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnBackupUtilityHostCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnButtonExportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnButtonImportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnButtonBackupCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnButtonRestoreCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmOnButtonDeleteBackupCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
void cmShowBackupUtilityHelp(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);

CmStorageListContext *cmFurlCreate(paf::Plugin *plugin, paf::ui::Scene *page);
void cmFurlDestroy(void);
void cmFurlPush(CmStorageListContext *ctx, paf::ui::Widget *widget);
paf::string cmFurlMakeListId(CmStorageListContext *ctx);

void cmLoadGameDataPlugin(int mode);
void cmLoadStorageManagerPlugin(int mgrType);

#endif /* CONTENT_MANAGER_PAGES_H */
