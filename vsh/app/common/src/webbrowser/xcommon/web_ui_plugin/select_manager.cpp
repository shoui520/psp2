/*
 * SceWebUIPlugin: SelectUiManager, ExtensionFilterBase, CustomAlertDialog,
 * CallbackHolder, SelectPopupPage, DownloadProgressDialog, MultiSelectListDialog.
 */
#include "web_ui_plugin_internal.h"
#include <arm_neon.h>

using namespace paf;
using namespace paf::common;
using namespace paf::math;
using namespace paf::ui;

/* ========================================================================= */
/* WebSelectUiManager (0x81003f8c..0x81004587)                               */
/* ========================================================================= */

WebSelectUiManager::WebSelectUiManager(Plugin *plugin)
	: m_popupPage(plugin, IDParam(), Plugin::PageOpenParam()),
	  m_multiDialog(), m_model(), m_itemCount(0), m_isMulti(false),
	  m_title(), m_webMapView(NULL)
{
}

WebSelectUiManager::~WebSelectUiManager()
{
}

int WebSelectUiManager::OnInit(Plugin *plugin)
{
	(void)plugin;
	m_popupPage.AddListener(this);
	m_multiDialog.AddListener(this);
	return 0;
}

int WebSelectUiManager::OnSuspend(Plugin *plugin)
{
	(void)plugin;
	WebMultiSelectModel *model = new WebMultiSelectModel();
	m_model = intrusive_ptr<WebMultiSelectModel>(model, true);
	if (m_model.get() != NULL)
		m_model->Enable();
	return 0;
}

int WebSelectUiManager::CloseAll()
{
	m_popupPage.Close();
	m_multiDialog.Close();
	return 0;
}

int WebSelectUiManager::OnResume(Plugin *plugin)
{
	(void)plugin;
	m_popupPage.Close();
	m_multiDialog.Close();
	m_model = intrusive_ptr<WebMultiSelectModel>(NULL, true);
	return 0;
}

int WebSelectUiManager::OnTerm(Plugin *plugin)
{
	(void)plugin;
	m_popupPage.RemoveListener(this);
	m_multiDialog.RemoveListener(this);
	return 0;
}

int WebSelectUiManager::OpenSelect(int32_t kind, const WebMapViewSelectParam *param,
				   void *webMapView)
{
	int ret = WEB_UI_ERR_NOT_LOADED;

	m_webMapView = webMapView;
	m_isMulti = param->isMenu;
	m_popupPage.Close();
	m_multiDialog.Close();

	if (kind != 1)
		return ret;

	if (param->isMulti) {
		ret = sceSysmoduleIsLoadedInternal(0x8000000CU);
		if (ret == 0) {
			m_model->Clear();
			WebMultiSelectDialogParam dlgParam;
			int32_t rowIdx = 0;

			for (uint32_t g = 0; g < param->groupCount; ++g) {
				const WebMapViewSelectGroup &grp = param->groups[g];
				for (uint32_t o = 0; o < grp.optionCount; ++o) {
					const WebMapViewSelectOption &opt = grp.options[o];
					WebMultiSelectItem item;
					Utf8ToUtf16(opt.label, &item.label, 0);
					item.disabled = opt.disabled;
					if (opt.selected)
						m_model->Select(0, rowIdx);
					dlgParam.items.push_back(item);
					++rowIdx;
				}
			}

			m_itemCount = (int32_t)dlgParam.items.size();
			dlgParam.resourcePlugin = m_plugin;
			dlgParam.model = m_model;
			ret = m_multiDialog.OpenList(dlgParam);
		}
	} else {
		WebPopupListOption opt;
		vector<WebSelectItemEntry> items;
		int32_t idx = 0;

		for (uint32_t g = 0; g < param->groupCount; ++g) {
			const WebMapViewSelectGroup &grp = param->groups[g];
			for (uint32_t o = 0; o < grp.optionCount; ++o) {
				const WebMapViewSelectOption &srcOpt = grp.options[o];
				WebSelectItemEntry entry;
				Utf8ToUtf16(srcOpt.label, &entry.text, 0);
				entry.disabled = srcOpt.disabled;
				items.push_back(entry);
				if (srcOpt.selected)
					opt.initialIndex = idx;
				++idx;
			}
		}

		ret = m_popupPage.OpenWithItems(items, opt);
	}
	return ret;
}

void WebSelectUiManager::OnMultiListEvent(int32_t event, void *arg)
{
	switch (event) {
	case 0:
	case 2:
	case 4:
		if (m_webMapView != NULL)
			ScePafWebMapView_40B2CB4E(m_webMapView, -1, 0, 1);
		CloseAll();
		break;
	case 1:
	case 3:
	case 5:
		if (arg != NULL && m_webMapView != NULL) {
			for (int32_t i = 0; i < m_itemCount; ++i)
				ScePafWebMapView_40B2CB4E(m_webMapView, i, 0, 0);

			intrusive_ptr<WebMultiSelectModel> model = m_model;
			if (model.get() != NULL) {
				for (map<WebMultiSelectModel::Key, int32_t>::iterator it = model->m_selected.begin();
				     it != model->m_selected.end(); ++it) {
					ScePafWebMapView_40B2CB4E(m_webMapView, it->first.row, 1, 0);
				}
				ScePafWebMapView_40B2CB4E(m_webMapView, 0, 1, 1);
			}
		}
		break;
	default:
		break;
	}
}

void WebSelectUiManager::NotifySingleSelection(void *webMapView, int32_t index, uint8_t done)
{
	if (!m_isMulti) {
		ScePafWebMapView_55A064F2(webMapView, index);
	} else if (index >= 0) {
		ScePafWebMapView_40B2CB4E(webMapView, index, 1, done);
	}
}

void WebSelectUiManager::OnPopupEvent(int32_t event, int32_t *indexPtr)
{
	if (event == 5) {
		if (m_webMapView != NULL)
			NotifySingleSelection(m_webMapView, -1, 1);
		m_popupPage.Close();
	} else if (event == 4) {
		if (indexPtr != NULL && m_webMapView != NULL)
			NotifySingleSelection(m_webMapView, *indexPtr, 1);
	}
}

void WebSelectUiManager::OnEvent(WebEventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_popupPage)
		OnPopupEvent(event, (int32_t *)arg);
	else if (sender == &m_multiDialog)
		OnMultiListEvent(event, arg);
}

/* ========================================================================= */
/* WebExtensionFilterBase (0x81004588..0x81004793)                           */
/* ========================================================================= */

WebExtensionFilterBase::WebExtensionFilterBase() : m_rules(), m_extraRules()
{
}

WebExtensionFilterBase::~WebExtensionFilterBase()
{
}

int WebExtensionFilterBase::CheckMimeAndExtension(const string &filename, const string &mimeType)
{
	int ret = 0;
	int32_t dotPos = (int32_t)filename.rfind('.', string::npos);

	if (dotPos >= 0) {
		string ext = filename.substr((size_t)(dotPos + 1), string::npos);
		for (uint32_t i = 0; i < m_rules.size(); ++i) {
			if (sce_paf_strncasecmp(ext.c_str(), m_rules[i].extension.c_str(),
						ext.length()) == 0 &&
			    sce_paf_strncasecmp(mimeType.c_str(), m_rules[i].mimeType.c_str(),
						mimeType.length()) == 0) {
				ret = WEB_DL_ERR_TYPE_UNSUPPORTED;
			}
		}
	}
	return ret;
}

int WebExtensionFilterBase::CheckExtension(const string &filename, int32_t *outCategory)
{
	int ret = 0;
	int32_t dotPos = (int32_t)filename.rfind('.', string::npos);

	if (dotPos >= 0) {
		string ext = filename.substr((size_t)(dotPos + 1), string::npos);
		for (uint32_t i = 0; i < m_rules.size(); ++i) {
			if (sce_paf_strncasecmp(ext.c_str(), m_rules[i].extension.c_str(),
						ext.length()) == 0) {
				ret = WEB_UI_ERR_BLOCKED_EXT;
				*outCategory = m_rules[i].category;
			}
		}
	}
	return ret;
}

/* ========================================================================= */
/* WebCustomAlertDialog (0x81004794..0x81004859)                             */
/* ========================================================================= */

WebCustomAlertDialog::WebCustomAlertDialog() : WebGuiDialog(&SceCommonGuiDialog_92752DE2)
{
}

int WebCustomAlertDialog::OpenCustom(const WebCustomAlertParam &param)
{
	int dialogId = WebOpenCustomAlertGuiDialog(&param, ResultCB, this);
	if (dialogId >= 0) {
		m_dialogId = dialogId;
		return 0;
	}
	return dialogId;
}

int WebCustomAlertDialog::Close()
{
	return WebGuiDialog::Close();
}

void WebCustomAlertDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	int32_t decided = (button == 2) ? 0 : -1;
	if (IsOpen()) {
		if (CloseOnResult())
			Close();
		WebGuiDialogResult res(m_param.name, decided);
		Notify(decided == 0 ? 1 : 0, &res);
	}
}

/* ========================================================================= */
/* WebCallbackHolder & 3G limit helper (0x8100485a..0x8100490b)              */
/* ========================================================================= */

WebCallbackHolder::WebCallbackHolder()
	: m_openCb(NULL), m_openUserdata(NULL),
	  m_closeCb(NULL), m_closeUserdata(NULL), m_reserved(0)
{
}

WebCallbackHolder::~WebCallbackHolder()
{
}

void WebCallbackHolder::SetCloseCallback(WebUiNotifyCallback cb, void *userdata)
{
	m_closeCb = cb;
	m_closeUserdata = userdata;
}

int WebCallbackHolder::InvokeCallback(WebUiNotifyCallback cb, int32_t event,
				      void *userdata, int32_t arg)
{
	if (cb != NULL) {
		cb(event, userdata, arg);
		return 0;
	}
	return WEB_UI_ERR_INVALID_ARG;
}

void WebFormat3gLimitSize(string *outText)
{
	int64_t limit = 0;
	SceTelephonyUtil_68D0E38D(3, &limit);
	WebFormatByteSize(outText, limit);
}

/* ========================================================================= */
/* WebSelectPopupPage (0x8100490c..0x81004daf)                               */
/* ========================================================================= */

struct WebPopupTempItem {
	WebPopupTempItem() : id(""), label(), disabled(false) {}

	IDParam id;
	wstring label;
	bool disabled;
};

WebSelectPopupPage::WebSelectPopupPage(Plugin *plugin, const IDParam &id,
				       const Plugin::PageOpenParam &openParam)
	: WebPopupListPage(plugin, IDParam(WEB_RCO_PAGE_SELECT_POPUP), Plugin::PageOpenParam()),
	  m_items(), m_opt(), m_maxTextWidth(0.0f), m_fontSize(0.0f)
{
	(void)id;
	(void)openParam;
}

WebSelectPopupPage::~WebSelectPopupPage()
{
}

int WebSelectPopupPage::OpenWithItems(const vector<WebSelectItemEntry> &items,
				      const WebPopupListOption &opt)
{
	m_items = items;
	m_opt = opt;
	return WebPopupListPage::Open();
}

void WebSelectPopupPage::OnInit(int32_t type, Handler *self, Event *e)
{
	WebPopupListPage::OnInit(type, self, e);
	if (m_items.empty())
		return;

	vector<WebPopupTempItem> tempItems;
	for (uint32_t i = 0; i < m_items.size(); ++i) {
		WebPopupTempItem item;
		item.label = m_items[i].text;
		item.disabled = m_items[i].disabled;
		tempItems.push_back(item);
	}

	m_opt.bindArg = this;
	m_opt.bindCb = BindOptionRow;
	m_maxTextWidth = 70.0f;
	m_fontSize = 22.0f;
	ShowItems((int32_t)tempItems.size(), m_opt);
}

void WebSelectPopupPage::OnEvent(WebEventDispatcher *sender, int32_t event, void *arg)
{
	(void)sender;
	(void)event;
	(void)arg;
}

void WebSelectPopupPage::OnSelected(int32_t index)
{
	int32_t selected = index;

	if (selected < 0 || (uint32_t)selected >= m_items.size()) {
		NotifyPopup(5, NULL);
		Hide(0.0f);
	} else {
		NotifyPopup(4, &selected);
		Hide(0.0f);
	}
}

void WebSelectPopupPage::OnHidden()
{
	Close();
}

void WebSelectPopupPage::TextLayoutDoneCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	if (userdata != NULL)
		WebFitTextWidgetFontSize(type, self, e, userdata);
}

void WebSelectPopupPage::BindOptionRow(Widget *item, int32_t index, void *userdata)
{
	WebSelectPopupPage *page = (WebSelectPopupPage *)userdata;
	if (item == NULL || page == NULL)
		return;

	wstring text = page->m_items[index].text;
	item->SetString(wstring(L" "));

	Widget *parent = item->m_parent;
	if (parent == NULL)
		return;

	page->m_plugin->TemplateOpen(parent, IDParam(WEB_RCO_TMPL_SELECT_ITEM),
				     Plugin::TemplateOpenParam());

	Text *textWidget = NULL;
	Widget *child = parent->FindChild(IDParam(WEB_RCO_WIDGET_SELECT_TEXT), 0);
	if (child != NULL && child->IsInherit(Text::TypeName()))
		textWidget = (Text *)parent->FindChild(IDParam(WEB_RCO_WIDGET_SELECT_TEXT), 0);

	if (textWidget != NULL) {
		textWidget->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		textWidget->SetString(text);

		AdjustParam adjustParam(textWidget->m_adjust_param != NULL
					? *textWidget->m_adjust_param
					: ScePafWidget_BE1CEA2E);
		adjustParam.m_left_margin = page->m_maxTextWidth;
		adjustParam.m_right_margin = page->m_fontSize;
		ScePafWidget_B1C23134(textWidget, adjustParam);
		textWidget->AddEventCallback(0x00100004, TextLayoutDoneCB, page);
	}

	if (page->m_items[index].disabled && textWidget != NULL) {
		((ButtonBase *)item)->Disable(false);
		item->m_hit_detect_b_mode = 3;
		item->m_hit_detect_mode = 3;
		v4 curColor = textWidget->GetColor();
		v4 halfColor = curColor * 0.5f;
		textWidget->SetColor(halfColor, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	}
}

/* ========================================================================= */
/* WebDownloadProgressDialog (0x81004db0..0x8100506f)                        */
/* ========================================================================= */

WebDownloadProgressDialog::WebDownloadProgressDialog()
	: WebGuiDialog(&SceCommonGuiDialog_92752DE2), m_progressBar(NULL),
	  m_baseParam(), m_titleText(), m_fileNameText(), m_totalSize(0)
{
}

int WebDownloadProgressDialog::OpenProgress(const WebDownloadProgressParam &param)
{
	int dialogId = WebOpenDownloadProgressGuiDialog(&param, ResultCB, this);
	if (dialogId >= 0) {
		m_dialogId = dialogId;
		sce_paf_memcpy(&m_baseParam, &param, sizeof(m_baseParam));
		m_titleText = param.titleText;
		m_fileNameText = param.fileNameText;
		m_totalSize = param.totalSize;
		m_progressBar = SceCommonGuiDialog_8947FC23(m_dialogId, 18);
		return 0;
	}
	return dialogId;
}

int WebDownloadProgressDialog::Close()
{
	return WebGuiDialog::Close();
}

void WebDownloadProgressDialog::HideProgress()
{
	if (m_progressBar != NULL)
		m_progressBar->Hide(0xff, NULL, NULL, 0.0f);
	Widget *sizeText = SceCommonGuiDialog_8947FC23(m_dialogId, 23);
	if (sizeText != NULL)
		sizeText->Hide(0xff, NULL, NULL, 0.0f);
}

void WebDownloadProgressDialog::EnableCancel()
{
	Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, 12);
	if (btn != NULL)
		((ButtonBase *)btn)->Enable(false);
}

void WebDownloadProgressDialog::DisableCancel()
{
	Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, 12);
	if (btn != NULL)
		((ButtonBase *)btn)->Disable(false);
}

void WebDownloadProgressDialog::UpdateProgress(int64_t receivedBytes)
{
	if (m_progressBar == NULL)
		return;

	float pct = (float)((double)(uint64_t)receivedBytes / (double)(uint64_t)m_totalSize)
		    * 100.0f;
	((ProgressBar *)m_progressBar)->SetValue(pct, false, ProgressBar::BAR_FORE);
	Widget *sizeText = SceCommonGuiDialog_8947FC23(m_dialogId, 23);
	if (sizeText != NULL) {
		string totalStr;
		string recvStr;
		WebFormatByteSize(&totalStr, m_totalSize);
		WebFormatByteSize(&recvStr, receivedBytes);
		string joined = recvStr + string(" / ") + totalStr;
		wstring wideJoined;
		Utf8ToUtf16(joined, &wideJoined, 0);
		sizeText->SetString(wideJoined);
	}
}

void WebDownloadProgressDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	int32_t decided = (button == 2) ? 0 : -1;
	if (IsOpen()) {
		if (CloseOnResult())
			Close();
		WebGuiDialogResult res(m_param.name, decided);
		Notify(decided == 0 ? 1 : 0, &res);
	}
}

/* ========================================================================= */
/* WebMultiSelectListDialog (0x81005070..0x81005133)                         */
/* ========================================================================= */

WebMultiSelectListDialog::WebMultiSelectListDialog()
	: WebGuiDialog(&SceCommonGuiDialog_92752DE2)
{
}

int WebMultiSelectListDialog::OpenList(const WebMultiSelectDialogParam &param)
{
	int dialogId = WebOpenMultiSelectGuiDialog(&param, ResultCB, this);
	if (dialogId >= 0) {
		m_dialogId = dialogId;
		return 0;
	}
	return dialogId;
}

int WebMultiSelectListDialog::Close()
{
	return WebGuiDialog::Close();
}

void WebMultiSelectListDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	int32_t decided = (button == 2) ? 0 : -1;
	if (IsOpen()) {
		if (CloseOnResult())
			Close();
		WebGuiDialogResult res(m_param.name, decided);
		Notify(decided == 0 ? 1 : 0, &res);
	}
}
