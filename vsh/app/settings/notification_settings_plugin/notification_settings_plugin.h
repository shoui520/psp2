/*
 * SceSettings notification_settings_plugin (0x8105e43a..0x810617c6 CEX/TOOL):
 * Per-application, per-function, and global notification alert settings.
 */
#ifndef NOTIFICATION_SETTINGS_PLUGIN_H
#define NOTIFICATION_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <widget/w_file_list.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include "../common/app_config_common.h"

struct NotificationFuncEntry {
	const char *key;
	const char *titleMsgId;
	const char *iconTexId;
};

/* 0x81280c1c (3 slots, size 0x18) */
class NotificationSettingsContext : public AppConfigContextBase {
public:
	__attribute__((noinline)) NotificationSettingsContext();
	virtual ~NotificationSettingsContext();
	virtual void loadParentalConfig();

	static __attribute__((noinline)) void createInstance();
	static __attribute__((noinline)) NotificationSettingsContext *getInstance();

	__attribute__((noinline)) AppConfigPageManager *getPageManager() { return m_pageManager; }
	__attribute__((noinline)) bool isAlertEnabled() const;
	__attribute__((noinline)) void setAlertEnabled(bool enabled);
	__attribute__((noinline)) const NotificationFuncEntry *getFuncEntry(int32_t index) const;
	__attribute__((noinline)) const NotificationFuncEntry *findFuncEntry(
		const paf::string &key) const;

	AppInfoSClientG *m_appInfoClient;
	AppConfigPageManager *m_pageManager;
	bool m_alertEnabled;
};

class NotificationVisualizerBase;

/* 0x81280b28 (13 slots, size 0x18) */
class NotificationSettingsPage : public AppConfigPageBase {
public:
	__attribute__((noinline)) explicit NotificationSettingsPage(paf::Plugin *plugin);
	virtual ~NotificationSettingsPage();

	virtual void onPageInit(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual void onPageActivate(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual void onPageDeactivate(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual int32_t onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual int32_t onPress(const char *elementId, const char *newValue,
				paf::ui::Widget *widget);
	virtual void onCustomEvent(SceAppMgrAppEvent *event);

	__attribute__((noinline)) void showWaitDialog(bool transparent);
	__attribute__((noinline)) void startLoadList();
	__attribute__((noinline)) void onLoadListFinished(int32_t result);

	static void loadListCallback(int32_t result, void *userdata);

	paf::ui::FileList *m_fileList;
	bool m_needReload;
	int32_t m_focusIndex;
	int32_t m_waitDialogId;
};

/* 0x81280b64 (13 slots, size 0x10) */
class NotificationStatusPage : public AppConfigPageBase {
public:
	__attribute__((noinline)) explicit NotificationStatusPage(paf::Plugin *plugin);
	virtual ~NotificationStatusPage();

	virtual void onPageInit(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual void onPageDeactivate(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual int32_t onCheckVisible(const char *elementId, bool *visible);
	virtual int32_t onPreCreate(const char *elementId, Element *element);
	virtual int32_t onPress(const char *elementId, const char *newValue,
				paf::ui::Widget *widget);

	bool m_hasNotificationLamp;
	paf::intrusive_ptr<NotificationVisualizerBase> m_selectedVisualizer;
};

/* 0x81280ba0 (4 slots, size 0x8) */
class NotificationVisualizerFactory : public AppConfigVisualizerFactory {
public:
	explicit NotificationVisualizerFactory(paf::Plugin *plugin)
		: AppConfigVisualizerFactory(plugin)
	{
	}
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> createVisualizer(
		paf::ui::Widget *parent, paf::string titleId);
	virtual paf::math::v4 getVisualSize();
	virtual ~NotificationVisualizerFactory() {}
};

/* 0x81280bb8 (5 slots, size 0x30) */
class NotificationLoadListJob : public AppConfigLoadListJob {
public:
	explicit NotificationLoadListJob(AppConfigCellSource *source)
		: AppConfigLoadListJob(source)
	{
	}
	virtual ~NotificationLoadListJob() {}
	virtual int32_t Run();
};

/* 0x81280bd4 (16 slots, size 0x34) */
class NotificationCellSource : public AppConfigCellSource {
public:
	static const char *TypeName();

	__attribute__((noinline)) explicit NotificationCellSource(paf::Plugin *plugin);
	virtual ~NotificationCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void startLoad(AppConfigLoadListCallback cb, void *userdata);
	virtual AppConfigLoadListJob *createLoadListJob();
};

/* 0x81280c4c (5 slots, size 0x4c) */
class NotificationAppInfoLoadJob : public AppConfigInfoLoadJob {
public:
	NotificationAppInfoLoadJob(AppConfigVisualizer *visualizer, paf::string titleId)
		: AppConfigInfoLoadJob(visualizer, titleId)
	{
	}
	virtual ~NotificationAppInfoLoadJob() {}
	virtual int32_t Run();
};

/* 0x81280c68 (5 slots, size 0x4c) */
class NotificationAppSaveJob : public AppConfigSaveJob {
public:
	NotificationAppSaveJob(AppConfigVisualizer *visualizer, paf::string titleId, int32_t value)
		: AppConfigSaveJob(visualizer, titleId, value)
	{
	}
	virtual ~NotificationAppSaveJob() {}
	virtual int32_t Run();
};

/* 0x81280c84 (5 slots, size 0x50) */
class NotificationFuncInfoLoadJob : public AppConfigInfoLoadJob {
public:
	NotificationFuncInfoLoadJob(AppConfigVisualizer *visualizer, paf::Plugin *plugin,
				    paf::string funcKey)
		: AppConfigInfoLoadJob(visualizer, funcKey)
		, m_plugin(plugin)
	{
	}
	virtual ~NotificationFuncInfoLoadJob() {}
	virtual int32_t Run();

	paf::Plugin *m_plugin;
};

/* 0x81280ca0 (5 slots, size 0x4c) */
class NotificationFuncSaveJob : public AppConfigSaveJob {
public:
	NotificationFuncSaveJob(AppConfigVisualizer *visualizer, paf::string funcKey, int32_t value)
		: AppConfigSaveJob(visualizer, funcKey, value)
	{
	}
	virtual ~NotificationFuncSaveJob() {}
	virtual int32_t Run();
};

/* 0x81280cbc (23 slots, size 0x60) */
class NotificationVisualizerBase : public AppConfigVisualizer {
public:
	static const char *TypeName();

	__attribute__((noinline)) NotificationVisualizerBase(paf::ui::Widget *parent,
							     paf::Plugin *plugin,
							     paf::string titleId);
	virtual ~NotificationVisualizerBase() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void updateEnabled(bool animate);
	virtual void applyEnabledState(bool enabled, bool animate);
	virtual void onButtonPressed();

	__attribute__((noinline)) bool getFlag(int32_t flagIndex) const;
	__attribute__((noinline)) void setFlag(int32_t flagIndex, bool enabled);
};

/* 0x81280d20 (23 slots, size 0x60) */
class NotificationAppVisualizer : public NotificationVisualizerBase {
public:
	static const char *TypeName();

	__attribute__((noinline)) NotificationAppVisualizer(paf::ui::Widget *parent,
							    paf::Plugin *plugin,
							    paf::string titleId);
	virtual ~NotificationAppVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void onInfoLoaded(int32_t result, const AppConfigItemData &data);
	virtual AppConfigInfoLoadJob *createInfoLoadJob();
	virtual AppConfigSaveJob *createSaveJob();
};

/* 0x81280d84 (23 slots, size 0x60) */
class NotificationFuncVisualizer : public NotificationVisualizerBase {
public:
	static const char *TypeName();

	__attribute__((noinline)) NotificationFuncVisualizer(paf::ui::Widget *parent,
							     paf::Plugin *plugin,
							     paf::string funcKey);
	virtual ~NotificationFuncVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void onInfoLoaded(int32_t result, const AppConfigItemData &data);
	virtual AppConfigInfoLoadJob *createInfoLoadJob();
	virtual AppConfigSaveJob *createSaveJob();
};

/* 0x81280de8 (23 slots, size 0x60) */
class NotificationMainSwitchVisualizer : public AppConfigVisualizer {
public:
	static const char *TypeName();

	__attribute__((noinline)) NotificationMainSwitchVisualizer(paf::ui::Widget *parent,
								   paf::Plugin *plugin,
								   paf::string titleId);
	virtual ~NotificationMainSwitchVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void onCheckBoxChanged(bool checked);
};

/* Plugin lifecycle entrypoints (registered in system_settings_main.cpp) */
void notificationSettingsPluginInit(paf::Plugin *plugin);
void notificationSettingsPluginExit(paf::Plugin *plugin);

#endif /* NOTIFICATION_SETTINGS_PLUGIN_H */
