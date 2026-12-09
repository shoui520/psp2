/*
 * SceGameCardInstallerPlugin: what its installers share (0x81007E9E..0x81008898).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/processmgr.h>
#include <appmgr.h>
#include <npdrm/npdrm.h>
#include <sysmodule/sysmodule.h>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include "../../shell/plugins.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_plugin.h"

using namespace paf;

#define IMPOSE_PLUGIN_FUNC_INSTALL_DONE		7
#define APPLAUNCHER_PLUGIN_FUNC_TITLE_CHANGED	4

extern "C" {
SceInt32 scePromoterUtilityInit(void);
SceInt32 scePromoterUtilityExit(void);
SceInt32 scePromoterUtilityPromotePkgWithRif(const char *path, int sync);
SceInt32 ScePromoterUtil_395739DF(float *progress);
}

static bool s_promoterInitialized = false;
static SceUInt32 s_holdFlags = 0;

int gameCardInstallerRemoveDir(const string &path)
{
	SceIoStat stat;

	if (sceIoGetstat(path.c_str(), &stat) != 0)
		return 0;

	string deleted = path + "__DEL__";
	int ret = LocalFile::RenameFile(path.c_str(), deleted.c_str());

	if (ret < 0)
		return ret;

	ret = Dir::RemoveRecursive(deleted.c_str());
	if (ret < 0)
		return ret;

	return 0;
}

int gameCardInstallerMountGameData(const char *appPath, const char *titleId, char *mountPoint)
{
	char rifName[48];

	sce_paf_memset(rifName, 0, sizeof(rifName));

	int ret = sceNpDrmGetFixedRifName(rifName, 0);

	if (ret < 0)
		return ret;

	string rifPath = string("gro0:license/app") + "/" + string(titleId) + "/" + rifName;

	ret = sceAppMgrGameDataMount(appPath, NULL, rifPath.c_str(), mountPoint);
	if (ret < 0)
		return ret;

	return 0;
}

void gameCardInstallerNotifyImpose(Plugin *plugin)
{
	if (plugin == NULL)
		return;

	Plugin *impose = Plugin::Find("impose_plugin");

	if (impose != NULL) {
		ShellPluginInterface *iface =
			static_cast<ShellPluginInterface *>(impose->GetInterface(1));

		if (iface != NULL)
			((void (*)(void))iface->func[IMPOSE_PLUGIN_FUNC_INSTALL_DONE])();
	}
}

void gameCardInstallerNotifyAppLauncher(Plugin *plugin, const char *titleId)
{
	if (plugin == NULL)
		return;

	Plugin *applauncher = Plugin::Find("applauncher_plugin");

	if (applauncher != NULL) {
		ShellPluginInterface *iface =
			static_cast<ShellPluginInterface *>(applauncher->GetInterface(1));

		if (iface != NULL)
			((void (*)(const string &, int))
				 iface->func[APPLAUNCHER_PLUGIN_FUNC_TITLE_CHANGED])(string(titleId), 1);
	}
}

int gameCardInstallerPromoterInit(void)
{
	if (s_promoterInitialized)
		return 0;

	int ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);

	if (ret < 0)
		return ret;

	ret = scePromoterUtilityInit();
	if (ret < 0)
		return ret;

	s_promoterInitialized = true;
	return 0;
}

int gameCardInstallerPromoterExit(void)
{
	if (!s_promoterInitialized)
		return 0;

	int ret = scePromoterUtilityExit();

	if (ret < 0)
		return ret;

	ret = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL);
	if (ret < 0)
		return ret;

	s_promoterInitialized = false;
	return 0;
}

int gameCardInstallerPromote(const char *path)
{
	if (!s_promoterInitialized)
		return GAMECARD_INSTALLER_ERROR_NOT_INITIALIZED;

	int ret = scePromoterUtilityPromotePkgWithRif(path, 0);

	if (ret < 0)
		return ret;

	return 0;
}

int gameCardInstallerPromoteResult(float *progress)
{
	if (!s_promoterInitialized)
		return GAMECARD_INSTALLER_ERROR_NOT_INITIALIZED;

	int ret = ScePromoterUtil_395739DF(progress);

	if (ret < 0)
		return ret;

	return 0;
}

int gameCardInstallerLoadIcon(Plugin *plugin, const char *path, intrusive_ptr<graph::Surface> *icon)
{
	int ret = 0;
	common::SharedPtr<File> file = LocalFile::Open(path, SCE_O_RDONLY, 0, &ret);

	if (file.get() == NULL || ret < 0)
		return ret < 0 ? ret : GAMECARD_INSTALLER_ERROR_ICON;

	graph::SurfacePool *pool = plugin->m_surface_pool;
	graph::Surface::LoadOption option;

	option.direct_load = true;
	*icon = graph::Surface::Load(pool, file, &option);
	file->Close();

	if (icon->get() == NULL || option.error < 0)
		return option.error < 0 ? option.error : GAMECARD_INSTALLER_ERROR_ICON;

	return 0;
}

void gameCardInstallerHold(SceUInt8 flags)
{
	if ((flags & GAMECARD_INSTALLER_HOLD_TOPMENU_BUSY) &&
	    !(s_holdFlags & GAMECARD_INSTALLER_HOLD_TOPMENU_BUSY)) {
		Plugin *topmenu = Plugin::Find("topmenu_plugin");

		if (topmenu != NULL) {
			ShellPluginInterface *iface =
				static_cast<ShellPluginInterface *>(topmenu->GetInterface(1));

			if (iface != NULL) {
				((void (*)(void))iface->func[TOPMENU_PLUGIN_FUNC_BUSY_BEGIN])();
				s_holdFlags |= GAMECARD_INSTALLER_HOLD_TOPMENU_BUSY;
			}
		}
	}
	if ((flags & GAMECARD_INSTALLER_HOLD_POWER) &&
	    !(s_holdFlags & GAMECARD_INSTALLER_HOLD_POWER) &&
	    sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT) >= 0)
		s_holdFlags |= GAMECARD_INSTALLER_HOLD_POWER;
	if ((flags & GAMECARD_INSTALLER_HOLD_TOPMENU_GAME) &&
	    !(s_holdFlags & GAMECARD_INSTALLER_HOLD_TOPMENU_GAME)) {
		Plugin *topmenu = Plugin::Find("topmenu_plugin");

		if (topmenu != NULL) {
			ShellPluginInterface *iface =
				static_cast<ShellPluginInterface *>(topmenu->GetInterface(1));

			if (iface != NULL) {
				((void (*)(void))iface->func[TOPMENU_PLUGIN_FUNC_GAME_HOLD])();
				s_holdFlags |= GAMECARD_INSTALLER_HOLD_TOPMENU_GAME;
			}
		}
	}
}

void gameCardInstallerRelease(SceUInt8 flags)
{
	if ((flags & GAMECARD_INSTALLER_HOLD_TOPMENU_GAME) &&
	    (s_holdFlags & GAMECARD_INSTALLER_HOLD_TOPMENU_GAME)) {
		Plugin *topmenu = Plugin::Find("topmenu_plugin");

		if (topmenu != NULL) {
			ShellPluginInterface *iface =
				static_cast<ShellPluginInterface *>(topmenu->GetInterface(1));

			if (iface != NULL) {
				((void (*)(void))iface->func[TOPMENU_PLUGIN_FUNC_GAME_RELEASE])();
				s_holdFlags ^= GAMECARD_INSTALLER_HOLD_TOPMENU_GAME;
			}
		}
	}
	if ((flags & GAMECARD_INSTALLER_HOLD_POWER) &&
	    (s_holdFlags & GAMECARD_INSTALLER_HOLD_POWER) &&
	    sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT) >= 0)
		s_holdFlags ^= GAMECARD_INSTALLER_HOLD_POWER;
	if ((flags & GAMECARD_INSTALLER_HOLD_TOPMENU_BUSY) &&
	    (s_holdFlags & GAMECARD_INSTALLER_HOLD_TOPMENU_BUSY)) {
		Plugin *topmenu = Plugin::Find("topmenu_plugin");

		if (topmenu != NULL) {
			ShellPluginInterface *iface =
				static_cast<ShellPluginInterface *>(topmenu->GetInterface(1));

			if (iface != NULL) {
				((void (*)(void))iface->func[TOPMENU_PLUGIN_FUNC_BUSY_END])();
				s_holdFlags ^= GAMECARD_INSTALLER_HOLD_TOPMENU_BUSY;
			}
		}
	}
}
