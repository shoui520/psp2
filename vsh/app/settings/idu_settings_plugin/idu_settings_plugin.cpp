/*
 * IDU settings plugin — plugin lifecycle and UI callbacks
 * (0x8104a01c..0x8104d440 CEX).
 */
#include "idu_settings_plugin.h"
#include "idu_download_job.h"
#include "idu_get_list_job.h"
#include "idu_mc_jobs.h"
#include "../common/bgdl_client.h"
#include "../common/storage_util.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <framework.h>
#include <job/job.h>
#include <common/shared_ptr.h>
#include <common/char_encoding.h>
#include <dir/dir.h>
#include <system/system.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_list_view.h>
#include <widget/w_list_item.h>
#include <widget/w_plane.h>
#include <widget/w_text_box.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_scene.h>
#include <ui_manager.h>
#include <data_accessor.h>
#define COMMON_GUI_INPUT_DIALOG_PARAM_CTOR
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
extern DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
extern int sceAVConfigChangeReg(int id, int val);
}

#define RCO_ID_LIST_VIEW               0x90531F74u
#define RCO_ID_CHECKBOX                0x0EF4A5AFu
#define RCO_ID_CHECKBOX_TEMPLATE       0xA596D040u
#define RCO_ID_MENUITEM_ICON           0x202F570Cu
#define RCO_ID_MENUITEM_TITLE          0x2FBCDEAEu
#define RCO_ID_MSG_SELECT_ALL          0x969EBB29u
#define RCO_ID_MSG_CLEAR_ALL           0x47611287u
#define RCO_ID_MSG_CANCEL_VB           0xADCD9ADFu
#define RCO_ID_MSG_DOWNLOAD_VB         0xA3C8EA77u
#define RCO_ID_MSG_ENTER_URL           0xA5E26F45u
#define RCO_ID_MSG_NO_MEMORY_CARD      0x4DF6D49Eu
#define RCO_ID_SOUND_BUTTON_ENTER      0x20413274u
#define RCO_ID_SOUND_BUTTON_CANCEL     0xC17D7980u

#define SETTINGS_ERROR_HANDLED         ((SceInt32)0x8010084C)

namespace {

static paf::job::JobQueue *s_iduJobQueue = NULL;
static paf::vector<paf::string> *s_iduUrlList = NULL;
static bool s_iduSelectAll = false;
static Locale s_savedCommonLocale = (Locale)-1;
static SceInt32 s_iduIsHtmlList = 0;

class IduSimpleDismissHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

class IduBackDismissHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		UIManager::backToPage(NULL, false);
	}
};

class IduUrlInputHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 3) {
			UIManager::backToPage(NULL, false);
		} else {
			paf::string url = SceCommonGuiDialog_1D4E3C83(dialogId);
			paf::common::SharedPtr<paf::job::JobItem> job(
				(paf::job::JobItem *)(new IduGetListJob(s_iduUrlList, url, &s_iduIsHtmlList)));
			s_iduJobQueue->Enqueue(job);
			UIManager::showFooter();
			SceSystemSettingsCore_51A8F9FA()->setString(
				"/CONFIG/SPECIFIC/contents_dl_url", url.c_str());
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

static void applyIduButtonSound(paf::ui::Button *btn, SceUInt32 soundIdHash)
{
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");
	paf::ui::WidgetSoundParam::Sound *sounds = NULL;
	uint32_t soundCount = 0;
	if (ScePafToplevel_DA3D4AF0(plugin, paf::IDParam(soundIdHash), &sounds, &soundCount) == 0) {
		btn->m_sound_num = (uint8_t)soundCount;
		btn->m_sounds = sounds;
	}
}

/* 0x8104a1a8 */
static void onPackageCheckBoxChanged(SceInt32 eventId, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;

	paf::ui::CheckBox *cb = (paf::ui::CheckBox *)handler;
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");
	paf::ui::Widget *sceneRoot = cb->m_scene;

	paf::ui::Button *selectAllBtn = NULL;
	if (sceneRoot->FindChild(paf::IDParam("download_footer_select_all"), 0) != NULL) {
		paf::ui::Widget *w = sceneRoot->FindChild(paf::IDParam("download_footer_select_all"), 0);
		if (w->IsInherit(paf::ui::Button::TypeName()))
			selectAllBtn = (paf::ui::Button *)sceneRoot->FindChild(
				paf::IDParam("download_footer_select_all"), 0);
	}

	paf::ui::ListView *listView = NULL;
	if (sceneRoot->FindChild(paf::IDParam(RCO_ID_LIST_VIEW), 0) != NULL) {
		paf::ui::Widget *w = sceneRoot->FindChild(paf::IDParam(RCO_ID_LIST_VIEW), 0);
		if (w->IsInherit(paf::ui::ListView::TypeName()))
			listView = (paf::ui::ListView *)sceneRoot->FindChild(
				paf::IDParam(RCO_ID_LIST_VIEW), 0);
	}

	SceUInt32 checkedCount = 0;
	SceUInt32 uncheckedCount = 0;
	SceUInt32 cellNum = listView->GetCellNum(0);
	for (SceUInt32 i = 0; i < cellNum; ++i) {
		paf::ui::ListItem *item = listView->GetListItem(0, i);
		paf::ui::CheckBox *itemCb = NULL;
		if (item->FindChild(paf::IDParam(RCO_ID_CHECKBOX), 0) != NULL) {
			paf::ui::Widget *w = item->FindChild(paf::IDParam(RCO_ID_CHECKBOX), 0);
			if (w->IsInherit(paf::ui::CheckBox::TypeName()))
				itemCb = (paf::ui::CheckBox *)item->FindChild(
					paf::IDParam(RCO_ID_CHECKBOX), 0);
		}
		if (itemCb->IsChecked())
			++checkedCount;
		else
			++uncheckedCount;
	}

	SceUInt32 activeCount = 0;
	BgdlTaskListItem bgdlItems[32];
	if (bgdlClientListTasksByState(32, -1, &activeCount, bgdlItems) != 0)
		activeCount = 0;

	if (cb->IsChecked() && checkedCount + activeCount > 32) {
		CommonGuiMessageDialogParam param(0);
		param.resourcePlugin = plugin;
		param.title.format = L"Cannot add any more contents.";
		param.defaultButton = 0;
		param.cancelButton = 0;
		param.handler = new IduSimpleDismissHandler();
		SceCommonGuiDialog_20B141F1(&param);
		cb->SetCheck(false, false);
	}

	if (uncheckedCount != 0 && checkedCount + activeCount <= 32) {
		if (s_iduSelectAll) {
			s_iduSelectAll = false;
			paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_SELECT_ALL)));
			selectAllBtn->SetString(label);
		}
	} else {
		s_iduSelectAll = true;
		paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_CLEAR_ALL)));
		selectAllBtn->SetString(label);
	}

	paf::ui::Button *execBtn = NULL;
	if (sceneRoot->FindChild(paf::IDParam("download_footer_exec"), 0) != NULL) {
		paf::ui::Widget *w = sceneRoot->FindChild(paf::IDParam("download_footer_exec"), 0);
		if (w->IsInherit(paf::ui::Button::TypeName()))
			execBtn = (paf::ui::Button *)sceneRoot->FindChild(
				paf::IDParam("download_footer_exec"), 0);
	}
	if (checkedCount != 0)
		execBtn->Enable(false);
	else
		execBtn->Disable(false);
}

/* 0x8104aa76 */
static void iduOnStartPageTransition(const char *pageId)
{
	if (sce_paf_strcmp(pageId, "download") == 0)
		UIManager::hideFooter();
}

/* 0x8104aa8e */
static void iduOnPageActivate(const char *pageId)
{
	if (sce_paf_strcmp(pageId, "download") != 0)
		return;

	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");
	BgdlConnectParam connParam;
	sce_paf_memset(&connParam, 0, sizeof(connParam));
	connParam.budgetMode = 2;

	int ret = bgdlClientInit(&connParam);
	if (ret != 0) {
		CommonGuiMessageDialogParam param(ret);
		SceCommonGuiDialog_A6422883(plugin, &param, new IduBackDismissHandler(), NULL);
		return;
	}

	int mcRet = vshCheckMemoryCard(0);
	if (mcRet < 0) {
		CommonGuiMessageDialogParam param(mcRet);
		param.resourcePlugin = plugin;
		param.title.format = plugin->GetString(paf::IDParam(RCO_ID_MSG_NO_MEMORY_CARD));
		param.handler = new IduBackDismissHandler();
		SceCommonGuiDialog_20B141F1(&param);
		return;
	}

	s_iduUrlList->clear();

	CommonGuiInputDialogParam inputParam;
	inputParam.text = plugin->GetString(paf::IDParam(RCO_ID_MSG_ENTER_URL));
	inputParam.maxLength = 127;
	inputParam.handler = new IduUrlInputHandler();

	SceInt32 dlgId = SceCommonGuiDialog_7C019CF0(&inputParam);
	paf::ui::Widget *tbWidget = SceCommonGuiDialog_8947FC23(dlgId, 22);
	if (tbWidget != NULL && tbWidget->IsInherit(paf::ui::TextBox::TypeName())) {
		paf::ui::TextBox *textBox = (paf::ui::TextBox *)tbWidget;
		textBox->SetPasswordMode(false);
		paf::ui::TextBox::ImeParam imeParam;
		imeParam.type = 5;
		textBox->SetImeParam(imeParam);

		char urlBuf[128];
		sce_paf_memset(urlBuf, 0, sizeof(urlBuf));
		SceSystemSettingsCore_51A8F9FA()->getString(
			"/CONFIG/SPECIFIC/contents_dl_url", urlBuf, sizeof(urlBuf), 1);
		if (urlBuf[0] == '\0')
			sce_paf_strncpy(urlBuf, "http://", sizeof(urlBuf) - 1);

		paf::string utf8(urlBuf);
		paf::wstring utf16;
		paf::common::Utf8ToUtf16(utf8, &utf16, 0);
		textBox->SetString(utf16);
	}
}

/* 0x8104af68 */
static void iduOnPageDeactivate(const char *pageId)
{
	if (sce_paf_strcmp(pageId, "download") == 0)
		bgdlClientTerm();
}

/* 0x8104af80 */
static SceInt32 iduOnCheckVisible(const char *elemId, bool *outVisible)
{
	if (sce_paf_strcmp(elemId, "download_dummy") == 0) {
		*outVisible = false;
		return 0;
	}
	if (paf::system::Model::GetType() == 1 && sce_paf_strcmp(elemId, "ps4_link") == 0) {
		*outVisible = false;
		return 0;
	}
	*outVisible = true;
	return 0;
}

/* 0x8104afc6 */
static void iduOnPostCreate(const char *elemId, paf::ui::Widget *widget)
{
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");

	if (sce_paf_strncmp(elemId, "idu_pkg_", 8) == 0) {
		widget->m_hit_detect_b_mode = 3;
		widget->m_hit_detect_mode = 3;

		paf::ui::Plane *iconPlane = NULL;
		if (widget->FindChild(paf::IDParam(RCO_ID_MENUITEM_ICON), 0) != NULL) {
			paf::ui::Widget *w = widget->FindChild(paf::IDParam(RCO_ID_MENUITEM_ICON), 0);
			if (w->IsInherit(paf::ui::Plane::TypeName()))
				iconPlane = (paf::ui::Plane *)widget->FindChild(
					paf::IDParam(RCO_ID_MENUITEM_ICON), 0);
		}

		paf::intrusive_ptr<paf::graph::Surface> surf;
		iconPlane->GetTexture(surf);
		paf::math::v4 zeroColor(0.0f, 0.0f, 0.0f, 0.0f);
		iconPlane->SetColor(zeroColor);

		paf::ui::AppIconSimple *appIcon = new paf::ui::AppIconSimple(iconPlane, NULL);
		appIcon->SetTexture(surf, 0, 0);
		appIcon->SetSize(*iconPlane->GetSize(0));

		if (s_iduIsHtmlList == 1) {
			paf::Plugin::TemplateOpenParam openParam;
			plugin->TemplateOpen(iconPlane, paf::IDParam(RCO_ID_CHECKBOX_TEMPLATE), openParam);
			paf::ui::Widget *cbWidget = widget->FindChild(paf::IDParam(RCO_ID_CHECKBOX), 0);
			cbWidget->AddEventCallback(0x10000008, onPackageCheckBoxChanged, NULL);
			paf::math::v4 hitCenter(-cbWidget->GetWorldMatrix().getImpl().getCol3().getX(),
						0.0f, 0.0f, 0.0f);
			paf::math::v4 hitSize(960.0f, 80.0f, 0.0f, 0.0f);
			cbWidget->SetHitBox(3, hitSize, hitCenter);

			paf::ui::Widget *selectAll = widget->m_scene->FindChild(
				paf::IDParam("download_footer_select_all"), 0);
			if (selectAll != NULL)
				selectAll->Show(0xFF, NULL, NULL, 0.0f);

			paf::ui::Widget *sceneRoot = widget->m_scene;
			if (sceneRoot->FindChild(paf::IDParam("download_footer_exec"), 0) != NULL) {
				paf::ui::Widget *w = sceneRoot->FindChild(
					paf::IDParam("download_footer_exec"), 0);
				if (w->IsInherit(paf::ui::Button::TypeName())) {
					paf::ui::Button *execBtn = (paf::ui::Button *)sceneRoot->FindChild(
						paf::IDParam("download_footer_exec"), 0);
					if (execBtn != NULL)
						execBtn->Disable(false);
				}
			}
		}
	}

	if (sce_paf_strcmp(elemId, "download_footer_cancel") == 0) {
		paf::ui::Button *btn = NULL;
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName()))
			btn = (paf::ui::Button *)widget;
		paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_CANCEL_VB)));
		btn->SetString(label);
		applyIduButtonSound(btn, RCO_ID_SOUND_BUTTON_CANCEL);
	}

	if (sce_paf_strcmp(elemId, "download_footer_exec") == 0) {
		paf::ui::Button *btn = NULL;
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName()))
			btn = (paf::ui::Button *)widget;
		paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_DOWNLOAD_VB)));
		btn->SetString(label);
		applyIduButtonSound(btn, RCO_ID_SOUND_BUTTON_ENTER);
	}

	if (sce_paf_strcmp(elemId, "download_footer_select_all") == 0) {
		paf::ui::Button *btn = NULL;
		if (widget != NULL && widget->IsInherit(paf::ui::Button::TypeName()))
			btn = (paf::ui::Button *)widget;

		paf::ui::Widget *parent = btn->m_parent;
		paf::ui::Widget *execBtn = NULL;
		if (parent->FindChild(paf::IDParam("download_footer_exec"), 0) != NULL) {
			paf::ui::Widget *w = parent->FindChild(paf::IDParam("download_footer_exec"), 0);
			if (w->IsInherit(paf::ui::Button::TypeName()))
				execBtn = parent->FindChild(paf::IDParam("download_footer_exec"), 0);
		}

		paf::ui::Widget *holder = new paf::ui::Widget(execBtn, NULL);
		paf::math::v4 zeroSize(0.0f, 0.0f, 0.0f, 0.0f);
		holder->SetSize(zeroSize);
		holder->SetAnchor(1, holder->m_anchor_y, holder->m_anchor_z, NULL);
		btn->SetParent(holder, NULL, 0);

		paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_SELECT_ALL)));
		btn->SetString(label);
		btn->SetAlign(2, btn->m_align_y, btn->m_align_z, NULL);
		btn->SetAnchor(1, btn->m_anchor_y, btn->m_anchor_z, NULL);
		paf::math::v4 pos(-10.0f, 0.0f, 0.0f, 0.0f);
		btn->SetPos(pos);
		applyIduButtonSound(btn, RCO_ID_SOUND_BUTTON_ENTER);
		btn->Hide(0xFF, NULL, NULL, 0.0f);
	}

	if (sce_paf_strcmp(elemId, "id_wait_time_to_start_video_playback") == 0) {
		paf::ui::Widget *title = widget->FindChild(paf::IDParam(RCO_ID_MENUITEM_TITLE), 0);
		paf::math::v4 size = *title->GetSize(0);
		size = size + paf::math::v4(7.0f, 0.0f, 0.0f, 0.0f);
		title->SetSize(size);
	}

	if (sce_paf_strncmp(elemId, "cleanup_mc", 10) == 0 ||
	    sce_paf_strncmp(elemId, "check_mc", 8) == 0) {
		paf::ui::Widget *title = widget->FindChild(paf::IDParam(RCO_ID_MENUITEM_TITLE), 0);
		paf::math::v4 size = *title->GetSize(0);
		size = size + paf::math::v4(80.0f, 0.0f, 0.0f, 0.0f);
		title->SetSize(size);
	}
}

/* 0x8104beb8 */
static SceInt32 iduOnPress(const char *elemId, SceInt32 arg, paf::ui::Widget *widget)
{
	(void)arg;
	paf::Plugin *plugin = paf::Plugin::Find("idu_settings_plugin");

	if (sce_paf_strcmp(elemId, "download_footer_select_all") == 0) {
		paf::ui::Widget *sceneRoot = widget->m_scene;
		paf::ui::ListView *listView = NULL;
		if (sceneRoot->FindChild(paf::IDParam(RCO_ID_LIST_VIEW), 0) != NULL) {
			paf::ui::Widget *w = sceneRoot->FindChild(paf::IDParam(RCO_ID_LIST_VIEW), 0);
			if (w->IsInherit(paf::ui::ListView::TypeName()))
				listView = (paf::ui::ListView *)sceneRoot->FindChild(
					paf::IDParam(RCO_ID_LIST_VIEW), 0);
		}
		SceUInt32 cellNum = listView->GetCellNum(0);

		paf::ui::Button *execBtn = NULL;
		if (sceneRoot->FindChild(paf::IDParam("download_footer_exec"), 0) != NULL) {
			paf::ui::Widget *w = sceneRoot->FindChild(
				paf::IDParam("download_footer_exec"), 0);
			if (w->IsInherit(paf::ui::Button::TypeName()))
				execBtn = (paf::ui::Button *)sceneRoot->FindChild(
					paf::IDParam("download_footer_exec"), 0);
		}

		if (s_iduSelectAll) {
			SceUInt32 activeCount = 0;
			BgdlTaskListItem bgdlItems[32];
			if (bgdlClientListTasksByState(32, -1, &activeCount, bgdlItems) != 0)
				activeCount = 0;
			for (SceUInt32 i = 0; i < cellNum; ++i) {
				paf::ui::ListItem *item = listView->GetListItem(0, i);
				paf::ui::CheckBox *cb = NULL;
				if (item->FindChild(paf::IDParam(RCO_ID_CHECKBOX), 0) != NULL) {
					paf::ui::Widget *w = item->FindChild(
						paf::IDParam(RCO_ID_CHECKBOX), 0);
					if (w->IsInherit(paf::ui::CheckBox::TypeName()))
						cb = (paf::ui::CheckBox *)item->FindChild(
							paf::IDParam(RCO_ID_CHECKBOX), 0);
				}
				cb->SetCheck(!s_iduSelectAll, false);
			}
			paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_SELECT_ALL)));
			((paf::ui::Button *)widget)->SetString(label);
			s_iduSelectAll = false;
			execBtn->Disable(false);
		} else {
			SceUInt32 checkedCount = 0;
			for (SceUInt32 i = 0; i < cellNum; ++i) {
				paf::ui::ListItem *item = listView->GetListItem(0, i);
				paf::ui::CheckBox *cb = NULL;
				if (item->FindChild(paf::IDParam(RCO_ID_CHECKBOX), 0) != NULL) {
					paf::ui::Widget *w = item->FindChild(
						paf::IDParam(RCO_ID_CHECKBOX), 0);
					if (w->IsInherit(paf::ui::CheckBox::TypeName()))
						cb = (paf::ui::CheckBox *)item->FindChild(
							paf::IDParam(RCO_ID_CHECKBOX), 0);
				}
				if (cb->IsChecked())
					++checkedCount;
			}

			SceUInt32 activeCount = 0;
			BgdlTaskListItem bgdlItems[32];
			if (bgdlClientListTasksByState(32, -1, &activeCount, bgdlItems) != 0)
				activeCount = 0;

			SceUInt32 total = checkedCount + activeCount;
			for (SceUInt32 i = 0; i < cellNum; ++i) {
				paf::ui::ListItem *item = listView->GetListItem(0, i);
				paf::ui::CheckBox *cb = NULL;
				if (item->FindChild(paf::IDParam(RCO_ID_CHECKBOX), 0) != NULL) {
					paf::ui::Widget *w = item->FindChild(
						paf::IDParam(RCO_ID_CHECKBOX), 0);
					if (w->IsInherit(paf::ui::CheckBox::TypeName()))
						cb = (paf::ui::CheckBox *)item->FindChild(
							paf::IDParam(RCO_ID_CHECKBOX), 0);
				}
				if (total >= 32) {
					CommonGuiMessageDialogParam param(0);
					param.resourcePlugin = plugin;
					param.title.format = L"Cannot add any more contents.";
					param.defaultButton = 0;
					param.cancelButton = 0;
					param.handler = new IduSimpleDismissHandler();
					SceCommonGuiDialog_20B141F1(&param);
					listView->SetFocus(0, i, (paf::ui::ListView::FocusAlignType)0, NULL);
					break;
				}
				if (cb->IsChecked() != !s_iduSelectAll) {
					cb->SetCheck(!s_iduSelectAll, false);
					++total;
				}
			}

			paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_CLEAR_ALL)));
			((paf::ui::Button *)widget)->SetString(label);
			s_iduSelectAll = true;
			execBtn->Enable(false);
		}
		return SETTINGS_ERROR_HANDLED;
	}

	if (sce_paf_strcmp(elemId, "download_footer_exec") == 0) {
		paf::ui::Widget *sceneRoot = widget->m_scene;
		paf::ui::ListView *listView = NULL;
		if (sceneRoot->FindChild(paf::IDParam(RCO_ID_LIST_VIEW), 0) != NULL) {
			paf::ui::Widget *w = sceneRoot->FindChild(paf::IDParam(RCO_ID_LIST_VIEW), 0);
			if (w->IsInherit(paf::ui::ListView::TypeName()))
				listView = (paf::ui::ListView *)sceneRoot->FindChild(
					paf::IDParam(RCO_ID_LIST_VIEW), 0);
		}
		SceUInt32 cellNum = listView->GetCellNum(0);
		paf::Dir::Remove("ux0:shell/bgimage.bgd");

		const char **urls = (const char **)sce_paf_malloc((cellNum + 1) * sizeof(const char *));
		if (urls == NULL)
			return (SceInt32)0x80100800;

		SceUInt32 count = 0;
		for (SceUInt32 i = 0; i < cellNum; ++i) {
			if (s_iduIsHtmlList == 1) {
				paf::ui::ListItem *item = listView->GetListItem(0, i);
				paf::ui::CheckBox *cb = NULL;
				if (item->FindChild(paf::IDParam(RCO_ID_CHECKBOX), 0) != NULL) {
					paf::ui::Widget *w = item->FindChild(
						paf::IDParam(RCO_ID_CHECKBOX), 0);
					if (w->IsInherit(paf::ui::CheckBox::TypeName()))
						cb = (paf::ui::CheckBox *)item->FindChild(
							paf::IDParam(RCO_ID_CHECKBOX), 0);
				}
				if (!cb->IsChecked())
					continue;
			}
			urls[count++] = (*s_iduUrlList)[i].c_str();
		}

		paf::common::SharedPtr<paf::job::JobItem> job(
			(paf::job::JobItem *)(new IduDownloadBackJob(urls, count, "idu_settings_plugin")));
		s_iduJobQueue->Enqueue(job);
		sce_paf_free(urls);
		return SETTINGS_ERROR_HANDLED;
	}

	if (sce_paf_strcmp(elemId, "format_mc") == 0) {
		int mcRet = vshCheckMemoryCard(2);
		if (mcRet < 0) {
			CommonGuiMessageDialogParam param(mcRet);
			param.resourcePlugin = plugin;
			param.title.format = plugin->GetString(paf::IDParam(RCO_ID_MSG_NO_MEMORY_CARD));
			param.handler = new IduSimpleDismissHandler();
			SceCommonGuiDialog_20B141F1(&param);
			return 0;
		}
		paf::common::SharedPtr<paf::job::JobItem> job(
			(paf::job::JobItem *)(new IduFormatMcJob()));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}

	if (sce_paf_strncmp(elemId, "cleanup_mc", 10) == 0) {
		int mcRet = vshCheckMemoryCard(2);
		if (mcRet < 0) {
			CommonGuiMessageDialogParam param(mcRet);
			param.resourcePlugin = plugin;
			param.title.format = plugin->GetString(paf::IDParam(RCO_ID_MSG_NO_MEMORY_CARD));
			param.handler = new IduSimpleDismissHandler();
			SceCommonGuiDialog_20B141F1(&param);
			return 0;
		}
		bool isIdu = (sce_paf_strcmp(elemId, "cleanup_mc_idu") == 0);
		paf::common::SharedPtr<paf::job::JobItem> job(
			(paf::job::JobItem *)(new IduCleanupMcJob(isIdu)));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}

	if (sce_paf_strncmp(elemId, "check_mc", 8) == 0) {
		int mcRet = vshCheckMemoryCard(2);
		if (mcRet < 0) {
			CommonGuiMessageDialogParam param(mcRet);
			param.resourcePlugin = plugin;
			param.title.format = plugin->GetString(paf::IDParam(RCO_ID_MSG_NO_MEMORY_CARD));
			param.handler = new IduSimpleDismissHandler();
			SceCommonGuiDialog_20B141F1(&param);
			return 0;
		}
		bool isIdu = (sce_paf_strcmp(elemId, "check_mc_idu") == 0);
		paf::common::SharedPtr<paf::job::JobItem> job(
			(paf::job::JobItem *)(new IduCheckMcJob(isIdu)));
		paf::job::JobQueue::default_queue->Enqueue(job);
	}

	return 0;
}

/* 0x8104d3f2 */
static SceInt32 iduOnValueChanged(const char *elemId, const char *value)
{
	paf::Plugin::Find("idu_settings_plugin");
	if (sce_paf_strcmp(elemId, "id_sound_output_device") == 0)
		return sceAVConfigChangeReg(2, sce_paf_strcmp(value, "1") == 0);
	return 0;
}

struct IduSettingsPluginInterface {
	void (*onStartPageTransition)(const char *);
	void (*onPageActivate)(const char *);
	void (*onPageDeactivate)(const char *);
	SceInt32 (*onCheckVisible)(const char *, bool *);
	void (*onGetString)(void);
	void (*onPostCreate)(const char *, paf::ui::Widget *);
	SceInt32 (*onPress)(const char *, SceInt32, paf::ui::Widget *);
	SceInt32 (*onValueChanged)(const char *, const char *);
	void *reserved[4];
};

static IduSettingsPluginInterface s_iduInterface = {
	iduOnStartPageTransition,
	iduOnPageActivate,
	iduOnPageDeactivate,
	iduOnCheckVisible,
	NULL,
	iduOnPostCreate,
	iduOnPress,
	iduOnValueChanged,
	{ NULL, NULL, NULL, NULL }
};

} /* namespace */

/* 0x8104a01c */
void iduSettingsPluginInit(paf::Plugin *plugin)
{
	paf::job::JobQueue::Option opt;
	s_iduJobQueue = new paf::job::JobQueue("SceSettingsIduSettings", &opt);
	s_iduUrlList = new paf::vector<paf::string>();
	s_iduSelectAll = false;
	plugin->SetLocale(Locale_EN);
	s_savedCommonLocale = (Locale)paf::Framework::Instance()->GetCommonResourceLocale();
	paf::Framework::Instance()->SetCommonResourceLocale(Locale_EN);
	plugin->SetInterface(1, &s_iduInterface);
}

/* 0x8104a0d4 */
void iduSettingsPluginStop(paf::Plugin *plugin)
{
	(void)plugin;
	paf::Framework::Instance()->SetCommonResourceLocale(s_savedCommonLocale);
	if (s_iduJobQueue != NULL) {
		s_iduJobQueue->CancelAllItems();
		s_iduJobQueue->WaitEmpty();
		delete s_iduJobQueue;
		s_iduJobQueue = NULL;
	}
	if (s_iduUrlList != NULL) {
		delete s_iduUrlList;
		s_iduUrlList = NULL;
	}
	s_iduSelectAll = false;
}
