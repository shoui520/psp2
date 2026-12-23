/*
 * Debug settings — misc pages:
 *   DebugBootParamPage, DebugUpdatePage (PhotoSettingsCopy on TOOL),
 *   DebugGamePage, DebugVideoPage, DebugLibgxmPage, DebugDtcpipPage,
 *   DebugLaunchAppPage, DebugLocationPage, DebugIduPage,
 *   DebugActivationPage (TOOL-only).
 */
#include "debug_settings_plugin.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <common/main_thread_call_list.h>
#include <common/string_util.h>
#include <job/job.h>
#include <thread/thread.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <buffer/buffer.h>
#include <widget/w_text.h>
#include <widget/w_progress_bar.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <registry_data_accessor.h>
#include <element_types.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>
#include <vshbridge.h>

extern "C" {
int sceAppMgrLaunchAppByName(unsigned int flags, const char *titleId, const char *param);
int sceAppMgrLaunchAppByUri(unsigned int flags, const char *uri);
#if FW_TYPE_CEX
int scePowerRequestStandby(void);
int vshSysconIduModeSet(void);
int vshSysconIduModeClear(void);
#endif
int SceShellUtil_636544FB(int flags);
#if FW_TYPE_TOOL
int vshAppMgrDebugSettingNotifyUpdate(int mode);
int sceKernelCheckDipsw(int bit);
int vshSDfCtlSetBootParameter(const char *path, SceSize len, int val);
int sceSblLicMgrGetUsageTimeLimit(SceUInt32 *seconds);
int sceSblLicMgrGetActivationKey(SceUInt8 *keyBuf);
int sceSblLicMgrActivateFromFs(void);
int sceSblLicMgrActivateDevkit(const char *path);
#endif
}

#if FW_TYPE_TOOL
extern SceInt32 debugDownloadActivationByUrl(char *outPath, SceSize outSize);
extern SceInt32 debugDownloadActivationByMtp(char *outPath, SceSize outSize);
#endif

#define DEBUG_ERROR_VALIDATION_FAILED   ((SceInt32)0x8010084C)
#define DEBUG_MSG_STANDBY_CONFIRM       0xBFBBFF70u
#define DEBUG_MSG_RESTART_CONFIRM       0x34EA1A97u
#define DEBUG_MSG_PLEASE_WAIT           0x9F328FA0u
#define DEBUG_MSG_COPY_COMPLETED        0x8CE16AEAu
#define DEBUG_MSG_RANGE_0_255           0xF31B1D0Du
#define DEBUG_ID_LIST_VIEW_CLIP_AREA    0xCE561ED6u
#if FW_TYPE_TOOL
#define DEBUG_MSG_EXPIRE_DATE           0x99D919DBu
#define DEBUG_MSG_EXPIRED               0x4A2E073Au
#define DEBUG_MSG_ACT_CONNECT_ERR       0x049C9E88u
#define DEBUG_MSG_ACT_FILE_NOT_FOUND    0xBD8A4E77u
#define DEBUG_MSG_ACT_INVALID_FILE      0x3BE494BEu
#define DEBUG_MSG_ACT_NEWER_REQUIRED    0x0935438Fu
#define DEBUG_MSG_ACT_NO_FILE           0x50100E96u
#endif

/* =========================================================================
 * DebugBootParamPage
 * ========================================================================= */

#if FW_TYPE_TOOL
static void onBootParamRestartConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(userData);
	SceInt32 paramIdx = static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(w->m_user_data[0]));
	SceInt32 paramVal = static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(w->m_user_data[1]));
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2) {
		const char *path = NULL;
		switch (paramIdx) {
		case 0: path = "bootparam:/development_mode"; break;
		case 1: path = "bootparam:/release_check_mode_console"; break;
		case 2: path = "bootparam:/memory_size_switch"; break;
		case 3: path = "bootparam:/platform_emulation_dolce"; break;
		case 4: path = "bootparam:/enable_extra_tty"; break;
		default: return;
		}
		vshSDfCtlSetBootParameter(path, sce_paf_strlen(path), paramVal);
		SceShellUtil_636544FB(0);
	}
}

static void showBootParamRestartDialog(const char *suffix, const char *value, paf::ui::Widget *widget)
{
	SceInt32 val = (sce_paf_strcmp(value, "0") != 0) ? 1 : 0;
	SceInt32 idx = -1;
	if (sce_paf_strcmp(suffix, "release_check_mode") == 0)
		idx = 0;
	else if (sce_paf_strcmp(suffix, "release_mode_console") == 0)
		idx = 1;
	else if (sce_paf_strcmp(suffix, "memory_size") == 0)
		idx = 2;
	else if (sce_paf_strcmp(suffix, "dolce_emu") == 0)
		idx = 3;
	else if (sce_paf_strcmp(suffix, "extra_tty") == 0)
		idx = 4;
	else
		return;

	widget->m_user_data[0] = reinterpret_cast<void *>(static_cast<SceIntPtr>(idx));
	widget->m_user_data[1] = reinterpret_cast<void *>(static_cast<SceIntPtr>(val));
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_RESTART_CONFIRM)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
				    onBootParamRestartConfirm, widget);
}
#endif

DebugBootParamPage::DebugBootParamPage() {}
DebugBootParamPage::~DebugBootParamPage() {}

bool DebugBootParamPage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_bp_release_check_mode") == 0) {
		SceAppSettings_736A13B1(elem, sceKernelCheckDipsw(159) ? "1" : "0");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_bp_release_mode_console") == 0) {
		SceAppSettings_736A13B1(elem, sceKernelCheckDipsw(129) ? "1" : "0");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_bp_memory_size") == 0) {
		SceAppSettings_736A13B1(elem, sceKernelCheckDipsw(128) ? "1" : "0");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_bp_dolce_emu") == 0) {
		SceAppSettings_736A13B1(elem, sceKernelCheckDipsw(152) ? "1" : "0");
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_bp_extra_tty") == 0) {
		SceAppSettings_736A13B1(elem, sceKernelCheckDipsw(184) ? "1" : "0");
		return true;
	}
#else
	(void)elementId;
	(void)elem;
#endif
	return false;
}

bool DebugBootParamPage::onSetValue(SceInt32 *outErr, const char *elementId,
				    const char *value, paf::ui::Widget *widget)
{
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strncmp(elementId, "id_bp_", 6) != 0)
		return false;
	showBootParamRestartDialog(elementId + 6, value, widget);
	*outErr = DEBUG_ERROR_VALIDATION_FAILED;
	return true;
#else
	(void)elementId;
	(void)value;
	(void)widget;
	return false;
#endif
}

/* =========================================================================
 * DebugUpdatePage / PhotoSettingsCopy (TOOL)
 * ========================================================================= */

#if FW_TYPE_TOOL
struct PhotoCopyParam {
	paf::string srcPath;
	paf::string dstPath;
	void (*callback)(SceInt32 err, void *userData);
	void *userData;

	PhotoCopyParam() : callback(NULL), userData(NULL)
	{
		srcPath.assign(NULL, 0);
		dstPath.assign(NULL, 0);
	}
};

static void photoCopyPowerTick(void *userData)
{
	(void)userData;
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

static void onPhotoCopyDialogEvent(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	(void)dialogId;
	(void)buttonType;
	(void)userData;
}

class PhotoSettingsCopyJob : public paf::job::JobItem {
public:
	PhotoSettingsCopyJob(const PhotoCopyParam &param)
		: paf::job::JobItem("PhotoSettingsCopy", NULL),
		  m_param(param), m_dialogId(-1), m_progressBar(NULL)
	{
		paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
		paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_PLEASE_WAIT)));
		paf::wstring title;
		m_dialogId = SceCommonGuiDialog_6CE14F66(
			plugin, title, msg, &SceCommonGuiDialog_A0E0A437,
			onPhotoCopyDialogEvent, NULL);
		paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(m_dialogId, 18);
		if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName()))
			m_progressBar = static_cast<paf::ui::ProgressBar *>(
				SceCommonGuiDialog_8947FC23(m_dialogId, 18));
		paf::common::MainThreadCallList::Register(photoCopyPowerTick, NULL);
	}

	virtual ~PhotoSettingsCopyJob() {}

	SceInt32 copyFile(const char *srcPath, const char *dstPath)
	{
		for (const char *p = dstPath + 1; ; ) {
			const char *slash = sce_paf_strchr(p, '/');
			if (slash == NULL)
				break;
			char dir[0x100];
			SceSize len = static_cast<SceSize>(slash - dstPath);
			sce_paf_strncpy(dir, dstPath, len);
			dir[len] = '\0';
			paf::Dir::Create(dir, 0406);
			p = slash + 1;
		}

		paf::LocalFile srcFile;
		paf::LocalFile dstFile;
		paf::LocalFileStat st;
		SceInt32 ret = paf::LocalFile::Getstat(srcPath, &st);
		if (ret != 0)
			return ret;

		paf::common::SharedPtr<paf::Buffer> buf = paf::MallocBuffer::Allocate(0x2000);
		if (buf.get() == NULL)
			return -1;

		paf::LocalFile::OpenArg arg;
		arg.file_type = 1;
		arg.filename = srcPath;
		arg.flag = SCE_O_RDONLY;
		arg.mode = st.st_mode;
		ret = srcFile.Open(&arg);
		if (ret == 0) {
			arg.filename = dstPath;
			arg.flag = SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC;
			arg.mode = 0406;
			ret = dstFile.Open(&arg);
			if (ret == 0) {
				SceUInt64 total = srcFile.GetFileSize();
				SceUInt64 remain = total;
				SceUInt64 writtenLast = 0;
				SceInt32 lastPct = 0;
				for (;;) {
					remain = (remain >= writtenLast) ? (remain - writtenLast) : 0;
					double pct = (static_cast<double>(total - remain) * 100.0) /
						     static_cast<double>(total);
					if (m_progressBar != NULL) {
						if (static_cast<SceInt32>(pct) - lastPct > 0)
							lastPct = static_cast<SceInt32>(pct);
						m_progressBar->SetValueAsync(static_cast<float>(lastPct), true,
									     paf::ui::ProgressBar::BAR_FORE);
					}
					SceSize toRead = (remain > 0x2000) ? 0x2000 : static_cast<SceSize>(remain);
					SceInt32 nread = srcFile.Read(buf->GetAddr(), toRead);
					if (nread == 0)
						break;
					if (nread < 0) {
						ret = nread;
						break;
					}
					SceInt32 nwritten = dstFile.Write(buf->GetAddr(), nread);
					if (nwritten < 0) {
						ret = nwritten;
						break;
					}
					writtenLast = static_cast<SceUInt64>(nwritten);
				}
			}
		}
		if (ret >= 0)
			dstFile.Flush();
		srcFile.Close();
		dstFile.Close();
		paf::thread::Sleep(500);
		return ret;
	}

	virtual SceInt32 Run(void)
	{
		return copyFile(m_param.srcPath.c_str(), m_param.dstPath.c_str());
	}

	virtual void Finish(SceInt32 result)
	{
		paf::common::MainThreadCallList::Unregister(photoCopyPowerTick, NULL);
		if (m_dialogId >= 0) {
			SceCommonGuiDialog_BC311DC0(m_dialogId);
			m_dialogId = -1;
		}
		if (m_param.callback != NULL)
			m_param.callback(result, m_param.userData);
	}

private:
	PhotoCopyParam m_param;
	SceInt32 m_dialogId;
	paf::ui::ProgressBar *m_progressBar;
};

static void startPhotoCopyJob(const PhotoCopyParam &param)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new PhotoSettingsCopyJob(param));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

static void onPhotoDbCopyDone(SceInt32 err, void *userData)
{
	(void)userData;
	paf::Plugin::Find("debug_settings_plugin");
	if (err != 0)
		debugShowErrorDialog(err);
	else
		debugShowMessageDialog(DEBUG_MSG_COPY_COMPLETED);
}
#endif

DebugUpdatePage::DebugUpdatePage() {}
DebugUpdatePage::~DebugUpdatePage() {}

bool DebugUpdatePage::onSetValue(SceInt32 *outErr, const char *elementId,
				 const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_export_photo_db") == 0) {
		PhotoCopyParam param;
		param.srcPath = "ux0:mms/photo/AVContent.db";
		param.dstPath = "host0:AVContent.db";
		param.callback = onPhotoDbCopyDone;
		startPhotoCopyJob(param);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_import_photo_db") == 0) {
		PhotoCopyParam param;
		param.srcPath = "host0:AVContent.db";
		param.dstPath = "ux0:mms/photo/AVContent.db";
		param.callback = onPhotoDbCopyDone;
		startPhotoCopyJob(param);
		return true;
	}
#else
	(void)elementId;
#endif
	return false;
}

/* =========================================================================
 * DebugGamePage
 * ========================================================================= */

#if FW_TYPE_TOOL
static void onGameDataPluginLoaded(paf::Plugin *plugin)
{
	if (plugin != NULL && sce_paf_strcmp(plugin->GetName(), "gamedata_plugin") == 0)
		debugCloseProgressDialog();
}
#endif

DebugGamePage::DebugGamePage() {}
DebugGamePage::~DebugGamePage() {}

#if FW_TYPE_TOOL
bool DebugGamePage::onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
	{
		if ((sce_paf_strcmp(pageId, "data_management") != 0 &&
		     sce_paf_strcmp(pageId, "data_management_dummy") != 0) ||
		    mode != 0)
			return false;

		paf::ui::Widget *clipArea = scene->FindChild(paf::IDParam(DEBUG_ID_LIST_VIEW_CLIP_AREA), 0);
		clipArea->Hide(0.0f, 0.0f);
		paf::ui::Widget *clipArea2 = scene->FindChild(paf::IDParam(DEBUG_ID_LIST_VIEW_CLIP_AREA), 0);
		clipArea2->m_hit_detect_b_mode = 3;
		clipArea2->m_hit_detect_mode = 3;
		return true;
	}

bool DebugGamePage::onPageInit(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
		if (sce_paf_strcmp(pageId, "id_game") == 0) {
			if (mode == 1)
				UIManager::reloadElement("id_game_fake_save_data_slot_broken", false);
			return true;
		}
		if (sce_paf_strcmp(pageId, "data_management") == 0) {
			if (mode == 0) {
				paf::ui::Widget *titleWidget = scene->FindChild(
					paf::IDParam(paf::string("main_page_title_text")), 0);
				if (titleWidget != NULL &&
				    titleWidget->IsInherit(paf::ui::Text::TypeName()) &&
				    plugin != NULL) {
					const wchar_t *str = plugin->GetString(
						paf::IDParam(paf::string("msg_game_add_data_psvita")));
					static_cast<paf::ui::Text *>(titleWidget)->SetString(paf::wstring(str));
				}

				paf::Plugin::InitParam initParam;
				initParam.name = "gamedata_plugin";
				initParam.resource_file = "vs0:vsh/game/gamedata_plugin.rco";
				initParam.caller_name = "debug_settings_plugin";
				SceUInt32 bgCount = UIManager::getBgPageCount();
				initParam.draw_priority = UIManager::getBgPage(bgCount - 1)->m_priority;
				initParam.module_file = "vs0:vsh/game/gamedata_plugin.suprx";
				initParam.arguments["mode"] = paf::Plugin::Argument(8);
				if (UIManager::isStandaloneMode())
					initParam.arguments["isMiniSettingsMode"] = paf::Plugin::Argument(1);
				debugShowProgressDialog(false);
				UIManager::hideBackButton();
				paf::Plugin::LoadAsync(initParam, onGameDataPluginLoaded, 0);
			}
			return true;
		}
		return false;
	}

bool DebugGamePage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_game_fake_no_memory_card") == 0) {
			SceInt32 val = 0;
			SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/GAME/fake_no_memory_card", &val);
			SceAppSettings_736A13B1(elem, (val == 1 || val == 2) ? "1" : "0");
			return true;
		}
		if (sce_paf_strcmp(elementId, "id_game_fake_save_data_slot_broken") == 0) {
			SceInt32 val = 0;
			SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/GAME/fake_sdslot_broken", &val);
			char buf[4];
			sce_paf_memset(buf, 0, sizeof(buf));
			sce_paf_snprintf(buf, sizeof(buf), "%d", val);
			SceAppSettings_736A13B1(elem, buf);
			return true;
		}
		if (sce_paf_strcmp(elementId, "id_game_target_slot") == 0) {
			SceInt32 val = 0;
			SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/GAME/fake_sdslot_broken", &val);
			if (val != 0) {
				char buf[4];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_snprintf(buf, sizeof(buf), "%d", val - 1);
				SceAppSettings_736A13B1(elem, buf);
			}
			return true;
		}
		return false;
	}

bool DebugGamePage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_game_add_data_psvita") == 0)
		debugAdjustButtonLayout(widget);
	if (sce_paf_strcmp(elementId, "id_game_fake_save_data_slot_broken") != 0)
			return false;

		Element *elem = SceSystemSettingsCore_15E54A2D(elementId);
		if (elem != NULL) {
			SceInt32 val = sce_paf_atoi(SceAppSettings_DDFAF536(elem)->c_str());
			if (val > 0) {
				char buf[9];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_snprintf(buf, sizeof(buf), "On : %03d", val - 1);
				if (widget->FindChild(paf::IDParam(paf::string("menuitem_value")), 0) != NULL) {
					paf::ui::Widget *child = widget->FindChild(
						paf::IDParam(paf::string("menuitem_value")), 0);
					if (child->IsInherit(paf::ui::Text::TypeName())) {
						paf::ui::Text *text = static_cast<paf::ui::Text *>(
							widget->FindChild(paf::IDParam(paf::string("menuitem_value")), 0));
						if (text != NULL) {
							paf::wstring wstr;
							paf::common::Utf8ToUtf16(buf, &wstr);
							text->SetString(wstr);
						}
					}
				}
			}
		}
		return true;
	}

bool DebugGamePage::onSetValue(SceInt32 *outErr, const char *elementId,
			       const char *value, paf::ui::Widget *widget)
{
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_game_fake_save_data_slot_broken") == 0) {
			if (sce_paf_strcmp(value, "-1") == 0)
				UIManager::open("debug_settings_slot_broken.xml", NULL, 0);
			else
				*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/GAME/fake_sdslot_broken", 0);
			return true;
		}
		if (sce_paf_strcmp(elementId, "id_game_target_slot") == 0) {
			SceInt32 regVal = 0;
			if (sce_paf_strlen(value) != 0) {
				SceUInt32 slot = static_cast<SceUInt32>(sce_paf_atoi(value));
				if (slot >= 0x100) {
					debugShowMessageDialog(DEBUG_MSG_RANGE_0_255);
					UIManager::reloadElement(elementId, false);
					*outErr = DEBUG_ERROR_VALIDATION_FAILED;
					return true;
				}
				regVal = static_cast<SceInt32>(slot + 1);
			}
			*outErr = SceSystemSettingsCore_51A8F9FA()->setInt("/CONFIG/GAME/fake_sdslot_broken", regVal);
			return true;
		}
		if (sce_paf_strcmp(elementId, "id_game_add_data_psvita") == 0) {
			UIManager::open("debug_settings.xml", "data_management", 0);
			return true;
		}
		return false;
	}

bool DebugGamePage::onUpdateValue(SceInt32 *outErr, const char *elementId,
				  const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_game_debug_info") == 0) {
			*outErr = vshAppMgrDebugSettingNotifyUpdate(4);
			return true;
		}
		if (sce_paf_strcmp(elementId, "id_game_fake_no_memory_card") == 0) {
			*outErr = vshAppMgrDebugSettingNotifyUpdate(0);
			return true;
		}
		if (sce_paf_strcmp(elementId, "id_game_target_slot") == 0) {
			UIManager::backToPage(NULL, false);
			return true;
		}
		return false;
	}

bool DebugGamePage::onPageEnd(const char *pageId)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	if (plugin != NULL &&
	    plugin->PageRoot(paf::IDParam(paf::string("data_management"))) != NULL) {
			paf::Plugin *gdPlugin = paf::Plugin::Find("gamedata_plugin");
			if (gdPlugin != NULL) {
				typedef void (**GameDataIface)(const char *);
				GameDataIface iface = static_cast<GameDataIface>(gdPlugin->GetInterface(1));
				if (iface != NULL)
					(*iface)(pageId);
			}
			return true;
		}
		return false;
	}
#else
bool DebugGamePage::onPageInit(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	(void)pageId;
	(void)mode;
	(void)scene;
	paf::Plugin::Find("debug_settings_plugin");
	return false;
}

bool DebugGamePage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	(void)elementId;
	(void)elem;
	*outErr = 0;
	return false;
}

bool DebugGamePage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_game_add_data_psvita") == 0)
		debugAdjustButtonLayout(widget);
	return false;
}

bool DebugGamePage::onSetValue(SceInt32 *outErr, const char *elementId,
			       const char *value, paf::ui::Widget *widget)
{
	(void)elementId;
	(void)value;
	(void)widget;
	*outErr = 0;
	return false;
}

bool DebugGamePage::onUpdateValue(SceInt32 *outErr, const char *elementId,
				  const char *value, paf::ui::Widget *widget)
{
	(void)elementId;
	(void)value;
	(void)widget;
	*outErr = 0;
	return false;
}

bool DebugGamePage::onPageEnd(const char *pageId)
{
	(void)pageId;
	paf::Plugin::Find("debug_settings_plugin");
	return false;
}
#endif

/* =========================================================================
 * DebugVideoPage (TOOL-only body)
 * ========================================================================= */

DebugVideoPage::DebugVideoPage() {}
DebugVideoPage::~DebugVideoPage() {}

bool DebugVideoPage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_video_profile_free") != 0 &&
	    sce_paf_strcmp(elementId, "id_video_debug_mode") != 0 &&
	    sce_paf_strcmp(elementId, "id_video_60i_display_mode") != 0)
		return false;

	SceInt32 flags = 0;
	SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/VIDEO/debug_videoplayer", &flags);
	const char *suffix = elementId + 9;
	if (sce_paf_strcmp(suffix, "profile_free") == 0)
		SceAppSettings_736A13B1(elem, (flags & 2) ? "1" : "0");
	else if (sce_paf_strcmp(suffix, "debug_mode") == 0)
		SceAppSettings_736A13B1(elem, (flags & 1) ? "1" : "0");
	else if (sce_paf_strcmp(suffix, "60i_display_mode") == 0)
		SceAppSettings_736A13B1(elem, (flags & 4) ? "1" : "0");
	return true;
#else
	(void)elementId;
	(void)elem;
	return false;
#endif
}

bool DebugVideoPage::onSetValue(SceInt32 *outErr, const char *elementId,
				const char *value, paf::ui::Widget *widget)
{
	(void)widget;
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_video_profile_free") != 0 &&
		    sce_paf_strcmp(elementId, "id_video_debug_mode") != 0 &&
		    sce_paf_strcmp(elementId, "id_video_60i_display_mode") != 0)
			return false;

		SceUInt32 flags = 0;
		*outErr = SceSystemSettingsCore_51A8F9FA()->getInt(
			"/CONFIG/VIDEO/debug_videoplayer", reinterpret_cast<SceInt32 *>(&flags));
		if (*outErr != 0)
			return true;

		const char *suffix = elementId + 9;
		bool setOn = (sce_paf_strcmp(value, "1") == 0);
		if (sce_paf_strcmp(suffix, "profile_free") == 0)
			flags = setOn ? (flags | 2u) : (flags & ~2u);
		else if (sce_paf_strcmp(suffix, "debug_mode") == 0)
			flags = setOn ? (flags | 1u) : (flags & ~1u);
		else if (sce_paf_strcmp(suffix, "60i_display_mode") == 0)
			flags = setOn ? (flags | 4u) : (flags & ~4u);

		*outErr = SceSystemSettingsCore_51A8F9FA()->setInt(
			"/CONFIG/VIDEO/debug_videoplayer", static_cast<SceInt32>(flags));
		return true;
#else
	(void)elementId;
	(void)value;
	return false;
#endif
	}

/* =========================================================================
 * DebugLibgxmPage (TOOL-only body)
 * ========================================================================= */

#if FW_TYPE_TOOL
static void onLibgxmRestartConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2) {
		SceSystemSettingsCore_51A8F9FA()->setInt("/DEVENV/TOOL/game_uses_gxmdbg",
							 static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(userData)));
		SceShellUtil_636544FB(0);
	}
}

static void showLibgxmRestartDialog(SceInt32 val)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(DEBUG_MSG_RESTART_CONFIRM)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
				    onLibgxmRestartConfirm,
				    reinterpret_cast<void *>(static_cast<SceIntPtr>(val)));
}
#endif

DebugLibgxmPage::DebugLibgxmPage() {}
DebugLibgxmPage::~DebugLibgxmPage() {}

bool DebugLibgxmPage::onSetValue(SceInt32 *outErr, const char *elementId,
				 const char *value, paf::ui::Widget *widget)
{
	(void)widget;
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_libgxm_debug_for_game") != 0)
		return false;
	showLibgxmRestartDialog(sce_paf_atoi(value));
	*outErr = DEBUG_ERROR_VALIDATION_FAILED;
	return true;
#else
	(void)elementId;
	(void)value;
	return false;
#endif
}

/* =========================================================================
 * DebugDtcpipPage
 * ========================================================================= */

SceInt32 debugLaunchDtcpipReset(void)
{
	paf::string uri("");
	uri += "dtcpip:";
	uri += ":reset";
	sceAppMgrLaunchAppByUri(0x10000, uri.c_str());
	return 0;
}

DebugDtcpipPage::DebugDtcpipPage() {}
DebugDtcpipPage::~DebugDtcpipPage() {}

bool DebugDtcpipPage::onSetValue(SceInt32 *outErr, const char *elementId,
				 const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_dtcpip_reset") != 0)
		return false;
	*outErr = debugLaunchDtcpipReset();
	return true;
}

/* =========================================================================
 * DebugLaunchAppPage
 * ========================================================================= */

DebugLaunchAppPage::DebugLaunchAppPage() {}
DebugLaunchAppPage::~DebugLaunchAppPage() {}

bool DebugLaunchAppPage::onSetValue(SceInt32 *outErr, const char *elementId,
				    const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_launch_ps_store") == 0) {
		*outErr = sceAppMgrLaunchAppByName(0x20000, "NPXS10002", NULL);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_launch_package_installer") == 0) {
		*outErr = sceAppMgrLaunchAppByName(0x20000, "NPXS10031", NULL);
		return true;
	}
	return false;
}

/* =========================================================================
 * DebugLocationPage
 * ========================================================================= */

DebugLocationPage::DebugLocationPage() {}
DebugLocationPage::~DebugLocationPage() {}

bool DebugLocationPage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
	{
		*outErr = 0;
		if (sce_paf_strcmp(elementId, "id_location_device_model") != 0)
			return false;
		if (!isDebugMenuAllowed(1)) {
			paf::vector<ListItemElement *> &items =
				static_cast<ListElement *>(elem)->m_items;
			for (paf::vector<ListItemElement *>::iterator it = items.begin();
			     it != items.end(); ++it) {
				if (*SceAppSettings_EECA5057(*it, "id") == "id_device_model_wifi") {
					items.erase(it);
					break;
				}
			}
		}
		return true;
	}

bool DebugLocationPage::onPageEnd(const char *pageId)
{
	const SceUInt32 *evId = reinterpret_cast<const SceUInt32 *>(pageId);
	if (*evId == 0x10000003u) {
		paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
#if FW_TYPE_TOOL
		if (plugin != NULL &&
		    plugin->PageRoot(paf::IDParam(paf::string("id_location"))) != NULL) {
			UIManager::reloadElement("id_location_debug_permission_status", false);
			return true;
		}
#else
		(void)plugin;
#endif
	}
	return false;
}

/* =========================================================================
 * DebugIduPage
 * ========================================================================= */

#if FW_TYPE_CEX
static void onIduStandbyConfirm(SceInt32 dialogId, SceInt32 buttonType, void *userData)
{
	paf::ui::Widget *w = static_cast<paf::ui::Widget *>(userData);
	SceInt32 kind = static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(w->m_user_data[0]));
	SceInt32 mode = static_cast<SceInt32>(reinterpret_cast<SceIntPtr>(w->m_user_data[1]));
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonType == 2 && kind == 0) {
		if (mode == 1)
			vshSysconIduModeSet();
		else if (mode == 0)
			vshSysconIduModeClear();
		scePowerRequestStandby();
	}
}

static void showIduConfirmDialog(const char *suffix, const char *value, paf::ui::Widget *widget)
{
	paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
	SceInt32 mode = (sce_paf_strcmp(value, "0") != 0) ? 1 : 0;
	if (sce_paf_strcmp(suffix, "operation_mode") == 0) {
		const wchar_t *msgStr = plugin->GetString(paf::IDParam(DEBUG_MSG_STANDBY_CONFIRM));
		widget->m_user_data[0] = reinterpret_cast<void *>(0);
		widget->m_user_data[1] = reinterpret_cast<void *>(static_cast<SceIntPtr>(mode));
		paf::wstring msg(msgStr);
		paf::wstring title;
		SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_92752DE2,
					    onIduStandbyConfirm, widget);
	}
}
#endif

DebugIduPage::DebugIduPage() {}
DebugIduPage::~DebugIduPage() {}

bool DebugIduPage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	*outErr = 0;
#if FW_TYPE_CEX
	if (sce_paf_strcmp(elementId, "id_idu_operation_mode") != 0)
		return false;
	SceAppSettings_736A13B1(elem, isDebugIduMode() ? "1" : "0");
	return true;
#else
	(void)elementId;
	(void)elem;
	return false;
#endif
}

bool DebugIduPage::onSetValue(SceInt32 *outErr, const char *elementId,
			      const char *value, paf::ui::Widget *widget)
{
	*outErr = 0;
#if FW_TYPE_CEX
	if (sce_paf_strcmp(elementId, "id_idu_operation_mode") != 0)
		return false;
	showIduConfirmDialog(elementId + 7, value, widget);
	*outErr = DEBUG_ERROR_VALIDATION_FAILED;
	return true;
#else
	(void)elementId;
	(void)value;
	(void)widget;
	return false;
#endif
}

/* =========================================================================
 * DebugActivationPage (TOOL-only)
 * ========================================================================= */

#if FW_TYPE_TOOL
class DebugSettingsActivateJob : public paf::job::JobItem {
public:
	typedef void (*Callback)(SceInt32 mode, SceInt32 result);

	DebugSettingsActivateJob(SceInt32 mode, Callback cb)
		: paf::job::JobItem("DebugSettingsActivate", NULL),
		  m_mode(mode), m_callback(cb)
	{
	}

	virtual ~DebugSettingsActivateJob() {}

	virtual SceInt32 Run(void)
	{
		SceInt32 ret = 0;
		if (m_mode == 0) {
			ret = sceSblLicMgrActivateFromFs();
		} else if (m_mode == 1) {
			char pathBuf[0x80];
			sce_paf_memset(pathBuf, 0, sizeof(pathBuf));
			if (debugDownloadActivationByUrl(pathBuf, sizeof(pathBuf)) != 0)
				ret = debugDownloadActivationByMtp(pathBuf, sizeof(pathBuf));
			if (ret == 0) {
				ret = sceSblLicMgrActivateDevkit(pathBuf);
				if (ret == (SceInt32)0x800F1302)
					ret = (SceInt32)0x800F1339;
			}
		}
		paf::thread::Sleep(500);
		return ret;
	}

	virtual void Finish(SceInt32 result)
	{
		if (m_callback != NULL)
			m_callback(m_mode, result);
	}

private:
	SceInt32 m_mode;
	Callback m_callback;
};

static void startDevkitActivateJob(SceInt32 mode, DebugSettingsActivateJob::Callback cb)
{
	paf::common::SharedPtr<paf::job::JobItem> job(new DebugSettingsActivateJob(mode, cb));
	paf::job::JobQueue::default_queue->Enqueue(job);
}

static void onDevkitActivateDone(SceInt32 mode, SceInt32 result)
{
	(void)mode;
	debugCloseProgressDialog();
	switch (result) {
	case 0:
		SceShellUtil_636544FB(0);
		return;
	case (SceInt32)0x8054001B:
	case (SceInt32)0x8054001F:
	case (SceInt32)0x8054002A:
	case (SceInt32)0x80540034:
		debugShowMessageDialog(DEBUG_MSG_ACT_CONNECT_ERR);
		return;
	case (SceInt32)0x80540011:
		debugShowMessageDialog(DEBUG_MSG_ACT_FILE_NOT_FOUND);
		return;
	case (SceInt32)0x800F1339:
	case (SceInt32)0x800F1324:
	case (SceInt32)0x800F1325:
	case (SceInt32)0x800F1326:
	case (SceInt32)0x800F1327:
	case (SceInt32)0x800F1328:
	case (SceInt32)0x800F1329:
		debugShowMessageDialog(DEBUG_MSG_ACT_INVALID_FILE);
		return;
	case (SceInt32)0x800F1311:
		debugShowMessageDialog(DEBUG_MSG_ACT_NEWER_REQUIRED);
		return;
	case (SceInt32)0x800F1302:
		debugShowMessageDialog(DEBUG_MSG_ACT_NO_FILE);
		return;
	default:
		debugShowErrorDialog(result);
		return;
	}
}

DebugActivationPage::DebugActivationPage() {}
DebugActivationPage::~DebugActivationPage() {}

bool DebugActivationPage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
	{
		*outErr = 0;
		if (sce_paf_strcmp(elementId, "id_show_expire_date_label") == 0) {
			paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
			SceUInt32 limitSec = 0;
			SceInt32 err = sceSblLicMgrGetUsageTimeLimit(&limitSec);
			*outErr = err;
			if (err != 0) {
				const char *msgKey = NULL;
				if (err == (SceInt32)0x800F1326)
					msgKey = "msg_error_lic_enotinitialized";
				else if (err == (SceInt32)0x800F1329)
					msgKey = "msg_error_lic_invalid_state";
				else if (err == (SceInt32)0x80251002)
					msgKey = "msg_error_rtc_initialized";
				if (msgKey != NULL) {
					const wchar_t *wstr = plugin->GetString(paf::IDParam(paf::string(msgKey)));
					paf::string utf8;
					paf::common::Utf16ToUtf8(wstr, &utf8);
					SceAppSettings_5FD4997E(elem, "title", utf8.c_str());
				}
			} else {
				char buf[0x80];
				sce_paf_memset(buf, 0, sizeof(buf));
				if (limitSec != 0) {
					SceUInt32 days = limitSec / 86400u;
					SceUInt32 hours = (limitSec % 86400u) / 3600u;
					SceUInt32 rem = (limitSec % 86400u) % 3600u;
					const wchar_t *prefix = plugin->GetString(paf::IDParam(DEBUG_MSG_EXPIRE_DATE));
					paf::string utf8;
					paf::common::Utf16ToUtf8(prefix, &utf8);
					sce_paf_snprintf(buf, sizeof(buf), "%s%d day + %02d:%02d:%02d",
							 utf8.c_str(), days, hours, rem / 60u, rem % 60u);
				} else {
					const wchar_t *exp = plugin->GetString(paf::IDParam(DEBUG_MSG_EXPIRED));
					paf::string utf8;
					paf::common::Utf16ToUtf8(exp, &utf8);
					sce_paf_snprintf(buf, sizeof(buf), "%s", utf8.c_str());
				}
				SceAppSettings_5FD4997E(elem, "title", buf);
			}
			return true;
		}
		if (sce_paf_strcmp(elementId, "id_show_activation_key_label") == 0) {
			SceUInt8 key[0x14];
			sce_paf_memset(key, 0, sizeof(key));
			if (sceSblLicMgrGetActivationKey(key) == 0) {
				char buf[0x40];
				sce_paf_memset(buf, 0, sizeof(buf));
				sce_paf_snprintf(buf, sizeof(buf),
						 "%02x%02x%02x%02x-%02x%02x%02x%02x-%02x%02x%02x%02x-"
						 "%02x%02x%02x%02x-%02x%02x%02x%02x",
						 key[0], key[1], key[2], key[3],
						 key[4], key[5], key[6], key[7],
						 key[8], key[9], key[10], key[11],
						 key[12], key[13], key[14], key[15],
						 key[16], key[17], key[18], key[19]);
				SceAppSettings_5FD4997E(elem, "title", buf);
			}
			return true;
		}
		return false;
	}

bool DebugActivationPage::onSetValue(SceInt32 *outErr, const char *elementId,
				     const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_activate_by_storage") == 0) {
		debugShowProgressDialog(true);
		startDevkitActivateJob(0, onDevkitActivateDone);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_activate_by_connecting_pc") == 0) {
		debugShowProgressDialog(true);
		startDevkitActivateJob(1, onDevkitActivateDone);
		return true;
	}
	return false;
}
#endif
