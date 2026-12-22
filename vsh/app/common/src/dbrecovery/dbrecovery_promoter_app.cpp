/*
 * SceDbRecoveryPlugin: the application database made again (SceDbrPromoterApp): the pages and
 * the icons of the applications found on the storages, in the places they had.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <std/algorithm>
#include <common/shared_ptr.h>
#include <system/system.h>
#include <plugin.h>
#include <kernel/regmgr.h>
#include <framework.h>
#include <file/localfile.h>
#include "../../../shell/src/dbsetup/dbsetup_internal.h"
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include "dbrecovery_plugin.h"
#include "dbrecovery_recoverer.h"
#include "dbrecovery_promoter.h"

PAF_VECTOR_INLINE_DTOR(int)
PAF_VECTOR_NOINLINE_CLEAR(DbrPendingApp, paf::allocator<DbrPendingApp>)
PAF_VECTOR_NOINLINE_PUSH_BACK(DbrPendingApp, paf::allocator<DbrPendingApp>)
PAF_VECTOR_INLINE_DTOR(paf::string)
PAF_VECTOR_INLINE_DTOR(const char *)
PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<LsdbPage>, paf::allocator<paf::common::SharedPtr<LsdbPage> >)
PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbValue, paf::allocator<LsdbValue>)
PAF_VECTOR_NOINLINE_PUSH_BACK(LsdbIconListPtr, paf::allocator<LsdbIconListPtr>)

using namespace paf;

extern "C" {
const char *SceActivityDb_E6C23731(void);
int SceActivityDb_6D8000C1(void);
}

#define JOB_QUEUE_PRIORITY	229
#define JOB_QUEUE_STACK_SIZE	0x8000

/* the storage the memory card's applications are on */
#define DBR_UX0			"ux0:"
#define DBR_UX0_LENGTH		4

#define DBR_PD0			"pd0:"
#define DBR_PD0_LENGTH		4

/* a theme's background image */
#define DBR_THEME_IMAGE_WIDTH	960
#define DBR_THEME_IMAGE_HEIGHT	512

/* a folder's icon */
#define DBR_ICON0_TYPE_FOLDER	7

/* the phone application: its title is the telephony plugin's to give */

/* the game plugin's promoter waits for another application */
#define GAME_ERROR_PROMOTE_PENDING	0x8010112B

/* how much of the step an icon moved out of the waiting page is */
#define DBR_PROGRESS_THEME	1.01f
#define DBR_PROGRESS_REMOVE	0.3f
#define DBR_ICON_TYPE_POWER	6
#define DBR_ICON0_TYPE_POWER	8
/* what refreshing a system application did to a part of it */
#define DBR_STATE_ADDED		1
#define DBR_STATE_UPDATED	2
#define DBR_STATE_REMOVED	3
#define LSDB_KEY_PARENTAL_LOCK	0x18B45AA7u
#define DBR_USERS_MAX		64
#define DBR_PROGRESS_REFRESH	0.25f
#define DBR_PROGRESS_HIDDEN	0.01f
#define DBR_PROGRESS_SYSTEM_APP	0.35f
#define DBR_PROGRESS_LEFTOVER	0.04f
/* the background colours a page may have, and with the wave backgrounds */
#define DBR_PAGE_COLORS		30
#define DBR_PAGE_COLORS_WAVE	31
/* the power button of a PS TV: its name among the titles, in a theme, and its place */
#define DBR_TITLE_POWER_BUTTON	"POWER_BUTTON"
#define DBR_THEME_POWER		""
#define DBR_THEME_ICON_POWER	6	/* HomeProperty::GetIconParam's type for it */
#define DBR_POWER_BUTTON_POS	2

/* the appmeta left in ur0 of applications that are gone */
static const char *s_leftoverDirs[1] = { "ur0:appmeta" };
/* where the memory card holds applications */
static const char *s_cardDirs[3] = { "ux0:appmeta", "ux0:pspemu/PSP/GAME", "ux0:psm" };
/* how much of the step one of the database's set-up steps is, and a folder's icon */
const float g_dbrProgressSetup = 1.0f;
const float g_dbrProgressFolder = 0.33f;
/* the home shows no icon after the recovery */
#define DBR_ERROR_NO_ICONS		((int)0x80105E05)
#define DBR_DATABASE_VERSION		60
#define DBR_PROGRESS_MOVE	0.85f

/* the system applications, in the order of their icons on a new home */
static const char *const s_layoutTitles[] = {
#if FW_TYPE_TOOL
	"NPXS10998", NULL, "NPXS10003", "NPXS10008", "NPXS10006",
	"NPXS10014", "NPXS10001", "NPXS10013", NULL, "NPXS10094",
#else
	"NPXS10007", "NPXS10002", "NPXS10003", "NPXS10008", "NPXS10006",
	"NPXS10014", "NPXS10001", "NPXS10013", "NPXS10021", "NPXS10094",
#endif
	"NPXS10010", "NPXS10009", "NPXS10004", "NPXS10072", "NPXS10091",
	"NPXS10026", "NPXS10000", "NPXS10012", NULL, "NPXS10015",
#if FW_TYPE_TOOL
	"NPXS10033", "NPXS10034", "NPXS10031", "NPXS10104", NULL,
	NULL, NULL, NULL, NULL, NULL,
#endif
};

static const char *const s_layoutTitlesDolce[] = {
#if FW_TYPE_TOOL
	"NPXS10998", "NPXS10003", NULL, "NPXS10008", "NPXS10006",
#else
	"NPXS10002", "NPXS10003", NULL, "NPXS10008", "NPXS10006",
#endif
	"NPXS10014", "NPXS10001", "NPXS10098", "NPXS10010", "NPXS10009",
	"NPXS10004", "NPXS10072", "NPXS10091", "NPXS10026", "NPXS10094",
	"NPXS10015", NULL, NULL, NULL, NULL,
#if FW_TYPE_TOOL
	"NPXS10033", "NPXS10034", "NPXS10031", "NPXS10104", NULL,
	NULL, NULL, NULL, NULL, NULL,
#endif
};

/* the system applications without an icon */
static const char *const s_hiddenTitles[] = {
	"NPXS10016", "NPXS10023", "NPXS10017", "NPXS10037", "NPXS10063",
	"NPXS10027", "NPXS10029", "NPXS10035", "NPXS10032", "NPXS10018",
	"NPXS10036", "NPXS10090", "NPXS10025", "NPXS10024", "NPXS10065",
	"NPXS10077", "NPXS10079", "NPXS10080", "NPXS10073", "NPXS10074",
	"NPXS10081", "NPXS10078", "NPXS10083", "NPXS10084", "NPXS10085",
	"NPXS10092", "NPXS10095", "NPXS10100", "NPXS10101",
#if FW_TYPE_TOOL
	"NPXS10002", "NPXS10030", "NPXS10068", "NPXS10103",
#else
	"NPXS10031", "NPXS10028",
#endif
};

/* PS TV's: a retail one ends with the application the activities are shown by */
static const char *s_hiddenTitlesDolce[] = {
	"NPXS10016", "NPXS10023", "NPXS10017", "NPXS10037", "NPXS10063",
	"NPXS10027", "NPXS10029", "NPXS10035", "NPXS10032", "NPXS10018",
	"NPXS10036", "NPXS10090", "NPXS10025", "NPXS10024", "NPXS10065",
	"NPXS10077", "NPXS10079", "NPXS10080", "NPXS10073", "NPXS10074",
	"NPXS10081", "NPXS10078", "NPXS10083", "NPXS10084", "NPXS10085",
	"NPXS10092", "NPXS10100", "NPXS10101",
#if FW_TYPE_TOOL
	"NPXS10002", "NPXS10030", "NPXS10068", "NPXS10103",
#else
	"NPXS10031", "NPXS10028", "TOPICS_LA",
#endif
};

#define DBR_COUNT_OF(array)	(sizeof(array) / sizeof((array)[0]))

DbrPromoterApp *g_dbrPromoterApp;

static inline const char *const *dbrGetLayoutTitles(unsigned int *count)
{
	const char *const *titles = system::Model::GetType() == system::Model::Type_Dolce
		? s_layoutTitlesDolce : s_layoutTitles;

	*count = system::Model::GetType() == system::Model::Type_Dolce
		? DBR_COUNT_OF(s_layoutTitlesDolce) : DBR_COUNT_OF(s_layoutTitles);
	return titles;
}

static inline const char *dbrGetActivityTitle(void)
{
	return SceActivityDb_6D8000C1() != 0 ? SceActivityDb_E6C23731() : NULL;
}

static inline const char *const *dbrGetHiddenTitles(unsigned int *count)
{
	const char *const *titles;

	if (system::Model::GetType() == system::Model::Type_Dolce) {
		for (unsigned int i = 0; i < DBR_COUNT_OF(s_hiddenTitlesDolce); i++) {
			if (sce_paf_strcmp(s_hiddenTitlesDolce[i], "TOPICS_LA") == 0)
				s_hiddenTitlesDolce[i] = dbrGetActivityTitle();
		}
		titles = s_hiddenTitlesDolce;
	} else {
		titles = s_hiddenTitles;
	}
	*count = system::Model::GetType() == system::Model::Type_Dolce
		? DBR_COUNT_OF(s_hiddenTitlesDolce) : DBR_COUNT_OF(s_hiddenTitles);
	return titles;
}

/* 0x81005750 */
DbrPromoterApp::DbrPromoterApp()
	: m_plugin(NULL), m_gamePlugin(NULL), m_client(NULL), m_intoFolders(false), m_total(0),
	  m_done(0), m_queue(NULL), m_gameMutex("SceDbrPromoterAppGame", 0), m_pageColor(0)
{
	m_layoutTitles = dbrGetLayoutTitles(&m_layoutTitleCount);
	m_hiddenTitles = dbrGetHiddenTitles(&m_hiddenTitleCount);

	job::JobQueue::Option option;

	option.priority = JOB_QUEUE_PRIORITY;
	option.stackSize = JOB_QUEUE_STACK_SIZE;
	m_queue = new job::JobQueue("SceDbrPromoterApp", &option);
	g_dbrPromoterApp = this;
}

/* 0x81005874 */
DbrPromoterApp::~DbrPromoterApp()
{
	m_theme.reset();
	if (m_client != NULL)
		operator delete(SceLsdb_56D8DCF0(m_client));
	m_client = NULL;
	g_dbrPromoterApp = NULL;
	delete m_queue;
	m_queue = NULL;
}

/* 0x81005996 */
int DbrPromoterApp::Init()
{
	m_plugin = Plugin::Find("dbrecovery_plugin");
	m_pageColor = m_plugin->GetArg("pagec", NULL);
	m_theme = *(const common::SharedPtr<LsdbThemeInfo> *)
		((DbRecoveryPluginInterface *)m_plugin->GetInterface(1))->GetOwner();

	Plugin *game = Plugin::Find("game_plugin");

	if (game == NULL)
		return -1;
	m_gamePlugin = (GamePluginInterface *)game->GetInterface(1);

	AppInfoSClient *client = new AppInfoSClient;

	m_client = client != NULL ? SceLsdb_D322A870(client) : NULL;
	if (m_client == NULL)
		return -1;
	return 0;
}

/* 0x81005AC0 */
void DbrPromoterApp::UpdateFolderIcons()
{
	if (m_changedFolders.size() != 0) {
		graph::SurfacePool *pool = (graph::SurfacePool *)(int)m_plugin->GetArg("spool", NULL);

		if (pool != NULL)
			dbRecoveryUpdateFolderIcons(pool, m_client, &m_changedFolders);
		m_changedFolders.clear();
	}
}

/* 0x81005B3E */
void DbrPromoterApp::AddProgress(float step)
{
	m_done += step;
	if (m_done < m_total)
		dbRecoverySetStepRatio(m_done / m_total);
}

/* 0x81005BA2 */
void DbrPromoterApp::AddChangedFolder(int pageNo)
{
	if (LSDB_IS_FOLDER_ID(pageNo)) {
		if (m_changedFolders.end() ==
		    find(m_changedFolders.begin(), m_changedFolders.end(), pageNo))
			m_changedFolders.push_back(pageNo);
	}
}

/* 0x81005C28 */
int DbrPromoterApp::SetupOrRemoveApp(const string *titleId)
{
	LsdbAppInfoPtr info(new LsdbAppInfo);
	int ret = SceLsdb_87EE0526(m_client, titleId, &info);

	if (ret != 0)
		return ret;

	const char *path = sceLsdbGetOriginalPath(&info);

	if ((path == NULL || sce_paf_memcmp(path, DBR_UX0, DBR_UX0_LENGTH) != 0) &&
	    SceLsdb_298134FE(&info) != 2)
		return 0;

	m_gameMutex.Lock();
	ret = ((int (*)(const LsdbAppInfoPtr *, int))
		m_gamePlugin->func[DBR_GAME_FUNC_SETUP_UR0])(&info, 1);
	m_gameMutex.Unlock();
	if (ret == 0)
		return 0;

	int pageNo = 0;

	if (SceLsdb_B33FE18E(m_client, titleId, true, &pageNo) == 0)
		AddChangedFolder(pageNo);
	return ret;
}

/* 0x81005E84 */
int DbrPromoterApp::AddPage(int pageNo)
{
	LsdbPage page;

	page.bgColor = m_pageColor;
	if (m_theme.get() != NULL && pageNo < LSDB_THEME_PAGES) {
		const BackgroundParam *bg = &m_theme->m_homeProperty.m_bgParam[pageNo];

		if (bg->m_imageFilePath.length() != 0) {
			shellThemeInfoGetFilePath(m_theme.get(), &page.themeFile, bg->m_imageFilePath);
			page.texWidth = DBR_THEME_IMAGE_WIDTH;
			page.texHeight = DBR_THEME_IMAGE_HEIGHT;
			page.imageWidth = DBR_THEME_IMAGE_WIDTH;
			page.imageHeight = DBR_THEME_IMAGE_HEIGHT;
		}
		if (bg->m_waveType >= 0)
			page.bgColor = bg->m_waveType;
		page.fontColor = bg->GetFontColor();
	}

	int ret;

	SceLsdb_DEC47CBD(true);
	{
		LsdbIconList icons;

		ret = SceLsdb_3387B5A3(m_client, pageNo, &icons, &page);
	}
	SceLsdb_DEC47CBD(false);
	return ret;
}

/* 0x81005F50 */
int DbrPromoterApp::FindFreePlace(int *pageNo, int *pos)
{
	int count = SceLsdb_94128795(m_client);
	int freePos = 0;
	int result = 0;

	if (count < 0)
		return count;

	int page = count;
	LsdbIconListPtr icons(new LsdbIconList);
	LsdbPageIconLists lists(1, icons);
	int ret = SceLsdb_D74AC354(m_client, count - 1, 1, &lists);

	if (ret != 0)
		return ret;

	if (icons->size() == 0 || (*icons)[icons->size() - 1]->pos < LSDB_PAGE_ICONS - 1) {
		if (icons->size() != 0)
			freePos = (*icons)[icons->size() - 1]->pos + 1;
		page = count - 1;
	} else if (page < DBR_PROMOTER_PAGES_MAX) {
		ret = AddPage(page);
		if (ret != 0)
			return ret;
	} else {
		page = LSDB_PAGE_NO_FOLDERS;
		for (int i = DBR_PROMOTER_PAGES_MAX - 1; i >= 0; i--) {
			ret = SceLsdb_D74AC354(m_client, i, 1, &lists);
			if (ret != 0)
				return ret;
			if (icons->size() < LSDB_PAGE_ICONS) {
				int last = LSDB_PAGE_ICONS - 1;

				for (int j = icons->size() - 1; j >= 0; j--) {
					if (icons->at(j)->pos != last)
						break;
					last--;
				}
				freePos = last;
				page = i;
				break;
			}
		}
	}
	*pageNo = page;
	*pos = freePos;
	return result;
}

/* 0x81006248 */
int DbrPromoterApp::PlaceWaitingIcons(LsdbIconListPtr *icons)
{
	int moved = 0;

	for (LsdbIconList::iterator it = (*icons)->begin(); it != (*icons)->end(); ++it) {
		if (SceLsdb_4DB9BCB4(m_client) >= DBR_PROMOTER_ICONS_MAX)
			break;
		m_done += DBR_PROGRESS_MOVE;
		if (m_done < m_total)
			dbRecoverySetStepRatio(m_done / m_total);

		int pageNo = 0;
		int pos = 0;

		if (FindFreePlace(&pageNo, &pos) != 0 || pageNo == LSDB_PAGE_NO_FOLDERS)
			break;
		if ((*it)->titleId.length() == 0 || SetupOrRemoveApp(&(*it)->titleId) == 0) {
			vector<int> fromPages;
			vector<int> toPages;
			vector<int> fromPositions;
			vector<int> toPositions;

			fromPages.push_back(LSDB_PAGE_NO_FOLDERS);
			fromPositions.push_back((*it)->pos);
			toPages.push_back(pageNo);
			toPositions.push_back(pos);
			if (SceLsdb_BF7AFB42(m_client, &fromPages, &fromPositions, &toPages,
					     &toPositions) != 0)
				continue;
			moved++;
		}
	}
	return moved;
}

/* 0x810064FE */
int DbrPromoterApp::PlaceAllWaitingIcons()
{
	LsdbIconListPtr icons(new LsdbIconList);
	LsdbPageIconLists lists(1, icons);
	int ret;
	int moved;

	do {
		ret = SceLsdb_D74AC354(m_client, LSDB_PAGE_NO_FOLDERS, 1, &lists);
		if (ret != 0)
			break;
		if (icons->size() == 0)
			break;
		moved = PlaceWaitingIcons(&icons);
		if (icons->size() != LSDB_PAGE_ICONS)
			break;
	} while (moved != 0);
	return ret;
}

/* 0x81006608 */
int DbrPromoterApp::IsPlaceTaken(int pageNo, int pos)
{
	LsdbIconListPtr icons(new LsdbIconList);
	LsdbPageIconLists lists(1, icons);
	int ret = SceLsdb_D74AC354(m_client, pageNo, 1, &lists);

	if (ret != 0) {
		if (ret == (int)LSDB_ERROR_NOT_FOUND) {
			if (AddPagesUpTo(pageNo) == 0)
				return 0;
		}
		return 1;
	}
	for (unsigned int i = 0; i < icons->size() && icons->at(i)->pos <= pos; i++) {
		if (icons->at(i)->pos == pos)
			return 1;
	}
	return 0;
}

/* whether the icons, in the order of their positions, have one at a position */
static inline bool dbrHasIconAt(LsdbIconList *icons, int pos)
{
	for (LsdbIconList::iterator it = icons->begin(); it != icons->end(); ++it) {
		if ((*it)->pos == pos)
			return true;
		if (pos < (*it)->pos)
			break;
	}
	return false;
}

/* 0x81006886: 1 when the place is free, or was moved to a free position of its page */
static int dbrFindFreePos(LsdbIconList *icons, LsdbIconLocation *location)
{
	if (!dbrHasIconAt(icons, location->pos))
		return 1;
	if (icons->size() < LSDB_PAGE_ICONS) {
		for (int i = 0; i < LSDB_PAGE_ICONS; i++) {
			if (!dbrHasIconAt(icons, i) && !SceLsdb_74DDAE58(location->pageNo, i)) {
				location->pos = i;
				return 1;
			}
		}
	}
	return 0;
}

/* 0x8100691A */
int DbrPromoterApp::FindPlaceInFolder(int *pageNo, int *pos, LsdbIconLocation *location,
				      bool *newFolder)
{
	LsdbIconListPtr icons(new LsdbIconList);
	LsdbPageIconLists lists(1, icons);

	if (SceLsdb_D74AC354(m_client, location->pageNo, 1, &lists) == 0) {
		if (dbrFindFreePos(icons.get(), location) != 0) {
			*pageNo = location->pageNo;
			*pos = location->pos;
			return 0;
		}
		return FindFreePlace(pageNo, pos);
	}

	vector<int> folders;
	int ret = SceLsdb_148D7572(m_client, &location->folderTitle, &folders);

	if (ret == 0) {
		for (vector<int>::iterator it = folders.begin(); it != folders.end(); ++it) {
			int folder = *it;

			ret = SceLsdb_D74AC354(m_client, folder, 1, &lists);
			if (ret != 0)
				return ret;
			if (dbrFindFreePos(icons.get(), location) != 0) {
				*pageNo = folder;
				*pos = location->pos;
				return 0;
			}
		}
	} else if (ret == (int)LSDB_ERROR_NOT_FOUND) {
		if (IsPlaceTaken(location->folderPageNo, location->folderPos) != 0) {
			ret = FindFreePlace(&location->folderPageNo, &location->folderPos);
			if (ret != 0)
				return ret;
		}
		*pageNo = location->folderPageNo;
		*pos = location->folderPos;
		*newFolder = true;
		return 0;
	}
	return FindFreePlace(pageNo, pos);
}

/* 0x81006D6E */
int DbrPromoterApp::FindPlaceInLastFolder(int *pageNo, int *pos, bool *newFolder,
					  LsdbIconLocation *location)
{
	int count = SceLsdb_94128795(m_client);

	if (count < 0)
		return count;
	if (count == 0) {
		int ret = AddPage(0);

		if (ret != 0)
			return ret;
		count = 1;
	}

	LsdbIconListPtr icons(new LsdbIconList);
	int last = count - 1;
	LsdbPageIconLists lists(1, icons);

	for (;;) {
		int ret = SceLsdb_D74AC354(m_client, last, 1, &lists);

		if (ret < 0)
			return ret;

		LsdbIcon *icon = NULL;

		if (icons->size() != 0)
			icon = icons->at(icons->size() - 1).get();
		if (icons->size() != 0 && icon->type == LSDB_ICON_TYPE_FOLDER &&
		    icon->folder->iconCount != LSDB_PAGE_ICONS) {
			*pageNo = icon->folder->id;
			*pos = icon->folder->iconCount;
			break;
		}
		if (icons->size() < LSDB_PAGE_ICONS) {
			char title[64];

			*pageNo = last;
			*pos = icons->size();
			sce_paf_snprintf(title, sizeof(title), "folder %d-%d", count, icons->size());
			location->folderTitle = title;
			*newFolder = true;
			break;
		}
		if (count >= DBR_PROMOTER_PAGES_MAX) {
			*pageNo = LSDB_PAGE_NO_FOLDERS;
			break;
		}
		ret = AddPage(count);
		if (ret < 0)
			return ret;
		last = count;
		count++;
	}
	return 0;
}

/* 0x81007024 */
int DbrPromoterApp::FindPlace(const char *titleId, int *pageNo, DbrAppRegistration *registration,
			      bool *newFolder, LsdbIconLocation *location)
{
	if (registration->liveAreaState == 0 || *pageNo == -1) {
		*pageNo = -1;
		return 0;
	}
	if (SceLsdb_4DB9BCB4(m_client) >= DBR_PROMOTER_ICONS_MAX) {
		*pageNo = LSDB_PAGE_NO_FOLDERS;
		return 0;
	}

	LsdbIcon *icon = registration->icon.get();

	if (m_intoFolders)
		return FindPlaceInLastFolder(pageNo, &icon->pos, newFolder, location);
	if (icon->pos >= 0)
		return AddPagesUpTo(*pageNo);

	const char *path = sceLsdbGetOriginalPath(&registration->info);
	int result = 0;

	if (path != NULL && sce_paf_memcmp(path, DBR_UX0, DBR_UX0_LENGTH) == 0 &&
	    SceLsdb_0746F1E9(titleId, location)) {
		int page = location->pageNo;

		if (LSDB_IS_FOLDER_ID(page))
			return FindPlaceInFolder(pageNo, &registration->icon->pos, location,
						 newFolder);

		int ret = AddPagesUpTo(page);

		if (ret != 0)
			return ret;
		*pageNo = location->pageNo;
		registration->icon->pos = location->pos;
		return result;
	}

	int ret = FindFreePlace(pageNo, &registration->icon->pos);

	if (ret != 0)
		return ret;
	return result;
}

template<class T> static inline void dbrEnqueueJob(job::JobQueue *queue, T *item)
{
	common::SharedPtr<job::JobItem> job(item);

	queue->Enqueue(job);
}

/* 0x81007172 */
int DbrPromoterApp::RegisterApp(const string *path, const char *titleId, AppInfoSClient *client,
				DbrAppRegistration *registration, int *pageNo)
{
	bool newFolder = false;
	DbrIconLocation location;
	int ret = FindPlace(titleId, pageNo, registration, &newFolder, &location);

	if (ret != 0)
		return ret;

	ret = SceLsdb_84D3F674(client, &registration->info, *pageNo,
			       &registration->icon, &registration->related);
	if (ret == 0)
		AddChangedFolder(*pageNo);
	if (ret == 0 && newFolder) {
		LsdbIconPtr folder(new LsdbIcon);

		folder->icon0Type = DBR_ICON0_TYPE_FOLDER;
		folder->type = LSDB_ICON_TYPE_FOLDER;
		folder->title = location.folderTitle;
		folder->pos = registration->icon->pos;
		registration->icon->pos = location.pos;
		ret = SceLsdb_E786531F(client, *pageNo, &registration->icon,
				       &folder, NULL, 0);
		if (ret != 0)
			return ret;
		AddChangedFolder(folder->folder->id);
		*pageNo = folder->folder->id;
	} else if (ret == (int)LSDB_ERROR_POSITION_USED) {
		ret = FindFreePlace(pageNo, &registration->icon->pos);
		if (ret != 0)
			return ret;
		ret = SceLsdb_84D3F674(client, &registration->info, *pageNo,
				       &registration->icon, &registration->related);
		if (ret != 0)
			return ret;
	} else if (ret != 0) {
		return ret;
	}

	if (path->c_str() != NULL && sce_paf_memcmp(path->c_str(), DBR_UX0, DBR_UX0_LENGTH) == 0) {
		if (*pageNo != LSDB_PAGE_NO_FOLDERS && *pageNo != -1) {
			dbrEnqueueJob(m_queue, new DbrSetUpUr0AppMetaJob(registration->info, 1));
		}
	} else {
		if (path->c_str() != NULL &&
		    sce_paf_memcmp(path->c_str(), DBR_PD0, DBR_PD0_LENGTH) == 0) {
			dbrEnqueueJob(m_queue, new DbrSetUpUr0AppMetaJob(registration->info, 0));
		}
		if (sceLsdbGetMetaContentsPath(&registration->info) == 0)
			SceLsdb_C875C57A(&string(titleId), SceLsdb_C070E42E(&registration->info));
	}
	return 0;
}

/* 0x81028310 */
int DbrSetUpUr0AppMetaJob::Run()
{
	DbrPromoterApp *promoter = g_dbrPromoterApp;
	int type = m_type;

	promoter->m_gameMutex.Lock();

	int ret = ((int (*)(const LsdbAppInfoPtr *, int))
		promoter->m_gamePlugin->func[DBR_GAME_FUNC_SETUP_UR0])(&m_info, type);

	promoter->m_gameMutex.Unlock();
	return ret;
}

/* 0x810076CA */
int DbrPromoterApp::PromoteApp(const char *dir, const char *titleId, bool update, int pageNo,
			       int pos)
{
	DbrAppRegistration registration;
	string path = string(dir) + "/" + titleId;

	m_gameMutex.Lock();

	int ret = ((int (*)(const char *, bool, DbrAppRegistration *))
		m_gamePlugin->func[DBR_GAME_FUNC_PROMOTE])(path.c_str(), true, &registration);

	m_gameMutex.Unlock();
	if (ret == 1)
		return 0;
	if (ret == 2) {
		if (pageNo >= 0) {
			LsdbIconPtr icon(new LsdbIcon);
			int found = SceLsdb_DE0DA538(m_client, &string(titleId), &icon, &pageNo, false);

			if (found != 0)
				return found;
			pos = icon->pos;
		}

		int removed = SceLsdb_B33FE18E(m_client, &string(titleId), false, NULL);

		if (removed != 0)
			return removed;
	} else if (ret != 0) {
		if (ret == (int)GAME_ERROR_PROMOTE_PENDING) {
			DbrPendingApp pending;

			pending.path = dir;
			pending.titleId = titleId;
			pending.pageNo = pageNo;
			pending.pos = pos;
			pending.update = update;
			m_pending.push_back(pending);
		}
		if (ret != (int)GAME_ERROR_PROMOTE_PENDING)
			sce_paf_printf_dummy();
		return ret;
	}

	registration.icon->pos = pos;
	if (update) {
		LsdbValue &appconf = (*registration.info)[LSDB_KEY_APPCONF];
		LsdbValue &current = (*registration.info)[LSDB_KEY_APPCONF];
		SceInt64 bits = DBR_APPCONF_UPDATED;

		if (current.type == LSDB_VALUE_INTEGER)
			bits = current.integer | DBR_APPCONF_UPDATED;
		appconf.SetInteger(bits);
	}
	return RegisterApp(&path, titleId, m_client, &registration, &pageNo);
}

/* 0x810080DA */
int DbrPromoterApp::PromotePhoneApp(const char *dir, const char *titleId, bool update, int pageNo,
				    int pos)
{
	int ret = 0;
	Plugin *plugin = Plugin::Find("telephony_plugin");

	if (plugin != NULL) {
		TelephonyPluginInterface *interface =
			(TelephonyPluginInterface *)plugin->GetInterface(1);

		if (interface != NULL) {
			DbrTelephonyModem *modem = (DbrTelephonyModem *)interface->getModem();

			if (modem != NULL) {
				const char *phoneTitleId = NULL;

				if (modem->GetPhoneTitleId(&phoneTitleId) == 0 && phoneTitleId != NULL) {
					if (sce_paf_strcmp(titleId, phoneTitleId) != 0) {
						ret = PromoteApp(dir, titleId, update, -1, -1);
						if (ret == 0)
							ret = PromoteApp(dir, phoneTitleId, update,
									 pageNo, pos);
					} else {
						ret = PromoteApp(dir, titleId, update, pageNo, pos);
					}
				}
			}
		}
	}
	return ret;
}

/* 0x810081A0 */
void DbrPromoterApp::PromotePendingApps()
{
	vector<DbrPendingApp> pending;

	while (m_pending.size() != 0 && pending.size() != m_pending.size()) {
		pending.swap(m_pending);
		m_pending.clear();
		for (vector<DbrPendingApp>::iterator it = pending.begin(); it != pending.end(); ++it) {
			const char *titleId = it->titleId.c_str();
			const char *dir = it->path.c_str();
			int pageNo = it->pageNo;
			int pos = it->pos;

			if (sce_paf_strcmp(titleId, DBR_TITLE_ID_PHONE) != 0)
				PromoteApp(dir, titleId, false, pageNo, pos);
			else
				PromotePhoneApp(dir, titleId, false, pageNo, pos);
		}
	}
}

/* a value's integer, 0 for a text */
static inline SceInt64 dbrValueInteger(const LsdbValue &value)
{
	return value.type == LSDB_VALUE_INTEGER ? value.integer : 0;
}

/* a value given another's type and content */
static inline void dbrAssignValue(LsdbValue *value, const LsdbValue &other)
{
	if (value == &other)
		return;
	if (other.type == LSDB_VALUE_INTEGER) {
		if (value->type == LSDB_VALUE_TEXT) {
			delete value->text;
			value->text = NULL;
		}
		value->integer = other.integer;
	} else if (other.type == LSDB_VALUE_TEXT) {
		if (value->type == LSDB_VALUE_TEXT && value->text != NULL)
			*value->text = *other.text;
		else
			value->text = new string(other.text != NULL ? *other.text : string(""));
	}
	value->type = other.type;
}

static inline bool dbrValuesEqual(const LsdbValue &left, const LsdbValue &right)
{
	if (left.type != right.type)
		return false;
	if (left.type == LSDB_VALUE_INTEGER)
		return left.integer == right.integer;
	if (left.type != LSDB_VALUE_TEXT || left.text == NULL || right.text == NULL)
		return false;
	return *left.text == *right.text;
}

/* whether a parameter stays as the database has it when its application is promoted again */
static inline bool dbrIsKeptKey(unsigned int key)
{
	if (key == LSDB_KEY_LIVEAREA_PATH || key == LSDB_KEY_APPCONF)
		return false;
	if (key == LSDB_KEY_PARENTAL_LOCK || key == LSDB_KEY_PARENTAL_LEVEL)
		return true;

	const unsigned int *keys = &s_lsdbKeys.liveareaPath;

	for (unsigned int i = 0; i < 7; i++) {
		if (keys[i] == key)
			return true;
	}
	return false;
}

/* an icon given what the promoted one shows; state is set when something changed */
static inline void dbrCopyIcon(LsdbIconPtr icon, const LsdbIconPtr *promoted, int *state)
{
	if (icon->title != (*promoted)->title) {
		icon->title = (*promoted)->title;
		*state = DBR_STATE_UPDATED;
	}
	if (icon->iconPath != (*promoted)->iconPath) {
		icon->iconPath = (*promoted)->iconPath;
		*state = DBR_STATE_UPDATED;
	}
	if (icon->type != (*promoted)->type) {
		icon->type = (*promoted)->type;
		*state = DBR_STATE_UPDATED;
	}
	if (icon->titleId != (*promoted)->titleId) {
		icon->titleId = (*promoted)->titleId;
		*state = DBR_STATE_UPDATED;
	}
	if (icon->icon0Type != (*promoted)->icon0Type) {
		icon->icon0Type = (*promoted)->icon0Type;
		*state = DBR_STATE_UPDATED;
	}
	if (icon->command != (*promoted)->command) {
		icon->command = (*promoted)->command;
		*state = DBR_STATE_UPDATED;
	}
	if (icon->parentalLockLv != (*promoted)->parentalLockLv) {
		icon->parentalLockLv = (*promoted)->parentalLockLv;
		*state = DBR_STATE_UPDATED;
	}
}

static inline bool dbrIsUx0Path(const char *path)
{
	return path != NULL && sce_paf_memcmp(path, DBR_UX0, DBR_UX0_LENGTH) == 0;
}

/* 0x8100827A */
static bool dbrIsOnMemoryCard(AppInfoSClient *client, const string *titleId)
{
	bool ret = false;
	LsdbValue value;

	if (SceLsdb_DB73BD7E(client, titleId, LSDB_KEY_ORG_PATH, &value) == 0) {
		const char *path = LsdbValueText(value);

		if (dbrIsUx0Path(path))
			ret = true;
	}
	return ret;
}

/* 0x8100831A */
int DbrPromoterApp::SaveIconLocations()
{
	int count = SceLsdb_94128795(m_client);

	if (count < 0)
		return count;
	if (count == 0)
		return 0;

	LsdbPageIconLists pages;

	for (int i = 0; i < count; i++)
		pages.push_back(LsdbIconListPtr(new LsdbIconList));

	int ret = SceLsdb_D74AC354(m_client, 0, count, &pages);

	if (ret != 0)
		return ret;

	int pageNo = 0;

	for (LsdbPageIconLists::iterator page = pages.begin(); page != pages.end(); ++page) {
		for (LsdbIconList::iterator it = (*page)->begin(); it != (*page)->end(); ++it) {
			LsdbIcon *icon = it->get();

			if (icon->titleId.length() != 0 &&
			    dbrIsOnMemoryCard(m_client, &icon->titleId)) {
				const char *titleId = icon->titleId.c_str();
				LsdbIconLocation location = { pageNo, icon->pos, 0, 0, NULL };

				SceLsdb_2AB5A403(titleId, &location);
			} else if (icon->type == LSDB_ICON_TYPE_FOLDER && icon->folder != NULL) {
				LsdbIconListPtr icons(new LsdbIconList);
				LsdbPageIconLists lists(1, icons);

				ret = SceLsdb_D74AC354(m_client, icon->folder->id, 1, &lists);
				if (ret != 0)
					continue;
				for (LsdbIconList::iterator child = icons->begin();
				     child != icons->end(); ++child) {
					LsdbIcon *inside = child->get();

					if (dbrIsOnMemoryCard(m_client, &inside->titleId)) {
						const char *titleId = inside->titleId.c_str();
						LsdbIconLocation location = {
							icon->folder->id, inside->pos, pageNo,
							icon->pos, icon->title.c_str()
						};

						SceLsdb_2AB5A403(titleId, &location);
					}
				}
			}
		}
		pageNo++;
	}
	return ret;
}

/* 0x810086C8 */
int DbrPromoterApp::PromoteThemes()
{
	Dir dir;
	DirEnt entry;
	GameJobParam param = { { 0 }, true };

	if (dir.Open("ux0:theme") != 0)
		return 0;
	while (dir.Read(&entry) == 0) {
		if (entry.type == DirEnt::Type_Dir && entry.name.length() != 0 &&
		    entry.name.c_str()[0] != '.') {
			AddProgress(DBR_PROGRESS_THEME);
			sce_paf_snprintf(param.path, sizeof(param.path), "ux0:theme/%s",
					 entry.name.c_str());
			((int (*)(const GameJobParam *))
				m_gamePlugin->func[DBR_GAME_FUNC_PARAM_JOB_RUN])(&param);
		}
	}
	return 0;
}

/* 0x8100882E */
int DbrPromoterApp::PromoteAppsIn(const char *dir, bool onlyNew, bool update)
{
	int mounted = 0;

	if (sce_paf_memcmp(dir, "ux0:pspemu/PSP/GAME", sizeof("ux0:pspemu/PSP/GAME")) == 0) {
		int ret = ((int (*)(void))m_gamePlugin->func[DBR_GAME_FUNC_PSPEMU_WORK_MOUNT])();

		mounted = 1;
		if (ret != 0)
			return 0;
	}
	do {
		Dir list;

		if (list.Open(dir) != 0)
			break;

		DirEnt entry;

		while (list.Read(&entry) == 0) {
			if (entry.type == DirEnt::Type_Dir && entry.name.length() != 0 &&
			    entry.name.c_str()[0] != '.') {
				AddProgress(DBR_PROGRESS_APP);
				if (!onlyNew || SceLsdb_76EC65E3(m_client, &entry.name) == 0)
					PromoteAnyApp(dir, entry.name.c_str(), update, 0, -1);
			}
		}
	} while (0);
	if (mounted)
		((int (*)(void))m_gamePlugin->func[DBR_GAME_FUNC_PSPEMU_WORK_UNMOUNT])();
	return 0;
}

/* 0x810089CA */
int DbrPromoterApp::QueryTitlesByPath(const char *pattern, vector<string> *titleIds)
{
	LsdbQueryCondition condition;

	condition.next = NULL;
	condition.key = LSDB_KEY_ORG_PATH;
	condition.op = LSDB_QUERY_OP_LIKE;

	{
		LsdbValue value(LSDB_VALUE_TEXT);

		value.SetText(pattern);
		condition.values.push_back(value);
	}

	int ret = SceLsdb_DD7D68C0(m_client, &condition, titleIds, 1);

	if (ret != 0)
		return ret;
	return ret;
}

/* 0x8102812C */
int DbrRemoveUr0AppMetaJob::Run()
{
	for (vector<string>::iterator it = m_titleIds->begin(); it != m_titleIds->end(); ++it) {
		string path = string("ur0:appmeta") + '/' + *it;

		Dir::RemoveRecursive(path.c_str());
	}
	return 0;
}

/* 0x81008AAC */
int DbrPromoterApp::RemoveAppsByPath(const char *pattern)
{
	vector<string> titleIds;

	if (QueryTitlesByPath(pattern, &titleIds) != 0)
		return 0;

	{
		common::SharedPtr<job::JobItem> job(new DbrRemoveUr0AppMetaJob(&titleIds));

		m_queue->Enqueue(job);
	}
	for (vector<string>::iterator it = titleIds.begin(); it != titleIds.end(); ++it) {
		m_done += DBR_PROGRESS_REMOVE;
		if (m_done < m_total)
			g_dbRecoveryProgress = g_dbRecoveryProgressBase +
					       g_dbRecoveryProgressSpan * min(m_done / m_total, 100.0f);

		int pageNo = 0;

		if (SceLsdb_B33FE18E(m_client, &*it, true, &pageNo) == 0)
			AddChangedFolder(pageNo);
	}
	m_queue->WaitEmpty();
	return 0;
}

/* 0x81008CFA */
int DbrPromoterApp::AddPowerIcon(int pageNo, int pos)
{
	LsdbIconPtr icon(new LsdbIcon);

	if (m_intoFolders)
		pos = 0;
	icon->pos = pos;
	icon->iconPath = "vs0:data/internal/icon/power.png";
	icon->type = DBR_ICON_TYPE_POWER;
	icon->icon0Type = DBR_ICON0_TYPE_POWER;

	int ret = AddPagesUpTo(pageNo);

	if (ret != 0)
		return ret;
	ret = SceLsdb_ED996867(m_client, pageNo, &icon);
	if (ret != 0)
		return ret;
	return 0;
}

/* 0x81008F0E */
int DbrPromoterApp::PromoteSystemApps(const char *const *titles, int count, float step)
{
	for (int i = 0; i < count; i++) {
		const char *titleId = titles[i];

		if (titleId != NULL && titleId[0] != '\0') {
			AddProgress(step);

			bool missing = false;

			if (SceLsdb_76EC65E3(m_client, &string(titleId)) == 0)
				missing = true;
			if (missing) {
				string path;
				const char *dirs[2] = { "vs0:app", "pd0:app" };

				for (unsigned int j = 0; j < 2; j++) {
					if (sce_paf_strcmp(titles[i], DBR_TITLE_POWER_BUTTON) == 0) {
						AddPowerIcon(i / LSDB_PAGE_ICONS, i % LSDB_PAGE_ICONS);
						break;
					}

					const char *dir = dirs[j];

					path = string(dir) + "/" + titles[i];
					if (Dir::IsDirectory(path.c_str())) {
						PromoteAnyApp(dir, titles[i], false, i / LSDB_PAGE_ICONS,
							      i % LSDB_PAGE_ICONS);
						break;
					}
				}
			}
		}
	}

	int hiddenCount = m_hiddenTitleCount;
	const char *const *hidden = m_hiddenTitles;

	for (int i = 0; i < hiddenCount; i++, hidden++) {
		if (*hidden != NULL && **hidden != '\0') {
			AddProgress(step);

			int found = SceLsdb_76EC65E3(m_client, &string(*hidden));

			if (found == 0)
				PromoteAnyApp("vs0:app", *hidden, false, -1, 0);
		}
	}
	PromotePendingApps();
	return 0;
}

/* 0x81009674 */
bool DbrPromoterApp::IsHiddenTitle(const char *titleId)
{
	if (sce_paf_strcmp(titleId, DBR_TITLE_ID_PHONE) == 0) {
		Plugin *plugin = Plugin::Find("telephony_plugin");

		if (plugin == NULL)
			return false;

		TelephonyPluginInterface *interface =
			(TelephonyPluginInterface *)plugin->GetInterface(1);

		if (interface == NULL)
			return false;

		DbrTelephonyModem *modem = (DbrTelephonyModem *)interface->getModem();

		if (modem == NULL)
			return false;

		const char *phoneTitleId = NULL;

		return modem->GetPhoneTitleId(&phoneTitleId) == 0 && phoneTitleId != NULL &&
		       sce_paf_strcmp(titleId, phoneTitleId) != 0;
	}

	for (unsigned int i = 0; i < m_layoutTitleCount; i++) {
		if (sce_paf_strcmp(titleId, m_layoutTitles[i]) == 0)
			return false;
	}
	for (unsigned int i = 0; i < m_hiddenTitleCount; i++) {
		if (sce_paf_strcmp(titleId, m_hiddenTitles[i]) == 0)
			return true;
	}
	return false;
}

/* 0x810093E0 */
int DbrPromoterApp::UpdateAppMeta(const char *titleId, LsdbAppInfoPtr *old, LsdbAppInfoPtr *info,
				  int *state)
{
	int ret = 0;
	bool broken = false;
	SceInt64 path = sceLsdbGetMetaContentsPath(info);
	SceInt64 oldPath = sceLsdbGetMetaContentsPath(old);

	if (oldPath == 0 && path == 0) {
		if (dbRecoveryHasLiveArea(titleId))
			return ret;

		SceInt64 version = 0;
		string dir;

		ret = SceLsdb_F9B38E6B(&string(titleId), 0, &version, &dir);
		if (ret == 0) {
			if (version != dbRecoveryGetTemplateVersion(dir.c_str())) {
				int removed = SceLsdb_EF880EFE(&string(titleId), NULL);

				if (removed != 0)
					return removed;
				*state = DBR_STATE_UPDATED;
			}
			return 0;
		}
		broken = true;
	}

	if ((oldPath != 0 && path == 0) || broken) {
		const char *dir = SceLsdb_C070E42E(info);

		ret = SceLsdb_C875C57A(&string(titleId), dir);
		if (ret == 0)
			*state = DBR_STATE_ADDED;
	} else if (oldPath == 0 && path != 0) {
		ret = SceLsdb_C87397C0(&string(titleId));
		if (ret == 0)
			*state = DBR_STATE_REMOVED;
	}
	return ret;
}

/* 0x81009748 */
int DbrPromoterApp::UpdateIcon(const char *titleId, LsdbIconPtr *icon, int liveAreaState,
			       int *state)
{
	int pageNo = 0;
	LsdbIconPtr current(new LsdbIcon);
	int ret = SceLsdb_DE0DA538(m_client, &string(titleId), &current, &pageNo, false);

	if (ret != 0) {
		current.reset();
		ret = 0;
	}
	if (liveAreaState == 0 || IsHiddenTitle(titleId))
		icon->reset();

	if (current != NULL) {
		if (*icon == NULL) {
			ret = SceLsdb_1A56D1F8(m_client, &string(titleId));
			if (ret != 0)
				return ret;
			*state = DBR_STATE_REMOVED;
		} else {
			dbrCopyIcon(current, icon, state);
			if (*state != 0) {
				ret = SceLsdb_C1A82AC8(m_client, pageNo, &current, liveAreaState,
						       NULL, 0);
				if (ret != 0)
					return ret;
				*state = DBR_STATE_UPDATED;
			}
		}
	} else if (*icon != NULL) {
		ret = FindLayoutPlace(titleId, &pageNo, &(*icon)->pos);
		if (ret == 0) {
			ret = SceLsdb_ED996867(m_client, pageNo, icon);
			if (ret == 0)
				*state = DBR_STATE_ADDED;
		}
		if (ret != 0) {
			int found = FindFreePlace(&pageNo, &(*icon)->pos);

			if (found != 0)
				return found;
			ret = SceLsdb_ED996867(m_client, pageNo, icon);
			if (ret != 0)
				return ret;
			*state = DBR_STATE_ADDED;
		}
	}
	return ret;
}

/* 0x81009E56 */
void DbrPromoterApp::MergeAppInfo(LsdbAppInfoPtr *info, LsdbAppInfoPtr *old, int *state)
{
	for (LsdbAppInfo::iterator it = (*info)->begin(); it != (*info)->end(); ++it) {
		if ((*old)->find(it->first) == (*old)->end()) {
			*state = DBR_STATE_UPDATED;
			break;
		}
	}

	bool samePath = sceLsdbGetMetaContentsPath(info) == sceLsdbGetMetaContentsPath(old);

	for (LsdbAppInfo::iterator it = (*old)->begin(); it != (*old)->end(); ++it) {
		unsigned int key = it->first;

		if (dbrIsKeptKey(key) || (samePath && key == LSDB_KEY_LIVEAREA_PATH)) {
			dbrAssignValue(&(**info)[it->first], it->second);
			continue;
		}

		LsdbAppInfo::iterator found = (*info)->find(key);

		if (found == (*info)->end()) {
			*state = DBR_STATE_UPDATED;
		} else if (key == LSDB_KEY_APPCONF) {
			SceInt64 oldConf = dbrValueInteger(it->second);
			SceInt64 conf = dbrValueInteger(found->second);

			if (((oldConf & DBR_APPCONF_SET) != 0) != ((conf & DBR_APPCONF_SET) != 0)) {
				conf &= ~(SceInt64)DBR_APPCONF_SHELL_BITS;
				if ((conf & DBR_APPCONF_SET) != 0)
					conf |= dbRecoveryGetAppconfBits();
			}
			if (dbrValueInteger(found->second) == conf) {
				dbrAssignValue(&found->second, it->second);
			} else {
				found->second.SetInteger(conf);
				*state = DBR_STATE_UPDATED;
			}
		} else if (!dbrValuesEqual(it->second, found->second)) {
			*state = DBR_STATE_UPDATED;
		}
	}
}

/* 0x8100A3D8 */
int DbrPromoterApp::UpdateAppInfo(const char *titleId, LsdbAppInfoPtr *old, LsdbAppInfoPtr *info,
				  int *state)
{
	int ret = 0;

	MergeAppInfo(info, old, state);
	if (*state != 0) {
		LsdbIconPtr icon;
		vector<LsdbAppInfoPtr> related;

		ret = SceLsdb_DEA13663(m_client, info, &icon, &related);
	}
	return ret;
}

/* 0x8100A48A */
bool DbrPromoterApp::IsSystemTitle(const char *titleId, bool *renamed)
{
	if (sce_paf_strcmp(titleId, DBR_TITLE_ID_PHONE) != 0) {
		for (unsigned int i = 0; i < m_layoutTitleCount; i++) {
			if (m_layoutTitles[i] != NULL &&
			    sce_paf_strcmp(titleId, m_layoutTitles[i]) == 0)
				return true;
		}
		for (unsigned int i = 0; i < m_hiddenTitleCount; i++) {
			if (m_hiddenTitles[i] != NULL &&
			    sce_paf_strcmp(titleId, m_hiddenTitles[i]) == 0)
				return true;
		}
	}

	Plugin *plugin = Plugin::Find("telephony_plugin");

	if (plugin != NULL) {
		TelephonyPluginInterface *interface =
			(TelephonyPluginInterface *)plugin->GetInterface(1);

		if (interface != NULL) {
			DbrTelephonyModem *modem = (DbrTelephonyModem *)interface->getModem();

			if (modem != NULL) {
				const char *phoneTitleId = NULL;

				if (modem->GetPhoneTitleId(&phoneTitleId) == 0 && phoneTitleId != NULL) {
					if (sce_paf_strcmp(titleId, DBR_TITLE_ID_PHONE) == 0 ||
					    sce_paf_strcmp(titleId, phoneTitleId) == 0)
						return true;
					*renamed = true;
				}
			}
		}
	}
	return false;
}

/* 0x8100A57E */
int DbrPromoterApp::RefreshSystemApp(LsdbAppInfoPtr *info)
{
	bool renamed = false;
	const char *titleId = LsdbValueText((*info)->find(LSDB_KEY_TITLE_ID)->second);
	const char *path = sceLsdbGetOriginalPath(info);

	if (LocalFile::IsDirectory(path) && IsSystemTitle(titleId, &renamed)) {
		int infoState = 0;
		int iconState = 0;
		int metaState = 0;
		DbrAppRegistration registration;

		m_gameMutex.Lock();

		int ret = ((int (*)(const char *, bool, DbrAppRegistration *))
			m_gamePlugin->func[DBR_GAME_FUNC_PROMOTE])(path, false, &registration);

		m_gameMutex.Unlock();
		if (ret != 0)
			return ret;
		ret = UpdateAppInfo(titleId, info, &registration.info, &infoState);
		if (ret != 0)
			return ret;
		ret = UpdateIcon(titleId, &registration.icon, registration.liveAreaState, &iconState);
		if (ret != 0)
			return ret;
		ret = UpdateAppMeta(titleId, info, &registration.info, &metaState);
		if (ret != 0)
			return ret;
		return ret;
	}

	int ret = RemoveApp(string(titleId));

	if (ret == 0) {
		if (renamed)
			ret = RemoveApp(string(DBR_TITLE_ID_PHONE));
		if (ret == 0) {
			char dir[128];

			for (int i = 0; i < DBR_USERS_MAX; i++) {
				sce_paf_snprintf(dir, sizeof(dir), "ur0:user/%02d/savedata/%s",
						 i, titleId);
				Dir::RemoveRecursive(dir);
			}
		}
	}
	return ret;
}

/* 0x8100ABC4 */
int DbrPromoterApp::RefreshSystemApps()
{
	vector<string> titleIds;
	int ret = QueryTitlesByPath("vs0:", &titleIds);

	if (ret != 0)
		return ret;
	for (unsigned int i = 0; i < titleIds.size(); i++) {
		m_done += DBR_PROGRESS_REFRESH;
		if (m_done < m_total)
			g_dbRecoveryProgress = g_dbRecoveryProgressBase +
					       g_dbRecoveryProgressSpan * min(m_done / m_total, 100.0f);

		const string &titleId = titleIds.at(i);
		LsdbAppInfoPtr info(new LsdbAppInfo);

		ret = SceLsdb_87EE0526(m_client, &titleId, &info);
		if (ret != 0)
			continue;
		ret = RefreshSystemApp(&info);
		if (ret != 0)
			continue;
	}
	return ret;
}

/* 0x8100AEF8 */
int DbrPromoterApp::ResetPage(int pageNo)
{
	vector<int> pageNos;

	pageNos.push_back(pageNo);

	common::SharedPtr<LsdbPage> page(new LsdbPage);

	page->bgColor = m_pageColor;

	LsdbPageList pages(1, page);

	return SceLsdb_6769DBC4(m_client, &pageNos, &pages);
}

/* 0x8100B032 */
int DbrPromoterApp::CheckPages()
{
	int pageNo = 0;
	LsdbPageList pages;
	int count = SceLsdb_94128795(m_client);

	if (count == 0)
		return 0;
	for (int i = 0; i < count; i++)
		pages.push_back(common::SharedPtr<LsdbPage>(new LsdbPage));

	int ret = SceLsdb_8FAD093B(m_client, 0, count, &pages);

	if (ret == 0) {
		int colors = (int)m_plugin->GetArg("icwvp", NULL) != 0 ? DBR_PAGE_COLORS_WAVE
								       : DBR_PAGE_COLORS;

		for (LsdbPageList::iterator it = pages.begin(); it != pages.end(); ++it) {
			LsdbPage *page = it->get();

			if (colors < page->bgColor ||
			    (page->themeFile.length() != 0 &&
			     !LocalFile::Exists(page->themeFile.c_str())))
				ret = ResetPage(pageNo);
			pageNo++;
		}
	}
	return ret;
}

/* 0x8100B20E */
vector<const char *> DbrPromoterApp::GetLayoutTitles()
{
	vector<const char *> titles;

	for (unsigned int i = 0; i < m_layoutTitleCount; i++)
		titles.push_back(m_layoutTitles[i]);
	if (system::Model::GetType() == system::Model::Type_Dolce) {
		if (titles.size() < DBR_POWER_BUTTON_POS + 1)
			titles.resize(DBR_POWER_BUTTON_POS + 1, NULL);
		titles[DBR_POWER_BUTTON_POS] = DBR_TITLE_POWER_BUTTON;
	}
	return titles;
}

/* 0x8100B292 */
vector<const char *> DbrPromoterApp::GetThemeLayoutTitles()
{
	vector<const char *> titles;
	vector<const char *> others;

	for (unsigned int i = 0; i < m_layoutTitleCount; i++) {
		if (m_layoutTitles[i] != NULL && m_layoutTitles[i][0] != '\0') {
			const IconParam *param = m_theme->m_homeProperty.GetIconParam(
				m_layoutTitles[i], 0);

			if (param != NULL && (unsigned int)param->m_pagePos < LSDB_THEME_PAGES &&
			    (unsigned int)param->m_iconPos < LSDB_PAGE_ICONS) {
				unsigned int index = param->m_iconPos + LSDB_PAGE_ICONS * param->m_pagePos;

				if (titles.size() < index + 1)
					titles.resize(index + 1, NULL);
				titles[index] = m_layoutTitles[i];
			} else {
				others.push_back(m_layoutTitles[i]);
			}
		}
	}
	if (system::Model::GetType() == system::Model::Type_Dolce) {
		const IconParam *param = m_theme->m_homeProperty.GetIconParam(DBR_THEME_POWER,
									      DBR_THEME_ICON_POWER);

		if (param != NULL && (unsigned int)param->m_pagePos < LSDB_THEME_PAGES &&
		    (unsigned int)param->m_iconPos < LSDB_PAGE_ICONS) {
			unsigned int index = param->m_iconPos + LSDB_PAGE_ICONS * param->m_pagePos;

			if (titles.size() < index + 1)
				titles.resize(index + 1, NULL);
			titles[index] = DBR_TITLE_POWER_BUTTON;
		} else {
			titles.push_back(DBR_TITLE_POWER_BUTTON);
		}
	}
	titles.insert(titles.end(), others.begin(), others.end());
	return titles;
}

/* 0x8100B460 */
int DbrPromoterApp::PromoteAllApps(bool card)
{
	int value = 0;
	int got = sceRegMgrGetKeyInt("/CONFIG/SHELL", "shell_auto_create_folder", &value);

	m_intoFolders = got == 0 ? value != 0 : false;

	vector<const char *> titles = m_theme != NULL && m_theme->m_slot == 1
		? GetThemeLayoutTitles() : GetLayoutTitles();
	int ret = PromoteSystemApps(&titles[0], titles.size(), DBR_PROGRESS_SYSTEM_APP);

	if (ret != 0)
		return ret;
	if (card) {
		for (int i = 0; i < 3; i++)
			ret = PromoteAppsIn(s_cardDirs[i], true, false);
		if (ret != 0)
			return ret;
	}
	return 0;
}

/* 0x8100B532 */
void DbrPromoterApp::RemoveLeftovers()
{
	for (int i = 0; i < 1; i++) {
		Dir list;
		DirEnt entry;

		if (list.Open(s_leftoverDirs[i]) != 0)
			continue;
		while (list.Read(&entry) == 0) {
			if (entry.type == DirEnt::Type_Dir && entry.name.length() != 0 &&
			    entry.name.c_str()[0] != '.') {
				AddProgress(DBR_PROGRESS_LEFTOVER);

				string path = string(s_leftoverDirs[i]) + '/' + entry.name;

				if (Dir::RemoveRecursive(path.c_str()) != 0)
					continue;
			}
		}
		list.Close();
		Dir::RemoveRecursive(s_leftoverDirs[i]);
	}
}

/* 0x8100B792 */
int DbrPromoterApp::CountThemes()
{
	Dir list;
	DirEnt entry;

	if (list.Open("ux0:theme") != 0)
		return 0;

	int count = 0;

	while (list.Read(&entry) == 0) {
		if (entry.type == DirEnt::Type_Dir && entry.name.length() != 0 &&
		    entry.name.c_str()[0] != '.')
			count++;
	}
	return count;
}

/* 0x8100B84A */
int DbrPromoterApp::CountDirEntries(const char *dir)
{
	Dir list;

	if (list.Open(dir) != 0)
		return 0;

	int count = 0;
	DirEnt entry;

	while (list.Read(&entry) == 0) {
		if (entry.type == DirEnt::Type_Dir && entry.name.length() != 0 &&
		    entry.name.c_str()[0] != '.')
			count++;
	}
	return count;
}

/* 0x8100B8E4 */
int DbrPromoterApp::CountAppsByPath(const char *pattern)
{
	vector<string> titleIds;

	if (QueryTitlesByPath(pattern, &titleIds) != 0)
		return 0;
	return titleIds.size();
}

/* 0x8100B9B0 */
int DbrPromoterApp::CountSystemTitles()
{
	int count = 0;
	unsigned int layoutCount = m_layoutTitleCount;
	const char *const *layout = m_layoutTitles;
	const char *const *hidden = m_hiddenTitles;
	unsigned int hiddenCount = m_hiddenTitleCount;

	for (unsigned int i = 0; i < layoutCount; i++, layout++) {
		if (*layout != NULL && **layout != '\0')
			count++;
	}

	int hiddenFound = 0;

	for (unsigned int i = 0; i < hiddenCount; i++, hidden++) {
		if (*hidden != NULL && **hidden != '\0')
			hiddenFound++;
	}
	return count + hiddenFound;
}

/* 0x8100B9FE */
float DbrPromoterApp::CountSystemAppsProgress()
{
	float total = 0.0f;

	{
		vector<string> titleIds;

		QueryTitlesByPath("vs0:", &titleIds);
		total += (float)(int)titleIds.size() * DBR_PROGRESS_REFRESH;
	}
	return total + (float)CountSystemTitles() * DBR_PROGRESS_HIDDEN;
}

/* 0x8100BAD8 */
int DbrPromoterApp::CountLeftovers()
{
	int count = 0;

	for (int i = 0; i < 1; i++) {
		Dir list;
		DirEnt entry;

		if (list.Open(s_leftoverDirs[i]) != 0)
			continue;
		while (list.Read(&entry) == 0) {
			if (entry.type == DirEnt::Type_Dir && entry.name.length() != 0 &&
			    entry.name.c_str()[0] != '.')
				count++;
		}
	}
	return count;
}

static inline bool dbrIsNewDatabase(int state)
{
	return state == (int)LSDB_ERROR_NO_DATABASE || state == (int)LSDB_ERROR_OLD_DATABASE ||
	       state == (int)LSDB_ERROR_BROKEN_DATABASE || state == (int)LSDB_ERROR_LOST_DATABASE ||
	       state == (int)LSDB_ERROR_EMPTY_DATABASE;
}

/* 0x8100BBA6 */
int DbrPromoterApp::ComputeTotal(int state, bool cardChanged, const string *cardMid,
				 const string *storedMid)
{
	int removed = 0;

	m_total = 0.0f;
	m_done = 0.0f;
	if (dbrIsNewDatabase(state)) {
		m_total += (float)dbRecoveryCountSetupSteps(m_client, state);
		m_total += (float)CountLeftovers() * DBR_PROGRESS_LEFTOVER;

		bool card = cardMid->length() != 0;
		float apps = 0.0f;

		apps += (float)CountSystemTitles() * DBR_PROGRESS_SYSTEM_APP;
		if (card) {
			int count = 0;

			for (int i = 0; i < 3; i++)
				count += CountDirEntries(s_cardDirs[i]);
			apps += (float)count * DBR_PROGRESS_APP;
		}
		m_total += apps;
		if (cardMid->length() != 0)
			m_total += (float)CountThemes() * DBR_PROGRESS_THEME;
	} else {
		m_total += (float)dbRecoveryCountSetupSteps(m_client, state);
		if (state == (int)LSDB_ERROR_REBUILD || state == (int)LSDB_ERROR_UPDATED)
			m_total += CountSystemAppsProgress();
		if (cardChanged) {
			if (storedMid->length() != 0) {
				removed = CountAppsByPath(DBR_UX0);
				m_total += (float)removed * DBR_PROGRESS_REMOVE + DBR_PROGRESS_HIDDEN;
			}
			if (cardMid->length() != 0) {
				int count = 0;

				for (int i = 0; i < 3; i++)
					count += CountDirEntries(s_cardDirs[i]);
				m_total += (float)count * DBR_PROGRESS_APP;
				m_total += (float)CountThemes() * DBR_PROGRESS_THEME;
			}
		}
	}

	int waiting = dbRecoveryCountWaitingIcons();

	if (waiting > removed)
		m_total += (float)(waiting - removed) * DBR_PROGRESS_MOVE;
	if (cardMid->length() != 0)
		m_total += 1.0f;
	m_total += (float)(SceLsdb_81759902() + 5) * g_dbrProgressFolder;
	return 0;
}

/* 0x8100BE60 */
int DbrPromoterApp::Run()
{
	bool cardChanged = IdDatStateManager::Instance()->IsMemoryCardChanged();
	const string *cardMid = &IdDatStateManager::Instance()->GetCardMid();
	IdDatStateManager *manager = IdDatStateManager::Instance();
	int ret = SceLsdb_C525B99E(m_client);

	if (ret != 0)
		return ret;

	bool keepLocations = false;
	int result = 0;

	if (!SceLsdb_8DEDCA55())
		keepLocations = LocalFile::Exists("ux0:appmeta");
	SceLsdb_30900530();

	int state = SceLsdb_B0E42B67();

	ComputeTotal(state, cardChanged, cardMid, &manager->GetStoredMid());
	if (dbrIsNewDatabase(state)) {
		RemoveLeftovers();
		dbRecoverySetUpDatabase(m_client, m_gamePlugin, state);
		PromoteAllApps(cardMid->length() != 0);
		if (cardMid->length() != 0)
			PromoteThemes();
	} else {
		if (state == (int)LSDB_ERROR_UPDATED) {
			SceLsdb_C02E38AD(false);
			CheckPages();
		}
		dbRecoverySetUpDatabase(m_client, m_gamePlugin, state);

		int language = SceLsdb_0CF73C33();

		if (Framework::Instance()->GetLocale() != language)
			SceLsdb_C6678B98(language);
		if (state == (int)LSDB_ERROR_REBUILD || state == (int)LSDB_ERROR_UPDATED) {
			RefreshSystemApps();
			PromoteSystemApps(m_layoutTitles, m_layoutTitleCount, DBR_PROGRESS_HIDDEN);
		}
		if (cardChanged) {
			if (manager->HasStoredMid()) {
				SceLsdb_DEC47CBD(true);
				RemoveAppsByPath(DBR_UX0);
				SceLsdb_DEC47CBD(false);
				AddProgress(DBR_PROGRESS_HIDDEN);
				SceLsdb_C5268ECB(m_client);
			}
			if (cardMid->length() != 0) {
				for (unsigned int i = 0; i < 3; i++) {
					bool update = sce_paf_strncmp(s_cardDirs[i], "ux0:appmeta",
								      sizeof("ux0:appmeta") - 1) == 0;

					PromoteAppsIn(s_cardDirs[i], false, update);
				}
				PromoteThemes();
			}
		} else if (keepLocations) {
			SaveIconLocations();
		}
	}

	PromotePendingApps();
	m_queue->WaitEmpty();
	if (dbRecoveryCountWaitingIcons() != 0)
		PlaceAllWaitingIcons();

	int count = SceLsdb_94128795(m_client);

	if (count >= 0) {
		for (int i = count - 1; i >= 0; i--)
			SceLsdb_76C05B2E(m_client, i);
	}
	if (*cardMid != manager->GetStoredMid())
		SceLsdb_8D08C3E7(cardMid);
	if (cardMid->length() != 0) {
		AddProgress(g_dbrProgressSetup);
		sceAppMgrUpdateSaveDataParam(DBR_UX0);
		if (cardChanged) {
			IdDatStateManager::Instance()->TakeOverMemoryCard();
			LocalFile::RemoveFile("ux0:data/crash_report.caf");
			sceRegMgrSetKeyInt("/CONFIG/PSM", "revocation_check_req", 1);
		}
	}
	UpdateFolderIcons();

	int icons = SceLsdb_CF4B3684(m_client, -1, 1);

	if (icons <= 0) {
		result = DBR_ERROR_NO_ICONS;
		if (icons != 0)
			result = icons;
	}
	if (cardChanged && cardMid->length() != 0 && !paf::Dir::IsExist(DBR_UX0))
		result = -1;
	g_dbRecoveryProgress = g_dbRecoveryProgressBase + g_dbRecoveryProgressSpan * 0.99f;
	ret = SceLsdb_F406822E(m_client, result == 0 ? DBR_DATABASE_VERSION : -1);
	if (ret != 0) {
		SceLsdb_E05F71CB();
		return ret;
	}
	dbRecoverySetStepRatio(1.0f);
	SceLsdb_E05F71CB();
	return result;
}
