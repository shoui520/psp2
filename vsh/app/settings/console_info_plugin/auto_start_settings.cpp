/*
 * SceSettings console_info_plugin Auto-Start Settings & Parental Helpers
 * (0x81031cce..0x810339c0, 0x81037b2c..0x81038a50, 0x8118213a..0x8118267e CEX):
 * TriggerUtil settings API, background job queue wrapper, parental level lookup,
 * and AutoStartSettings page handler.
 */
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <thread/mutex.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <element_types.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <appinfo_sclient_g.h>
#include "console_info_plugin.h"

using namespace paf;

extern "C" {
int32_t sceSysmoduleLoadModuleInternal(uint32_t id);
int32_t sceSysmoduleUnloadModuleInternal(uint32_t id);
}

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

/* 0x81182450 */
ConsoleInfoJobQueue::ConsoleInfoJobQueue(const char *name, SceInt32 priority)
{
	if (name == NULL)
		return;
	job::JobQueue::Option opt;
	opt.priority = priority;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_queue = common::SharedPtr<job::JobQueue>(new job::JobQueue(name, &opt));
}

ConsoleInfoJobQueue::~ConsoleInfoJobQueue()
{
}

/* 0x81182618 */
ViewIconJob::ViewIconJob(AutoStartSettings *owner, const string &titleId,
			 const char *elementId)
	: job::JobItem("ViewIconThread", NULL),
	  m_owner(owner),
	  m_titleId(titleId),
	  m_elementId(elementId),
	  m_surface(NULL)
{
}

ViewIconJob::~ViewIconJob()
{
}

int ViewIconJob::Run()
{
	return 0;
}

void ViewIconJob::Finish(int result)
{
	(void)result;
}

/* 0x81037b2c */
TriggerUtilSettingsApi::TriggerUtilSettingsApi()
	: m_listener(NULL),
	  m_mutex(NULL)
{
	m_mutex = new thread::Mutex("SceTriggerUtilSettingsApiMutex", 0);
}

/* 0x81037b64 */
TriggerUtilSettingsApi::~TriggerUtilSettingsApi()
{
	if (m_mutex != NULL) {
		delete m_mutex;
		m_mutex = NULL;
	}
}

/* 0x81037c26 */
SceInt32 TriggerUtilSettingsApi::initialize()
{
	sceSysmoduleLoadModuleInternal(0x20u);
	if (m_jobQueue.get() != NULL)
		return 0;
	m_jobQueue = common::SharedPtr<ConsoleInfoJobQueue>(
		new ConsoleInfoJobQueue("SceAutoStartSettingsJobQueue", 0x10000100));
	return 0;
}

/* 0x81037d5e */
void TriggerUtilSettingsApi::terminate()
{
	m_jobQueue.reset();
	sceSysmoduleUnloadModuleInternal(0x20u);
}

/* 0x81031cce */
AutoStartSettings::AutoStartSettings()
	: m_loaded(false)
{
	m_currentPage.clear();
	m_itemIds.clear();
}

/* 0x81031d62 */
AutoStartSettings::~AutoStartSettings()
{
}

/* 0x81033898 */
void AutoStartSettings::onTriggerUtilEvent(SceInt32 errorCode, bool changed)
{
	if (!m_loaded)
		return;

	if (errorCode != 0) {
		CommonGuiMessageDialogParam param(errorCode);
		param.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&param);
	} else if (changed) {
		UIManager::reloadPage(false, NULL);
	}
}

void AutoStartSettings::onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
}

/* 0x81031ebc */
void AutoStartSettings::onPluginInit(Plugin *plugin)
{
	(void)plugin;
	if (m_api.get() == NULL) {
		m_api = common::SharedPtr<TriggerUtilSettingsApi>(new TriggerUtilSettingsApi());
		m_api->initialize();
	}
	if (m_uiJobQueue.get() == NULL) {
		m_uiJobQueue = common::SharedPtr<ConsoleInfoJobQueue>(
			new ConsoleInfoJobQueue("SceAutoStartSettingsUiJobQueue", 0x10000100));
	}
}

/* 0x8103210a */
void AutoStartSettings::onPluginExit(Plugin *plugin)
{
	(void)plugin;
	m_uiJobQueue.reset();
	if (m_api.get() != NULL) {
		m_api->terminate();
		m_api.reset();
	}
}
