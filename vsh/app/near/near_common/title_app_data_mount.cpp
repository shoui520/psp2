/*
 * TitleAppDataMount: a title's application data mounted by id 104, where the received gifts
 * are. Sony's build compiles it apart from the gift path builders that use it (they call
 * GetInstance and GetMountPoint out of line).
 */
#include "near_gift_path.h"
#include "near_common.h"

#include <std/string.h>
#include <appmgr/appmgr.h>

namespace near_common {

TitleAppDataMount::TitleAppDataMount()
	: m_mounted(false)
{
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
}

TitleAppDataMount *TitleAppDataMount::GetInstance()
{
	static TitleAppDataMount s_instance;
	return &s_instance;
}

void TitleAppDataMount::ReleaseInstance()
{
}

int TitleAppDataMount::Mount(const char *titleId, char *outMountPoint)
{
	if (titleId == NULL)
		return -1;

	int ret = sceAppMgrAppDataMountById(104, titleId, (ScePfsRndDriveId *)m_mountPoint);
	if (outMountPoint != NULL)
		sce_paf_strncpy(outMountPoint, m_mountPoint, sizeof(m_mountPoint));
	if (!m_mounted && (ret == 0 || ret == NEAR_MOUNT_ERROR_ALREADY))
		m_mounted = true;
	return ret;
}

int TitleAppDataMount::Umount()
{
	int ret = sceAppMgrUmount(m_mountPoint);
	if (ret == 0)
		m_mounted = false;
	return ret;
}

int TitleAppDataMount::GetMountPoint(char *outMountPoint)
{
	if (outMountPoint == NULL)
		return NEAR_MOUNT_ERROR_INVALID_ARG;
	if (!m_mounted)
		return NEAR_MOUNT_ERROR_NOT_MOUNTED;

	sce_paf_strncpy(outMountPoint, m_mountPoint, sizeof(m_mountPoint));
	return 0;
}

TitleAppDataMount::~TitleAppDataMount()
{
	if (m_mounted) {
		if (sceAppMgrUmount(m_mountPoint) == 0)
			m_mounted = false;
	}
}

} /* namespace near_common */
