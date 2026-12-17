#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <thread/thread.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

void shellSizeTextKb(paf::wstring *out, uint32_t kb);

int32_t plusGetDeviceSpace(const char *device, uint64_t *outMaxSize, uint64_t *outFreeSize);
int32_t plusGetServerStorageUsage(uint64_t *outMaxSize, uint64_t *outUsedSize, bool *outCorrupted);
void *gamedataMtpGetClient(void);
int32_t gamedataMtpGetStorageSize(uint32_t storageType, void *outInfo);

int32_t gamedataGetFreeSpaceTarget(int32_t mode, int32_t mcMgrType, bool isMini)
{
	if (mode == 0 || isMini)
		return 0;

	if (mcMgrType == 11 || mcMgrType == 12)
		return 1;

	return 2;
}

ShowFreeSpaceJob::ShowFreeSpaceJob(paf::Plugin *plugin, int32_t target)
	: paf::job::JobItem("Job_ShowFreeSpace", NULL),
	  m_freeSpace(0),
	  m_target(target),
	  m_plugin(plugin)
{
}

int32_t ShowFreeSpaceJob::Run()
{
	int32_t res = 0;

	if (m_target == 0) {
		uint64_t maxSize;
		uint64_t freeSize;
		res = plusGetDeviceSpace("ux0:", &maxSize, &freeSize);
		if (res == 0)
			m_freeSpace = freeSize;
	} else if (m_target == 1) {
		uint64_t usedSize = 0;
		uint64_t maxSize = 0;
		res = plusGetServerStorageUsage(&maxSize, &usedSize, NULL);
		if (res == 0)
			m_freeSpace = maxSize - usedSize;
	} else if (m_target == 2) {
		if (gamedataMtpGetClient() == NULL)
			return static_cast<int32_t>(0x80104801u);

		int32_t retry = 0;
		for (;;) {
			uint64_t storageInfo[3];
			res = gamedataMtpGetStorageSize(10, storageInfo);
			if (res == 0) {
				m_freeSpace = storageInfo[1];
				break;
			}
			if (res != static_cast<int32_t>(0x80540103u) || ++retry >= 4)
				break;
			paf::thread::Sleep(25);
			if (IsCanceled())
				break;
		}
	} else {
		return static_cast<int32_t>(0x80104800u);
	}

	return res;
}

void ShowFreeSpaceJob::Finish(int result)
{
	if (m_plugin == NULL)
		return;

	paf::wstring sizeText;
	if (result >= 0)
		shellSizeTextKb(&sizeText, static_cast<uint32_t>(m_freeSpace >> 10));
	else
		sizeText = L"-";

	paf::ui::Widget *page = m_plugin->PageRoot(paf::IDParam(0x0BC6169Bu));
	if (page == NULL)
		return;

	paf::ui::Widget *labelWidget = page->FindChild(paf::IDParam(0xC495053Bu), 0);
	if (labelWidget != NULL) {
		const wchar_t *labelStr = m_plugin->GetString(paf::IDParam(0x30DB2375u));
		labelWidget->SetString(paf::wstring(labelStr));
	}

	paf::ui::Widget *valueWidget1 = page->FindChild(paf::IDParam(0x234D29A9u), 0);
	if (valueWidget1 != NULL)
		valueWidget1->SetString(sizeText);

	paf::ui::Widget *valueWidget2 = page->FindChild(paf::IDParam(0x8E5B8E75u), 0);
	if (valueWidget2 != NULL)
		valueWidget2->SetString(sizeText);
}
