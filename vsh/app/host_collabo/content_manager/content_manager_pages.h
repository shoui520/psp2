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

CmStorageListContext *cmFurlCreate(paf::Plugin *plugin, paf::ui::Scene *page);
void cmFurlDestroy(void);
void cmFurlPush(CmStorageListContext *ctx, paf::ui::Widget *widget);
paf::string cmFurlMakeListId(CmStorageListContext *ctx);

void cmLoadGameDataPlugin(int mode);
void cmLoadStorageManagerPlugin(int mgrType);

#endif /* CONTENT_MANAGER_PAGES_H */
