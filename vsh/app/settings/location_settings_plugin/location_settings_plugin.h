/*
 * SceSettings location_settings_plugin (0x8105b232..0x8105d834 CEX/TOOL):
 * Per-application and global location data permission settings.
 */
#ifndef LOCATION_SETTINGS_PLUGIN_H
#define LOCATION_SETTINGS_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <widget/w_file_list.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include "../common/app_config_common.h"

struct LocationPermissionAppInfo {
	paf::string titleId;
	paf::string title;
	paf::string iconPath;
	int32_t status;
};

extern "C" {
int32_t SceLibLocationPermission_35A05111(uint32_t *outCount);
int32_t sceLocationPermissionGetInfo(uint32_t index, LocationPermissionAppInfo *outInfo);
int32_t SceLibLocationPermission_6ACFB882(uint32_t index, int32_t status);
int32_t SceLibLocationPermission_3B8D755E(int32_t *outStatus);
int32_t SceLibLocationPermission_7899CA29(int32_t status);
int32_t SceLibLocationPermission_810F3D2A(int32_t *outStatus);
int32_t SceLibLocationPermission_861AB52D(int32_t *outStatus);
int32_t SceLibLocationPermission_EAC9023C(int32_t *outStatus);
}

/* 0x812809e8 (3 slots, size 0x20) */
class LocationSettingsContext : public AppConfigContextBase {
public:
	__attribute__((noinline)) LocationSettingsContext();
	virtual ~LocationSettingsContext();
	virtual void loadParentalConfig();

	static __attribute__((noinline)) void createInstance();
	static __attribute__((noinline)) LocationSettingsContext *getInstance();

	__attribute__((noinline)) AppConfigPageManager *getPageManager() { return m_pageManager; }
	__attribute__((noinline)) int32_t getRestrictionReason() const;
	__attribute__((noinline)) bool isMainSwitchEnabled() const;
	__attribute__((noinline)) int32_t setMainSwitchEnabled(bool enabled);
	__attribute__((noinline)) bool is3GModel() const;

	AppInfoSClientG *m_appInfoClient;
	AppConfigPageManager *m_pageManager;
	bool m_mainEnabled;
	bool m_parentalAllowed;
	bool m_globalAllowed;
	bool m_appSettingAllowed;
	bool m_is3GModel;
	SceUID m_libLocPermModId;
};

/* 0x81280918 (13 slots, size 0x14) */
class LocationSettingsPage : public AppConfigPageBase {
public:
	__attribute__((noinline)) explicit LocationSettingsPage(paf::Plugin *plugin);
	virtual ~LocationSettingsPage();

	virtual void onPageInit(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual void onPageActivate(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual void onPageDeactivate(const char *pageId, int32_t type, paf::ui::Scene *page);
	virtual int32_t onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual int32_t onPress(const char *elementId, const char *newValue,
				paf::ui::Widget *widget);
	virtual void onCustomEvent(SceAppMgrAppEvent *event);

	__attribute__((noinline)) void showWaitDialog(bool transparent);
	__attribute__((noinline)) void startLoadList();
	__attribute__((noinline)) void showRestrictionDialog(const paf::IDParam &msgId);
	__attribute__((noinline)) void onLoadListFinished(int32_t result);

	static void loadListCallback(int32_t result, void *userdata);

	paf::ui::FileList *m_fileList;
	int32_t m_focusIndex;
	int32_t m_waitDialogId;
};

/* 0x8128096c (4 slots, size 0x8) */
class LocationVisualizerFactory : public AppConfigVisualizerFactory {
public:
	explicit LocationVisualizerFactory(paf::Plugin *plugin)
		: AppConfigVisualizerFactory(plugin)
	{
	}
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> createVisualizer(
		paf::ui::Widget *parent, paf::string titleId);
	virtual paf::math::v4 getVisualSize();
	virtual ~LocationVisualizerFactory() {}
};

/* 0x81280984 (5 slots, size 0x30) */
class LocationLoadListJob : public AppConfigLoadListJob {
public:
	explicit LocationLoadListJob(AppConfigCellSource *source)
		: AppConfigLoadListJob(source)
	{
	}
	virtual ~LocationLoadListJob() {}
	virtual int32_t Run();
};

/* 0x812809a0 (16 slots, size 0x34) */
class LocationCellSource : public AppConfigCellSource {
public:
	static const char *TypeName();

	__attribute__((noinline)) explicit LocationCellSource(paf::Plugin *plugin);
	virtual ~LocationCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void startLoad(AppConfigLoadListCallback cb, void *userdata);
	virtual AppConfigLoadListJob *createLoadListJob();
};

/* 0x812809fc (5 slots, size 0x4c) */
class LocationAppInfoLoadJob : public AppConfigInfoLoadJob {
public:
	LocationAppInfoLoadJob(AppConfigVisualizer *visualizer, paf::string titleId)
		: AppConfigInfoLoadJob(visualizer, titleId)
	{
	}
	virtual ~LocationAppInfoLoadJob() {}
	virtual int32_t Run();
};

/* 0x81280a18 (5 slots, size 0x4c) */
class LocationAppSaveJob : public AppConfigSaveJob {
public:
	LocationAppSaveJob(AppConfigVisualizer *visualizer, paf::string titleId, int32_t value)
		: AppConfigSaveJob(visualizer, titleId, value)
	{
	}
	virtual ~LocationAppSaveJob() {}
	virtual int32_t Run();
};

/* 0x81280a34 (23 slots, size 0x60) */
class LocationAppVisualizer : public AppConfigVisualizer {
public:
	static const char *TypeName();

	__attribute__((noinline)) LocationAppVisualizer(paf::ui::Widget *parent,
							paf::Plugin *plugin,
							paf::string titleId);
	virtual ~LocationAppVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void updateEnabled(bool animate);
	virtual void onInfoLoaded(int32_t result, const AppConfigItemData &data);
	virtual void applyEnabledState(bool enabled, bool animate);
	virtual AppConfigInfoLoadJob *createInfoLoadJob();
	virtual AppConfigSaveJob *createSaveJob();
	virtual void onCheckBoxChanged(bool checked);
};

/* 0x81280a98 (23 slots, size 0x60) */
class LocationMainSwitchVisualizer : public AppConfigVisualizer {
public:
	static const char *TypeName();

	__attribute__((noinline)) LocationMainSwitchVisualizer(paf::ui::Widget *parent,
							       paf::Plugin *plugin,
							       paf::string titleId);
	virtual ~LocationMainSwitchVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void onCheckBoxChanged(bool checked);
};

/* Plugin lifecycle entrypoints (registered in system_settings_main.cpp) */
void locationSettingsPluginInit(paf::Plugin *plugin);
void locationSettingsPluginExit(paf::Plugin *plugin);

#endif /* LOCATION_SETTINGS_PLUGIN_H */
