/*
 * SceSettings datetime_settings_plugin (0x810394a6..0x8103b44e CEX):
 * Plugin manager, page controllers (Main / Manual / Auto via Internet),
 * and NP status check job for automatic clock sync.
 */
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <framework.h>
#include <plugin.h>
#include <system/system.h>
#include <thread/thread.h>
#include <job/job.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/core/event.h>
#include <data_accessor/data_accessor.h>
#include <ui_manager/ui_manager.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <initialsetup_plugin/initialsetup_plugin.h>
#include <sysupchk.h>
#include "datetime_settings_plugin.h"

using namespace paf;

extern "C" {
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
int32_t SceNpManager_27112D01(void);
int32_t SceNpManager_375A8BC0(int32_t *reqId, int32_t flags);
int32_t SceNpManager_FAEA7A73(void);
int32_t SceNpManager_EB16514C(int32_t reqId);
int32_t SceNpManager_D1D191FB(int32_t reqId);
int32_t SceNpManager_96534006(int32_t reqId, int32_t *result);
}

namespace {

class DateTimeErrorDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~DateTimeErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
	}
};

/* 0x8127ff5c */
class DateTimeStatusCheckJob : public job::JobItem {
public:
	explicit DateTimeStatusCheckJob(DateTimeNetSyncClient *client)
		: job::JobItem("StatusCheckThread", NULL),
		  m_client(client)
	{
	}

	virtual ~DateTimeStatusCheckJob() {}

	/* 0x8103b3a4 */
	virtual int Run()
	{
		SceInt32 status = 0;
		SceInt32 reqId = m_client->m_reqId;
		while (!IsCanceled()) {
			status = SceNpManager_D1D191FB(reqId);
			if ((SceUInt32)status > 1u)
				break;
			thread::Sleep(100);
		}
		return status;
	}

	/* 0x8103b3d2 */
	virtual void Finish(int result)
	{
		if (result >= 0) {
			SceInt32 res = 0;
			SceNpManager_96534006(m_client->m_reqId, &res);
			if (res >= 0) {
				res = SceNpManager_FAEA7A73();
				m_client->finish(res);
			} else {
				if (IsCanceled())
					res = 0;
				SceNpManager_FAEA7A73();
				m_client->finish(res);
			}
		} else {
			SceNpManager_FAEA7A73();
			m_client->finish(result);
		}
	}

	DateTimeNetSyncClient *m_client;
};

static DateTimePluginManager *s_manager = NULL;

/* 0x8103954e */
void cbStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	s_manager->onStartPageTransition(pageId, type, page);
}

/* 0x81039566 */
void cbPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	s_manager->onPageActivate(pageId, type, page);
}

/* 0x8103957e */
void cbPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	s_manager->onPageDeactivate(pageId, type, page);
}

/* 0x81039596 */
SceInt32 cbCheckVisible(const char *elementId, bool *visible)
{
	return s_manager->onCheckVisible(elementId, visible);
}

/* 0x810395ae */
SceInt32 cbPreCreate(const char *elementId, Element *element)
{
	return s_manager->onPreCreate(elementId, element);
}

/* 0x810395c6 */
SceInt32 cbPostCreate(const char *elementId, ui::Widget *widget)
{
	return s_manager->onPostCreate(elementId, widget);
}

/* 0x810395de */
SceInt32 cbPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	return s_manager->onPress(elementId, newValue, widget);
}

/* 0x810395f6 */
SceInt32 cbPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	return s_manager->onPress2(elementId, newValue, widget);
}

static UIManagerCallbacks s_callbacks = {
	cbStartPageTransition,
	cbPageActivate,
	cbPageDeactivate,
	cbCheckVisible,
	cbPreCreate,
	cbPostCreate,
	cbPress,
	cbPress2,
	NULL
};

} /* anonymous namespace */

/* 0x81039610 */
DateTimePluginManager::DateTimePluginManager()
	: m_currentPage(0)
{
}

DateTimePluginManager::~DateTimePluginManager()
{
}

/* 0x8103961c */
void DateTimePluginManager::init(Plugin *plugin)
{
	(void)plugin;
	DateTimeSettingsModel *model = DateTimeSettingsModel::Instance();
	SceInt32 ret = model->LoadFromRegistry();
	if (ret != 0)
		return;

	m_pages.push_back(new DateTimeMainPage());
	m_pages.push_back(new DateTimeAutoPage());
	m_pages.push_back(new DateTimeManualPage());

	for (vector<DateTimePageBase *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		(*it)->init();
	}
}

/* 0x8103972c */
void DateTimePluginManager::term(Plugin *plugin)
{
	(void)plugin;
	for (vector<DateTimePageBase *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (*it != NULL) {
			(*it)->term();
			delete *it;
		}
	}
	m_pages.clear();
}

/* 0x8103977c */
void DateTimePluginManager::onStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	if (sce_paf_strcmp(pageId, "setting_list_datetime") == 0) {
		m_currentPage = 0;
	} else if (sce_paf_strcmp(pageId, "setting_list_datetime_settings") == 0 ||
		   sce_paf_strcmp(pageId, "setting_list_set_via_internet") == 0) {
		m_currentPage = 1;
	} else if (sce_paf_strcmp(pageId, "setting_list_set_manual") == 0) {
		m_currentPage = 2;
	} else {
		return;
	}
	m_pages.at(m_currentPage)->onStartPageTransition(pageId, type, page);
}

/* 0x81039814 */
void DateTimePluginManager::onPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	m_pages.at(m_currentPage)->onPageActivate(pageId, type, page);
}

/* 0x81039844 */
void DateTimePluginManager::onPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	m_pages.at(m_currentPage)->onPageDeactivate(pageId, type, page);
}

/* 0x81039874 */
SceInt32 DateTimePluginManager::onCheckVisible(const char *elementId, bool *visible)
{
	return m_pages.at(m_currentPage)->onCheckVisible(elementId, visible);
}

/* 0x8103989e */
SceInt32 DateTimePluginManager::onPreCreate(const char *elementId, Element *element)
{
	return m_pages.at(m_currentPage)->onPreCreate(elementId, element);
}

/* 0x810398c8 */
SceInt32 DateTimePluginManager::onPostCreate(const char *elementId, ui::Widget *widget)
{
	return m_pages.at(m_currentPage)->onPostCreate(elementId, widget);
}

/* 0x810398f2 */
SceInt32 DateTimePluginManager::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	return m_pages.at(m_currentPage)->onPress(elementId, newValue, widget);
}

/* 0x81039922 */
SceInt32 DateTimePluginManager::onPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	return m_pages.at(m_currentPage)->onPress2(elementId, newValue, widget);
}

/* 0x8103ad10 */
DateTimePageBase::DateTimePageBase()
{
}

DateTimePageBase::~DateTimePageBase()
{
}

/* 0x81039954 */
DateTimeManualPage::DateTimeManualPage()
{
}

/* 0x81039974 */
DateTimeManualPage::~DateTimeManualPage()
{
}

SceInt32 DateTimeManualPage::onCheckVisible(const char *elementId, bool *visible)
{
	(void)elementId;
	*visible = true;
	return 0;
}

/* 0x810399ee */
void DateTimeManualPage::buildSpinnerView(ui::Widget *parent)
{
	DateTimeSettingsModel *model = DateTimeSettingsModel::Instance();
	SceDateTime cur;
	sce_paf_memset(&cur, 0, sizeof(cur));
	cur.month = 1;
	cur.day = 1;
	model->GetCurrentDateTime(&cur);

	ui::Plane *plane = new ui::Plane(parent, NULL);
	math::v4 size(960.0f, 352.0f, 0.0f, 0.0f);
	plane->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	math::v4 color(0.0f, 0.0f, 0.0f, 0.0f);
	plane->SetColor(color, NULL, 0x10001, 0, 0.0f, NULL, NULL);

	Plugin *plugin = Plugin::Find("datetime_settings_plugin");
	DateTimeSettingParam param;
	param.dateTime = cur;
	param.mode = 0;
	param.dateFormat = model->GetDateFormat();
	param.timeFormat = model->GetTimeFormat();
	param.minYear = model->GetMinYear();
	param.maxYear = model->GetMaxYear();
	param.amText = plugin->GetString(IDParam("", 0xB43853C8u));
	param.pmText = plugin->GetString(IDParam("", 0x2701888Fu));
	param.plugin = plugin;
	param.parentPlane = plane;

	if (m_view.get() == NULL)
		m_view = common::SharedPtr<DateTimeSettingView>(new DateTimeSettingView());
	m_view->Build(param);
}

/* 0x81039d54 */
SceInt32 DateTimeManualPage::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "user_custom_set_manual") == 0) {
		buildSpinnerView(widget);
	} else if (sce_paf_strcmp(elementId, "set_manual_cancel_button") == 0) {
		ui::Button *btn = (widget != NULL && widget->IsInherit(ui::Button::TypeName()))
			? (ui::Button *)widget : NULL;
		wstring label(Framework::Instance()->GetCommonString(IDParam("", 0xADCD9ADFu)));
		btn->SetString(label);
		ui::WidgetSoundParam::Sound *sounds = NULL;
		uint32_t soundNum = 0;
		Plugin *plugin = Plugin::Find("datetime_settings_plugin");
		if (ScePafToplevel_DA3D4AF0(plugin, IDParam("", 0xC17D7980u), &sounds, &soundNum) == 0) {
			btn->m_sound_num = (uint8_t)soundNum;
			btn->m_sounds = sounds;
		}
	} else if (sce_paf_strcmp(elementId, "set_manual_ok_button") == 0) {
		ui::Button *btn = (widget != NULL && widget->IsInherit(ui::Button::TypeName()))
			? (ui::Button *)widget : NULL;
		wstring label(Framework::Instance()->GetCommonString(IDParam("", 0x805BECA6u)));
		btn->SetString(label);
		ui::WidgetSoundParam::Sound *sounds = NULL;
		uint32_t soundNum = 0;
		Plugin *plugin = Plugin::Find("datetime_settings_plugin");
		if (ScePafToplevel_DA3D4AF0(plugin, IDParam("", 0x20413274u), &sounds, &soundNum) == 0) {
			btn->m_sound_num = (uint8_t)soundNum;
			btn->m_sounds = sounds;
		}
	}
	return 0;
}

/* 0x8103a078 */
SceInt32 DateTimeManualPage::cancelView()
{
	if (m_view.get() != NULL) {
		m_view->Cancel();
		m_view.reset();
	}
	return 0;
}

/* 0x8103a0e0 */
SceInt32 DateTimeManualPage::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (m_view->IsBusy())
		return (SceInt32)0x8010084Cu;

	DateTimeSettingsModel::Instance();
	if (sce_paf_strcmp(elementId, "set_manual_cancel_button") == 0) {
		cancelView();
	} else if (sce_paf_strcmp(elementId, "set_manual_ok_button") == 0) {
		DateTimeSettingsModel *model = DateTimeSettingsModel::Instance();
		SceDateTime dt;
		sce_paf_memset(&dt, 0, sizeof(dt));
		dt.month = 1;
		dt.day = 1;
		m_view->GetSelectedDateTime(&dt);
		model->SetDateTime(&dt);
		cancelView();
	}
	return 0;
}

/* 0x8103a1c4 */
DateTimeMainPage::DateTimeMainPage()
{
}

/* 0x8103a1dc */
DateTimeMainPage::~DateTimeMainPage()
{
}

/* 0x8103a218 */
SceInt32 DateTimeMainPage::onCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "toggle_switch_auto_summer_time") == 0) {
		if (!DateTimeSettingsModel::Instance()->HasSummerTime())
			*visible = false;
	}
	return 0;
}

/* 0x8103a24c */
void DateTimeMainPage::formatTimezoneValueText(ui::Widget *textWidget)
{
	wstring str;
	textWidget->GetString(str);
	size_t pos = str.find(L' ');
	wstring sub = str.substr(0, pos);
	textWidget->SetString(sub);
	((ui::Text *)textWidget)->SetLayoutAttribute((graph::TextLayoutAttribute)0, 2);
}

/* 0x8103aa20 */
void DateTimeMainPage::onTimezoneTextLayout(SceInt32 eventId, ui::Handler *widget,
					    ui::Event *event, void *userData)
{
	(void)eventId;
	(void)userData;
	if (event == NULL)
		return;

	ui::Text *text = (ui::Text *)widget;
	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	if ((ScePafMisc_C51EF81D() & 1) != 0 && lineCount > 2) {
		float fontSize = 0.0f;
		text->GetStyleAttribute((graph::TextStyleAttribute)1, 0, fontSize);
		if (fontSize == 24.0f) {
			text->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
			text->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
			return;
		}
	}
	if (lineCount > 1)
		text->SetStyleAttribute((graph::TextStyleAttribute)1, 0, 0, false);
}

/* 0x8103a2f0 */
SceInt32 DateTimeMainPage::onPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "list_timezone") == 0) {
		ui::Widget *child = widget->FindChild(IDParam("", 0x4C5DFE96u), 0);
		ui::Text *text = (child != NULL && child->IsInherit(ui::Text::TypeName()))
			? (ui::Text *)child : NULL;
		formatTimezoneValueText(text);
		return 0;
	}

	size_t prefixLen = sce_paf_strlen("list_item_timezone_");
	if (sce_paf_strncmp(elementId, "list_item_timezone_", prefixLen) == 0) {
		ui::Button *btn = (widget != NULL && widget->IsInherit(ui::Button::TypeName()))
			? (ui::Button *)widget : NULL;
		wstring fullText;
		btn->GetString(fullText);
		wstring space(L" ");
		btn->SetString(space);

		ui::Widget *parent = btn->m_parent;
		Plugin *plugin = Plugin::Find("datetime_settings_plugin");
		Plugin::TemplateOpenParam tplParam;
		plugin->TemplateOpen(parent, IDParam("", 0x6DB62C84u), tplParam);

		ui::Widget *utcChild = parent->FindChild(IDParam("", 0xC661E594u), 0);
		ui::Text *utcText = (utcChild != NULL && utcChild->IsInherit(ui::Text::TypeName()))
			? (ui::Text *)utcChild : NULL;
		size_t sp = fullText.find(L' ');
		if (utcText != NULL) {
			wstring utcPart = fullText.substr(0, sp);
			utcText->SetString(utcPart);
		}

		ui::Widget *cityChild = parent->FindChild(IDParam("", 0x38D26AA6u), 0);
		ui::Text *cityText = (cityChild != NULL && cityChild->IsInherit(ui::Text::TypeName()))
			? (ui::Text *)cityChild : NULL;
		if (cityText != NULL) {
			wstring cityPart = fullText.substr(sp + 1, (size_t)-1);
			cityText->SetString(cityPart);
			cityText->AddEventListener(0x100004,
						   new ui::EventCBListener(onTimezoneTextLayout, this),
						   false);
		}
	}
	return 0;
}

/* 0x8103a924 */
SceInt32 DateTimeMainPage::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)widget;
	DateTimeSettingsModel *model = DateTimeSettingsModel::Instance();
	if (sce_paf_strcmp(elementId, "list_date_format") == 0) {
		model->SetDateFormat(sce_paf_atoi(newValue));
	} else if (sce_paf_strcmp(elementId, "list_time_format") == 0) {
		model->SetTimeFormat(sce_paf_atoi(newValue));
	} else if (sce_paf_strcmp(elementId, "list_timezone") == 0) {
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		SceInt32 ret = accessor->setInt("/CONFIG/DATE/auto_summer_time", 1);
		if (ret != 0)
			return ret;
		model->SetTimeZone(sce_paf_atoi(newValue));
		UIManager::reloadElement("toggle_switch_auto_summer_time", true);
	} else if (sce_paf_strcmp(elementId, "toggle_switch_auto_summer_time") == 0) {
		model->SetAutoSummerTime(sce_paf_atoi(newValue));
	}
	return 0;
}

/* 0x8103a9e2 */
SceInt32 DateTimeMainPage::onPress2(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)newValue;
	if (sce_paf_strcmp(elementId, "list_timezone") == 0) {
		ui::Text *text = (widget != NULL && widget->IsInherit(ui::Text::TypeName()))
			? (ui::Text *)widget : NULL;
		formatTimezoneValueText(text);
	}
	return 0;
}

/* 0x8103b10c */
DateTimeNetSyncClient::DateTimeNetSyncClient(DateTimeNetSyncListener *listener)
	: m_listener(listener),
	  m_reqId(0)
{
}

/* 0x8103b118 */
DateTimeNetSyncClient::~DateTimeNetSyncClient()
{
}

/* 0x8103b170 */
SceInt32 DateTimeNetSyncClient::start()
{
	SceInt32 ret = SceNpManager_27112D01();
	if (ret != 0) {
		m_listener->onSyncComplete(ret);
		return 0;
	}
	ret = SceNpManager_375A8BC0(&m_reqId, 96);
	if (ret != 0) {
		SceNpManager_FAEA7A73();
		m_listener->onSyncComplete(ret);
		return 0;
	}
	m_job = common::SharedPtr<job::JobItem>(new DateTimeStatusCheckJob(this));
	return job::JobQueue::default_queue->Enqueue(m_job);
}

/* 0x8103b2ea */
SceInt32 DateTimeNetSyncClient::cancel()
{
	m_job->Cancel();
	return SceNpManager_EB16514C(m_reqId);
}

/* 0x8103b2fe */
void DateTimeNetSyncClient::finish(SceInt32 result)
{
	m_job.reset();
	m_listener->onSyncComplete(result);
}

/* 0x8103ad20 */
DateTimeNetSyncController::DateTimeNetSyncController()
	: m_client(NULL),
	  m_dialogId(0)
{
}

/* 0x8103ad34 */
DateTimeNetSyncController::~DateTimeNetSyncController()
{
	if (m_client != NULL)
		delete m_client;
}

/* 0x8103ad98 */
SceInt32 DateTimeNetSyncController::init()
{
	if (m_client == NULL)
		m_client = new DateTimeNetSyncClient(this);
	return 0;
}

/* 0x8103adbe */
SceInt32 DateTimeNetSyncController::term()
{
	if (m_client != NULL) {
		delete m_client;
		m_client = NULL;
	}
	return 0;
}

/* 0x8103b0da */
SceInt32 DateTimeNetSyncController::onDialogOpen(SceInt32 dialogId, void *userData)
{
	(void)dialogId;
	DateTimeNetSyncController *self = (DateTimeNetSyncController *)userData;
	if (self != NULL)
		self->m_client->start();
	return 0;
}

/* 0x8103b0e8 */
void DateTimeNetSyncController::onDialogCancel(SceInt32 dialogId, SceInt32 button, void *userData)
{
	(void)dialogId;
	(void)button;
	DateTimeNetSyncController *self = (DateTimeNetSyncController *)userData;
	if (self != NULL)
		self->m_client->cancel();
}

/* 0x8103b0f4 */
void DateTimeNetSyncController::onSysupchkDone(SceInt32 result, void *userData)
{
	(void)result;
	if (userData != NULL)
		Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
}

/* 0x8103addc */
SceInt32 DateTimeNetSyncController::startSync()
{
	Plugin *plugin = Plugin::Find("datetime_settings_plugin");
	wstring waitMsg(plugin->GetString(IDParam("", 0x632B6733u)));
	wstring title;
	m_dialogId = SceCommonGuiDialog_6CE14F66(plugin, title, waitMsg,
						 &SceCommonGuiDialog_F8B2D7E1,
						 onDialogCancel, this);
	SceCommonGuiDialog_B1BA8D9E(m_dialogId, onDialogOpen, this);
	return 0;
}

/* 0x8103af0e */
void DateTimeNetSyncController::onSyncComplete(SceInt32 result)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	if (result == 0)
		return;

	if (result == (SceInt32)0x80550412u) {
		ShellSysupchkParam param;
		param.caller = "datetime_settings_plugin";
		param.callback = onSysupchkDone;
		param.arg = this;
		param.checkMode = 1;
		param.dialogMode = 3;
		param.launchMode = 1;
		param.acceptedFlag = 0;

		ShellSysupchkInitParam initParam;
		initParam.SetParam(param);
		initParam.Load(NULL, 0);
	} else {
		Plugin *plugin = Plugin::Find("datetime_settings_plugin");
		CommonGuiMessageDialogParam param(result);
		SceCommonGuiDialog_A6422883(plugin, &param, new DateTimeErrorDialogHandler(), NULL);
	}
}

/* 0x8103aab8 */
DateTimeAutoPage::DateTimeAutoPage()
{
}

/* 0x8103aad8 */
DateTimeAutoPage::~DateTimeAutoPage()
{
}

/* 0x8103ab52 */
SceInt32 DateTimeAutoPage::init()
{
	if (m_controller.get() == NULL) {
		m_controller = common::SharedPtr<DateTimeNetSyncController>(
			new DateTimeNetSyncController());
		m_controller->init();
	}
	return 0;
}

/* 0x8103ac7c */
SceInt32 DateTimeAutoPage::term()
{
	if (m_controller.get() != NULL) {
		m_controller->term();
		m_controller.reset();
	}
	return 0;
}

SceInt32 DateTimeAutoPage::onCheckVisible(const char *elementId, bool *visible)
{
	(void)elementId;
	*visible = true;
	return 0;
}

/* 0x8103acec */
SceInt32 DateTimeAutoPage::onPress(const char *elementId, const char *newValue, ui::Widget *widget)
{
	(void)newValue;
	(void)widget;
	if (sce_paf_strcmp(elementId, "button_set_via_internet") == 0)
		m_controller->startSync();
	return 0;
}

/* 0x810394a6 */
void datetimeSettingsPluginInit(Plugin *plugin)
{
	if (s_manager == NULL)
		s_manager = new DateTimePluginManager();
	s_manager->init(plugin);
	plugin->SetInterface(1, &s_callbacks);
}

/* 0x810394ec */
void datetimeSettingsPluginStart(Plugin *plugin)
{
	(void)plugin;
}

/* 0x81039502 */
void datetimeSettingsPluginStop(Plugin *plugin)
{
	(void)plugin;
}

/* 0x81039518 */
void datetimeSettingsPluginExit(Plugin *plugin)
{
	if (s_manager != NULL) {
		s_manager->term(plugin);
		delete s_manager;
		s_manager = NULL;
	}
}
