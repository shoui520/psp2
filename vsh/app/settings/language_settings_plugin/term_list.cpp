#include "term_list.h"
#include "term_edit.h"
#include "language_settings_handler.h"
#include <std/string.h>
#include <std/stdlib.h>
#include <kernel/processmgr.h>
#include <power.h>
#include <shell_util.h>
#include <plugin.h>
#include <timer/timer.h>
#include <thread/thread.h>
#include <graphics/drawobj/draw_obj.h>
#include <widget/w_button.h>
#include <widget/w_scroll_view_base.h>
#include <ui_manager.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/shell/popup_list.h>
#include <vsh/cdlg/src/savedata_dialog/savedata_filelist.h>

extern "C" int scePowerCancelRequest(void);

#define RCO_ID_TEMPLATE_TERM_LIST		0xBD58F7A1u
#define RCO_ID_TERM_LIST_VIEW			0xC0B1EFB1u
#define RCO_ID_TERM_LIST_INFO			0xC79DFE2Fu
#define RCO_ID_MAIN_PAGE_BUTTON_BACK		0x4810335Bu
#define RCO_ID_OPTION_BUTTON			0x95110B01u
#define RCO_ID_TEMPLATE_OPTION_BUTTON		0x2EF44D83u
#define RCO_ID_MSG_SELECT_ALL			0x969EBB29u
#define RCO_ID_MSG_CLEAR_ALL			0x47611287u
#define RCO_ID_MSG_ERROR_OCCURRED		0xC51AA4A4u
#define RCO_ID_MSG_DELETE_TERM_CONF		0xC499B57Eu
#define RCO_ID_MSG_DELETE_SOME_FAILED		0x55820903u
#define RCO_ID_TEMPLATE_TERM_LIST_ITEM		0x1DF7B758u
#define RCO_ID_TERM_LIST_ITEM			0xDB3F8F73u
#define RCO_ID_TERM_LIST_ITEM_LABEL		0x4B1A007Eu
#define RCO_ID_TERM_LIST_ITEM_BUTTON		0x0DD6D65Au
#define RCO_ID_TERM_LIST_CHECKBOX_TEMPLATE	0x1CE8045Eu

#define SCE_IME_ERROR_DIC_DELETE_PARTIAL	((int)0x80100783)

const char *g_termListOkId = "term_list_ok";
const char *g_termListCancelId = "term_list_cancel";
const char *g_termListSelectAllId = "term_list_select_all";

static const SceUInt32 s_optionMenuMsgIds[2] = {
	0x331A021Du, /* msg_add_term */
	0xF1811D32u, /* msg_delete */
};

namespace {

class TermErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual void operator()(int dialogId, int result)
	{
		(void)result;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

class TermListVisualizer : public filelist::BasicVisualizer {
public:
	static const char *TypeName()
	{
		return "term_visualizer";
	}

	TermListVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, int index);

	virtual ~TermListVisualizer() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == TypeName())
			return true;
		return filelist::BasicVisualizer::IsInherit(type);
	}

	virtual const char *GetTypeName() const
	{
		return TypeName();
	}

	virtual void Stop()
	{
		PushCacheItem((SceUInt32)TypeName());
		filelist::BasicVisualizer::Stop();
	}

	virtual void OnCheckChanged(bool checked)
	{
		TermListPage::GetInstance()->onItemChecked(m_index, checked);
	}

	void updateCheckBox()
	{
		paf::ui::Widget *btn = m_listItem->FindChild(paf::IDParam(RCO_ID_TERM_LIST_ITEM_BUTTON), 0);
		filelist::CheckBoxStateParam cbParam;
		cbParam.templateId = paf::IDParam(RCO_ID_TERM_LIST_CHECKBOX_TEMPLATE);
		if (TermListPage::GetInstance()->getMode() == 1 && m_index >= 0) {
			if (TermDictManager::GetInstance()->getEntry(m_index).selected)
				SetCheckBoxState(1, cbParam);
			else
				SetCheckBoxState(0, cbParam);
			btn->m_hit_detect_b_mode = 3;
			btn->m_hit_detect_mode = 3;
		} else {
			SetCheckBoxState(-1, cbParam);
			btn->m_hit_detect_mode = 0;
			btn->m_hit_detect_b_mode = 0;
			btn->SetHitBox(1, paf::math::v4(120.0f, 0.0f, 0.0f, 0.0f),
				       paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		}
	}

	static void onItemButtonPress(int eventId, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData)
	{
		(void)handler;
		(void)event;
		TermListVisualizer *self = (TermListVisualizer *)userData;
		if (self != NULL && eventId == 0x10000008)
			TermListPage::GetInstance()->openEditPage(self->m_index);
	}

private:
	int m_index;
};

TermListVisualizer::TermListVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, int index)
	: filelist::BasicVisualizer(parent, plugin, paf::IDParam(), paf::IDParam()),
	  m_index(index)
{
	CreateOrPopCacheItem((SceUInt32)TypeName(), parent,
			     paf::IDParam(RCO_ID_TEMPLATE_TERM_LIST_ITEM),
			     paf::IDParam(RCO_ID_TERM_LIST_ITEM));
	TermEntry &entry = TermDictManager::GetInstance()->getEntry(m_index);
	SetText(paf::IDParam(RCO_ID_TERM_LIST_ITEM_LABEL), entry.tango, -1);
	AddChildEventCallback(paf::IDParam(RCO_ID_TERM_LIST_ITEM_BUTTON),
			      0x10000008, onItemButtonPress, this);
	updateCheckBox();
}

class TermListVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index)
	{
		paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
		paf::ui::filelist::Visualizer *vis = new TermListVisualizer(parent, plugin, index);
		return paf::intrusive_ptr<paf::ui::filelist::Visualizer>(vis);
	}

	virtual paf::math::v4 GetCellSize()
	{
		return paf::math::v4(80.0f, 80.0f, 80.0f, 80.0f);
	}
};

class TermListCellSource : public paf::ui::filelist::CellSource, public TermDictListener {
public:
	static const char *TypeName()
	{
		return "term_cell_source";
	}

	explicit TermListCellSource(const paf::common::SharedPtr<filelist::NullVisualizerFactory> &factory)
		: m_factory(factory),
		  m_dirty(false),
		  m_count(-1)
	{
	}

	virtual ~TermListCellSource() {}

	virtual bool IsInherit(const char *type) const
	{
		if (type == TypeName())
			return true;
		return paf::ui::filelist::CellSource::IsInherit(type);
	}

	virtual const char *GetTypeName() const
	{
		return TypeName();
	}

	virtual bool IsDirty()
	{
		return m_dirty;
	}

	virtual void Update(paf::ui::filelist::CellListAccessor &accessor)
	{
		m_dirty = false;
		if (m_count < 0) {
			accessor.Delete(0, accessor.GetNum());
		} else {
			if (m_count > 0) {
				accessor.Delete(0, accessor.GetNum());
				accessor.Insert(0, m_count);
			}
			int focusIdx = TermDictManager::GetInstance()->findLastEntry();
			if (focusIdx < 0)
				focusIdx = 0;
			TermListPage::GetInstance()->onListLoaded(m_count, focusIdx);
		}
	}

	virtual int64_t GetID(int32_t index)
	{
		return (int64_t)index;
	}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param)
	{
		if (m_factory.get() != NULL && param.m_id < (int64_t)m_count)
			return m_factory->CreateVisualizer(param.m_parent, (SceInt32)param.m_id);
		return paf::ui::filelist::CellSource::GetVisualizer(param);
	}

	virtual paf::math::v4 GetVisualSize()
	{
		if (m_factory.get() != NULL)
			return m_factory->GetCellSize();
		return paf::ui::filelist::CellSource::GetVisualSize();
	}

	virtual void onLoadComplete(int result)
	{
		m_count = TermDictManager::GetInstance()->getCount();
		if (result != 0) {
			TermListPage::GetInstance()->showLoadError(result);
		} else {
			m_dirty = true;
		}
	}

	void requestReload()
	{
		m_count = -1;
		m_dirty = true;
		TermDictManager::GetInstance()->loadWords(this);
	}

private:
	paf::common::SharedPtr<filelist::NullVisualizerFactory> m_factory;
	bool m_dirty;
	int m_count;
};

static void hideWidgetImmediate(paf::ui::Widget *w)
{
	w->Hide(0xFF, NULL, NULL, 0.0f);
}

static void showWidgetImmediate(paf::ui::Widget *w)
{
	w->Show(0xFF, NULL, NULL, 0.0f);
}

} /* namespace */

/* ---- TermOptionMenu ---- */

TermOptionMenu::TermOptionMenu()
	: m_callback(NULL),
	  m_userData(NULL),
	  m_button(NULL),
	  m_reserved(0)
{
}

TermOptionMenu::~TermOptionMenu()
{
}

void TermOptionMenu::clearItems()
{
	m_items.clear();
}

void TermOptionMenu::addItem(int itemId)
{
	m_items.push_back(itemId);
}

void TermOptionMenu::setVisible(bool visible, bool glow)
{
	if (visible) {
		ScePafWidget_44B22ACA(m_button, (paf::common::transition::Type)0xFF, 0.0f, 0, 0);
		m_button->AddEventCallback(0x10000008, onButtonPress, this);
		m_button->SetGlowAnim(glow ? 7 : 0, false);
	} else {
		ScePafWidget_F1176ACC(m_button, (paf::common::transition::Type)0xFF, 0.0f, 0, 0);
		m_button->DeleteEventCallback(0x10000008, NULL, NULL);
	}
}

void TermOptionMenu::init(paf::ui::Widget *parent)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(parent, paf::IDParam(RCO_ID_TEMPLATE_OPTION_BUTTON), openParam);

	paf::ui::Widget *child = parent->FindChild(paf::IDParam(RCO_ID_OPTION_BUTTON), 0);
	if (child != NULL && child->IsInherit(paf::ui::CornerButton::TypeName()))
		m_button = (paf::ui::CornerButton *)parent->FindChild(paf::IDParam(RCO_ID_OPTION_BUTTON), 0);
	else
		m_button = NULL;

	paf::graph::DrawObj *drawObj = m_button->GetDrawObj(0);
	paf::math::v4 color(0.0f, 0.82352942f, 0.039215688f, 0.94999999f);
	drawObj->SetColor(color);
	hideWidgetImmediate(m_button);
	setVisible(false, false);
}

void TermOptionMenu::show(bool glow)
{
	setVisible(true, glow);
}

void TermOptionMenu::hide()
{
	setVisible(false, false);
}

void TermOptionMenu::openPopup()
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	ShellPopupListParam param(3, plugin);
	param.minSize[0] = 132.0f;
	param.minSize[1] = 46.0f;
	param.maxSize[0] = 480.0f;
	param.maxSize[1] = 272.0f;
	param.padding[0] = 20.0f;
	param.padding[1] = 20.0f;
	param.anchor = m_button;
	param.anchorOffset[0] = 60.0f;
	param.SetCloseCallback(onPopupClose, this);

	param.texts.resize(m_items.size(), paf::wstring());
	for (unsigned int i = 0; i < m_items.size(); ++i) {
		const wchar_t *str = plugin->GetString(paf::IDParam(s_optionMenuMsgIds[m_items.at(i)]));
		if (str != NULL)
			param.texts.at(i) = str;
	}

	if (!param.texts.empty())
		shellPopupListOpen(&param, 0, 0);
}

void TermOptionMenu::onButtonPress(int eventId, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData)
{
	(void)handler;
	(void)event;
	TermOptionMenu *self = (TermOptionMenu *)userData;
	if (self != NULL && eventId == 0x10000008)
		self->openPopup();
}

void TermOptionMenu::onPopupClose(int result, void *userData)
{
	TermOptionMenu *self = (TermOptionMenu *)userData;
	if (self != NULL && result >= 0) {
		int itemId = self->m_items.at((unsigned int)result);
		if (self->m_callback != NULL)
			self->m_callback(itemId, self->m_userData);
	}
}

/* ---- TermListPage ---- */

TermListPage *TermListPage::s_instance = NULL;

TermListPage::~TermListPage()
{
	if (m_optionMenu != NULL) {
		delete m_optionMenu;
		m_optionMenu = NULL;
	}
	TermDictManager::Destroy();
}

void TermListPage::Create(const TermListParam *param)
{
	if (s_instance == NULL)
		s_instance = new TermListPage(param);
}

void TermListPage::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

TermListPage *TermListPage::GetInstance()
{
	return s_instance;
}

void TermListPage::onCreatePage(paf::ui::Widget *page)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::intrusive_ptr<filelist::BasicSegmentSource> segSource(new filelist::BasicSegmentSource());
	paf::common::SharedPtr<filelist::NullVisualizerFactory> factory(new TermListVisualizerFactory());
	paf::intrusive_ptr<TermListCellSource> cellSource(new TermListCellSource(factory));

	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(page, paf::IDParam(RCO_ID_TEMPLATE_TERM_LIST), openParam);

	paf::ui::Widget *listChild = page->FindChild(paf::IDParam(RCO_ID_TERM_LIST_VIEW), 0);
	if (listChild != NULL && listChild->IsInherit(paf::ui::FileList::TypeName()))
		m_fileList = (paf::ui::FileList *)page->FindChild(paf::IDParam(RCO_ID_TERM_LIST_VIEW), 0);
	else
		m_fileList = NULL;

	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> segPtr(segSource.get());
	m_fileList->SetSegmentSource(segPtr);
	m_fileList->AddEventCallback(0x100004, onWidgetLayoutEvent, NULL);

	paf::ui::Widget *infoChild = page->FindChild(paf::IDParam(RCO_ID_TERM_LIST_INFO), 0);
	if (infoChild != NULL && infoChild->IsInherit(paf::ui::Text::TypeName()))
		m_infoText = (paf::ui::Text *)page->FindChild(paf::IDParam(RCO_ID_TERM_LIST_INFO), 0);
	else
		m_infoText = NULL;

	m_infoText->AddEventCallback(0x100004, onWidgetLayoutEvent, NULL);
	m_infoText->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);

	hideWidgetImmediate(m_fileList);
	hideWidgetImmediate(m_infoText);

	m_fileList->SetHitBox(3, paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
			      paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	paf::math::v4 margin = m_fileList->m_vertical_bar_margin + paf::math::v4(0.0f, 80.0f, 0.0f, 0.0f);
	m_fileList->SetVerticalBarMargin(margin);

	paf::ui::filelist::SegmentListAccessor::OptionParam opt;
	paf::intrusive_ptr<paf::ui::filelist::CellSource> cellPtr(cellSource.get());
	segSource->InsertSegment(0, cellPtr, opt);

	m_optionMenu->init(page->m_parent);
	m_firstLoad = true;
	m_selectAllState = true;
}

void TermListPage::updateOptionMenu()
{
	if (m_mode != 0)
		return;

	int cellNum = m_fileList->GetCellNum(0);
	m_optionMenu->clearItems();
	m_optionMenu->addItem(0);
	if (cellNum > 0)
		m_optionMenu->addItem(1);
	m_optionMenu->show(false);
}

void TermListPage::hideOptionMenu()
{
	m_optionMenu->hide();
}

void TermListPage::reloadList()
{
	if (m_fileList == NULL || m_infoText == NULL)
		return;

	hideWidgetImmediate(m_fileList);
	hideWidgetImmediate(m_infoText);

	paf::intrusive_ptr<paf::ui::filelist::CellSource> src = m_fileList->GetCellSource(0);
	if (src.get() != NULL)
		((TermListCellSource *)src.get())->requestReload();
}

void TermListPage::openEditPage(int index)
{
	if (m_mode != 0)
		return;

	TermEditParam param;
	param.isJapanese = (m_langId == 15) ? 1 : 0;
	param.langId = m_langId;
	param.editIndex = index;
	TermEditBase::Create(&param);
	UIManager::open("language_settings_term_edit.xml", "term_edit_page", 0);
}

void TermListPage::updateDeleteFooter()
{
	paf::ui::Widget *parent = m_fileList->m_parent;
	paf::ui::Button *okBtn = NULL;
	paf::ui::Widget *okChild = parent->FindChild(paf::IDParam(g_termListOkId), 0);
	if (okChild != NULL && okChild->IsInherit(paf::ui::Button::TypeName()))
		okBtn = (paf::ui::Button *)parent->FindChild(paf::IDParam(g_termListOkId), 0);

	if (TermDictManager::GetInstance()->getSelectedCount() > 0) {
		if (okBtn != NULL)
			okBtn->Enable(false);
	} else {
		if (okBtn != NULL)
			okBtn->Disable(false);
	}

	paf::ui::Widget *cancelChild = parent->FindChild(paf::IDParam(g_termListCancelId), 0);
	if (cancelChild != NULL && cancelChild->IsInherit(paf::ui::Button::TypeName())) {
		paf::ui::Button *cancelBtn =
			(paf::ui::Button *)parent->FindChild(paf::IDParam(g_termListCancelId), 0);
		if (cancelBtn != NULL)
			cancelBtn->Enable(false);
	}

	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::ui::Button *selAllBtn = NULL;
	paf::ui::Widget *selAllChild = parent->FindChild(paf::IDParam(g_termListSelectAllId), 0);
	if (selAllChild != NULL && selAllChild->IsInherit(paf::ui::Button::TypeName()))
		selAllBtn = (paf::ui::Button *)parent->FindChild(paf::IDParam(g_termListSelectAllId), 0);

	if (TermDictManager::GetInstance()->getSelectedCount() ==
	    TermDictManager::GetInstance()->getCount()) {
		m_selectAllState = false;
		if (selAllBtn != NULL && plugin != NULL) {
			paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_CLEAR_ALL)));
			selAllBtn->SetString(label);
		}
	} else {
		m_selectAllState = true;
		if (selAllBtn != NULL && plugin != NULL) {
			paf::wstring label(plugin->GetString(paf::IDParam(RCO_ID_MSG_SELECT_ALL)));
			selAllBtn->SetString(label);
		}
	}
}

void TermListPage::onItemChecked(int index, bool checked)
{
	TermDictManager::GetInstance()->getEntry(index).selected = checked;
	updateDeleteFooter();
}

void TermListPage::updateFocusNavigation(int count)
{
	paf::ui::Widget *parent = m_fileList->m_parent;
	paf::ui::Widget *backBtn = parent->FindChild(paf::IDParam(RCO_ID_MAIN_PAGE_BUTTON_BACK), 0);
	paf::ui::Widget *optBtn = parent->FindChild(paf::IDParam(RCO_ID_OPTION_BUTTON), 0);
	if (backBtn == NULL || optBtn == NULL)
		return;

	if (count > 0) {
		backBtn->SetFocusDirection(3, paf::IDParam(RCO_ID_TERM_LIST_VIEW));
		backBtn->SetFocusDirection(0, paf::IDParam(RCO_ID_TERM_LIST_VIEW));
		optBtn->SetFocusDirection(2, paf::IDParam(RCO_ID_TERM_LIST_VIEW));
		optBtn->SetFocusDirection(0, paf::IDParam(RCO_ID_TERM_LIST_VIEW));
	} else {
		backBtn->SetFocusDirection(3, paf::IDParam(RCO_ID_OPTION_BUTTON));
		backBtn->SetFocusDirection(0, paf::IDParam(RCO_ID_MAIN_PAGE_BUTTON_BACK));
		optBtn->SetFocusDirection(2, paf::IDParam(RCO_ID_MAIN_PAGE_BUTTON_BACK));
		optBtn->SetFocusDirection(0, paf::IDParam(RCO_ID_OPTION_BUTTON));
		optBtn->SetFocus(0);
	}
}

void TermListPage::onListLoaded(int count, int focusIndex)
{
	(void)focusIndex;
	if (count > 0) {
		showWidgetImmediate(m_fileList);
		hideWidgetImmediate(m_infoText);
	} else {
		hideWidgetImmediate(m_fileList);
		showWidgetImmediate(m_infoText);
	}
	updateFocusNavigation(count);

	bool glow = m_firstLoad;
	m_optionMenu->clearItems();
	m_optionMenu->addItem(0);
	if (count > 0) {
		m_optionMenu->addItem(1);
		m_optionMenu->show(false);
	} else {
		m_optionMenu->show(glow);
	}
	m_firstLoad = false;
}

void TermListPage::showLoadError(int errorCode)
{
	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	CommonGuiMessageDialogParam param(errorCode);
	param.messageId = RCO_ID_MSG_ERROR_OCCURRED;
	SceCommonGuiDialog_A6422883(plugin, &param, new TermErrorDialogHandler(), 0);
	onListLoaded(0, 0);
}

void TermListPage::refreshVisualizers()
{
	int num = m_fileList->GetGeneratedNum();
	for (int i = 0; i < num; ++i) {
		paf::ui::listview::ListPos pos = m_fileList->GetGeneratedPos(i);
		paf::ui::ListItem *item = m_fileList->GetListItem(pos.m_segment, pos.m_cell);
		if (item != NULL) {
			paf::intrusive_ptr<paf::ui::filelist::Visualizer> vis =
				paf::ui::filelist::GetVisualizer(item);
			if (vis.get() != NULL && vis->IsInherit(TermListVisualizer::TypeName()))
				((TermListVisualizer *)vis.get())->updateCheckBox();
		}
	}
}

void TermListPage::updateModeUI()
{
	refreshVisualizers();
	((paf::ui::Widget *)m_fileList)->SetFocus((paf::ui::Widget::SetFocusInfo *)NULL);

	if (m_mode == 1) {
		UIManager::showFooter();
		m_optionMenu->hide();
		paf::math::v4 size = paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f) -
				     paf::math::v4(0.0f, 64.0f, 0.0f, 0.0f);
		m_fileList->m_parent->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		paf::math::v2 focus = m_fileList->GetViewFocus() + paf::math::v2(0.0f, 32.0f);
		m_fileList->SetViewFocus(focus, NULL, true, true);
		m_fileList->SetHitBox(3, paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
				      paf::math::v4(0.0f, -32.0f, 0.0f, 0.0f));
		paf::math::v4 margin = m_fileList->m_vertical_bar_margin -
				       paf::math::v4(0.0f, 80.0f, 0.0f, 0.0f);
		m_fileList->SetVerticalBarMargin(margin);
	} else {
		UIManager::showBackButton();
		int cellNum = m_fileList->GetCellNum(0);
		m_optionMenu->clearItems();
		m_optionMenu->addItem(0);
		if (cellNum > 0)
			m_optionMenu->addItem(1);
		m_optionMenu->show(false);
		paf::math::v4 size(960.0f, 448.0f, 0.0f, 0.0f);
		m_fileList->m_parent->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		paf::math::v2 focus = m_fileList->GetViewFocus() - paf::math::v2(0.0f, 32.0f);
		m_fileList->SetViewFocus(focus, NULL, true, true);
		m_fileList->SetHitBox(3, paf::math::v4(960.0f, 448.0f, 0.0f, 0.0f),
				      paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		paf::math::v4 margin = m_fileList->m_vertical_bar_margin +
				       paf::math::v4(0.0f, 80.0f, 0.0f, 0.0f);
		m_fileList->SetVerticalBarMargin(margin);
	}
}

void TermListPage::disableDeleteFooter()
{
	paf::ui::Widget *parent = m_fileList->m_parent;
	paf::ui::Button *okBtn = NULL;
	paf::ui::Widget *okChild = parent->FindChild(paf::IDParam(g_termListOkId), 0);
	if (okChild != NULL && okChild->IsInherit(paf::ui::Button::TypeName()))
		okBtn = (paf::ui::Button *)parent->FindChild(paf::IDParam(g_termListOkId), 0);

	paf::ui::Button *cancelBtn = NULL;
	paf::ui::Widget *cancelChild = parent->FindChild(paf::IDParam(g_termListCancelId), 0);
	if (cancelChild != NULL && cancelChild->IsInherit(paf::ui::Button::TypeName()))
		cancelBtn = (paf::ui::Button *)parent->FindChild(paf::IDParam(g_termListCancelId), 0);

	if (okBtn != NULL)
		okBtn->Disable(false);
	if (cancelBtn != NULL)
		cancelBtn->Disable(false);
}

void TermListPage::onDeleteCancel()
{
	if (m_mode != 1)
		return;

	disableDeleteFooter();
	m_mode = 0;
	updateModeUI();
}

void TermListPage::onDeleteOk()
{
	if (m_mode != 1)
		return;

	paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
	paf::wstring msg(plugin->GetString(paf::IDParam(RCO_ID_MSG_DELETE_TERM_CONF)));
	paf::wstring title;
	SceCommonGuiDialog_6CE14F66(plugin, title, msg,
				    &SceCommonGuiDialog_92752DE2,
				    onDeleteConfirmDialog, this);
}

void TermListPage::onSelectAll()
{
	if (m_mode != 1)
		return;

	if (m_selectAllState)
		TermDictManager::GetInstance()->selectAll();
	else
		TermDictManager::GetInstance()->clearAllSelected();
	refreshVisualizers();
	updateDeleteFooter();
}

void TermListPage::startDeleteJob()
{
	TermDictManager::GetInstance()->deleteSelectedWords(this);
	languageSettingsShowWaitDialog(onWaitDialogClosed, this, 1000.0f);
}

void TermListPage::onDeleteComplete(int result)
{
	languageSettingsCloseWaitDialog();
	if (result != 0) {
		paf::IDParam msgId(RCO_ID_MSG_ERROR_OCCURRED);
		CommonGuiMessageDialogParam param(result);
		if (result == SCE_IME_ERROR_DIC_DELETE_PARTIAL) {
			msgId = paf::IDParam(RCO_ID_MSG_DELETE_SOME_FAILED);
			param.defaultButton = 0;
			param.cancelButton = 0;
		}
		paf::Plugin *plugin = paf::Plugin::Find("language_settings_plugin");
		param.messageId = msgId.GetIDHash();
		SceCommonGuiDialog_A6422883(plugin, &param, new TermErrorDialogHandler(), 0);
	}
	reloadList();
	m_mode = 0;
	updateModeUI();
}

void TermListPage::onOptionMenuSelect(int itemId)
{
	if (itemId == 0) {
		TermEditParam param;
		param.isJapanese = (m_langId == 15) ? 1 : 0;
		param.langId = m_langId;
		param.editIndex = -1;
		TermEditBase::Create(&param);
		UIManager::open("language_settings_term_edit.xml", "term_edit_page", 0);
	} else if (itemId == 1) {
		if (m_mode != 1) {
			m_mode = 1;
			TermDictManager::GetInstance()->clearAllSelected();
			updateModeUI();
			updateDeleteFooter();
		}
	}
}

void TermListPage::onWidgetLayoutEvent(int eventId, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData)
{
	(void)event;
	(void)userData;
	paf::ui::Widget *w = (paf::ui::Widget *)handler;
	if (w->m_name.GetIDHash() == paf::IDParam("term_list_view").GetIDHash()) {
		if (s_instance != NULL)
			s_instance->reloadList();
		w->DeleteEventCallback(eventId, NULL, NULL);
	} else if (w->m_name.GetIDHash() == paf::IDParam("term_list_info").GetIDHash()) {
		if (w->GetSize(0)->extract_x() > 780.0f) {
			if (w != NULL && w->IsInherit(paf::ui::Text::TypeName())) {
				paf::ui::Text *txt = (paf::ui::Text *)w;
				txt->SetAdjust(0, txt->m_adjust_y, txt->m_adjust_z);
				paf::math::v4 sz = *txt->GetSize(0);
				sz.set_x(780.0f);
				txt->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
				txt->SetLayoutAttribute((paf::graph::TextLayoutAttribute)13, true);
			}
		} else {
			w->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			w->DeleteEventCallback(eventId, NULL, NULL);
		}
	}
}

void TermListPage::onDeleteConfirmDialog(int dialogId, int result, void *userData)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (result == 2 && userData != NULL) {
		TermListPage *self = (TermListPage *)userData;
		self->disableDeleteFooter();
		sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DEFAULT);
		sceShellUtilRegisterEventHandler(onShellUtilEvent, userData);
		sceShellUtilLock(5);
	}
}

void TermListPage::onWaitDialogClosed(void *userData)
{
	if (userData != NULL) {
		sceShellUtilUnlock(5);
		scePowerCancelRequest();
		sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DEFAULT);
	}
}

void TermListPage::onOptionMenuCallback(int itemId, void *userData)
{
	if (userData != NULL)
		((TermListPage *)userData)->onOptionMenuSelect(itemId);
}

static void startDeleteJobWrapper(void *userData)
{
	if (userData != NULL)
		((TermListPage *)userData)->startDeleteJob();
}

void TermListPage::onShellUtilEvent(int result, int event, int param, void *userData)
{
	(void)result;
	(void)param;
	if (event == 1) {
		paf::thread::CallQueue::main_thread_callqueue.Enqueue(
			"ShellUtilEventHandler",
			startDeleteJobWrapper,
			userData);
		sceShellUtilRegisterEventHandler(NULL, NULL);
	}
}
