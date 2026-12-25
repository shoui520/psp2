/*
 * Debug settings — DebugNpPage (0x8103cd04..0x8103e0f0 CEX;
 * TOOL adds id_np_tpps_proxy_* + NoticeUpgradableStatusJob).
 */
#include "debug_settings_plugin.h"
#include "debug_multi_account.h"
#include "../datetime_settings_plugin/datetime_settings_plugin.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string>
#include <common/string_util.h>
#include <rtc/rtc.h>
#include <thread/thread.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_text_box.h>
#include <registry_data_accessor.h>
#include <element_types.h>
#include <vshbridge.h>
#include "lsdb_keys.h"
#include "../common/encoded_text.h"
#if FW_TYPE_TOOL
#include <job/job.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <kernel/sysmodule.h>
#endif

extern "C" {
int vshNpDrmUpdateDebugSettings(void);
int SceShellUtil_636544FB(int flags);
int SceShellUtil_3219A1C0(int flags);
typedef void (*SceShellUtilEventHandler)(int result, int mode, void *userData);
int sceShellUtilRegisterEventHandler(SceShellUtilEventHandler handler, void *userData);
#if FW_TYPE_TOOL
int vshAppMgrDebugSettingNotifyUpdate(int mode);
int scePromoterUtilityInit(void);
int scePromoterUtilityExit(void);
int scePromoterUtilityUpdateUpgradableStatus(int *result);
#endif
}

#define DEBUG_ERROR_VALIDATION_FAILED   ((SceInt32)0x8010084C)
#define DEBUG_MSG_OK                    0x805BECA6u
#define DEBUG_MSG_CANCEL                0xADCD9ADFu
#define DEBUG_TEX_CHECK_MARK            0x7897906Du
#define DEBUG_MSG_INVALID_BIRTHDAY      0x45E44192u
#if FW_TYPE_TOOL
#define DEBUG_MSG_INVALID_PORT          0x19042E9Au
#endif

static MultiAccountManager *s_multiAccountMgr = NULL;

static void onColdResetMainThread(void *arg)
{
	(void)arg;
	SceShellUtil_636544FB(0);
}

static void onShellUtilEvent(int result, int mode, void *userData)
{
	(void)result;
	(void)userData;
	if (mode == 10) {
		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			"ShellUtilEventHandler", onColdResetMainThread, NULL);
		sceShellUtilRegisterEventHandler(NULL, NULL);
	}
}

static void onMultiAccountLoaded(SceInt32 result)
{
	(void)result;
	UIManager::reloadElement("id_np_account_name", false);
	debugCloseProgressDialog();
}

static void onMultiAccountSwitched(SceInt32 result)
{
	if (result != 0) {
		debugCloseProgressDialog();
		debugShowErrorDialog(result);
	} else {
		sceShellUtilRegisterEventHandler(onShellUtilEvent, NULL);
		SceShellUtil_3219A1C0(0);
	}
}

static void onMultiAccountDeleted(SceInt32 result)
{
	debugCloseProgressDialog();
	if (result != 0)
		debugShowErrorDialog(result);
	else
		UIManager::backToPage(NULL, false);
}

#if FW_TYPE_TOOL
static void onNoticeUpgradableStatusFinish(SceInt32 result)
{
	debugCloseProgressDialog();
	if (result != 0)
		debugShowErrorDialog(result);
}

class NoticeUpgradableStatusJob : public paf::job::JobItem {
public:
	NoticeUpgradableStatusJob(void (*callback)(SceInt32))
		: paf::job::JobItem("NoticeUpgradableStatusJob", NULL), m_callback(callback)
	{
	}

	virtual ~NoticeUpgradableStatusJob() {}

	virtual SceInt32 Run(void)
	{
		int status = 0;
		SceInt32 ret = vshNpDrmUpdateDebugSettings();
		if (ret == 0) {
			ret = vshAppMgrDebugSettingNotifyUpdate(1);
			if (ret == 0) {
				ret = scePromoterUtilityInit();
				if (ret == 0) {
					ret = scePromoterUtilityUpdateUpgradableStatus(&status);
					scePromoterUtilityExit();
					paf::thread::Sleep(500);
				}
			}
		}
		return ret;
	}

	virtual void Finish(SceInt32 result)
	{
		if (m_callback != NULL)
			m_callback(result);
	}

private:
	void (*m_callback)(SceInt32);
};

static void startNoticeUpgradableStatusJob(void)
{
	if (sceSysmoduleIsLoadedInternal(SCE_SYSMODULE_INTERNAL_PROMOTER_UTIL) == 0) {
		debugShowProgressDialog(true);
		paf::common::SharedPtr<paf::job::JobItem> job(
			new NoticeUpgradableStatusJob(onNoticeUpgradableStatusFinish));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}
}
#endif

static inline void renameMultiAccount(SceInt32 index, paf::string name)
{
	s_multiAccountMgr->startRename(index, name, NULL);
}

static inline void switchMultiAccount(SceInt32 index)
{
	debugShowProgressDialog(false);
	s_multiAccountMgr->startSwitch(index, onMultiAccountSwitched);
}

static inline void deleteMultiAccount(SceInt32 index)
{
	debugShowProgressDialog(false);
	s_multiAccountMgr->startDelete(index, onMultiAccountDeleted);
}

static void addMultiAccountElement(SceInt32 index)
{
	LinkButtonElement *elem = new LinkButtonElement(true);
	char idBuf[0x20];
	sce_paf_memset(idBuf, 0, sizeof(idBuf));
	sce_paf_snprintf(idBuf, sizeof(idBuf), "id_multi_accounts_A%02d", index);
	SceAppSettings_5FD4997E(elem, "id", idBuf);
	MultiAccountEntry *entry = s_multiAccountMgr->getEntry(index);
	SceAppSettings_5FD4997E(elem, "title", entry->getName().c_str());
	SceAppSettings_5FD4997E(elem, "file", "debug_settings_multi_accounts.xml");
	UIManager::addElement(NULL, elem);
}

DebugNpPage::DebugNpPage() {}
DebugNpPage::~DebugNpPage() {}

void DebugNpPage::onStart(paf::Plugin *plugin)
{
	(void)plugin;
	bool visible = false;
	DebugSettingsManager::Instance()->OnCheckVisible("id_multi_accounts", &visible);
	if (visible)
		s_multiAccountMgr = new MultiAccountManager();
	else
		s_multiAccountMgr = NULL;
}

void DebugNpPage::onStop(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_multiAccountMgr != NULL) {
		delete s_multiAccountMgr;
		s_multiAccountMgr = NULL;
	}
}

bool DebugNpPage::onPageInit(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	if (sce_paf_strcmp(pageId, "id_multi_accounts_new_page") == 0) {
		SceInt32 slot = s_multiAccountMgr->findEmptySlot();
		s_multiAccountMgr->setSelectedAccount(slot);
		return true;
	}
	if (sce_paf_strcmp(pageId, "id_multi_accounts") == 0) {
		if (mode == 1)
			UIManager::reloadPage(false, NULL);
		return true;
	}
	if (sce_paf_strcmp(pageId, "id_multi_accounts_page") == 0) {
		if (mode == 0) {
			paf::ui::Widget *titleWidget = scene->FindChild(
				paf::IDParam(paf::string("main_page_title_text")), 0);
			if (titleWidget == NULL)
				return true;
			if (titleWidget->IsInherit(paf::ui::Text::TypeName())) {
				MultiAccountEntry *entry = s_multiAccountMgr->getEntry(
					s_multiAccountMgr->getSelectedAccount());
				static_cast<paf::ui::Text *>(titleWidget)->SetString(
					EncodedText(entry->getName()).wstr());
			}
		}
		return true;
	}
	if (sce_paf_strcmp(pageId, "id_np") == 0) {
		if (mode == 0 && s_multiAccountMgr != NULL && !s_multiAccountMgr->isLoaded()) {
			debugShowProgressDialog(true);
			s_multiAccountMgr->startLoad(onMultiAccountLoaded);
		}
		return true;
	}
	return false;
}

bool DebugNpPage::onPageActivate(const char *pageId, SceInt32 mode, paf::ui::Scene *scene)
{
	(void)scene;
	if (sce_paf_strcmp(pageId, "id_multi_accounts") != 0)
		return false;
	if (mode == 0) {
		for (SceInt32 i = 0; i < 64; ++i) {
			if (s_multiAccountMgr->getEntry(i)->isValid())
				addMultiAccountElement(i);
		}
	}
	return true;
}

bool DebugNpPage::onCheckVisible(SceInt32 *outErr, const char *elementId, bool *outVisible)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_multi_accounts_new_page") == 0) {
		*outVisible = s_multiAccountMgr->isLoaded();
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_multi_accounts_new_np_nav_only") == 0) {
		*outVisible = isDebugMenuAllowed(0);
		return true;
	}
	if (sce_paf_strncmp(elementId, "id_multi_accounts_A", 19) == 0) {
		SceInt32 idx = sce_paf_atoi(elementId + 19);
		*outVisible = s_multiAccountMgr->getEntry(idx)->isValid();
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strncmp(elementId, "id_np_tpps_proxy_", 17) == 0) {
		if (sce_paf_strcmp(elementId + 17, "flag") != 0) {
			SceInt32 flag = 0;
			SceSystemSettingsCore_51A8F9FA()->getInt("/CONFIG/NP2/tpps_proxy_flag", &flag);
			if (flag == 0)
				*outVisible = false;
		}
		return true;
	}
#endif
	return false;
}

bool DebugNpPage::onGetValue(SceInt32 *outErr, const char *elementId, Element *elem)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_np_account_name") == 0) {
		MultiAccountEntry *entry = s_multiAccountMgr->getEntry(
			s_multiAccountMgr->getCurrentAccount());
		SceAppSettings_736A13B1(elem, entry->getName().c_str());
		return true;
	}

	if (sce_paf_strncmp(elementId, "id_multi_accounts_new_", 22) == 0) {
		MultiAccountEntry *entry = s_multiAccountMgr->getEntry(
			s_multiAccountMgr->getSelectedAccount());
		const char *suffix = elementId + 22;
		if (sce_paf_strcmp(suffix, "name") == 0) {
			SceAppSettings_736A13B1(elem, entry->getName().c_str());
			return true;
		}
		if (sce_paf_strcmp(suffix, "np_env") == 0) {
			SceAppSettings_736A13B1(elem, entry->getNpEnv().c_str());
			return true;
		}
		if (sce_paf_strcmp(suffix, "np_nav_only") == 0) {
			SceAppSettings_736A13B1(elem, entry->getNavOnly() ? "1" : "0");
			return true;
		}
		if (sce_paf_strcmp(suffix, "yob") == 0) {
			SceInt32 yob = entry->getYob();
			char buf[5] = {0};
			sce_paf_snprintf(buf, sizeof(buf), "%d", yob);
			SceAppSettings_736A13B1(elem, buf);
			return true;
		}
		if (sce_paf_strcmp(suffix, "mob") == 0) {
			SceInt32 mob = entry->getMob();
			char buf[3] = {0};
			sce_paf_snprintf(buf, sizeof(buf), "%d", mob);
			SceAppSettings_736A13B1(elem, buf);
			return true;
		}
		if (sce_paf_strcmp(suffix, "dob") == 0) {
			SceInt32 dob = entry->getDob();
			char buf[3] = {0};
			sce_paf_snprintf(buf, sizeof(buf), "%d", dob);
			SceAppSettings_736A13B1(elem, buf);
			return true;
		}
		if (sce_paf_strcmp(suffix, "country") == 0) {
			SceAppSettings_736A13B1(elem, entry->getCountry().c_str());
			return true;
		}
		if (sce_paf_strcmp(suffix, "language") == 0) {
			SceAppSettings_736A13B1(elem, entry->getLanguage().c_str());
			return true;
		}
	} else if (sce_paf_strncmp(elementId, "id_multi_accounts_", 18) == 0) {
		MultiAccountEntry *entry = s_multiAccountMgr->getEntry(
			s_multiAccountMgr->getSelectedAccount());
		const char *suffix = elementId + 18;
		if (sce_paf_strcmp(suffix, "np_env") == 0) {
			SceAppSettings_736A13B1(elem, entry->getNpEnv().c_str());
			return true;
		}
		if (sce_paf_strcmp(suffix, "signin_id") == 0) {
			SceAppSettings_736A13B1(elem, entry->getLoginId().c_str());
			return true;
		}
	}

	if (sce_paf_strcmp(elementId, "id_np_ad_clock_diff") == 0) {
		if (debugAdClockIsEnabled())
			SceAppSettings_736A13B1(elem, "0");
		else
			SceAppSettings_736A13B1(elem, "1");
		return true;
	}
	return false;
}

bool DebugNpPage::onPostCreate(SceInt32 *outErr, const char *elementId, paf::ui::Widget *widget)
{
	*outErr = 0;
	if (sce_paf_strcmp(elementId, "id_multi_accounts") == 0 ||
	    sce_paf_strcmp(elementId, "id_np_tpps_proxy") == 0) {
		debugAdjustButtonLayout(widget);
	}

	if (sce_paf_strcmp(elementId, "id_multi_accounts_new_page") == 0) {
		if (s_multiAccountMgr->findEmptySlot() < 0)
			UIManager::disableElement(elementId);
		return true;
	}

	if (sce_paf_strncmp(elementId, "id_multi_accounts_A", 19) == 0) {
		SceInt32 idx = sce_paf_atoi(elementId + 19);
		if (s_multiAccountMgr->getCurrentAccount() == idx) {
			if (widget->FindChild(paf::IDParam(paf::string("menuitem_icon")), 0) != NULL) {
				paf::ui::Widget *child = widget->FindChild(
					paf::IDParam(paf::string("menuitem_icon")), 0);
				if (child->IsInherit(paf::ui::Plane::TypeName())) {
					paf::ui::Plane *plane = static_cast<paf::ui::Plane *>(
						widget->FindChild(paf::IDParam(paf::string("menuitem_icon")), 0));
					if (plane != NULL) {
						paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
						paf::intrusive_ptr<paf::graph::Surface> tex =
							plugin->GetTexture(paf::IDParam(DEBUG_TEX_CHECK_MARK));
						plane->SetTexture(tex);
						plane->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
						paf::math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
						plane->SetColor(white, NULL, 0x10001, 0, 0.0f, NULL, NULL);
					}
				}
			}
			UIManager::disableElement(elementId);
		} else {
			if (widget->FindChild(paf::IDParam(paf::string("menuitem_icon")), 0) != NULL) {
				paf::ui::Widget *child = widget->FindChild(
					paf::IDParam(paf::string("menuitem_icon")), 0);
				if (child->IsInherit(paf::ui::Plane::TypeName())) {
					paf::ui::Plane *plane = static_cast<paf::ui::Plane *>(
						widget->FindChild(paf::IDParam(paf::string("menuitem_icon")), 0));
					if (plane != NULL) {
						paf::intrusive_ptr<paf::graph::Surface> emptyTex;
						plane->SetTexture(emptyTex);
						plane->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
					}
				}
			}
		}
		return true;
	}

	if (sce_paf_strcmp(elementId, "id_np_ad_clock_diff_detail_dummy") == 0) {
		debugAdClockCreateWidget(widget);
		return true;
	}

	if (sce_paf_strcmp(elementId, "id_np_ad_clock_diff_cancel_button") == 0) {
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName())) {
			paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
			const wchar_t *str = plugin->GetString(paf::IDParam(DEBUG_MSG_CANCEL));
			static_cast<paf::ui::Button *>(widget)->SetString(paf::wstring(str));
		}
		return true;
	}

	if (sce_paf_strcmp(elementId, "id_np_ad_clock_diff_ok_button") == 0) {
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName())) {
			paf::Plugin *plugin = paf::Plugin::Find("debug_settings_plugin");
			const wchar_t *str = plugin->GetString(paf::IDParam(DEBUG_MSG_OK));
			static_cast<paf::ui::Button *>(widget)->SetString(paf::wstring(str));
		}
		return true;
	}

#if FW_TYPE_TOOL
	if (sce_paf_strncmp(elementId, "id_np_tpps_proxy_", 17) == 0) {
		if (sce_paf_strcmp(elementId + 17, "flag") != 0) {
			if (widget->FindChild(paf::IDParam(paf::string("menuitem_value")), 0) != NULL) {
				paf::ui::Widget *child = widget->FindChild(
					paf::IDParam(paf::string("menuitem_value")), 0);
				if (child->IsInherit(paf::ui::TextBox::TypeName())) {
					paf::ui::TextBox *textBox = static_cast<paf::ui::TextBox *>(
						widget->FindChild(paf::IDParam(paf::string("menuitem_value")), 0));
					if (textBox != NULL) {
						paf::ui::TextBox::ImeParam imeParam;
						textBox->GetImeParam(imeParam);
						imeParam.filter = reinterpret_cast<
							int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
							ScePafWidget_48D5B0D2);
						textBox->SetImeParam(imeParam);
					}
				}
			}
		}
		return true;
	}
#endif

	return false;
}

bool DebugNpPage::onSetValue(SceInt32 *outErr, const char *elementId,
			     const char *value, paf::ui::Widget *widget)
{
	(void)widget;
	*outErr = 0;

	if (sce_paf_strcmp(elementId, "id_np_account_name") == 0) {
		paf::string name(value);
		renameMultiAccount(s_multiAccountMgr->getCurrentAccount(), name);
		return true;
	}

	if (sce_paf_strcmp(elementId, "id_np_env") == 0) {
		debugStartFormatWithProgress(0);
		return true;
	}

	if (sce_paf_strncmp(elementId, "id_multi_accounts_new_", 22) == 0) {
		MultiAccountEntry *entry = s_multiAccountMgr->getEntry(
			s_multiAccountMgr->getSelectedAccount());
		paf::string valStr(value);
		const char *suffix = elementId + 22;

		if (sce_paf_strcmp(suffix, "name") == 0) {
			entry->setName(valStr);
			return true;
		}
		if (sce_paf_strcmp(suffix, "np_env") == 0) {
			entry->setNpEnv(valStr);
			return true;
		}
		if (sce_paf_strcmp(suffix, "np_nav_only") == 0) {
			entry->setNavOnly(sce_paf_atoi(valStr.c_str()));
			return true;
		}
		if (sce_paf_strcmp(suffix, "yob") == 0) {
			entry->setYob(sce_paf_atoi(valStr.c_str()));
			return true;
		}
		if (sce_paf_strcmp(suffix, "mob") == 0) {
			entry->setMob(sce_paf_atoi(valStr.c_str()));
			return true;
		}
		if (sce_paf_strcmp(suffix, "dob") == 0) {
			entry->setDob(sce_paf_atoi(valStr.c_str()));
			return true;
		}
		if (sce_paf_strcmp(suffix, "country") == 0) {
			entry->setCountry(valStr);
			return true;
		}
		if (sce_paf_strcmp(suffix, "language") == 0) {
			entry->setLanguage(valStr);
			return true;
		}
		if (sce_paf_strcmp(suffix, "create") == 0) {
			SceInt32 yob = entry->getYob();
			SceInt32 mob = entry->getMob();
			SceInt32 dob = entry->getDob();
			SceInt32 days = paf::rtc::GetDaysInMonth((SceUInt16)yob, (SceUInt16)mob);
			SceInt32 maxYear = DateTimeSettingsModel::Instance()->GetMaxYear();
			if (yob >= 1900 && yob <= maxYear &&
			    days != (SceInt32)0x80251082 &&
			    dob != 0 && dob <= days) {
				switchMultiAccount(s_multiAccountMgr->getSelectedAccount());
			} else {
				debugShowMessageDialog(DEBUG_MSG_INVALID_BIRTHDAY);
				*outErr = DEBUG_ERROR_VALIDATION_FAILED;
			}
			return true;
		}
	} else if (sce_paf_strncmp(elementId, "id_multi_accounts_A", 19) == 0) {
		s_multiAccountMgr->setSelectedAccount(sce_paf_atoi(elementId + 19));
		return true;
	} else if (sce_paf_strncmp(elementId, "id_multi_accounts_", 18) == 0) {
		const char *suffix = elementId + 18;
		if (sce_paf_strcmp(suffix, "switch") == 0) {
			switchMultiAccount(s_multiAccountMgr->getSelectedAccount());
			return true;
		}
		if (sce_paf_strcmp(suffix, "delete") == 0) {
			deleteMultiAccount(s_multiAccountMgr->getSelectedAccount());
			return true;
		}
	}

	if (sce_paf_strcmp(elementId, "id_np_ad_clock_diff") == 0) {
		if (sce_paf_strcmp(value, "1") == 0)
			UIManager::open("debug_settings_ad_clock.xml", NULL, 0);
		else
			*outErr = debugAdClockReset();
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_np_ad_clock_diff_ok_button") == 0) {
		*outErr = debugAdClockOnButton(false);
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_np_ad_clock_diff_cancel_button") == 0) {
		*outErr = debugAdClockOnButton(true);
		return true;
	}
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_np_tpps_proxy_port") == 0) {
		SceInt32 port = sce_paf_atoi(value);
		if (port <= 0 || port > 0xFFFF) {
			debugShowMessageDialog(DEBUG_MSG_INVALID_PORT);
			UIManager::reloadElement("id_np_tpps_proxy_port", false);
			*outErr = DEBUG_ERROR_VALIDATION_FAILED;
		}
		return true;
	}
#endif
	return false;
}

bool DebugNpPage::onUpdateValue(SceInt32 *outErr, const char *elementId,
				const char *value, paf::ui::Widget *widget)
{
	(void)value;
	(void)widget;
	*outErr = 0;
#if FW_TYPE_TOOL
	if (sce_paf_strcmp(elementId, "id_np_upgradable_app_debug") == 0) {
		startNoticeUpgradableStatusJob();
		return true;
	}
	if (sce_paf_strcmp(elementId, "id_np_tpps_proxy_flag") == 0) {
		UIManager::reloadPage(false, NULL);
		return true;
	}
#endif
	if (sce_paf_strcmp(elementId, "id_np_npdrm_loose_setting") == 0) {
		*outErr = vshNpDrmUpdateDebugSettings();
		return true;
	}
	return false;
}
