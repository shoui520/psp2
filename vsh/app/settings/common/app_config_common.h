/*
 * SceSettings shared app_config infrastructure (0x8117f4bc..0x8118213a CEX):
 * Shared by location_settings_plugin, notification_settings_plugin, and
 * psn_settings_plugin for per-app settings list pages.
 */
#ifndef SETTINGS_COMMON_APP_CONFIG_COMMON_H
#define SETTINGS_COMMON_APP_CONFIG_COMMON_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <plugin.h>
#include <job/job.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <widget/w_button.h>
#include <widget/w_check_box.h>
#include <widget/w_plane.h>
#include <widget/w_appicon_simple.h>
#include <widget/w_file_list.h>
#include <element_types.h>
#include <appmgr.h>
#include <vsh/cdlg/src/savedata_dialog/savedata_filelist.h>
#include "view_icon_job.h"

class AppConfigCellSource;
class AppConfigVisualizer;
class AppConfigPageBase;

typedef void (*AppConfigLoadListCallback)(int32_t result, void *userdata);

/* 0x8128095c (4 slots) */
class AppConfigVisualizerFactory {
public:
	explicit AppConfigVisualizerFactory(paf::Plugin *plugin);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> createVisualizer(
		paf::ui::Widget *parent, paf::string titleId) = 0;
	virtual paf::math::v4 getVisualSize() = 0;
	virtual ~AppConfigVisualizerFactory() {}

	paf::Plugin *m_plugin;
};

/* 0x812933a4 (5 slots) */
class AppConfigLoadListJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) explicit AppConfigLoadListJob(AppConfigCellSource *source);
	virtual ~AppConfigLoadListJob();

	virtual int32_t Run() = 0;
	virtual void Finish(int32_t result);

	paf::vector<paf::string> m_titleIds;
	AppConfigCellSource *m_source;
};

/* 0x8129335c (16 slots) */
class AppConfigCellSource : public paf::ui::filelist::CellSource {
public:
	static const char *TypeName();

	__attribute__((noinline)) explicit AppConfigCellSource(
		const paf::common::SharedPtr<AppConfigVisualizerFactory> &factory);
	virtual ~AppConfigCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();
	virtual void startLoad(AppConfigLoadListCallback cb, void *userdata);
	virtual AppConfigLoadListJob *createLoadListJob() = 0;

	__attribute__((noinline)) void cancelLoad();
	__attribute__((noinline)) void onLoadListFinished(int32_t result,
							  paf::vector<paf::string> &titleIds);

	paf::vector<paf::string> m_titleIds;
	bool m_dirty;
	paf::common::SharedPtr<AppConfigVisualizerFactory> m_factory;
	paf::common::SharedPtr<paf::job::JobItem> m_loadJob;
	AppConfigLoadListCallback m_callback;
	void *m_userdata;
};

/* 0x812933c0 (3 slots) */
class AppConfigContextBase {
public:
	__attribute__((noinline)) AppConfigContextBase();
	virtual ~AppConfigContextBase();
	virtual void loadParentalConfig();

	__attribute__((noinline)) paf::job::JobQueue *getJobQueue(int32_t queueType);
	__attribute__((noinline)) bool isParentalRestricted(paf::string titleId,
							    int32_t parentalLevel);

	static AppConfigContextBase *s_instance;
	static AppConfigContextBase *getInstance();
	static __attribute__((noinline)) void destroyInstance();

	int32_t m_contentStartControl;
	int32_t m_browserStartControl;
};

/* 0x812933d4 (5 slots) */
struct AppConfigItemData {
	AppConfigItemData(paf::string id)
	{
		titleId = id;
		titleName = NULL;
		iconPath = NULL;
		value = 0;
		restricted = false;
	}

	paf::string titleId;
	paf::wstring titleName;
	paf::string iconPath;
	int32_t value;
	bool restricted;
};

class AppConfigInfoLoadJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) AppConfigInfoLoadJob(AppConfigVisualizer *visualizer,
						       const paf::string &titleId);
	virtual ~AppConfigInfoLoadJob() {}

	virtual int32_t Run() = 0;
	virtual void Finish(int32_t result);

	AppConfigVisualizer *m_visualizer;
	AppConfigItemData m_data;
};

/* 0x812933f0 (5 slots) */
class AppConfigSaveJob : public paf::job::JobItem {
public:
	__attribute__((noinline)) AppConfigSaveJob(AppConfigVisualizer *visualizer,
						   const paf::string &titleId,
						   int32_t value);
	virtual ~AppConfigSaveJob() {}

	virtual int32_t Run() = 0;
	virtual void Finish(int32_t result);

	AppConfigVisualizer *m_visualizer;
	AppConfigItemData m_data;
};

/* 0x8129340c (5 slots) */
class AppConfigIconLoadJob : public ViewIconLoadJob {
public:
	AppConfigIconLoadJob(paf::ui::Widget *parent,
			     const paf::string &iconPath,
			     const char *pluginName,
			     AppConfigVisualizer *visualizer)
		: ViewIconLoadJob(parent, iconPath, pluginName)
		, m_visualizer(visualizer)
	{
	}

	virtual ~AppConfigIconLoadJob() {}
	virtual void Finish(int32_t result);

	AppConfigVisualizer *m_visualizer;
};

/* 0x81293428 (23 slots) */
class AppConfigVisualizer : public filelist::BasicVisualizer {
public:
	static const char *TypeName();

	__attribute__((noinline)) AppConfigVisualizer(paf::ui::Widget *parent,
						      paf::Plugin *plugin,
						      const paf::string &titleId);
	virtual ~AppConfigVisualizer();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();

	virtual void updateEnabled(bool animate);
	virtual void onInfoLoaded(int32_t result, const AppConfigItemData &data);
	virtual void onSaveFinished(int32_t result) { (void)result; }
	virtual void onIconLoaded();
	virtual void applyEnabledState(bool enabled, bool animate) { (void)enabled; (void)animate; }
	virtual AppConfigInfoLoadJob *createInfoLoadJob() { return NULL; }
	virtual AppConfigSaveJob *createSaveJob() { return NULL; }
	virtual void onButtonPressed() {}
	virtual void onCheckBoxChanged(bool checked) { (void)checked; }

	/* the list item's widget of an ID */
	paf::ui::Widget *findItemWidget(const char *id)
	{
		return GetListItem()->FindChild(paf::IDParam(id), 0);
	}

	__attribute__((noinline)) paf::ui::Text *findTitleText();
	__attribute__((noinline)) paf::wstring getTitleText();
	__attribute__((noinline)) paf::ui::Button *findButton();
	__attribute__((noinline)) paf::ui::CheckBox *findCheckBox();
	__attribute__((noinline)) paf::ui::Button *findHintButton();
	__attribute__((noinline)) paf::ui::Plane *findIconPlane();
	__attribute__((noinline)) void cancelIconLoad();
	__attribute__((noinline)) void cancelInfoLoad();
	__attribute__((noinline)) void cleanupCommon();
	__attribute__((noinline)) void setWidgetsEnabled(bool enabled, bool animate);
	__attribute__((noinline)) void ensureAppIconSimple(float size);
	__attribute__((noinline)) paf::ui::AppIconSimple *getAppIconSimple();
	__attribute__((noinline)) void setHintText(const paf::wstring &hintText);
	__attribute__((noinline)) void bindButton();
	__attribute__((noinline)) void bindCheckBox();
	__attribute__((noinline)) void initTitle(float titleWidth);
	__attribute__((noinline)) void setTitleText(const paf::wstring &title);
	__attribute__((noinline)) void enqueueInfoLoad();
	__attribute__((noinline)) void enqueueIconLoad(const paf::string &iconPath);
	__attribute__((noinline)) void enqueueSave();
	__attribute__((noinline)) void onTitleTextChanged(paf::ui::Text *text);
	__attribute__((noinline)) void showHintDialog();

	static void onTitleEvent(int32_t eventId, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userdata);
	static void onHintButtonEvent(int32_t eventId, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userdata);
	static void onButtonEvent(int32_t eventId, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userdata);
	static void onCheckBoxEvent(int32_t eventId, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userdata);

	paf::string m_titleId;
	bool m_enabled;
	bool m_restricted;
	int32_t m_value;
	paf::ui::Widget *m_parentWidget;
	paf::common::SharedPtr<paf::job::JobItem> m_infoJob;
	paf::common::SharedPtr<paf::job::JobItem> m_iconJob;
	paf::wstring m_hintText;
};

/* 0x8129348c (13 slots) */
class AppConfigPageBase {
public:
	__attribute__((noinline)) explicit AppConfigPageBase(paf::Plugin *plugin);
	virtual ~AppConfigPageBase() = 0;

	virtual int32_t onGetValue(const char *elementId, char *outValue, uint32_t maxLen)
	{
		(void)elementId;
		(void)outValue;
		(void)maxLen;
		return 0;
	}
	virtual int32_t onSetValue(const char *elementId, const char *value)
	{
		(void)elementId;
		(void)value;
		return 0;
	}
	virtual void onPageInit(const char *pageId, int32_t type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual void onPageActivate(const char *pageId, int32_t type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual void onPageDeactivate(const char *pageId, int32_t type, paf::ui::Scene *page)
	{
		(void)pageId;
		(void)type;
		(void)page;
	}
	virtual int32_t onCheckVisible(const char *elementId, bool *visible)
	{
		(void)elementId;
		*visible = true;
		return 0;
	}
	virtual int32_t onPreCreate(const char *elementId, Element *element)
	{
		(void)elementId;
		(void)element;
		return 0;
	}
	virtual int32_t onPostCreate(const char *elementId, paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)widget;
		return 0;
	}
	virtual int32_t onPress(const char *elementId, const char *newValue,
				paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)newValue;
		(void)widget;
		return 0;
	}
	virtual int32_t onPostPress(const char *elementId, const char *newValue,
				    paf::ui::Widget *widget)
	{
		(void)elementId;
		(void)newValue;
		(void)widget;
		return 0;
	}
	virtual void onCustomEvent(SceAppMgrAppEvent *event) { (void)event; }

	paf::Plugin *m_plugin;
};

/* 0x81181f40..0x8118213a */
class AppConfigPageManager {
public:
	__attribute__((noinline)) AppConfigPageManager();
	__attribute__((noinline)) ~AppConfigPageManager();

	__attribute__((noinline)) void clear();
	__attribute__((noinline)) void setCurrentPageId(const paf::string &pageId);
	__attribute__((noinline)) void registerPage(const paf::string &pageId,
						    AppConfigPageBase *page);
	__attribute__((noinline)) AppConfigPageBase *findPage(const paf::string &pageId);
	__attribute__((noinline)) AppConfigPageBase *currentPage();

	paf::map<paf::string, AppConfigPageBase *> m_pages;
	paf::string m_currentPageId;
};

#endif /* SETTINGS_COMMON_APP_CONFIG_COMMON_H */
