/*
 * SceSettings datetime_settings_plugin (0x810394a6..0x8103b44e CEX):
 * Date & Time settings (Manual date/time spinner view, Time Zone & format
 * selection, and Set Automatically via Internet / NP status check).
 */
#ifndef SETTINGS_DATETIME_SETTINGS_PLUGIN_H
#define SETTINGS_DATETIME_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <element_types.h>
#include <ui_manager/ui_manager.h>

class DateTimeSettingView;

class DateTimeSettingsModel {
public:
	static DateTimeSettingsModel *Instance();
	~DateTimeSettingsModel();

	SceInt32 ApplyRtcConf();
	__attribute__((noinline)) const wchar_t *GetDateFormatString();
	const wchar_t *GetDateTimeFormatString(bool showSeconds);
	void FormatDateTime(const SceDateTime *dt, paf::wstring *out, bool showSeconds);
	__attribute__((noinline)) SceInt32 ApplyPafDateTimeFormat();
	SceInt32 SetDateFormat(SceInt32 fmt);
	SceInt32 SetTimeFormat(SceInt32 fmt);
	SceInt32 SetTimeZone(SceInt32 tz);
	SceInt32 SetAutoSummerTime(SceInt32 enable);
	bool HasSummerTime();
	SceInt32 GetDateFormat();
	SceInt32 GetTimeFormat();
	SceInt32 GetCurrentDateTime(SceDateTime *out);
	SceInt32 SetDateTime(const SceDateTime *dt);
	SceInt16 GetMinYear();
	SceInt16 GetMaxYear();
	SceInt32 LoadFromRegistry();

private:
	DateTimeSettingsModel()
		: m_dateFormat(0),
		  m_timeFormat(0),
		  m_timeZone(0),
		  m_autoSummerTime(0)
	{
	}

	SceInt32 m_dateFormat;
	SceInt32 m_timeFormat;
	SceInt32 m_timeZone;
	SceInt32 m_autoSummerTime;
};

class DateTimePageBase {
public:
	DateTimePageBase();
	virtual ~DateTimePageBase() = 0;

	virtual SceInt32 init() { return 0; }
	virtual SceInt32 term() { return 0; }
	virtual void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual void onPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible)
	{
		(void)elementId;
		(void)visible;
		return 0;
	}
	virtual SceInt32 onPreCreate(const char *elementId, Element *element)
	{
		(void)elementId;
		(void)element;
		return 0;
	}
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)widget;
		return 0;
	}
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)newValue;
		(void)widget;
		return 0;
	}
	virtual SceInt32 onPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)newValue;
		(void)widget;
		return 0;
	}
};

class DateTimeMainPage : public DateTimePageBase {
public:
	DateTimeMainPage();
	virtual ~DateTimeMainPage();

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	virtual SceInt32 onPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget);

	void formatTimezoneValueText(paf::ui::Widget *textWidget);
	static void onTimezoneTextLayout(SceInt32 eventId, paf::ui::Handler *widget,
					 paf::ui::Event *event, void *userData);
};

class DateTimeManualPage : public DateTimePageBase {
public:
	DateTimeManualPage();
	virtual ~DateTimeManualPage();

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);

	void buildSpinnerView(paf::ui::Widget *parent);
	SceInt32 cancelView();

	paf::common::SharedPtr<DateTimeSettingView> m_view;
};

class DateTimeNetSyncListener {
public:
	virtual ~DateTimeNetSyncListener() {}
	virtual void onSyncComplete(SceInt32 result) = 0;
};

class DateTimeNetSyncClient {
public:
	explicit DateTimeNetSyncClient(DateTimeNetSyncListener *listener);
	~DateTimeNetSyncClient();

	SceInt32 start();
	SceInt32 cancel();
	void finish(SceInt32 result);

	DateTimeNetSyncListener *m_listener;
	SceInt32 m_reqId;
	paf::common::SharedPtr<paf::job::JobItem> m_job;
};

class DateTimeNetSyncController : public DateTimeNetSyncListener {
public:
	DateTimeNetSyncController();
	virtual ~DateTimeNetSyncController();
	virtual void onSyncComplete(SceInt32 result);

	__attribute__((noinline)) SceInt32 init();
	__attribute__((noinline)) SceInt32 term();
	SceInt32 startSync();

	static SceInt32 onDialogOpen(SceInt32 dialogId, void *userData);
	static void onDialogCancel(SceInt32 dialogId, SceInt32 button, void *userData);
	static void onSysupchkDone(SceInt32 result, void *userData);

	DateTimeNetSyncClient *m_client;
	SceInt32 m_dialogId;
};

class DateTimeAutoPage : public DateTimePageBase {
public:
	DateTimeAutoPage();
	virtual ~DateTimeAutoPage();

	virtual SceInt32 init();
	virtual SceInt32 term();
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);

	paf::common::SharedPtr<DateTimeNetSyncController> m_controller;
};

class DateTimePluginManager {
public:
	__attribute__((noinline)) DateTimePluginManager();
	~DateTimePluginManager();

	__attribute__((noinline)) void init(paf::Plugin *plugin);
	__attribute__((noinline)) void term(paf::Plugin *plugin);
	__attribute__((noinline)) void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	__attribute__((noinline)) void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	__attribute__((noinline)) void onPageDeactivate(const char *pageId, SceInt32 type, paf::ui::Scene *page);
	__attribute__((noinline)) SceInt32 onCheckVisible(const char *elementId, bool *visible);
	__attribute__((noinline)) SceInt32 onPreCreate(const char *elementId, Element *element);
	__attribute__((noinline)) SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	__attribute__((noinline)) SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget);
	__attribute__((noinline)) SceInt32 onPress2(const char *elementId, const char *newValue, paf::ui::Widget *widget);

	paf::vector<DateTimePageBase *> m_pages;
	SceUInt16 m_currentPage;
};

/* Plugin entry points */
void datetimeSettingsPluginInit(paf::Plugin *plugin);
void datetimeSettingsPluginStart(paf::Plugin *plugin);
void datetimeSettingsPluginStop(paf::Plugin *plugin);
void datetimeSettingsPluginExit(paf::Plugin *plugin);

#endif /* SETTINGS_DATETIME_SETTINGS_PLUGIN_H */
