/*
 * job_auto_upload_setting.cpp: Job_AutoUploadSetting (0x810091A8..0x81009480).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <console_info/console_info_file.h>

#include "plus_jobs.h"
#include "plus_auto_upload.h"
#include "plus_savedata_exec.h"

int consoleInfoAddInt(int index, SceUInt32 delta, int mode);

/* 0x810091A8 */
Job_AutoUploadSetting::Job_AutoUploadSetting(const OnlineStorageItemInfo &item, bool enabled,
					     FinishCallback cb, void *userData)
	: paf::job::JobItem("Job_AutoUploadSetting", NULL),
	  m_callback(cb),
	  m_enabled(enabled),
	  m_corrupted(false),
	  m_item(item),
	  m_userData(userData)
{
}

/* 0x810092A6 / 0x81009364 */
Job_AutoUploadSetting::~Job_AutoUploadSetting()
{
}

/* 0x81009374 */
int Job_AutoUploadSetting::Run(void)
{
	int ret;
	if (!m_enabled) {
		SceUInt8 corrupted = 0;
		ret = plusSetAutoUploadAppSetting(m_item.titleId.c_str(), 0, &corrupted);
		if (ret >= 0) {
			plusRemoveAutoUploadSavedataByDirName(m_item.titleId.c_str(), NULL);
		} else if (corrupted != 0) {
			plusResetAutoUploadAppList(NULL);
		}
	} else {
		int mcState = 2;
		ret = checkServerMcMatchByTitle(m_item.titleId.c_str(), &mcState, NULL);
		if (mcState == 1) {
			consoleInfoAddInt(246, 1, 0);
			m_corrupted = true;
			return ret;
		}
		SceUInt8 corrupted = 0;
		ret = plusSetAutoUploadAppSetting(m_item.titleId.c_str(), 1, &corrupted);
		if (ret >= 0) {
			plusInitSystemLanguage();
			paf::string shortTitle = plusGetAppShortTitleFromLsdb(m_item.titleId.c_str());
			ret = plusAddAutoUploadSavedataEntry(m_item.saveDataDirName.c_str(),
							     m_item.titleId.c_str(),
							     shortTitle.c_str(),
							     (SceUInt32)m_item.storageType);
		} else if (corrupted != 0) {
			plusResetAutoUploadAppList(NULL);
		}
	}
	return ret;
}

/* 0x81009464 */
void Job_AutoUploadSetting::Finish(int result)
{
	typedef void (*FinishCb3)(int result, bool flag, void *userData);
	if (m_callback != NULL) {
		FinishCb3 cb = (FinishCb3)m_callback;
		cb(result, m_corrupted, m_userData);
	}
}
