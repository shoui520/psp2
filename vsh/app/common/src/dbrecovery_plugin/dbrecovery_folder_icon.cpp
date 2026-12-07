/*
 * SceDbRecoveryPlugin: the icons of the folders that lost an icon, drawn again from the icons
 * they still hold.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/stdlib.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <regmgr/regmgr.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include "../../../shell/src/applauncher_plugin/src/applauncher.h"
#include "../../../shell/src/applauncher_plugin/src/applauncher_home.h"
#include "../../../shell/src/livespace_db/lsdb_keys.h"
#include "dbrecovery_plugin.h"
#include "dbrecovery_promoter.h"

/* shown for an application the console's parental level locks */
#define DBR_ICON_LOCKED_PATH		"vs0:data/internal/icon/parental_lock.png"
/* the level of an application locked at every level */
#define DBR_PARENTAL_LOCK_ALWAYS	99

/* the lists of surfaces: an element is added out of line, the list destroyed in line */
PAF_VECTOR_NOINLINE_PUSH_BACK(ApplauncherFolderSurface, paf::allocator<ApplauncherFolderSurface>)
PAF_VECTOR_INLINE_DTOR(ApplauncherFolderSurface)

void applauncherIconCaptureCreate(paf::graph::SurfacePool *pool);
void applauncherIconCaptureDestroy(void);

bool dbRecoveryLoadIconSurface(paf::graph::SurfacePool *pool, const LsdbIcon *icon, int parental,
	ApplauncherFolderSurface *surface);
int dbRecoverySaveFolderIcon(AppInfoSClient *client, int folderId,
	paf::vector<ApplauncherFolderSurface> *surfaces);
void dbRecoveryDrawFolderIcons(paf::graph::SurfacePool *pool, AppInfoSClient *client,
	paf::vector<int> *folders);

/* an icon's image loaded as a surface; false when it cannot be */
bool dbRecoveryLoadIconSurface(paf::graph::SurfacePool *pool, const LsdbIcon *icon, int parental,
	ApplauncherFolderSurface *surface)
{
	int level = icon->parentalLockLv;
	const char *path;

	if (level == DBR_PARENTAL_LOCK_ALWAYS || (parental != 0 && level != 0 && level > parental))
		path = DBR_ICON_LOCKED_PATH;
	else
		path = icon->iconPath.c_str();

	int error = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, SCE_O_RDONLY, 0, &error);

	if (file.get() == NULL)
		return false;

	paf::graph::Surface::LoadOption option;
	paf::intrusive_ptr<paf::graph::Surface> loaded = paf::graph::Surface::Load(pool, file, &option);

	if (option.error != 0)
		return false;

	surface->m_pos = icon->pos;
	surface->m_surface = loaded;
	return true;
}

/* a folder's icon drawn from the surfaces of its icons, and kept in the database */
int dbRecoverySaveFolderIcon(AppInfoSClient *client, int folderId,
	paf::vector<ApplauncherFolderSurface> *surfaces)
{
	int size = 0;
	LsdbIconPtr icon(new LsdbIcon());
	int pageNo = 0;
	int ret = SceLsdb_7F53B3B6(client, &folderId, &pageNo, &icon);

	if (ret != 0)
		return ret;

	void *png = applauncherIconCaptureFolder(surfaces, &size);

	ret = SceLsdb_C1A82AC8(client, pageNo, &icon, LSDB_ICON_FIELD_IMAGE, png, size);
	sce_paf_free(png);
	if (ret != 0)
		return ret;
	return 0;
}

void dbRecoveryDrawFolderIcons(paf::graph::SurfacePool *pool, AppInfoSClient *client,
	paf::vector<int> *folders)
{
	int parental = -1;

	sceRegMgrGetKeyInt("/CONFIG/SECURITY/PARENTAL", "content_start_control", &parental);

	LsdbIconListPtr icons(new LsdbIconList());
	LsdbPageIconLists lists(1, icons);

	for (paf::vector<int>::iterator it = folders->begin(); it != folders->end(); ++it) {
		g_dbrPromoterApp->AddProgress(g_dbrProgressFolder);

		paf::vector<ApplauncherFolderSurface> surfaces;

		if (SceLsdb_D74AC354(client, *it, 1, &lists) != 0)
			continue;

		LsdbIconList *list = icons.get();

		for (SceUInt32 i = 0; i < list->size(); ++i) {
			ApplauncherFolderSurface surface;

			if (dbRecoveryLoadIconSurface(pool, list->at(i).get(), parental, &surface))
				surfaces.push_back(surface);
		}
		if (surfaces.size() != 0)
			dbRecoverySaveFolderIcon(client, *it, &surfaces);
	}
}

void dbRecoveryUpdateFolderIcons(paf::graph::SurfacePool *pool, AppInfoSClient *client,
	paf::vector<int> *folders)
{
	applauncherIconCaptureCreate(pool);
	dbRecoveryDrawFolderIcons(pool, client, folders);
	applauncherIconCaptureDestroy();
}
