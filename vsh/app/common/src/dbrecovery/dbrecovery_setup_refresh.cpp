/*
 * SceDbRecoveryPlugin: the set-up step that refreshes what an older database kept of the
 * applications: the PSP titles are promoted again, the live areas of game data are dropped,
 * and every folder gets its icon drawn again.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include "../../../shell/src/livespace_db/livespace_db.h"
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include "dbrecovery_plugin.h"
#include "dbrecovery_promoter.h"

/* how Sony's build made the lists' members: destroyed in line, an element added out of line */
PAF_VECTOR_INLINE_DTOR(paf::string)
PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbValue, paf::allocator<LsdbValue>)
PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbIconListPtr, paf::allocator<LsdbIconListPtr>)

/* the categories of the titles refreshed */
#define DBR_CATEGORY_PSP	"ME"
#define DBR_CATEGORY_GAME_DATA	"gda"

#define DBR_PSP_GAME_PATH_MAX	128

int dbRecoveryRefreshPspTitles(AppInfoSClient *client, GamePluginInterface *gamePlugin);
int dbRecoveryRemoveGameDataLiveAreas(AppInfoSClient *client);

int dbRecoveryRefreshBegin(AppInfoSClient *client, GamePluginInterface *gamePlugin)
{
	return 0;
}

/* the PSP titles promoted again from the memory card, their live areas dropped */
int dbRecoveryRefreshPspTitles(AppInfoSClient *client, GamePluginInterface *gamePlugin)
{
	paf::vector<paf::string> titleIds;
	int ret;

	{
		LsdbQueryCondition condition;

		condition.next = NULL;
		condition.key = LSDB_KEY_CATEGORY;
		condition.op = LSDB_QUERY_OP_EQUAL;

		{
			LsdbValue value(LSDB_VALUE_TEXT);

			value.SetText(DBR_CATEGORY_PSP);
			condition.values.push_back(value);
		}

		ret = SceLsdb_DD7D68C0(client, &condition, &titleIds, 0);
		if (ret != 0)
			return ret;
	}

	for (paf::vector<paf::string>::iterator it = titleIds.begin(); it != titleIds.end(); ++it) {
		char path[DBR_PSP_GAME_PATH_MAX];

		sce_paf_snprintf(path, sizeof(path), "ux0:pspemu/PSP/GAME/%s", it->c_str());

		DbrAppRegistration registration;

		((int (*)(const char *, bool, DbrAppRegistration *))
			gamePlugin->func[DBR_GAME_FUNC_PROMOTE])(path, false, &registration);
		ret = SceLsdb_EF880EFE(&*it, NULL);
		if (ret != 0)
			ret = 0;
	}
	return ret;
}

/* the live areas of the game data that have one dropped */
int dbRecoveryRemoveGameDataLiveAreas(AppInfoSClient *client)
{
	paf::vector<paf::string> titleIds;
	int ret;

	{
		LsdbQueryCondition condition;

		condition.next = NULL;
		condition.key = LSDB_KEY_CATEGORY;
		condition.op = LSDB_QUERY_OP_EQUAL;

		{
			LsdbValue value(LSDB_VALUE_TEXT);

			value.SetText(DBR_CATEGORY_GAME_DATA);
			condition.values.push_back(value);
		}

		ret = SceLsdb_DD7D68C0(client, &condition, &titleIds, 0);
		if (ret != 0)
			return ret;
	}

	for (paf::vector<paf::string>::iterator it = titleIds.begin(); it != titleIds.end(); ++it) {
		if (dbRecoveryHasLiveArea(it->c_str())) {
			ret = SceLsdb_EF880EFE(&*it, NULL);
			if (ret != 0)
				ret = 0;
		}
	}
	return ret;
}

int dbRecoveryRefreshLiveAreas(AppInfoSClient *client, GamePluginInterface *gamePlugin)
{
	dbRecoveryRefreshPspTitles(client, gamePlugin);
	dbRecoveryRemoveGameDataLiveAreas(client);

	int count = SceLsdb_94128795(client);

	if (count >= 0) {
		LsdbPageIconLists lists;

		for (int i = 0; i < count; ++i)
			lists.push_back(LsdbIconListPtr(new LsdbIconList()));

		if (SceLsdb_D74AC354(client, 0, count, &lists) == 0) {
			for (LsdbPageIconLists::iterator page = lists.begin(); page != lists.end();
			     ++page) {
				LsdbIconList *icons = page->get();

				for (LsdbIconList::iterator icon = icons->begin(); icon != icons->end();
				     ++icon) {
					if ((*icon)->type == LSDB_ICON_TYPE_FOLDER)
						g_dbrPromoterApp->AddChangedFolder((*icon)->folder->id);
				}
			}
		}
	}
	return 0;
}

int dbRecoveryRefreshEnd(AppInfoSClient *client, GamePluginInterface *gamePlugin)
{
	return 0;
}
