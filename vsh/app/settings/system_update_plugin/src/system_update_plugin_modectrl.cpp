/*
 * system_update_plugin_modectrl.cpp: update mode & progress weighting controller
 * Covers 0x810c7110..0x810c7374 (CEX).
 */
#include "system_update_plugin_modectrl.h"
#include "system_update_plugin_controller.h"
#include "system_update_plugin_corectrl.h"
#include <vsh/app/common/src/format_util/format_partition.h>

extern "C" {
int vshIoUmount(int id, int force, int reservedA, int reservedB);
int vshIoMount(int id, const char *path, int permission, int reservedA, int reservedB, int reservedC);
}

#define SCE_VSH_MOUNT_UD0 0x700

SystemUpdateModeCtrl *SystemUpdateModeCtrl::s_instance = NULL;

bool SystemUpdateModeCtrl::Create()
{
	if (s_instance != NULL)
		return false;
	s_instance = new SystemUpdateModeCtrl();
	return s_instance != NULL;
}

void SystemUpdateModeCtrl::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

bool SystemUpdateModeCtrl::Init(paf::Plugin *plugin)
{
	m_plugin = plugin;
	m_terminated = false;
	m_formatPending = false;
	m_downloadWeight = 0;
	m_formatState = 0;
	return true;
}

void SystemUpdateModeCtrl::Term()
{
	m_terminated = true;
	m_paths.clear();
}

int SystemUpdateModeCtrl::GetProgress(int *outPercent, int *outRemainingSec)
{
	int dlPercent = 0;
	int exPercent = 0;
	int dlRemain = 0;
	int exRemain = 0;

	SystemUpdateController::Instance()->GetDownloadProgress(&dlPercent, &dlRemain);
	SystemUpdateCoreCtrl::Instance()->GetExtractProgress(&exPercent, &exRemain);

	int dlPart = (int)((float)((float)dlPercent * (float)m_downloadWeight) / 100.0f);
	int exPart = (int)((float)((float)exPercent * (float)(100 - m_downloadWeight)) / 100.0f);
	*outPercent = dlPart + exPart;
	*outRemainingSec = dlRemain + exRemain;
	return 0;
}

void SystemUpdateModeCtrl::SetDownloadWeight(int weight)
{
	m_downloadWeight = weight;
}

SystemUpdateResult SystemUpdateModeCtrl::FormatUd0()
{
	SystemUpdateResult res;
	res.error = 0;
	res.detail = 0;

	int ret = vshIoUmount(SCE_VSH_MOUNT_UD0, 0, 0, 0);
	if (ret < 0) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		res.detail = ret;
	}
	vshFormatPartition(11, 0);
	ret = vshIoMount(SCE_VSH_MOUNT_UD0, NULL, 0, 0, 0, 0);
	if (ret < 0) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		res.detail = ret;
	}
	return res;
}
