/*
 * SceSettings main plugin orchestrator: plugin loader, embedded XML table,
 * network init job, PSM license recovery, signin NetCheck flow, and app event pump.
 * Covers 0x81000490..0x81004824 (CEX).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/appmgr.h>
#include <kernel/pfsmgr.h>
#include <appmgr.h>
#include <kernel/sysmodule.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <net/net.h>
#include <libnetctl.h>
#include <libhttp.h>
#include <libssl.h>
#include <np.h>
#include <np/np_common.h>
#include <np/np_auth.h>
#include <np/np_manager.h>
#include <common_dialog.h>
#include <netcheck_dialog.h>
#include <framework.h>
#include <plugin.h>
#include <job/job.h>
#include <file/memfile.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <common/shared_ptr.h>
#include <common/main_thread_call_list.h>
#include <widget/w_scene.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include <vsh/app/shell/src/livespace_db/lsdb_keys.h>
#include <ui_manager.h>
#include "system_settings_main.h"
#include "../datetime_settings_plugin/datetime_settings_plugin.h"
#include "../network_settings_plugin/network_settings_plugin.h"
#include "../powersave_settings_plugin/powersave_settings_plugin.h"
#include "../location_settings_plugin/location_settings_plugin.h"
#include "../notification_settings_plugin/notification_settings_plugin.h"
#include "../peripherals_settings_plugin/peripherals_settings_plugin.h"
#include "../security_settings_plugin/security_settings_plugin.h"
#include "../sound_settings_plugin/sound_settings_plugin.h"
#include "../system_settings_plugin/system_settings_plugin.h"

/* Generated embedded XML byte arrays (from vsh/app/settings/<plugin>/xml/*.xml) */
#include "settings_xml_data.inc"

extern "C" {
int scePsmDrmKdcInit(SceSize poolSize, void *pool, const char *rootDir);
int SceDrmPsmKdc_7EE0F1BC(void);
int SceDrmPsmKdc_D342757C(const void *ticket, SceSize ticketSize, const char *contentId,
			  void *rifBuf, SceSize rifBufSize);
int SceDrmPsmKdc_C2889519(char *rifName, SceUInt64 accountId);
int SceNpManager_DDF30B0E(void *loginId, void *onlineId, SceUInt64 *accountId);

struct SettingsNetCheckInitArg {
	SceUInt16 enabled[2];
	SceUInt16 useAgeRestriction;
	SceUInt16 cleared[2];
	SceUInt8 reserved[122];
};
SceInt32 SceCommonDialog_243D6A36(SceNetCheckDialogParam *param, SettingsNetCheckInitArg *arg);
}

using namespace paf;

#define SETTINGS_ERROR_NO_MEMORY		((int)0x80100800)
#define SETTINGS_ERROR_UNKNOWN_PLUGIN		((int)0x801008A1)
#define SETTINGS_ERROR_APPMGR_NO_PARAM		((int)0x80802015)
#define SETTINGS_SHARED_INFO_FLAG		0x4501E73Fu

#define RCO_ID_MSG_WAIT				0x632B6733u
#define RCO_ID_MSG_SYSTEM_UPDATE		0x7F8F9DBCu
#define RCO_ID_TEX_SETTINGS_BG			0xA67CB5DFu
#define RCO_ID_MAIN_PAGE_BACKGROUND		0xCB7CA879u
#define RCO_ID_TEMPLATE_MAIN_PAGE_BG		0xF32068FAu

struct SettingsXmlEntry {
	const char *name;
	const void *data;
	SceUInt32 size;
};

static const SettingsXmlEntry s_xmlTable[] = {
	{ "bluetooth_settings.xml", xml_bluetooth_settings, sizeof(xml_bluetooth_settings) },
	{ "bluetooth_settings_menu.xml", xml_bluetooth_settings_menu, sizeof(xml_bluetooth_settings_menu) },
	{ "console_info.xml", xml_console_info, sizeof(xml_console_info) },
	{ "datetime_settings.xml", xml_datetime_settings, sizeof(xml_datetime_settings) },
	{ "debug_settings.xml", xml_debug_settings, sizeof(xml_debug_settings) },
	{ "debug_settings_multi_accounts.xml", xml_debug_settings_multi_accounts, sizeof(xml_debug_settings_multi_accounts) },
	{ "debug_settings_ad_clock.xml", xml_debug_settings_ad_clock, sizeof(xml_debug_settings_ad_clock) },
	{ "debug_settings_network_clock.xml", xml_debug_settings_network_clock, sizeof(xml_debug_settings_network_clock) },
	{ "debug_settings_slot_broken.xml", xml_debug_settings_slot_broken, sizeof(xml_debug_settings_slot_broken) },
#if FW_TYPE_TOOL
	{ "empr_settings.xml", xml_empr_settings, sizeof(xml_empr_settings) },
#endif
	{ "idu_settings.xml", xml_idu_settings, sizeof(xml_idu_settings) },
	{ "language_settings.xml", xml_language_settings, sizeof(xml_language_settings) },
	{ "language_settings_input_general.xml", xml_language_settings_input_general, sizeof(xml_language_settings_input_general) },
	{ "language_settings_input_jp.xml", xml_language_settings_input_jp, sizeof(xml_language_settings_input_jp) },
	{ "language_settings_input_zh_t.xml", xml_language_settings_input_zh_t, sizeof(xml_language_settings_input_zh_t) },
	{ "language_settings_term_edit.xml", xml_language_settings_term_edit, sizeof(xml_language_settings_term_edit) },
	{ "location_settings.xml", xml_location_settings, sizeof(xml_location_settings) },
	{ "network_settings.xml", xml_network_settings, sizeof(xml_network_settings) },
	{ "notification_settings.xml", xml_notification_settings, sizeof(xml_notification_settings) },
	{ "notification_settings_status.xml", xml_notification_settings_status, sizeof(xml_notification_settings_status) },
	{ "powersave_settings.xml", xml_powersave_settings, sizeof(xml_powersave_settings) },
	{ "psn_settings.xml", xml_psn_settings, sizeof(xml_psn_settings) },
	{ "psn_settings_account_management.xml", xml_psn_settings_account_management, sizeof(xml_psn_settings_account_management) },
	{ "psn_settings_avatar.xml", xml_psn_settings_avatar, sizeof(xml_psn_settings_avatar) },
	{ "psn_settings_change_password.xml", xml_psn_settings_change_password, sizeof(xml_psn_settings_change_password) },
	{ "psn_settings_change_subaccount.xml", xml_psn_settings_change_subaccount, sizeof(xml_psn_settings_change_subaccount) },
	{ "psn_settings_deactivate_all.xml", xml_psn_settings_deactivate_all, sizeof(xml_psn_settings_deactivate_all) },
	{ "psn_settings_policies.xml", xml_psn_settings_policies, sizeof(xml_psn_settings_policies) },
	{ "psn_settings_privacy_setting.xml", xml_psn_settings_privacy_setting, sizeof(xml_psn_settings_privacy_setting) },
	{ "psn_settings_subaccount_management.xml", xml_psn_settings_subaccount_management, sizeof(xml_psn_settings_subaccount_management) },
	{ "reset.xml", xml_reset, sizeof(xml_reset) },
	{ "security_settings.xml", xml_security_settings, sizeof(xml_security_settings) },
	{ "sound_settings.xml", xml_sound_settings, sizeof(xml_sound_settings) },
	{ "system_settings.xml", xml_system_settings, sizeof(xml_system_settings) },
	{ "system_update.xml", xml_system_update, sizeof(xml_system_update) },
	{ "system_update_com.xml", xml_system_update_com, sizeof(xml_system_update_com) },
	{ "telephony_cs.xml", xml_telephony_cs, sizeof(xml_telephony_cs) },
	{ "telephony_misc_gui.xml", xml_telephony_misc_gui, sizeof(xml_telephony_misc_gui) },
	{ "telephony_settings.xml", xml_telephony_settings, sizeof(xml_telephony_settings) },
	{ "wifi_save_manually.xml", xml_wifi_save_manually, sizeof(xml_wifi_save_manually) },
	{ "wifi_saved_ap_edit.xml", xml_wifi_saved_ap_edit, sizeof(xml_wifi_saved_ap_edit) },
	{ "wifi_saved_ap_menu.xml", xml_wifi_saved_ap_menu, sizeof(xml_wifi_saved_ap_menu) },
	{ "wifi_saved_conn_state.xml", xml_wifi_saved_conn_state, sizeof(xml_wifi_saved_conn_state) },
	{ "wifi_saved_conn_test.xml", xml_wifi_saved_conn_test, sizeof(xml_wifi_saved_conn_test) },
	{ "wifi_settings.xml", xml_wifi_settings, sizeof(xml_wifi_settings) },
	{ "wifi_start_save.xml", xml_wifi_start_save, sizeof(xml_wifi_start_save) },
	{ "wifi_settings_dolce.xml", xml_wifi_settings_dolce, sizeof(xml_wifi_settings_dolce) },
	{ "wifi_saved_ap_menu_dolce.xml", xml_wifi_saved_ap_menu_dolce, sizeof(xml_wifi_saved_ap_menu_dolce) },
	{ "wifi_easy_settings.xml", xml_wifi_easy_settings, sizeof(xml_wifi_easy_settings) },
	{ "peripherals_settings.xml", xml_peripherals_settings, sizeof(xml_peripherals_settings) },
	{ "theme_settings.xml", xml_theme_settings, sizeof(xml_theme_settings) },
	{ "accessibility.xml", xml_accessibility, sizeof(xml_accessibility) },
};

namespace {

static void *s_netMem = NULL;
static bool s_netModulesLoaded = false;
static bool s_netInited = false;
static bool s_netCtlInited = false;
static bool s_sslInited = false;
static bool s_httpInited = false;
static bool s_npInited = false;

static job::JobQueue *s_recoverPsmJobQueue = NULL;
static bool s_recoverPsmNeedWallpaper = true;

static bool s_signinAbortForUpdater = false;
static bool s_signinAbortForWifi = false;
static bool s_signinWallpaperOpened = false;
static int s_signinWaitDialogId = -1;
static bool s_waitingUpdaterUnload = false;

static SceInt32 s_launchMode = -1;
static SceUID s_sharedInfoEvf = -1;
static UIManager *s_uiManager = NULL;

void emptyPluginFn(Plugin *plugin)
{
	(void)plugin;
}

void emptySetParamFn(Plugin::InitParam2 *param)
{
	(void)param;
}

class SettingsNetworkInitJobItem : public job::JobItem {
public:
	SettingsNetworkInitJobItem() : job::JobItem("SceSettingsNetworkInit", NULL)
	{
	}

	virtual ~SettingsNetworkInitJobItem()
	{
	}

	virtual int Run()
	{
		int ret;
		if (!s_netModulesLoaded) {
			ret = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
			if (ret != 0)
				return ret;
			ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_COMMERCE2);
			if (ret != 0)
				return ret;
			ret = sceSysmoduleLoadModule(SCE_SYSMODULE_NP_UTILITY);
			if (ret != 0)
				return ret;
			s_netModulesLoaded = true;
		}
		if (!s_netInited) {
			SceNetInitParam param;
			param.size = 0x8000;
			if (s_netMem == NULL)
				s_netMem = sce_paf_malloc(0x8000);
			param.memory = s_netMem;
			param.flags = 0;
			ret = sceNetInit(&param);
			if (ret != 0)
				return ret;
			s_netInited = true;
		}
		if (!s_netCtlInited) {
			ret = sceNetCtlInit();
			if (ret != 0)
				return ret;
			s_netCtlInited = true;
		}
		if (!s_sslInited) {
			ret = sceSslInit(0x4B000);
			if (ret < 0)
				return ret;
			s_sslInited = true;
		}
		if (!s_httpInited) {
			ret = sceHttpInit(0x14000);
			if (ret < 0)
				return ret;
			s_httpInited = true;
		}
		if (!s_npInited) {
			ret = sceNpInit(NULL, NULL);
			if (ret < 0)
				return ret;
			s_npInited = true;
		}
		return 0;
	}

	virtual void Finish(int result)
	{
		(void)result;
	}
};

class CloseSettingsErrorHandler : public CommonGuiDialogHandler {
public:
	CloseSettingsErrorHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		Plugin *plugin = Plugin::Find("system_settings_main");
		if (plugin != NULL) {
			SystemSettingsMainInterface *iface =
				(SystemSettingsMainInterface *)plugin->GetInterface(1);
			iface->onCloseAll();
		}
	}
};

struct NpAuthTicketWaitContext {
	SceInt32 reserved;
	SceUInt8 *ticketBuf;
	SceSize ticketSize;
	thread::Mutex *mutex;
	thread::Cond *cond;
	SceInt32 result;
};

int onNpAuthTicketCallback(SceInt32 reqId, SceInt32 result, void *userArg)
{
	NpAuthTicketWaitContext *ctx = (NpAuthTicketWaitContext *)userArg;
	ctx->result = result;
	if (result < 0) {
		ctx->cond->NotifyAll();
		return result;
	}

	SceUInt8 *buf = new SceUInt8[result];
	if (buf == NULL) {
		ctx->result = (SceInt32)0x80AF0022;
		ctx->cond->NotifyAll();
		return 0;
	}

	int ret = sceNpAuthGetTicket(reqId, buf, result);
	if (ret < 0) {
		delete[] buf;
	} else {
		ctx->ticketBuf = buf;
		ctx->ticketSize = (SceSize)result;
	}
	ctx->result = ret;
	ctx->cond->NotifyAll();
	return 0;
}

void onNpAuthCheckCallback(void *userData)
{
	(void)userData;
	sceNpCheckCallback();
}

class RecoverPsmLicenseJob : public job::JobItem {
public:
	RecoverPsmLicenseJob() : job::JobItem("SceSettingsRecoverPsmLicense", NULL)
	{
	}

	virtual ~RecoverPsmLicenseJob()
	{
	}

	int collectContentIds()
	{
		AppInfoSClientG client;
		int ret = client.Initialize();
		if (ret != 0)
			return ret;

		LsdbQueryCondition cond;
		cond.key = 0x21CA76B1u;
		cond.values.push_back(LsdbValue(string("mb")));
		cond.values.push_back(LsdbValue(string("mba")));
		cond.op = LSDB_QUERY_OP_EQUAL;
		cond.mask = 0;
		cond.next = NULL;

		vector<string> titleIds;
		ret = client.FindTitles(&cond, &titleIds, 0);
		if (ret != 0)
			return ret;

		for (vector<string>::iterator it = titleIds.begin(); it != titleIds.end(); ++it) {
			LsdbValue val;
			ret = client.GetAppInfoValue(&(*it), LSDB_KEY_CONTENT_ID, &val);
			if (ret != 0)
				return ret;
			if (val.type == LSDB_VALUE_TEXT && val.text != NULL)
				m_contentIds.push_back(*val.text);
			else
				m_contentIds.push_back(string(""));
		}

		client.Terminate();
		return 0;
	}

	virtual int Run()
	{
		int ret = collectContentIds();
		if (ret != 0)
			return ret;

		int err = 0;
		ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		if (ret >= 0) {
			void *kdcPool = sce_paf_malloc(0x8000);
			if (kdcPool != NULL)
				ret = scePsmDrmKdcInit(0x8000, kdcPool, "ux0:psm");
			else
				ret = SETTINGS_ERROR_NO_MEMORY;
		}
		err = ret;
		if (err != 0 || (err = sceNpAuthInit()) != 0) {
			SceDrmPsmKdc_7EE0F1BC();
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
			return err;
		}

		void *rifBuf = sce_paf_malloc(0x400);
		if (rifBuf == NULL) {
			SceDrmPsmKdc_7EE0F1BC();
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
			return SETTINGS_ERROR_NO_MEMORY;
		}

		for (vector<string>::iterator it = m_contentIds.begin();
		     it != m_contentIds.end(); ++it) {
			string contentId = *it;
			string serviceId = contentId.substr(0, 19);

			common::MainThreadCallList::Register(onNpAuthCheckCallback, NULL);

			NpAuthTicketWaitContext ctx;
			ctx.ticketBuf = NULL;
			ctx.ticketSize = 0;
			ctx.result = 0;
			ctx.mutex = new thread::Mutex("SceSettingsRecoverPsmLicense", 0);
			ctx.cond = new thread::Cond(*ctx.mutex, "SceSettingsRecoverPsmLicense", 0);

			ctx.mutex->Lock();
			SceNpAuthRequestParameter reqParam;
			sce_paf_memset(&reqParam, 0, sizeof(reqParam));
			reqParam.size = sizeof(reqParam);
			reqParam.version.major = 3;
			reqParam.version.minor = 0;
			reqParam.serviceId = serviceId.c_str();
			reqParam.ticketCb = onNpAuthTicketCallback;
			reqParam.cbArg = &ctx;

			SceInt32 reqId = sceNpAuthCreateStartRequest(&reqParam);
			if (reqId < 0) {
				ctx.mutex->Unlock();
				err = reqId;
			} else {
				ctx.cond->Wait(0);
				if (ctx.result != 0) {
					ctx.mutex->Unlock();
					err = ctx.result;
				} else {
					err = sceNpAuthDestroyRequest(reqId);
					if (err >= 0)
						err = ctx.result;
					ctx.mutex->Unlock();
				}
			}

			if (err != 0) {
				delete[] ctx.ticketBuf;
				delete ctx.mutex;
				delete ctx.cond;
				break;
			}

			common::MainThreadCallList::Unregister(onNpAuthCheckCallback, NULL);

			err = SceDrmPsmKdc_D342757C(ctx.ticketBuf, ctx.ticketSize,
						    contentId.c_str(), rifBuf, 0x400);
			if (err != 0) {
				delete[] ctx.ticketBuf;
				delete ctx.mutex;
				delete ctx.cond;
				break;
			}

			SceUInt64 accountId = 0;
			err = SceNpManager_DDF30B0E(NULL, NULL, &accountId);
			if (err != 0) {
				delete[] ctx.ticketBuf;
				delete ctx.mutex;
				delete ctx.cond;
				break;
			}

			char rifName[64];
			err = SceDrmPsmKdc_C2889519(rifName, accountId);
			if (err != 0) {
				delete[] ctx.ticketBuf;
				delete ctx.mutex;
				delete ctx.cond;
				break;
			}

			ScePfsRndDriveId mountPoint;
			sce_paf_memset(&mountPoint, 0, sizeof(mountPoint));
			string titleId = contentId.substr(7, 9);
			err = sceAppMgrAppDataMountById(106, titleId.c_str(), &mountPoint);
			if (err != 0) {
				delete[] ctx.ticketBuf;
				delete ctx.mutex;
				delete ctx.cond;
				break;
			}

			string licenseDir = string(mountPoint.drive_id) + "/License/";
			string licensePath = licenseDir + rifName;
			Dir::CreateRecursive(licenseDir.c_str(), 0x186);

			common::SharedPtr<File> file =
				LocalFile::Open(licensePath.c_str(), 0x602, 0x186, &err);
			if (file.get() != NULL) {
				int written = file->Write(rifBuf, 0x400);
				if (written < 0)
					err = written;
				file->Close();
			}
			sceAppMgrUmount(mountPoint.drive_id);

			delete[] ctx.ticketBuf;
			delete ctx.mutex;
			delete ctx.cond;
		}

		sce_paf_free(rifBuf);
		sceNpAuthTerm();
		SceDrmPsmKdc_7EE0F1BC();
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		return err;
	}

	virtual void Finish(int result)
	{
		if (result != 0) {
			CommonGuiMessageDialogParam param(result);
			param.resourcePlugin = Plugin::Find("system_settings_main");
			param.handler = new CloseSettingsErrorHandler();
			SceCommonGuiDialog_20B141F1(&param);
		} else {
			Plugin *plugin = Plugin::Find("system_settings_main");
			if (plugin != NULL) {
				SystemSettingsMainInterface *iface =
					(SystemSettingsMainInterface *)plugin->GetInterface(1);
				iface->onCloseAll();
			}
		}
	}

	vector<string> m_contentIds;
};

static inline void openOverlayWallpaper(Plugin *mainPlugin)
{
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 140;
	openParam.option = Plugin::PageOption_Create;
	ui::Scene *scene = mainPlugin->PageOpen(IDParam("overlay_wallpaper"), openParam);

	Plugin::TemplateOpenParam tplParam;
	mainPlugin->TemplateOpen(scene, IDParam("", RCO_ID_TEMPLATE_MAIN_PAGE_BG), tplParam);

	ui::Widget *bg = scene->FindChild(IDParam("", RCO_ID_MAIN_PAGE_BACKGROUND), 0);
	bg->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);

	intrusive_ptr<graph::Surface> tex =
		mainPlugin->GetTexture(IDParam("", RCO_ID_TEX_SETTINGS_BG));
	bg->SetTexture(tex);

	Timer *timer = new Timer(200.0f, 0, 0, -1, NULL);
	bg->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
}

void onRecoverPsmNetCheckUpdate(void *userData)
{
	(void)userData;
	if (sceNetCheckDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_FINISHED) {
		SceNetCheckDialogResult res;
		int ret = sceNetCheckDialogGetResult(&res);
		if (ret != 0) {
			CommonGuiMessageDialogParam param(ret);
			param.resourcePlugin = Plugin::Find("system_settings_main");
			param.handler = new CloseSettingsErrorHandler();
			SceCommonGuiDialog_20B141F1(&param);
		}
		sceNetCheckDialogTerm();

		common::SharedPtr<job::JobItem> item(new RecoverPsmLicenseJob());
		s_recoverPsmJobQueue = new job::JobQueue("SceSettingsRecoverPsmJob", NULL);
		s_recoverPsmJobQueue->Enqueue(item);
	}

	if (s_recoverPsmNeedWallpaper) {
		Plugin *netCheck = Plugin::Find("NetCheckDialog");
		if (netCheck != NULL && netCheck->PageRoot(IDParam("page_background")) != NULL) {
			Plugin *mainPlugin = Plugin::Find("system_settings_main");
			openOverlayWallpaper(mainPlugin);
			s_recoverPsmNeedWallpaper = false;
		}
	}
}

int startRecoverPsmLicense(void)
{
	Plugin *mainPlugin = Plugin::Find("system_settings_main");

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.resourcePlugin = mainPlugin;
	dlgParam.text = mainPlugin->GetString(IDParam("", RCO_ID_MSG_WAIT));
	dlgParam.layout = SceCommonGuiDialog_2A68B4A4;
	dlgParam.priority = 149;
	SceCommonGuiDialog_CCFCD9A6(&dlgParam);

	SceNetCheckDialogParam ncParam;
	sceNetCheckDialogParamInit(&ncParam);
	SettingsNetCheckInitArg initArg;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	initArg.enabled[0] = 1;
	initArg.enabled[1] = 1;
	ncParam.mode = SCE_NETCHECK_DIALOG_MODE_PSN;
	SceCommonDialogColor bgColor = { 0, 0, 0, 0 };
	ncParam.commonParam.bgColor = &bgColor;

	int ret = SceCommonDialog_243D6A36(&ncParam, &initArg);
	if (ret != 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = mainPlugin;
		errParam.handler = new CloseSettingsErrorHandler();
		SceCommonGuiDialog_20B141F1(&errParam);
	}

	common::MainThreadCallList::Register(onRecoverPsmNetCheckUpdate, NULL);
	return 0;
}

void onSystemUpdatePluginWaitClose(void *userData)
{
	(void)userData;
	if (Plugin::Find("system_update_plugin") == NULL) {
		if (s_waitingUpdaterUnload) {
			Plugin *plugin = Plugin::Find("system_settings_main");
			if (plugin != NULL) {
				SystemSettingsMainInterface *iface =
					(SystemSettingsMainInterface *)plugin->GetInterface(1);
				iface->onCloseAll();
			}
		}
	} else if (!s_waitingUpdaterUnload) {
		s_waitingUpdaterUnload = true;
	}
}

void onSigninNetCheckUpdate(void *userData)
{
	(void)userData;
	if (sceNetCheckDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_FINISHED) {
		SceNetCheckDialogResult res;
		int ret = sceNetCheckDialogGetResult(&res);
		if (ret != 0) {
			CommonGuiMessageDialogParam param(ret);
			param.resourcePlugin = Plugin::Find("system_settings_main");
			param.handler = new CloseSettingsErrorHandler();
			SceCommonGuiDialog_20B141F1(&param);
		}
		sceNetCheckDialogTerm();

		if (s_signinAbortForUpdater) {
			common::MainThreadCallList::Register(onSystemUpdatePluginWaitClose, NULL);
		} else if (s_signinAbortForWifi) {
			common::MainThreadCallList::Unregister(onSigninNetCheckUpdate, NULL);
			Plugin *mainPlugin = Plugin::Find("system_settings_main");
			Plugin::PageCloseParam closeParam;
			mainPlugin->PageClose(IDParam("overlay_wallpaper"), closeParam);
			SceCommonGuiDialog_BC311DC0(s_signinWaitDialogId);
			s_signinWallpaperOpened = false;
			s_signinAbortForWifi = false;
			return;
		} else {
			Plugin *plugin = Plugin::Find("system_settings_main");
			if (plugin != NULL) {
				SystemSettingsMainInterface *iface =
					(SystemSettingsMainInterface *)plugin->GetInterface(1);
				iface->onCloseAll();
			}
		}
	}

	if (!s_signinWallpaperOpened) {
		Plugin *netCheck = Plugin::Find("NetCheckDialog");
		if (netCheck != NULL && netCheck->PageRoot(IDParam("page_background")) != NULL) {
			Plugin *mainPlugin = Plugin::Find("system_settings_main");
			openOverlayWallpaper(mainPlugin);
			s_signinWallpaperOpened = true;
		}
	}
}

int startSigninNetCheck(void)
{
	Plugin *mainPlugin = Plugin::Find("system_settings_main");

	CommonGuiLayoutDialogParam dlgParam;
	dlgParam.resourcePlugin = mainPlugin;
	dlgParam.text = mainPlugin->GetString(IDParam("", RCO_ID_MSG_WAIT));
	dlgParam.layout = SceCommonGuiDialog_2A68B4A4;
	dlgParam.priority = 149;
	s_signinWaitDialogId = SceCommonGuiDialog_CCFCD9A6(&dlgParam);

	SceNetCheckDialogParam ncParam;
	sceNetCheckDialogParamInit(&ncParam);
	SettingsNetCheckInitArg initArg;
	sceClibMemset(&initArg, 0, sizeof(initArg));
	initArg.enabled[0] = 1;
	initArg.enabled[1] = 1;
	ncParam.mode = SCE_NETCHECK_DIALOG_MODE_PSN;
	SceCommonDialogColor bgColor = { 0, 0, 0, 0 };
	ncParam.commonParam.bgColor = &bgColor;

	int ret = SceCommonDialog_243D6A36(&ncParam, &initArg);
	if (ret != 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = mainPlugin;
		errParam.handler = new CloseSettingsErrorHandler();
		SceCommonGuiDialog_20B141F1(&errParam);
	}

	common::MainThreadCallList::Register(onSigninNetCheckUpdate, NULL);
	return 0;
}

int abortSigninNetCheckForUpdater(void)
{
	s_signinAbortForUpdater = true;
	return sceNetCheckDialogAbort();
}

int abortSigninNetCheckForWifi(void)
{
	s_signinAbortForWifi = true;
	if (sceNetCheckDialogAbort() < 0)
		sce_paf_printf_dummy();
	return 0;
}

void onBgPopResumeSignin(UIManager *uiMgr)
{
	if (UIManager::getBgPageCount() == 1) {
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		if (bg != NULL && bg->m_title == "signin") {
			startSigninNetCheck();
			uiMgr->setOnBgPop(NULL);
		}
	}
}

SceInt32 loadSettingsPlugin(const char *pluginName, const char *callerName,
			    void (*callback)(Plugin *), const char *arg)
{
	Plugin::InitParam param;
	param.name = pluginName;
	param.caller_name = callerName;
	param.draw_priority = UIManager::getBgPage(UIManager::getBgPageCount() - 1)->m_priority;

	Plugin::Argument pluginArg;
	pluginArg.type = Plugin::ArgumentType_String;
	pluginArg.str = arg;
	param.arguments["arg"] = pluginArg;

	IDParam pluginId(pluginName);
	(void)pluginId;

	if (param.name == "system_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = systemSettingsPluginInit;
#if FW_TYPE_CEX
		param.start_func = systemSettingsPluginStart;
		param.stop_func = systemSettingsPluginStop;
#else
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
#endif
		param.exit_func = emptyPluginFn;
		param.resource_file = "vs0:app/NPXS10015/system_settings_plugin.rco";
	} else if (param.name == "system_update_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* systemUpdatePluginInit */
		param.start_func = emptyPluginFn; /* systemUpdatePluginStart */
		param.stop_func = emptyPluginFn; /* systemUpdatePluginStop */
		param.exit_func = emptyPluginFn; /* systemUpdatePluginExit */
		param.resource_file = "vs0:app/NPXS10015/system_update_plugin.rco";
	} else if (param.name == "network_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = networkSettingsPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = networkSettingsPluginExit;
		param.exit_func = emptyPluginFn;
		param.resource_file = "vs0:app/NPXS10015/network_settings_plugin.rco";
	} else if (param.name == "wifi_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* wifiSettingsPluginInit */
		param.start_func = emptyPluginFn; /* wifiSettingsPluginStart */
		param.stop_func = emptyPluginFn;
		param.exit_func = emptyPluginFn; /* wifiSettingsPluginExit */
		param.resource_file = "vs0:app/NPXS10015/wifi_settings_plugin.rco";
	} else if (param.name == "bluetooth_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = bluetoothSettingsPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = bluetoothSettingsPluginExit;
		param.resource_file = "vs0:app/NPXS10015/bluetooth_settings_plugin.rco";
	} else if (param.name == "telephony_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* telephonySettingsPluginInit */
		param.start_func = emptyPluginFn; /* telephonySettingsPluginStart */
		param.stop_func = emptyPluginFn; /* telephonySettingsPluginStop */
		param.exit_func = emptyPluginFn; /* telephonySettingsPluginExit */
		param.resource_file = "vs0:app/NPXS10015/telephony_settings_plugin.rco";
	} else if (param.name == "psn_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* psnSettingsPluginInit */
		param.start_func = emptyPluginFn; /* psnSettingsPluginStart */
		param.stop_func = emptyPluginFn; /* psnSettingsPluginStop */
		param.exit_func = emptyPluginFn; /* psnSettingsPluginExit */
		param.resource_file = "vs0:app/NPXS10015/psn_settings_plugin.rco";
	} else if (param.name == "notification_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = notificationSettingsPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = notificationSettingsPluginExit;
		param.resource_file = "vs0:app/NPXS10015/notification_settings_plugin.rco";
	} else if (param.name == "sound_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = soundSettingsPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = soundSettingsPluginExit;
		param.resource_file = "vs0:app/NPXS10015/sound_settings_plugin.rco";
	} else if (param.name == "location_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = locationSettingsPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = locationSettingsPluginExit;
		param.resource_file = "vs0:app/NPXS10015/location_settings_plugin.rco";
	} else if (param.name == "security_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = securitySettingsPluginInit;
		param.start_func = securitySettingsPluginStart;
		param.stop_func = securitySettingsPluginStop;
		param.exit_func = securitySettingsPluginExit;
		param.resource_file = "vs0:app/NPXS10015/security_settings_plugin.rco";
	} else if (param.name == "datetime_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = datetimeSettingsPluginInit;
		param.start_func = datetimeSettingsPluginStart;
		param.stop_func = datetimeSettingsPluginStop;
		param.exit_func = datetimeSettingsPluginExit;
		param.resource_file = "vs0:app/NPXS10015/datetime_settings_plugin.rco";
	} else if (param.name == "language_settings_plugin") {
		param.resource_file = "vs0:app/NPXS10015/language_settings_plugin.rco";
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* languageSettingsPluginInit */
		param.start_func = emptyPluginFn; /* languageSettingsPluginStart */
		param.stop_func = emptyPluginFn; /* languageSettingsPluginStop */
		param.exit_func = emptyPluginFn;
	} else if (param.name == "console_info_plugin") {
		param.resource_file = "vs0:app/NPXS10015/console_info_plugin.rco";
		param.set_param_func = emptySetParamFn;
		param.init_func = consoleInfoPluginInit;
		param.start_func = consoleInfoPluginStart;
		param.stop_func = consoleInfoPluginStop;
		param.exit_func = consoleInfoPluginExit;
	} else if (param.name == "reset_plugin") {
		param.resource_file = "vs0:app/NPXS10015/reset_plugin.rco";
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* resetPluginInit */
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = emptyPluginFn; /* resetPluginExit */
	} else if (param.name == "powersave_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = powersaveSettingsPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = emptyPluginFn;
		param.resource_file = "vs0:app/NPXS10015/powersave_settings_plugin.rco";
	} else if (param.name == "idu_settings_plugin") {
		param.resource_file = "vs0:app/NPXS10015/idu_settings_plugin.rco";
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* iduSettingsPluginInit */
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = emptyPluginFn; /* iduSettingsPluginExit */
	} else if (param.name == "peripherals_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = peripheralsSettingsPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = peripheralsSettingsPluginExit;
		param.resource_file = "vs0:app/NPXS10015/peripherals_settings_plugin.rco";
	} else if (param.name == "theme_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* themeSettingsPluginInit */
		param.start_func = emptyPluginFn; /* themeSettingsPluginStart */
		param.stop_func = emptyPluginFn; /* themeSettingsPluginStop */
		param.exit_func = emptyPluginFn; /* themeSettingsPluginExit */
		param.resource_file = "vs0:app/NPXS10015/theme_settings_plugin.rco";
	} else if (param.name == "accessibility_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = accessibilityPluginInit;
		param.start_func = emptyPluginFn;
		param.stop_func = emptyPluginFn;
		param.exit_func = accessibilityPluginExit;
		param.resource_file = "vs0:app/NPXS10015/accessibility_plugin.rco";
	} else if (param.name == "debug_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* debugSettingsPluginInit */
		param.start_func = emptyPluginFn; /* debugSettingsPluginStart */
		param.stop_func = emptyPluginFn; /* debugSettingsPluginStop */
		param.exit_func = emptyPluginFn; /* debugSettingsPluginExit */
		param.resource_file = "vs0:app/NPXS10015/debug_settings_plugin.rco";
#if FW_TYPE_TOOL
	} else if (param.name == "empr_settings_plugin") {
		param.set_param_func = emptySetParamFn;
		param.init_func = emptyPluginFn; /* emprSettingsPluginInit */
		param.start_func = emptyPluginFn; /* emprSettingsPluginStart */
		param.stop_func = emptyPluginFn; /* emprSettingsPluginStop */
		param.exit_func = emptyPluginFn; /* emprSettingsPluginExit */
		param.resource_file = "vs0:app/NPXS10015/empr_settings_plugin.rco";
#endif
	} else {
		return SETTINGS_ERROR_UNKNOWN_PLUGIN;
	}

	Plugin::LoadAsync(param, callback, Plugin::LoadUnloadOption_None);
	return 0;
}

UIManagerCallbacks *getPluginCallbacks(const char *pluginName)
{
	if (sce_paf_strcmp(pluginName, "system_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "system_update_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "wifi_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "network_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "bluetooth_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "telephony_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "psn_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "notification_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "sound_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "location_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "security_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "datetime_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "language_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "console_info_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "reset_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "powersave_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "idu_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "peripherals_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "theme_settings_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "accessibility_plugin") != 0 &&
	    sce_paf_strcmp(pluginName, "debug_settings_plugin") != 0
#if FW_TYPE_TOOL
	    && sce_paf_strcmp(pluginName, "empr_settings_plugin") != 0
#endif
	) {
		return NULL;
	}

	Plugin *plugin = Plugin::Find(pluginName);
	if (plugin == NULL)
		return NULL;
	return (UIManagerCallbacks *)plugin->GetInterface(1);
}

common::SharedPtr<File> openSettingsXmlFile(const char *name)
{
	SceUInt32 count = (SceUInt32)(sizeof(s_xmlTable) / sizeof(s_xmlTable[0]));
	for (SceUInt32 i = 0; i < count; i++) {
		if (sce_paf_strcmp(name, s_xmlTable[i].name) == 0) {
			int err;
			common::SharedPtr<MemFile> mf =
				MemFile::Open(s_xmlTable[i].data, s_xmlTable[i].size, &err);
			return common::SharedPtr<File>(mf);
		}
	}
	return common::SharedPtr<File>();
}

SceInt32 getSettingsLaunchMode(void)
{
	return s_launchMode;
}

void onSettingsCloseAll(void)
{
	if (s_launchMode == 2) {
		SceUID evf = sceKernelOpenEventFlag("SceSettingsSharedInfo");
		if (evf >= 0)
			sceKernelSetEventFlag(evf, SETTINGS_SHARED_INFO_FLAG);
	}
	sceAppMgrDestroyAppByName(NULL);
}

SceInt32 openSettingsPage(const char *xmlName, const char *pageId)
{
	return UIManager::open(xmlName, pageId, 0);
}

SceInt32 backToSettingsPage(const char *pageId, bool animate)
{
	return UIManager::backToPage(pageId, animate);
}

void onPluginLoadedCallback(Plugin *plugin)
{
	if (plugin != NULL && sce_paf_strcmp(plugin->GetName(), "psn_settings_plugin") == 0) {
		void **iface = (void **)plugin->GetInterface(1);
		if (iface != NULL) {
			typedef void (*PsnNotifyFn)(int, int);
			PsnNotifyFn fn = (PsnNotifyFn)iface[13];
			fn(1, 0);
		}
	}
}

static inline SettingsBgPage *makeBgPage(bool isSystem, const string &title, const string &pluginName)
{
	SettingsBgPage *page = new SettingsBgPage;
	if (page != NULL) {
		page->m_isSystem = isSystem;
		page->m_title = title;
		page->m_pluginName = pluginName;
		page->m_param = string();
		page->m_bgPageId = string();
		page->m_priority = 255;
		page->m_loadedPlugin = NULL;
	}
	return page;
}

void onReopenUpdaterUpdate(void *userData)
{
	(void)userData;
	if (Plugin::Find("system_update_plugin") == NULL) {
		common::MainThreadCallList::Unregister(onReopenUpdaterUpdate, NULL);
		s_uiManager->pushBgPage(makeBgPage(true, string("updater"), string()));
		if (UIManager::open("system_update.xml", NULL, (SceInt32)"updater") == 0)
			settingsNetworkInit();
	}
}

int handleAppParam(void)
{
	string param("");
	char *buf = new char[1024];
	if (buf != NULL) {
		sce_paf_memset(buf, 0, 1024);
		int ret = sceAppMgrGetAppParam(buf);
		if (ret >= 0) {
			if (sce_paf_strncmp(buf, "settings_dlg:", 13) == 0)
				param = buf + 13;
			else
				param = buf;
			delete[] buf;
		} else {
			delete[] buf;
			if (ret == SETTINGS_ERROR_APPMGR_NO_PARAM)
				return ret;
		}
	}

	if (!param.empty()) {
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		if (bg != NULL && bg->m_title == param)
			return 0;
	}

	const char *xmlName = "system_settings.xml";
	const char *pageId = NULL;
	const char *openArg = NULL;

	if (param == "") {
		/* default system_settings.xml */
	} else if (param == "updater" || param == "updater::via_downloader" ||
		   param == "updater::com") {
		if (param == "updater" || param == "updater::via_downloader")
			xmlName = "system_update.xml";
		else
			xmlName = "system_update_com.xml";
		openArg = param.c_str();

		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		if (bg != NULL) {
			if (bg->m_title == "signin")
				abortSigninNetCheckForUpdater();
			if (bg->m_title == "updater::com" && param == "updater") {
				s_uiManager->openBackground(NULL, "dummy", 151);
				UIManager::backToPage("__close_all__", false);
				s_uiManager->popBgPage();
				common::MainThreadCallList::Register(onReopenUpdaterUpdate, NULL);
				return 0;
			}
		}
	} else if (param == "updater::via_game" || param == "updater::via_mc") {
		s_uiManager->pushBgPage(
			makeBgPage(false, param, string("system_update_plugin")));
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		Plugin *mainPlugin = Plugin::Find("system_settings_main");
		const wchar_t *title =
			mainPlugin->GetString(IDParam("", RCO_ID_MSG_SYSTEM_UPDATE));
		s_uiManager->openBackground(title, bg->m_bgPageId.c_str(), bg->m_priority);
		settingsNetworkInit();
		return loadSettingsPlugin("system_update_plugin", "system_settings_main",
					  onPluginLoadedCallback, param.c_str());
	} else if (param == "telephony") {
		xmlName = "telephony_settings.xml";
		pageId = "telephony_operator_message";
	} else if (param == "location") {
		xmlName = "location_settings.xml";
		pageId = "location_settings";
	} else if (param == "wifi::wps") {
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		if (bg != NULL && bg->m_title == "signin") {
			abortSigninNetCheckForWifi();
			s_uiManager->setOnBgPop(onBgPopResumeSignin);
		} else {
			settingsNetworkInit();
		}
		xmlName = "wifi_settings.xml";
		pageId = "page_wifi_wps";
	} else if (param == "wifi::aoss") {
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		if (bg != NULL && bg->m_title == "signin") {
			abortSigninNetCheckForWifi();
			s_uiManager->setOnBgPop(onBgPopResumeSignin);
		} else {
			settingsNetworkInit();
		}
		xmlName = "wifi_settings.xml";
		pageId = "page_wifi_aoss";
	} else if (param == "wifi::rakuraku") {
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		if (bg != NULL && bg->m_title == "signin") {
			abortSigninNetCheckForWifi();
			s_uiManager->setOnBgPop(onBgPopResumeSignin);
		} else {
			settingsNetworkInit();
		}
		xmlName = "wifi_settings.xml";
		pageId = "page_wifi_rakuraku";
	} else if (param == "wifi::manual") {
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		if (bg != NULL && bg->m_title == "signin") {
			abortSigninNetCheckForWifi();
			s_uiManager->setOnBgPop(onBgPopResumeSignin);
		} else {
			settingsNetworkInit();
		}
		xmlName = "wifi_start_save.xml";
		pageId = "page_wifi_start_save";
	} else if (param == "wifi::easy") {
		settingsNetworkInit();
		xmlName = "wifi_settings_dolce.xml";
		pageId = "page_wifi_main_dolce";
	} else if (param == "reset::format_mc_for_promote") {
		xmlName = "reset.xml";
		pageId = "format_mc_for_promote";
	} else if (param == "signin") {
		s_uiManager->pushBgPage(makeBgPage(false, param, string()));
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		s_uiManager->openBackground(NULL, bg->m_bgPageId.c_str(), bg->m_priority);
		settingsNetworkInit();
		return startSigninNetCheck();
	} else if (param == "psn::account_information") {
		settingsNetworkInit();
		xmlName = "psn_settings_account_management.xml";
		pageId = "account_management";
	} else if (param == "psn::profile") {
		settingsNetworkInit();
		xmlName = "psn_settings.xml";
		pageId = "profile";
	} else if (param == "psn::account_panel_selection") {
		settingsNetworkInit();
		xmlName = "psn_settings.xml";
		pageId = "select_panel";
	} else if (param == "psn::activation::psm") {
		s_uiManager->pushBgPage(makeBgPage(false, param, string("psn_settings_plugin")));
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		s_uiManager->openBackground(NULL, bg->m_bgPageId.c_str(), bg->m_priority);
		settingsNetworkInit();
		return loadSettingsPlugin("psn_settings_plugin", "system_settings_main",
					  onPluginLoadedCallback, param.c_str());
	} else if (param == "psn::twitter") {
		settingsNetworkInit();
		xmlName = "psn_settings.xml";
		pageId = "twitter";
	} else if (param == "console_info::psm") {
		settingsNetworkInit();
		xmlName = "console_info.xml";
		pageId = "id_psmobile";
	} else if (param == "recover_psm_license") {
		s_uiManager->pushBgPage(makeBgPage(false, param, string()));
		SettingsBgPage *bg = UIManager::getBgPage(UIManager::getBgPageCount() - 1);
		s_uiManager->openBackground(NULL, bg->m_bgPageId.c_str(), bg->m_priority);
		settingsNetworkInit();
		return startRecoverPsmLicense();
	} else if (param == "custom_themes") {
		settingsNetworkInit();
		xmlName = "theme_settings.xml";
		pageId = "setting_list_custom_themes";
	} else if (param == "debug::crash_test") {
		*(volatile int *)0 = 0;
	} else if (param == "sandbox::generic_page1") {
		xmlName = "sandbox_settings.xml";
		pageId = "id_generic_page1";
	}

	s_uiManager->pushBgPage(makeBgPage(true, param, string()));
	int ret = UIManager::open(xmlName, pageId, (SceInt32)openArg);
	if (ret == 0)
		settingsNetworkInit();
	return ret;
}

void onMainThreadEventPump(void *userData)
{
	(void)userData;
	SceInt32 num = 0;
	if (sceAppMgrReceiveEventNum(&num) != 0 || num <= 0)
		return;

	for (SceInt32 i = 0; i < num; i++) {
		SceAppMgrAppEvent event;
		sce_paf_memset(&event, 0, sizeof(event));
		if (sceAppMgrReceiveEvent(&event) != 0)
			break;

		if (event.eventId == 0x10000003) {
			if (s_sharedInfoEvf != -1) {
				int pollRet = sceKernelPollEventFlag(
					s_sharedInfoEvf, SETTINGS_SHARED_INFO_FLAG, 0, NULL);
				sceKernelClearEventFlag(s_sharedInfoEvf, 0);
				if (pollRet == 0)
					break;
			}
		} else if (event.eventId == 0x20000004) {
			while (handleAppParam() == 0)
				;
		}

		if (s_uiManager != NULL && !Framework::Instance()->IsShutdownRequested())
			UIManager::notifyCustomCallback((SceInt32)&event);

		Plugin *updater = Plugin::Find("system_update_plugin");
		if (updater != NULL) {
			void **iface = (void **)updater->GetInterface(1);
			if (iface != NULL) {
				typedef void (*UpdaterEventFn)(SceAppMgrAppEvent *);
				UpdaterEventFn fn = (UpdaterEventFn)iface[12];
				fn(&event);
			}
		}
	}
}

static SystemSettingsMainInterface s_mainInterface = {
	(SceInt32 (*)(const char *, const char *, void (*)(paf::Plugin *)))loadSettingsPlugin,
	openSettingsXmlFile,
	getPluginCallbacks,
	getSettingsLaunchMode,
	onSettingsCloseAll,
	openSettingsPage,
	backToSettingsPage,
};

} /* namespace */

int settingsNetworkInit(void)
{
	if (job::JobQueue::default_queue != NULL) {
		common::SharedPtr<job::JobItem> item(new SettingsNetworkInitJobItem());
		job::JobQueue::default_queue->Enqueue(item);
	}
	return 0;
}

int settingsNetworkTerm(void)
{
	if (s_npInited) {
		sceNpTerm();
		s_npInited = false;
	}
	if (s_httpInited) {
		sceHttpTerm();
		s_httpInited = false;
	}
	if (s_sslInited) {
		sceSslTerm();
		s_sslInited = false;
	}
	if (s_netCtlInited) {
		sceNetCtlTerm();
		s_netCtlInited = false;
	}
	if (s_netInited) {
		sceNetTerm();
		s_netInited = false;
	}
	if (s_netMem != NULL)
		sce_paf_free(s_netMem);
	if (s_netModulesLoaded) {
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_UTILITY);
		sceSysmoduleUnloadModule(SCE_SYSMODULE_NP_COMMERCE2);
		sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
		s_netModulesLoaded = false;
	}
	return 0;
}

void systemSettingsMainInit(Plugin *plugin)
{
	if (Framework::Instance() != NULL) {
		ui::Environment *env = Framework::Instance()->GetEnvironmentInstance();
		math::v4 focusColor(0.0f, 140.0f / 255.0f, 1.0f, 1.0f);
		env->m_focus_cursor.m_color = focusColor;
		env->m_focus_cursor_rear.m_color = focusColor;
	}

	plugin->SetInterface(1, &s_mainInterface);

	SceAppMgrAppStatus status;
	SceAppMgrAppStatus parentStatus;
	sce_paf_memset(&status, 0, sizeof(status));
	sceAppMgrGetStatusByName(NULL, &status);
	if (status.launchSourceAppId > 0)
		sceAppMgrGetStatusByAppId(status.launchSourceAppId, &parentStatus);

	if (sce_paf_strcmp(status.appName, "NPXS10015") == 0) {
		s_launchMode = 0;
		s_sharedInfoEvf =
			sceKernelCreateEventFlag("SceSettingsSharedInfo", 0x80, 0, NULL);
	} else if (sce_paf_strcmp(status.appName, "NPXS10016") == 0) {
		s_launchMode =
			sce_paf_strcmp(parentStatus.appName, "NPXS10015") == 0 ? 2 : 1;
	} else if (sce_paf_strcmp(status.appName, "NPXS10104") == 0) {
		s_launchMode = 3;
	}

	settingsWaitModuleLoad();
}

void systemSettingsMainStart(Plugin *plugin)
{
	s_uiManager = new UIManager();
	if (s_uiManager != NULL && s_uiManager->initialize(plugin) == 0)
		common::MainThreadCallList::Register(onMainThreadEventPump, NULL);
}

void systemSettingsMainStop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(onMainThreadEventPump, NULL);
	if (s_uiManager != NULL)
		s_uiManager->terminate();
}

void systemSettingsMainExit(Plugin *plugin)
{
	(void)plugin;
	settingsNetworkTerm();
	if (s_uiManager != NULL) {
		delete s_uiManager;
		s_uiManager = NULL;
	}
	if (s_sharedInfoEvf != -1) {
		sceKernelDeleteEventFlag(s_sharedInfoEvf);
		s_sharedInfoEvf = -1;
	}
}
