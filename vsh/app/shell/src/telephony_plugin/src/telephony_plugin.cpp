/*
 * telephony_plugin.cpp: paf::Plugin entry points and GetInterface(1) table
 * for shell.self's telephony subsystem (3.650.011-CEX: 0x8124E796..0x8124EC67).
 */
#include "tel_internal.h"
#include "dbmanager/tel_sms_dbmanager.h"

#include <kernel/processmgr.h>
#include <plugin.h>

extern "C" {
int sceKernelPowerLock(int type);
int sceKernelPowerUnlock(int type);
}

namespace telephony {

static TelSmsLogicObserverInterface *s_smsObserver = NULL;
static TelSmsLogicApiInterface *s_smsApi = NULL;
static TelephonyModem *s_generalModem = NULL;
static TelephonyService *s_generalService = NULL;
static int s_useLegacyDbPath = 0;

static TelSmsLogicObserverInterface *getSmsObserver()
{
	return s_smsObserver;
}

static TelSmsLogicApiInterface *getSmsApi()
{
	return s_smsApi;
}

static TelephonyModem *getGeneralModem()
{
	return s_generalModem;
}

static TelephonyService *getGeneralService()
{
	return s_generalService;
}

static TelephonyPluginFullInterface s_pluginInterface = {
	getSmsObserver,
	getSmsApi,
	getGeneralModem,
	getGeneralService
};

static TelSmsManagerAttributeFactory s_attrFactory;
static TelLogicFactory s_logicFactory;

/* 0x8124E7C8 */
static __attribute__((noinline)) TelephonyResult migrateSmsDb(const paf::string &legacyPath,
							      const paf::string &newPath)
{
	TelephonyResult res;
	TelSmsDbMigrator *migrator = new (telGetAllocator())
		TelSmsDbMigrator(legacyPath, newPath);
	if (migrator != NULL) {
		res = migrator->MigrateIfNeeded();
		delete migrator;
	}
	return res;
}

/* 0x8124E882 */
static __attribute__((noinline)) int telephonyPluginInitImpl(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_pluginInterface);
	TelAttributeManager::Initialize(&s_attrFactory);

	TelAttributeManager *attrMgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr;
	attr.attributeId = 0x20002;
	TelephonyResult res = attrMgr->GetAttribute(&attr);
	int migrateFlag = attr.intValue;
	if (res.GetCode() != 0)
		migrateFlag = 0;

	if (migrateFlag != 0) {
		sceKernelPowerLock(0);
		paf::string legacyPath("ur0:vsh/shell/telephony/telephony_sms.db");
		paf::string newPath("ur0:shell/telephony/telephony_sms.db");
		s_useLegacyDbPath = migrateSmsDb(legacyPath, newPath).GetCode();
		sceKernelPowerUnlock(0);
	}

	return 0;
}

/* 0x8124EA46 */
static __attribute__((noinline)) int telephonyPluginStartImpl()
{
	TelAttributeManager *attrMgr = TelAttributeManager::GetInstance();
	TelAttributeValue attr;
	attr.attributeId = 0x20002;
	TelephonyResult res = attrMgr->GetAttribute(&attr);
	int modeAttr = attr.intValue;
	if (res.GetCode() != 0)
		modeAttr = 0;

	int mode = 2;
	if (modeAttr != 2)
		mode = (modeAttr == 1) ? 1 : 0;

	s_logicFactory.CreateAndStart(mode, &s_smsObserver, &s_smsApi,
				      &s_generalModem, &s_generalService,
				      s_useLegacyDbPath);
	return 0;
}

/* 0x8124EB48 */
static __attribute__((noinline)) int telephonyPluginStopImpl()
{
	s_logicFactory.StopAndDestroy();
	s_smsObserver = NULL;
	s_smsApi = NULL;
	s_generalModem = NULL;
	s_generalService = NULL;
	TelAttributeManager::Terminate();
	return 0;
}

} /* namespace telephony */

/* 0x8124E796 */
void telephonyPluginInit(paf::Plugin *plugin)
{
	telephony::telSetPluginAllocator(plugin);
	telephony::telephonyPluginInitImpl(plugin);
}

/* 0x8124E7A6 */
void telephonyPluginStart(paf::Plugin *plugin)
{
	(void)plugin;
	telephony::telephonyPluginStartImpl();
}

/* 0x8124E7AE */
void telephonyPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	telephony::telephonyPluginStopImpl();
}

/* 0x8124E7B6 */
void telephonyPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
}
