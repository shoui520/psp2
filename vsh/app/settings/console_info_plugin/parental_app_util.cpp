/*
 * SceSettings console_info_plugin — Parental app restriction helpers (0x8118213a..0x81182450 CEX).
 */
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <data_accessor/data_accessor.h>
#include <appinfo_sclient_g.h>
#include "console_info_plugin.h"

using namespace paf;

PAF_VECTOR_NOINLINE_PUSH_BACK(ParentalAppEntry, paf::allocator<ParentalAppEntry>)

/* 0x8118213a */
SceInt32 loadParentalLevels(vector<ParentalAppEntry> *outList,
			    const vector<string> &titleIds)
{
	AppInfoSClientG client;
	SceInt32 ret = client.Initialize();
	if (ret != 0)
		return ret;

	for (unsigned int i = 0; i < titleIds.size(); ++i) {
		common::SharedPtr<LsdbIcon> icon(new LsdbIcon());
		client.FindTitleIcon(&titleIds[i], &icon, 0);
		ParentalAppEntry entry;
		entry.parentalLevel = (icon.get() != NULL) ? icon->parentalLockLv : 0;
		entry.titleId = titleIds[i];
		outList->push_back(entry);
	}
	return 0;
}

/* 0x811822f8 */
bool isAppRestrictedByParental(const vector<ParentalAppEntry> *list,
			       unsigned int index)
{
	string browserId("NPXS10003");
	if (sce_paf_strcmp((*list)[index].titleId.c_str(), browserId.c_str()) == 0) {
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		int browserCtrl = 0;
		if (accessor->getInt("/CONFIG/SECURITY/PARENTAL/browser_start_control",
				     &browserCtrl) == 0 &&
		    browserCtrl != 0)
			return true;
	}

	DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
	int contentCtrl = 0;
	int level = 0;
	if (accessor->getInt("/CONFIG/SECURITY/PARENTAL/content_start_control",
			     &contentCtrl) == 0)
		level = contentCtrl;

	if (level != 0) {
		int appLevel = 0;
		if (list->size() > index)
			appLevel = (*list)[index].parentalLevel;
		if (level < appLevel)
			return true;
	}
	return false;
}
