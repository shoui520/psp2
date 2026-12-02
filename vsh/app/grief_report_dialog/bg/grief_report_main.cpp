/*
 * SceGriefReportDialogApp: main entry, AppMgr event loop, URI parameter parser,
 * network check polling job, and report data loader jobs (0x81000000..0x81001022).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <netcheck_dialog.h>
#include <libkernel/libkernel.h>
#include <sysmodule/sysmodule.h>
#include <std/new>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <common/main_thread_call_list.h>
#include <common/shared_ptr.h>
#include <framework.h>
#include <job/job.h>
#include <plugin.h>
#include <thread/thread.h>
#include "grief_report_bg.h"

struct NetCheckDialogInitArg {
	SceUInt16 enabled[2];
	SceUInt16 useAgeRestriction;
	SceUInt16 cleared[2];
	SceUInt8 reserved[122];
};

extern "C" {
int sceAppMgrGetAppParam(char *param);
SceInt32 SceCommonDialog_243D6A36(SceNetCheckDialogParam *param, NetCheckDialogInitArg *arg);
SceInt32 SceNpManager_A775A452(void);

extern const char sceUserMainThreadName[] = "SceGriefReportDialogMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const char sceProcessName[] = "SceGriefReportDialog";
}

using namespace paf;

namespace {

enum {
	APPMGR_EVENT_ON_ACTIVATE = 0x10000003,
	APPMGR_EVENT_ON_NEW_PARAM = 0x20000004
};

class GriefReportUriParam {
public:
	explicit GriefReportUriParam(const char *rawParam)
		: m_type(0), m_tempSize(0), m_tempPath(), m_rawParam(), m_dispatched(false)
	{
		if (rawParam != NULL)
			m_rawParam = rawParam;
	}

	virtual ~GriefReportUriParam()
	{
	}

	int ParseKey(const char *key, string *outValue);
	int ParseAll();

	int m_type;
	int m_tempSize;
	string m_tempPath;
	string m_rawParam;
	uint8_t m_dispatched;
};

job::JobQueue *s_netCheckQueue = NULL;
const char *s_keyValueSep = "=";
const char *s_paramSep = "&";
GriefReportUriParam *s_uriParam = NULL;
SceUID s_dialogModId = 0;
SceUID s_npGriefModId = 0;
job::JobQueue *s_firstExecQueue = NULL;
common::SharedPtr<job::JobItem> s_unusedJobPtr;

int griefCreateNetCheckQueue();
int griefEnqueueNetCheckJob();
int griefShowBgError(int type, int errCode, GriefReportCompleteFn cb);
int griefOnDialogComplete();
int griefEnqueueDataJob(job::JobQueue *queue);
void griefOnAppMgrEvent(void *userdata);

class NetCheckPollingJob : public job::JobItem {
public:
	NetCheckPollingJob()
		: job::JobItem("NetCheckPollingJob", NULL), m_psnSucceeded(false)
	{
	}

	virtual ~NetCheckPollingJob()
	{
	}

	virtual int Run()
	{
		SceNetCheckDialogParam param;
		sceNetCheckDialogParamInit(&param);
		param.sdkVersion = 0xFFFFFFFFu;

		NetCheckDialogInitArg initArg;
		sceClibMemset(&initArg, 0, sizeof(initArg));
		initArg.enabled[0] = 1;
		initArg.enabled[1] = 1;
		initArg.useAgeRestriction = 0;
		initArg.cleared[0] = 0;
		initArg.cleared[1] = 0;
		param.mode = SCE_NETCHECK_DIALOG_MODE_PSN;

		SceCommonDialog_243D6A36(&param, &initArg);
		while (sceNetCheckDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED)
			thread::Sleep(100);

		SceNetCheckDialogResult result;
		sceNetCheckDialogGetResult(&result);
		SceInt32 res = result.result;
		m_psnSucceeded = (result.psnModeSucceeded != 0);
		sceNetCheckDialogTerm();
		return res;
	}

	virtual void Finish(int result)
	{
		if ((result == 0 && m_psnSucceeded) || SceNpManager_A775A452() == 1)
			griefEnqueueDataJob(s_netCheckQueue);
		else
			griefShowBgError(1, 0, griefOnDialogComplete);
	}

private:
	bool m_psnSucceeded;
};

class GriefReportDataJobBase : public job::JobItem {
public:
	GriefReportDataJobBase(const char *name)
		: job::JobItem(name, NULL)
	{
	}

	virtual ~GriefReportDataJobBase()
	{
	}

	virtual int Run() = 0;
	virtual void Finish(int result) = 0;
};

class GriefReportGroupMessageDataJob : public GriefReportDataJobBase {
public:
	GriefReportGroupMessageDataJob()
		: GriefReportDataJobBase("GriefReportGroupMessageDataJob")
	{
		sce_paf_memset(m_data, 0, sizeof(m_data));
	}

	virtual ~GriefReportGroupMessageDataJob()
	{
	}

	virtual int Run()
	{
		return griefReadGroupMessageTempFile(s_uriParam->m_tempPath.c_str(),
						     s_uriParam->m_tempSize, m_data);
	}

	virtual void Finish(int result)
	{
		if (result != 0) {
			Plugin *plugin = Plugin::Find("grief_report_dialog_bg_plugin");
			if (plugin != NULL) {
				BgPluginInterface *iface =
					static_cast<BgPluginInterface *>(plugin->GetInterface(1));
				if (iface != NULL)
					iface->showError(1, result, griefOnDialogComplete);
			}
		} else {
			SceGriefReportDialog_4747BB9E();
			SceGriefReportDialog_1FC01F49(m_data, griefOnDialogComplete, NULL);
		}
	}

private:
	uint32_t m_pad;
	uint8_t m_data[GRIEF_DATA_SIZE_GROUP_MESSAGE];
};

class GriefReportUserProfileDataJob : public GriefReportDataJobBase {
public:
	GriefReportUserProfileDataJob()
		: GriefReportDataJobBase("GriefReportGroupMessageDataJob")
	{
		sce_paf_memset(m_data, 0, sizeof(m_data));
	}

	virtual ~GriefReportUserProfileDataJob()
	{
	}

	virtual int Run()
	{
		return griefReadUserProfileTempFile(s_uriParam->m_tempPath.c_str(),
						    s_uriParam->m_tempSize, m_data);
	}

	virtual void Finish(int result)
	{
		if (result != 0) {
			Plugin *plugin = Plugin::Find("grief_report_dialog_bg_plugin");
			if (plugin != NULL) {
				BgPluginInterface *iface =
					static_cast<BgPluginInterface *>(plugin->GetInterface(1));
				if (iface != NULL)
					iface->showError(1, result, griefOnDialogComplete);
			}
		} else {
			SceGriefReportDialog_4747BB9E();
			SceGriefReportDialog_69FC8188(m_data, griefOnDialogComplete, NULL);
		}
	}

private:
	uint32_t m_pad;
	uint8_t m_data[GRIEF_DATA_SIZE_USER_PROFILE];
};

class GriefReportGameAlartDataJob : public GriefReportDataJobBase {
public:
	GriefReportGameAlartDataJob()
		: GriefReportDataJobBase("GriefReportGameAlartDataJob")
	{
		sce_paf_memset(m_data, 0, sizeof(m_data));
	}

	virtual ~GriefReportGameAlartDataJob()
	{
	}

	virtual int Run()
	{
		return griefReadGameAlertTempFile(s_uriParam->m_tempPath.c_str(),
						  s_uriParam->m_tempSize, m_data);
	}

	virtual void Finish(int result)
	{
		if (result != 0) {
			Plugin *plugin = Plugin::Find("grief_report_dialog_bg_plugin");
			if (plugin != NULL) {
				BgPluginInterface *iface =
					static_cast<BgPluginInterface *>(plugin->GetInterface(1));
				if (iface != NULL)
					iface->showError(1, result, griefOnDialogComplete);
			}
		} else {
			SceGriefReportDialog_4747BB9E();
			SceGriefReportDialog_DF1C6A13(m_data, griefOnDialogComplete, NULL);
		}
	}

private:
	uint32_t m_pad;
	uint8_t m_data[GRIEF_DATA_SIZE_GAME_ALERT];
};

class GriefReportActivityDataJob : public GriefReportDataJobBase {
public:
	GriefReportActivityDataJob()
		: GriefReportDataJobBase("GriefReportActivityDataJob")
	{
		sce_paf_memset(m_data, 0, sizeof(m_data));
	}

	virtual ~GriefReportActivityDataJob()
	{
	}

	virtual int Run()
	{
		return griefReadActivityTempFile(s_uriParam->m_tempPath.c_str(),
						 s_uriParam->m_tempSize, m_data);
	}

	virtual void Finish(int result)
	{
		if (result != 0) {
			Plugin *plugin = Plugin::Find("grief_report_dialog_bg_plugin");
			if (plugin != NULL) {
				BgPluginInterface *iface =
					static_cast<BgPluginInterface *>(plugin->GetInterface(1));
				if (iface != NULL)
					iface->showError(1, result, griefOnDialogComplete);
			}
		} else {
			SceGriefReportDialog_4747BB9E();
			SceGriefReportDialog_CBF4F0CB(m_data, griefOnDialogComplete, NULL);
		}
	}

private:
	uint32_t m_pad;
	uint8_t m_data[GRIEF_DATA_SIZE_ACTIVITY];
};

class GriefReportGeneralDataJob : public GriefReportDataJobBase {
public:
	GriefReportGeneralDataJob()
		: GriefReportDataJobBase("GriefReportGeneralDataJob")
	{
		sce_paf_memset(m_data, 0, sizeof(m_data));
	}

	virtual ~GriefReportGeneralDataJob()
	{
	}

	virtual int Run()
	{
		return griefReadGeneralTempFile(s_uriParam->m_tempPath.c_str(),
						s_uriParam->m_tempSize, m_data);
	}

	virtual void Finish(int result)
	{
		if (result != 0) {
			Plugin *plugin = Plugin::Find("grief_report_dialog_bg_plugin");
			if (plugin != NULL) {
				BgPluginInterface *iface =
					static_cast<BgPluginInterface *>(plugin->GetInterface(1));
				if (iface != NULL)
					iface->showError(1, result, griefOnDialogComplete);
			}
		} else {
			SceGriefReportDialog_4747BB9E();
			SceGriefReportDialog_01AF3028(m_data, griefOnDialogComplete, NULL);
		}
	}

private:
	uint32_t m_pad;
	uint8_t m_data[GRIEF_DATA_SIZE_GENERAL];
};

class GriefReportDialogFirstExecJob : public job::JobItem {
public:
	GriefReportDialogFirstExecJob()
		: job::JobItem("GriefReportDialogFirstExecJob", NULL)
	{
	}

	virtual ~GriefReportDialogFirstExecJob()
	{
	}

	virtual int Run()
	{
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE);

		GriefNetInitConfig netCfg;
		netCfg.netMemory = NULL;
		netCfg.netMemSize = 0;
		netCfg.netFlags = 0;
		netCfg.sslMemSize = 307200;
		netCfg.httpMemSize = 0x10000;
		griefNetSetParam(&netCfg);
		griefNetCommerceInit();

		sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY);
		sceSysmoduleLoadModule(SCE_SYSMODULE_NP_BASIC);

		int status = 0;
		s_dialogModId = sceKernelLoadStartModule(
			"vs0:app/NPXS10065/grief_report_dialog.suprx", 0, NULL, 0, NULL, &status);

		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
		int ret = sceSysmoduleLoadModuleInternal(
			SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);

		s_npGriefModId = sceKernelLoadStartModule("vs0:vsh/common/np_grief_report.suprx", 0,
							  NULL, 0, NULL, &status);
		return ret;
	}

	virtual void Finish(int result)
	{
		if (result < 0) {
			griefShowBgError(1, result, griefOnDialogComplete);
			return;
		}
		griefCreateNetCheckQueue();
		common::MainThreadCallList::Register(griefOnAppMgrEvent, NULL);
	}
};

__attribute__((noinline)) int griefCreateNetCheckQueue()
{
	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = thread::GetPriority()->high;
	opt.stackSize = 0x4000;
	s_netCheckQueue = new job::JobQueue("SceGriefReportDialogNetCheckQueue", &opt);
	return 0;
}

__attribute__((noinline)) int griefEnqueueNetCheckJob()
{
	common::SharedPtr<job::JobItem> jobItem(new NetCheckPollingJob());
	if (s_netCheckQueue != NULL) {
		if (s_netCheckQueue->NumItems() != 0)
			return GRIEF_BG_ERR_BUSY;
		s_netCheckQueue->Enqueue(jobItem);
	}
	return 0;
}

__attribute__((noinline)) int griefShowBgError(int type, int errCode, GriefReportCompleteFn cb)
{
	Plugin *plugin = Plugin::Find("grief_report_dialog_bg_plugin");
	if (plugin == NULL)
		return GRIEF_BG_ERR_BUSY;
	BgPluginInterface *iface = static_cast<BgPluginInterface *>(plugin->GetInterface(1));
	if (iface == NULL)
		return GRIEF_BG_ERR_BUSY;
	iface->showError(type, errCode, cb);
	return 0;
}

__attribute__((noinline)) int griefCreateUriParam(const char *rawParam)
{
	if (s_uriParam == NULL) {
		s_uriParam = new GriefReportUriParam(rawParam);
		if (s_uriParam == NULL)
			return GRIEF_BG_ERR_NO_MEMORY;
	}
	return 0;
}

__attribute__((noinline)) void griefDestroyUriParam()
{
	if (s_uriParam != NULL) {
		delete s_uriParam;
		s_uriParam = NULL;
	}
}

__attribute__((noinline)) int griefValidateUriParam()
{
	return 0;
}

__attribute__((noinline)) int GriefReportUriParam::ParseKey(const char *key, string *outValue)
{
	if (key == NULL)
		return GRIEF_BG_ERR_INVALID_PARAM;

	size_t pos = m_rawParam.find(key);
	if (pos == string::npos)
		return 0;

	size_t eqPos = m_rawParam.find(s_keyValueSep, pos);
	if (eqPos != string::npos) {
		size_t valStart = eqPos + 1;
		size_t ampPos = m_rawParam.find(s_paramSep, valStart);
		if (ampPos != string::npos)
			*outValue = m_rawParam.substr(valStart, ampPos - valStart);
		else
			*outValue = m_rawParam.substr(valStart, string::npos);
	}
	return 0;
}

__attribute__((noinline)) int GriefReportUriParam::ParseAll()
{
	string typeStr;
	string sizeStr;

	ParseKey("type", &typeStr);
	ParseKey("temppath", &m_tempPath);
	ParseKey("tempsize", &sizeStr);

	if (typeStr.size() == 0 || m_tempPath.size() == 0 || sizeStr.size() == 0)
		return GRIEF_BG_ERR_INVALID_PARAM;

	m_type = sce_paf_strtol(typeStr.c_str(), NULL, 10);
	if (m_type < 0)
		return GRIEF_BG_ERR_INVALID_PARAM;

	m_tempSize = sce_paf_strtol(sizeStr.c_str(), NULL, 10);
	if (m_tempSize == 0)
		return GRIEF_BG_ERR_INVALID_PARAM;

	return 0;
}

__attribute__((noinline)) int griefReadAppParam(string *outParam)
{
	char *buf = new char[1024];
	if (buf == NULL)
		return GRIEF_BG_ERR_INVALID_PARAM;

	sce_paf_memset(buf, 0, 1024);
	int ret = sceAppMgrGetAppParam(buf);
	if (ret == 0) {
		if (sce_paf_strncmp(buf, "psgr:send?", 10) != 0) {
			*outParam = buf;
		} else {
			*outParam = buf + 10;
			griefCreateUriParam(buf);
			ret = s_uriParam->ParseAll();
		}
	}
	delete[] buf;
	return ret;
}

__attribute__((noinline)) int griefOnDialogComplete()
{
	griefDestroyUriParam();
	SceGriefReportDialog_439CCBC9();
	return sceAppMgrDestroyAppByName("NPXS10065");
}

__attribute__((noinline)) int griefEnqueueDataJob(job::JobQueue *queue)
{
	if (queue == NULL)
		return GRIEF_BG_ERR_INVALID_PARAM;
	if (s_uriParam == NULL)
		return GRIEF_BG_ERR_BUSY;
	if (s_uriParam->m_dispatched == 1)
		return 0;

	switch (s_uriParam->m_type) {
	case GRIEF_REPORT_TYPE_GROUP_MESSAGE: {
		common::SharedPtr<job::JobItem> item(new GriefReportGroupMessageDataJob());
		queue->Enqueue(item);
		break;
	}
	case GRIEF_REPORT_TYPE_ACTIVITY: {
		common::SharedPtr<job::JobItem> item(new GriefReportActivityDataJob());
		queue->Enqueue(item);
		break;
	}
	case GRIEF_REPORT_TYPE_GENERAL: {
		common::SharedPtr<job::JobItem> item(new GriefReportGeneralDataJob());
		queue->Enqueue(item);
		break;
	}
	case GRIEF_REPORT_TYPE_USER_PROFILE: {
		common::SharedPtr<job::JobItem> item(new GriefReportUserProfileDataJob());
		queue->Enqueue(item);
		break;
	}
	case GRIEF_REPORT_TYPE_GAME_ALERT: {
		common::SharedPtr<job::JobItem> item(new GriefReportGameAlartDataJob());
		queue->Enqueue(item);
		break;
	}
	default:
		return GRIEF_BG_ERR_INVALID_PARAM;
	}

	s_uriParam->m_dispatched = 1;
	return 0;
}

void griefOnCommonResourceLoaded()
{
}

__attribute__((noinline)) void griefLoadBgPlugin()
{
	Plugin::InitParam param;
	param.name = "grief_report_dialog_bg_plugin";
	param.resource_file = "vs0:app/NPXS10065/grief_report_dialog_bg_plugin.rco";
	param.caller_name = "__main__";
	param.set_param_func = bgPluginSetParam;
	param.init_func = bgPluginInit;
	param.start_func = bgPluginStart;
	param.stop_func = bgPluginStop;
	param.exit_func = bgPluginExit;
	param.draw_priority = 150;
	Plugin::LoadAsync(param, NULL, 0);
}

void griefOnAppMgrEvent(void *userdata)
{
	(void)userdata;

	int eventNum;
	sceAppMgrReceiveEventNum(&eventNum);

	bool hasParamEvent = false;
	string appParam("");
	for (int i = 0; i < eventNum; ++i) {
		SceAppMgrAppEvent ev;
		sceAppMgrReceiveEvent(&ev);
		if (ev.eventId == APPMGR_EVENT_ON_ACTIVATE ||
		    ev.eventId == APPMGR_EVENT_ON_NEW_PARAM)
			hasParamEvent = true;
	}

	if (!hasParamEvent)
		return;

	do {
		appParam = "";
	} while (griefReadAppParam(&appParam) == 0 && appParam.size() != 0);

	if (s_uriParam != NULL) {
		if (griefValidateUriParam() != 0)
			griefShowBgError(1, GRIEF_BG_ERR_INVALID_PARAM, griefOnDialogComplete);
		else
			griefEnqueueNetCheckJob();
	} else {
		griefShowBgError(1, GRIEF_BG_ERR_INVALID_PARAM, griefOnDialogComplete);
	}
}

} /* namespace */

int main()
{
	Framework::InitParam fwParam;
	fwParam.screen_width = 960;
	fwParam.screen_height = 544;
	fwParam.mode = Framework::Mode_Application;
	fwParam.surface_pool_size = 0x200000;
	fwParam.allow_button_control = true;

	new Framework(fwParam);
	Framework::Instance()->LoadCommonResourceAsync(griefOnCommonResourceLoaded);

	griefLoadBgPlugin();

	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = thread::GetPriority()->high;
	opt.stackSize = 0x4000;
	s_firstExecQueue = new job::JobQueue("SceGriefReportDialogFirstExecQueue", &opt);

	{
		common::SharedPtr<job::JobItem> firstJob(new GriefReportDialogFirstExecJob());
		if (s_firstExecQueue != NULL)
			s_firstExecQueue->Enqueue(firstJob);
	}

	Framework::Instance()->Run();

	common::MainThreadCallList::Unregister(griefOnAppMgrEvent, NULL);
	Framework *fw = Framework::Instance();
	if (fw != NULL)
		delete fw;

	int status = 0;
	sceKernelStopUnloadModule(s_dialogModId, 0, NULL, 0, NULL, &status);
	sceKernelStopUnloadModule(s_npGriefModId, 0, NULL, 0, NULL, &status);

	if (griefNetIsCommerceInitialized() == 1)
		griefNetCommerceTerm();

	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_NP_BASIC);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_NP_UTILITY);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_BXCE);
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_COMMON_GUI_DIALOG);
	return 0;
}
