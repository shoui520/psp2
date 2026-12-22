/*
 * SceSettings shared app_config infrastructure (0x8117f4bc..0x8118213a CEX):
 * Shared by location_settings_plugin, notification_settings_plugin, and
 * psn_settings_plugin for per-app settings list pages.
 */
#include "app_config_common.h"

#include <timer/timer.h>
#include <common/property_list.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <data_accessor/data_accessor.h>
#include <std/string.h>

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
}

using namespace paf;

namespace {
const char kAppConfigCellSourceTypeName[] = "app_config_cell_source";
const char kAppConfigVisualizerTypeName[] = "app_config_visualizer";
} /* namespace */

AppConfigContextBase *AppConfigContextBase::s_instance = NULL;

/* 0x8117f4bc */
AppConfigVisualizerFactory::AppConfigVisualizerFactory(Plugin *plugin)
	: m_plugin(plugin)
{
}

/* 0x8117f4d0 */
bool AppConfigCellSource::IsInherit(const char *type) const
{
	if (type == kAppConfigCellSourceTypeName)
		return true;
	return ui::filelist::CellSource::IsInherit(type);
}

/* 0x8117f4e8 */
const char *AppConfigCellSource::GetTypeName() const
{
	return kAppConfigCellSourceTypeName;
}

const char *AppConfigCellSource::TypeName()
{
	return kAppConfigCellSourceTypeName;
}

/* 0x8117f4f4 */
AppConfigCellSource::AppConfigCellSource(
	const common::SharedPtr<AppConfigVisualizerFactory> &factory)
	: m_titleIds()
	, m_dirty(false)
	, m_factory(factory)
	, m_loadJob()
	, m_callback(NULL)
	, m_userdata(NULL)
{
	m_titleIds.clear();
	m_loadJob.reset();
	m_callback = NULL;
	m_userdata = NULL;
}

/* 0x8117f5fe */
void AppConfigCellSource::cancelLoad()
{
	if (m_loadJob.get() != NULL) {
		m_loadJob->Cancel();
		m_loadJob.reset();
	}
	m_callback = NULL;
}

/* 0x8117f66a / 0x8117f78a */
AppConfigCellSource::~AppConfigCellSource()
{
	cancelLoad();
}

/* 0x8117f7a2 */
void AppConfigCellSource::startLoad(AppConfigLoadListCallback cb, void *userdata)
{
	cancelLoad();
	m_callback = cb;
	m_userdata = userdata;
	m_loadJob = common::SharedPtr<job::JobItem>(createLoadListJob());
	AppConfigContextBase::getInstance()->getJobQueue(1)->Enqueue(m_loadJob);
}

/* 0x8117f8ba */
void AppConfigCellSource::onLoadListFinished(int32_t result, const vector<string> &titleIds)
{
	m_titleIds.clear();
	for (size_t i = 0; i < titleIds.size(); ++i)
		m_titleIds.push_back(titleIds[i]);

	if (result != 0) {
		if (m_callback != NULL) {
			AppConfigLoadListCallback cb = m_callback;
			m_callback = NULL;
			cb(result, m_userdata);
		}
	} else {
		m_dirty = true;
	}
}

/* 0x8105c6cc */
bool AppConfigCellSource::IsDirty()
{
	return m_dirty;
}

/* 0x8117f9d4 */
void AppConfigCellSource::Update(ui::filelist::CellListAccessor &accessor)
{
	m_dirty = false;
	accessor.Delete(0, accessor.GetNum());
	if (!m_titleIds.empty())
		accessor.Insert(0, (int32_t)m_titleIds.size());
	if (m_callback != NULL) {
		AppConfigLoadListCallback cb = m_callback;
		m_callback = NULL;
		cb(0, m_userdata);
	}
}

/* 0x8105a2b8 */
int64_t AppConfigCellSource::GetID(int32_t index)
{
	return (int64_t)index;
}

/* 0x8117fa14 */
intrusive_ptr<ui::filelist::Visualizer> AppConfigCellSource::GetVisualizer(
	ui::filelist::VisualizerBindParam &param)
{
	if (m_factory.get() != NULL && (uint64_t)param.m_id < m_titleIds.size()) {
		string titleId = m_titleIds.at((uint32_t)param.m_id);
		return m_factory->createVisualizer(param.m_parent, titleId);
	}
	return ui::filelist::CellSource::GetVisualizer(param);
}

/* 0x8117fae6 */
math::v4 AppConfigCellSource::GetVisualSize()
{
	if (m_factory.get() != NULL)
		return m_factory->getVisualSize();
	return ui::filelist::CellSource::GetVisualSize();
}

/* 0x8117fafc */
AppConfigLoadListJob::AppConfigLoadListJob(AppConfigCellSource *source)
	: job::JobItem("AppConfigLoadList", NULL)
	, m_titleIds()
	, m_source(source)
{
}

/* 0x8117fb32 / 0x8117fb9a */
AppConfigLoadListJob::~AppConfigLoadListJob()
{
}

/* 0x8117fc06 */
void AppConfigLoadListJob::Finish(int32_t result)
{
	if (!IsCanceled())
		m_source->onLoadListFinished(result, m_titleIds);
}

/* 0x8117fc24 */
AppConfigContextBase::AppConfigContextBase()
	: m_contentStartControl(0)
	, m_browserStartControl(0)
{
	ui::filelist::Manager::InitParam initParam(string(""));
	ui::filelist::Manager::Initialize(initParam);
}

/* 0x8117fc9c / 0x8117fcb6 */
AppConfigContextBase::~AppConfigContextBase()
{
	ui::filelist::Manager::Finalize();
}

/* 0x8117fcd6 */
job::JobQueue *AppConfigContextBase::getJobQueue(int32_t queueType)
{
	ui::filelist::Manager::QueueType qType = ui::filelist::Manager::QUEUE_TYPE_NORMAL;
	if (queueType == 0)
		qType = ui::filelist::Manager::QUEUE_TYPE_FAST;
	else if (queueType == 2)
		qType = ui::filelist::Manager::QUEUE_TYPE_SLOW;
	return ui::filelist::Manager::GetJobQueue(qType);
}

/* 0x8117fcf8 */
void AppConfigContextBase::loadParentalConfig()
{
	DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
	int32_t val = 0;
	if (da->getInt("/CONFIG/SECURITY/PARENTAL/content_start_control", &val) != 0)
		val = 0;
	m_contentStartControl = val;

	int32_t browserVal = 0;
	if (da->getInt("/CONFIG/SECURITY/PARENTAL/browser_start_control", &browserVal) != 0)
		browserVal = 0;
	m_browserStartControl = browserVal;
}

/* 0x8105fde0 */
void AppConfigContextBase::destroyInstance()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

/* 0x8117fd68 */
bool AppConfigContextBase::isParentalRestricted(string titleId, int32_t parentalLevel)
{
	if (titleId == string("NPXS10003") && m_browserStartControl != 0)
		return true;
	return (m_contentStartControl != 0 && m_contentStartControl < parentalLevel);
}

/* 0x8117fdfc */
bool AppConfigVisualizer::IsInherit(const char *type) const
{
	if (type == kAppConfigVisualizerTypeName)
		return true;
	return filelist::BasicVisualizer::IsInherit(type);
}

/* 0x8117fe14 */
const char *AppConfigVisualizer::GetTypeName() const
{
	return kAppConfigVisualizerTypeName;
}

const char *AppConfigVisualizer::TypeName()
{
	return kAppConfigVisualizerTypeName;
}

/* 0x8117fe20 */
AppConfigVisualizer::AppConfigVisualizer(ui::Widget *parent, Plugin *plugin, const string &titleId)
	: filelist::BasicVisualizer(parent, plugin, IDParam(0u), IDParam(0u))
	, m_titleId(titleId)
	, m_enabled(false)
	, m_restricted(false)
	, m_value(0)
	, m_parentWidget(parent)
	, m_infoJob()
	, m_iconJob()
	, m_hintText()
{
	m_hintText.assign(NULL, 0);
}

/* 0x8117ff5a / 0x81180062 */
AppConfigVisualizer::~AppConfigVisualizer()
{
}

/* 0x8118007a */
void AppConfigVisualizer::Start()
{
	updateEnabled(false);
	filelist::BasicVisualizer::Start();
}

/* 0x81118b46 */
void AppConfigVisualizer::Stop()
{
	filelist::BasicVisualizer::Stop();
}

/* 0x8118008e */
void AppConfigVisualizer::updateEnabled(bool animate)
{
	m_enabled = true;
	applyEnabledState(!m_restricted, animate);
}

/* 0x811800ac */
ui::Text *AppConfigVisualizer::findTitleText()
{
	if (GetListItem()->FindChild(IDParam(string("menuitem_title")), 0) != NULL &&
	    GetListItem()->FindChild(IDParam(string("menuitem_title")), 0)
		    ->IsInherit(ui::Text::TypeName())) {
		return static_cast<ui::Text *>(
			GetListItem()->FindChild(IDParam(string("menuitem_title")), 0));
	}
	return NULL;
}

/* 0x8118027e */
wstring AppConfigVisualizer::getTitleText()
{
	wstring text(L"");
	ui::Text *w = findTitleText();
	if (w != NULL)
		w->GetString(text);
	return text;
}

/* 0x811802c0 */
void AppConfigVisualizer::onInfoLoaded(int32_t result, const AppConfigItemData &data)
{
	(void)result;
	(void)data;
	m_infoJob.reset();
	updateEnabled(false);
}

/* 0x81180328 */
void AppConfigVisualizer::onIconLoaded()
{
	m_iconJob.reset();
}

/* 0x81180384 */
ui::Button *AppConfigVisualizer::findButton()
{
	if (GetListItem()->FindChild(IDParam(string("menuitem_button")), 0) != NULL &&
	    GetListItem()->FindChild(IDParam(string("menuitem_button")), 0)
		    ->IsInherit(ui::Button::TypeName())) {
		return static_cast<ui::Button *>(
			GetListItem()->FindChild(IDParam(string("menuitem_button")), 0));
	}
	return NULL;
}

/* 0x81180556 */
ui::CheckBox *AppConfigVisualizer::findCheckBox()
{
	if (GetListItem()->FindChild(IDParam(string("menuitem_checkbox")), 0) != NULL &&
	    GetListItem()->FindChild(IDParam(string("menuitem_checkbox")), 0)
		    ->IsInherit(ui::CheckBox::TypeName())) {
		return static_cast<ui::CheckBox *>(
			GetListItem()->FindChild(IDParam(string("menuitem_checkbox")), 0));
	}
	return NULL;
}

/* 0x81180728 */
ui::Button *AppConfigVisualizer::findHintButton()
{
	if (GetListItem()->FindChild(IDParam(string("menuitem_hint")), 0) != NULL &&
	    GetListItem()->FindChild(IDParam(string("menuitem_hint")), 0)
		    ->IsInherit(ui::Button::TypeName())) {
		return static_cast<ui::Button *>(
			GetListItem()->FindChild(IDParam(string("menuitem_hint")), 0));
	}
	return NULL;
}

/* 0x811808fa */
void AppConfigVisualizer::cancelIconLoad()
{
	if (m_iconJob.get() != NULL) {
		m_iconJob->Cancel();
		m_iconJob.reset();
	}
}

/* 0x81180962 */
void AppConfigVisualizer::cancelInfoLoad()
{
	if (m_infoJob.get() != NULL) {
		m_infoJob->Cancel();
		m_infoJob.reset();
	}
}

/* 0x811809ca */
void AppConfigVisualizer::cleanupCommon()
{
	cancelInfoLoad();
	cancelIconLoad();
	DeleteChildEventCallback(IDParam(string("menuitem_title")), 0x00100004,
				 onTitleEvent, this);
	ui::Button *hintBtn = findHintButton();
	if (hintBtn != NULL)
		hintBtn->DeleteEventCallback(0x10000008, onHintButtonEvent, this);
	ui::CheckBox *cb = findCheckBox();
	if (cb != NULL)
		cb->DeleteEventCallback(0x10000008, onCheckBoxEvent, this);
	ui::Button *btn = findButton();
	if (btn != NULL)
		btn->DeleteEventCallback(0x10000008, onButtonEvent, this);
}

/* 0x81180ae4 */
void AppConfigVisualizer::setWidgetsEnabled(bool enabled, bool animate)
{
	ui::ListItem *item = GetListItem();
	ui::Button *btn = findButton();
	ui::Button *hintBtn = findHintButton();
	ui::CheckBox *cb = findCheckBox();

	math::v4 titleColor;
	float metaAlpha;
	if (enabled) {
		if (btn != NULL)
			btn->Enable(false);
		if (hintBtn != NULL)
			hintBtn->Enable(false);
		if (cb != NULL)
			cb->Enable(false);
		titleColor = math::v4(1.0f, 1.0f, 1.0f, 1.0f);
		metaAlpha = 1.0f;
	} else {
		math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		if (btn != NULL) {
			btn->SetDisableColor(white);
			btn->Disable(false);
		}
		if (hintBtn != NULL) {
			hintBtn->SetDisableColor(white);
			hintBtn->Disable(false);
		}
		if (cb != NULL) {
			cb->SetDisableColor(white);
			cb->Disable(false);
		}
		titleColor = math::v4(214.0f / 255.0f, 214.0f / 255.0f, 214.0f / 255.0f, 1.0f);
		metaAlpha = 0.7f;
	}

	Timer *alphaTimer = animate ? new Timer(200.0f) : NULL;
	item->SetMetaAlpha(metaAlpha, alphaTimer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	ui::Text *title = findTitleText();
	if (title != NULL) {
		Timer *colorTimer = animate ? new Timer(200.0f) : NULL;
		title->SetColor(titleColor, colorTimer, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	}
}

/* 0x81180d3a */
ui::Plane *AppConfigVisualizer::findIconPlane()
{
	if (GetListItem()->FindChild(IDParam(string("menuitem_icon")), 0) != NULL &&
	    GetListItem()->FindChild(IDParam(string("menuitem_icon")), 0)
		    ->IsInherit(ui::Plane::TypeName())) {
		return static_cast<ui::Plane *>(
			GetListItem()->FindChild(IDParam(string("menuitem_icon")), 0));
	}
	return NULL;
}

/* 0x81180f0c */
void AppConfigVisualizer::ensureAppIconSimple(float size)
{
	ui::Plane *iconPlane = findIconPlane();
	iconPlane->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	if (iconPlane->GetChild(0) == NULL ||
	    !iconPlane->GetChild(0)->IsInherit(ui::AppIconSimple::TypeName())) {
		ui::AppIconSimple *icon = new ui::AppIconSimple(iconPlane, NULL);
		math::v4 sz(size, size, 0.0f, 0.0f);
		icon->SetSize(sz);
		math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);
		icon->SetColor(white);
	}
}

/* 0x8118100a */
ui::AppIconSimple *AppConfigVisualizer::getAppIconSimple()
{
	if (findIconPlane()->GetChild(0) != NULL &&
	    findIconPlane()->GetChild(0)->IsInherit(ui::AppIconSimple::TypeName())) {
		return static_cast<ui::AppIconSimple *>(findIconPlane()->GetChild(0));
	}
	return NULL;
}

/* 0x81181050 */
void AppConfigVisualizer::setHintText(const wstring &hintText)
{
	m_hintText = hintText;
	ui::Button *hintBtn = findHintButton();
	ui::CheckBox *cb = findCheckBox();
	if (hintBtn != NULL) {
		hintBtn->AddEventListener(0x10000008,
					  new ui::EventCBListener(onHintButtonEvent, this), true);
		if (cb != NULL) {
			hintBtn->SetFocusInGroup(true);
			cb->SetFocusDirectionWidget(2, hintBtn);
			hintBtn->SetFocusDirectionWidget(3, cb);
		}
	}
}

/* 0x811810ec */
void AppConfigVisualizer::bindButton()
{
	ui::Button *btn = findButton();
	if (btn != NULL) {
		btn->AddEventListener(0x10000008,
				      new ui::EventCBListener(onButtonEvent, this), true);
	}
}

/* 0x81181144 */
void AppConfigVisualizer::bindCheckBox()
{
	ui::CheckBox *cb = findCheckBox();
	if (cb != NULL) {
		cb->AddEventListener(0x10000008,
				     new ui::EventCBListener(onCheckBoxEvent, this), true);
	}
}

/* 0x8118119c */
void AppConfigVisualizer::initTitle(float titleWidth)
{
	ui::ListItem *item = GetListItem();
	item->m_property_list.SetValue(IDParam(string("title_width")),
				       common::property_list::PropertyValue(titleWidth));

	ui::Text *title = findTitleText();
	scePafWidgetSetFontSize(title, 28.0f, graph::TextStyleAttribute_Point, 0, 0);
	title->SetAdjust(0, title->m_adjust_y, title->m_adjust_z);
	math::v4 sz = *title->GetSize(0);
	sz.set_x(titleWidth);
	title->SetSize(sz);
	title->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	DeleteChildEventCallback(IDParam(string("menuitem_title")), 0x00100004,
				 onTitleEvent, this);
	SetText(IDParam(string("menuitem_title")), wstring(L""), -1);

	bool multiline = false;
	findTitleText()->GetLayoutAttribute(graph::TextLayoutAttribute_WordWrap, multiline);
	if (multiline) {
		item->SetTextAutoScrollTarget(IDParam(0u));
		ScePafWidget_B93118F3(title, false);
	} else {
		item->SetTextAutoScrollTarget(IDParam(string("menuitem_title")));
		ScePafWidget_B93118F3(title, true);
	}
}

/* 0x81181560 */
void AppConfigVisualizer::setTitleText(const wstring &title)
{
	bool multiline = false;
	findTitleText()->GetLayoutAttribute(graph::TextLayoutAttribute_WordWrap, multiline);
	if (multiline) {
		SetText(IDParam(string("menuitem_title")), title, -1);
	} else {
		wstring singleLine = title;
		for (size_t i = 0; i < singleLine.size(); ++i) {
			if (singleLine[i] == L'\n')
				singleLine[i] = L' ';
		}
		SetText(IDParam(string("menuitem_title")), singleLine, -1);
	}

	if (findHintButton() != NULL) {
		ui::Text *t = findTitleText();
		t->SetAdjust(2, t->m_adjust_y, t->m_adjust_z);
	}

	AddChildEventCallback(IDParam(string("menuitem_title")), 0x00100004,
			      onTitleEvent, this);
}

/* 0x811817a0 */
void AppConfigVisualizer::enqueueInfoLoad()
{
	m_infoJob = common::SharedPtr<job::JobItem>(createInfoLoadJob());
	AppConfigContextBase::getInstance()->getJobQueue(1)->Enqueue(m_infoJob);
}

/* 0x811818aa */
void AppConfigVisualizer::enqueueIconLoad(const string &iconPath)
{
	m_iconJob = common::SharedPtr<job::JobItem>(
		new AppConfigIconLoadJob(findIconPlane(), iconPath, m_plugin->m_name.c_str(), this));
	AppConfigContextBase::getInstance()->getJobQueue(2)->Enqueue(m_iconJob);
}

/* 0x811819f6 */
void AppConfigVisualizer::enqueueSave()
{
	common::SharedPtr<job::JobItem> saveJob(createSaveJob());
	AppConfigContextBase::getInstance()->getJobQueue(1)->Enqueue(saveJob);
}

/* 0x81181ab2 */
void AppConfigVisualizer::onTitleTextChanged(ui::Text *text)
{
	float titleWidth = GetListItem()->m_property_list
				   .GetValue(IDParam(string("title_width")))
				   .m_float;
	float fontSize = 0.0f;
	text->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, fontSize);
	uint32_t adjustX = text->m_adjust_x;
	uint32_t lineCount = 0;
	if (text->GetLineCount(lineCount) == 0) {
		if (fontSize > 24.0f && lineCount >= 2) {
			scePafWidgetSetFontSize(text, 24.0f, graph::TextStyleAttribute_Point, 0, 0);
			if (adjustX == 2) {
				math::v4 sz = *text->GetSize(0);
				sz.set_x(titleWidth);
				text->SetSize(sz);
			}
		} else {
			text->SetMetaAlpha(1.0f, NULL, ui::Widget::ANIM_META_ALPHA,
					   0, 0.0f, NULL, NULL);
		}
	}
}

/* 0x81181c2e */
void AppConfigVisualizer::onTitleEvent(int32_t eventId, ui::Handler *handler,
				       ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	ui::Text *text = NULL;
	if (handler != NULL && static_cast<ui::Widget *>(handler)->IsInherit(ui::Text::TypeName()))
		text = static_cast<ui::Text *>(handler);
	static_cast<AppConfigVisualizer *>(userdata)->onTitleTextChanged(text);
}

/* 0x81181c58 */
void AppConfigVisualizer::showHintDialog()
{
	CommonGuiListDialogParam param;
	param.resourcePlugin = m_plugin;
	wstring title(L"");
	ui::Text *titleWidget = findTitleText();
	if (titleWidget != NULL)
		titleWidget->GetString(title);
	param.heading = title;
	SceCommonGuiDialog_D44D1EFB(&param, 0, 1, m_hintText);
	SceCommonGuiDialog_BACBA7F2(&param);
}

/* 0x81181d10 */
void AppConfigVisualizer::onHintButtonEvent(int32_t eventId, ui::Handler *handler,
					    ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (userdata != NULL)
		static_cast<AppConfigVisualizer *>(userdata)->showHintDialog();
}

/* 0x81181d1c */
void AppConfigVisualizer::onButtonEvent(int32_t eventId, ui::Handler *handler,
					ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (userdata != NULL)
		static_cast<AppConfigVisualizer *>(userdata)->onButtonPressed();
}

/* 0x81181d2a */
void AppConfigVisualizer::onCheckBoxEvent(int32_t eventId, ui::Handler *handler,
					  ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	if (userdata != NULL) {
		AppConfigVisualizer *self = static_cast<AppConfigVisualizer *>(userdata);
		ui::CheckBox *cb = self->findCheckBox();
		if (cb != NULL)
			self->onCheckBoxChanged(cb->IsChecked());
	}
}

/* 0x81181d4a */
AppConfigInfoLoadJob::AppConfigInfoLoadJob(AppConfigVisualizer *visualizer, const string &titleId)
	: job::JobItem("AppConfigInfoLoad", NULL)
	, m_visualizer(visualizer)
{
	m_data.titleId = titleId;
	m_data.titleName.assign(NULL, 0);
	m_data.iconPath.assign(NULL, 0);
	m_data.value = 0;
	m_data.restricted = false;
}

/* 0x81181e02 */
void AppConfigInfoLoadJob::Finish(int32_t result)
{
	if (!IsCanceled())
		m_visualizer->onInfoLoaded(result, m_data);
}

/* 0x81181e20 */
AppConfigSaveJob::AppConfigSaveJob(AppConfigVisualizer *visualizer,
				   const string &titleId,
				   int32_t value)
	: job::JobItem("AppConfigSave", NULL)
	, m_visualizer(visualizer)
{
	m_data.titleId = titleId;
	m_data.titleName.assign(NULL, 0);
	m_data.iconPath.assign(NULL, 0);
	m_data.restricted = false;
	m_data.value = value;
}

/* 0x81181ee6 */
void AppConfigSaveJob::Finish(int32_t result)
{
	if (!IsCanceled())
		m_visualizer->onSaveFinished(result);
}

/* 0x81181f00 */
void AppConfigIconLoadJob::Finish(int32_t result)
{
	ViewIconLoadJob::Finish(result);
	if (!IsCanceled())
		m_visualizer->onIconLoaded();
}

/* 0x81181f1c */
AppConfigPageBase::AppConfigPageBase(Plugin *plugin)
	: m_plugin(plugin)
{
}

/* 0x81181f30 */
AppConfigPageBase::~AppConfigPageBase()
{
}

/* 0x81181f40 */
AppConfigPageManager::AppConfigPageManager()
	: m_pages()
	, m_currentPageId()
{
	m_pages.clear();
	m_currentPageId.assign(NULL, 0);
}

/* 0x81181f8e */
void AppConfigPageManager::clear()
{
	for (map<string, AppConfigPageBase *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (it->second != NULL)
			delete it->second;
	}
	m_pages.clear();
}

/* 0x81181ffc */
AppConfigPageManager::~AppConfigPageManager()
{
	clear();
}

/* 0x810419dc */
void AppConfigPageManager::setCurrentPageId(const string &pageId)
{
	m_currentPageId = pageId;
}

/* 0x81182038 */
void AppConfigPageManager::registerPage(const string &pageId, AppConfigPageBase *page)
{
	m_pages.insert(pair<string, AppConfigPageBase *>(pageId, page));
}

/* 0x81182096 */
AppConfigPageBase *AppConfigPageManager::findPage(const string &pageId)
{
	map<string, AppConfigPageBase *>::iterator it = m_pages.find(pageId);
	if (it != m_pages.end())
		return it->second;
	return NULL;
}

/* 0x811820d2 */
AppConfigPageBase *AppConfigPageManager::currentPage()
{
	return findPage(m_currentPageId);
}
