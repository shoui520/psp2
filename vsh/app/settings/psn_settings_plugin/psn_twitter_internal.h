/*
 * SceSettings psn_settings_plugin — Twitter settings internal declarations.
 */
#ifndef SETTINGS_PSN_TWITTER_INTERNAL_H
#define SETTINGS_PSN_TWITTER_INTERNAL_H

#include "psn_settings_internal.h"
#include "../common/app_config_common.h"
#include "../common/appinfo_ipc_client.h"
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include <common/char_encoding.h>

class TwitterSettingsContext : public AppConfigContextBase {
public:
	TwitterSettingsContext();
	virtual ~TwitterSettingsContext();
	virtual void loadParentalConfig();

	static void createInstance();
	static TwitterSettingsContext *getInstance();

	bool isTwitterRestricted();
	bool getNeedReload() const;
	void setNeedReload(bool need);

	AppInfoSClientG *m_appInfoClient;
	bool m_needReload;
};

class TwitterAppInfoLoadJob : public AppConfigInfoLoadJob {
public:
	TwitterAppInfoLoadJob(AppConfigVisualizer *visualizer, paf::string titleId);
	virtual ~TwitterAppInfoLoadJob() {}
	virtual SceInt32 Run();
};

class TwitterAppSaveJob : public AppConfigSaveJob {
public:
	TwitterAppSaveJob(AppConfigVisualizer *visualizer, paf::string titleId, SceInt32 value);
	virtual ~TwitterAppSaveJob() {}
	virtual SceInt32 Run();
};

class TwitterAppVisualizer : public AppConfigVisualizer {
public:
	TwitterAppVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId);
	virtual ~TwitterAppVisualizer() {}
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void onInfoLoaded(SceInt32 result, const AppConfigItemData &data);
	virtual void onCheckBoxChanged(bool checked);
	virtual void applyEnabledState(bool enabled, bool animate);
	virtual AppConfigInfoLoadJob *createInfoLoadJob();
	virtual AppConfigSaveJob *createSaveJob();
};

class TwitterDeleteVisualizer : public AppConfigVisualizer {
public:
	TwitterDeleteVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin, const paf::string &titleId);
	virtual ~TwitterDeleteVisualizer() {}
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void onButtonPressed();
};

class TwitterVisualizerFactory : public AppConfigVisualizerFactory {
public:
	explicit TwitterVisualizerFactory(paf::Plugin *plugin);
	virtual ~TwitterVisualizerFactory() {}
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> createVisualizer(
		paf::ui::Widget *parent, paf::string titleId);
	virtual paf::math::v4 getVisualSize();
};

class TwitterLoadListJob : public AppConfigLoadListJob {
public:
	explicit TwitterLoadListJob(AppConfigCellSource *source);
	virtual ~TwitterLoadListJob() {}
	virtual SceInt32 Run();
};

class TwitterCellSource : public AppConfigCellSource {
public:
	explicit TwitterCellSource(paf::Plugin *plugin);
	virtual ~TwitterCellSource();
	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual AppConfigLoadListJob *createLoadListJob();
};

#endif /* SETTINGS_PSN_TWITTER_INTERNAL_H */
