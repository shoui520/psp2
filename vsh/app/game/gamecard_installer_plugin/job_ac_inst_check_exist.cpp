/*
 * SceGameCardInstallerPlugin: Job_AcInstCheckExist, which tells which additional contents of the
 * game card the memory card has already, names them, finds the application they are of and
 * tells whether the memory card has room for them (0x81009AE8..0x8100AA2C).
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/libkernel.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <appmgr/appmgr.h>
#include <npdrm/npdrm.h>
#include <pfsmgr/pfsmgr.h>
#include <regmgr/regmgr.h>
#include <vshbridge/vshbridge.h>
#include <std/new>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <dir/dir.h>
#include <job/job.h>
#include <plugin.h>
#include "gamecard_installer_plugin.h"
#include "../../shell/src/livespace_db/lsdb_keys.h"
#include "gamecard_installer_jobs.h"

using namespace paf;

#define RIF_NAME_SIZE		0x30
#define ACCOUNT_ID_SIZE		8
#define TITLE_ID_SIZE		10
#define LABEL_SIZE		17
/* the room an install leaves free */
#define INSTALL_MARGIN		0x2000000
/* the mount of an application's own data, its icon in it */
#define MOUNT_ID_APP_DATA	110
#define TEXTURE_ID_DEFAULT_ICON	0x264C5084u
/* no such device */
#define SCE_ERROR_ERRNO_ENODEV_KERNEL	0x80010013

Job_AcInstCheckExist::Job_AcInstCheckExist(Plugin *plugin, Callback callback,
					   const vector<string> &titleIds,
					   const vector<GameCardAcEntry> &entries,
					   SceInt32 clusters, SceInt32 language, void *arg)
	: job::JobItem("Job_AcInstCheckExist", NULL), m_arg(arg), m_plugin(plugin),
	  m_callback(callback), m_titleIds(titleIds), m_entries(entries), m_clusters(clusters),
	  m_language(language), m_allInstalled(true), m_size(0)
{
}

Job_AcInstCheckExist::~Job_AcInstCheckExist()
{
}

int Job_AcInstCheckExist::LoadIcon(const LsdbAppInfoPtr *info, const char *titleId,
				   intrusive_ptr<graph::Surface> *icon)
{
	ScePfsRndDriveId mountPoint;

	sceClibMemset(&mountPoint, 0, sizeof(mountPoint));

	string path;
	int type = SceLsdb_298134FE(info);

	if ((type == 2 || type == 3) &&
	    sceAppMgrAppDataMountById(MOUNT_ID_APP_DATA, titleId, &mountPoint) >= 0)
		path = string(mountPoint.drive_id) + string("icon0.png");

	if (path.length() == 0) {
		*icon = m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON));
	} else if (gameCardInstallerLoadIcon(m_plugin, path.c_str(), icon) < 0) {
		*icon = m_plugin->GetTexture(IDParam(TEXTURE_ID_DEFAULT_ICON));
	}

	if (mountPoint.drive_id[0] != '\0') {
		int ret = sceAppMgrUmount(mountPoint.drive_id);

		if (ret < 0)
			return ret;
	}
	return 0;
}

int Job_AcInstCheckExist::Run()
{
	if (m_entries.size() == 0)
		return GAMECARD_INSTALLER_ERROR_NOT_INITIALIZED;

	SceUInt64 accountId = 0;
	char accountIdBin[ACCOUNT_ID_SIZE];

	sceClibMemset(accountIdBin, 0, sizeof(accountIdBin));

	int ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", accountIdBin,
				     sizeof(accountIdBin));

	if (ret < 0)
		return ret;
	sceClibMemcpy_safe(&accountId, accountIdBin, sizeof(accountId));

	char rifName[RIF_NAME_SIZE];

	sce_paf_memset(rifName, 0, sizeof(rifName));
	ret = sceNpDrmGetFixedRifName(rifName, 0);
	if (ret < 0)
		return ret;

	SceIoStat stat;
	string path;

	for (vector<GameCardAcEntry>::iterator it = m_entries.begin(); it != m_entries.end();
	     ++it) {
		path.clear();
		sceClibMemset(&stat, 0, sizeof(stat));

		/* its directory, and its licence */
		path = string("ux0:addcont/") + it->titleId + string("/") + it->label;

		bool dirExists = Dir::IsExist(path.c_str());

		path = string("ux0:license/addcont/") + it->titleId + string("/") + it->label +
		       string("/") + string(rifName);

		bool licenseExists = Dir::IsExist(path.c_str());
		char titleId[16];
		char label[20];
		SceAppMgrAcdirParam param;

		sceClibStrncpy(titleId, it->titleId.c_str(), TITLE_ID_SIZE);
		sceClibStrncpy(label, it->label.c_str(), LABEL_SIZE);
		sceClibMemset(&param, 0, sizeof(param));
		ret = vshAppMgrAcInstGetAcdirParam(titleId, label, &param);
		if (ret < 0)
			return ret;

		it->title = string(param.title);
		sceClibMemcpy_safe(&it->keystone, param.keystone, sizeof(it->keystone));
		if (dirExists && licenseExists) {
			it->installed = true;
		} else {
			if (m_allInstalled)
				m_allInstalled = false;
			it->installed = false;
		}
	}

	/* the application they are of: the first of the card's that is installed */
	{
		LsdbAppInfoPtr info(new LsdbAppInfo());
		AppInfoQClient client;

		SceLsdb_A6D8772C(&client);
		ret = SceLsdb_E90B81CD(&client);
		if (ret < 0) {
			SceLsdb_E2101B03(&client);
			return ret;
		}

		for (SceUInt32 i = 0; i < m_titleIds.size(); i++) {
			SceAppMgrAppStatus status;

			sceClibMemset(&stat, 0, sizeof(stat));
			if (sceAppMgrGetStatusByName(m_titleIds[i].c_str(), &status) >= 0 &&
			    sceAppMgrGetAppIdByAppId(status.appId) != -1 &&
			    SceLsdb_D239031A(&client, &m_titleIds[i], &info) == 0) {
				m_app.title = string(sceLsdbGetTitle(&info));
				LoadIcon(&info, m_titleIds[i].c_str(), &m_app.icon);
				m_app.titleId = m_titleIds[i];
				break;
			}
		}
		SceLsdb_E2101B03(&client);
	}

	SceUInt64 maxSize = 0;
	SceUInt64 freeSize = 0;

	ret = gameCardInstallerGetDeviceSize("ux0:", &maxSize, &freeSize);
	if (ret < 0) {
		if (ret == (int)SCE_ERROR_ERRNO_ENODEV_KERNEL)
			ret = GAMECARD_INSTALLER_ERROR_NO_MEMORY_CARD;
		return ret;
	}

	GameCardDevInfo card;

	ret = sceIoDevctl("gro0:", GAMECARD_DEVCTL_GET_INFO, NULL, 0, &card, sizeof(card));
	if (ret < 0)
		return ret;

	SceUInt64 size = (SceUInt64)m_clusters * card.clusterSize;
	SceInt64 rest = freeSize - (size + INSTALL_MARGIN);

	if (rest < 0) {
		m_size = -rest;
		return GAMECARD_INSTALLER_ERROR_NO_SPACE;
	}
	m_size = size;
	return 0;
}

void Job_AcInstCheckExist::Finish(int result)
{
	if (m_callback != NULL)
		m_callback(result, m_entries, m_app, m_allInstalled, m_size, m_arg);
}
