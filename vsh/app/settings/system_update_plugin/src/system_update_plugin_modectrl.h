/*
 * system_update_plugin_modectrl.h: update mode & progress weighting controller
 * for system_update_plugin (vsh/app/settings/system_update_plugin/).
 */
#ifndef SYSTEM_UPDATE_PLUGIN_MODECTRL_H
#define SYSTEM_UPDATE_PLUGIN_MODECTRL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <system_update/system_update_job.h>

class SystemUpdateModeCtrl {
public:
	SystemUpdateModeCtrl() {}
	~SystemUpdateModeCtrl() {}

	static bool Create();
	static void Destroy();
	static SystemUpdateModeCtrl *Instance() { return s_instance; }

	bool Init(paf::Plugin *plugin);
	void Term();
	int GetProgress(int *outPercent, int *outRemainingSec);
	void SetDownloadWeight(int weight);
	SystemUpdateResult FormatUd0();

	paf::vector<paf::string> m_paths;	/* +0x00 (12B) */
	int m_modeState;			/* +0x0C */
	int m_modeOption;			/* +0x10 */
	int m_downloadWeight;			/* +0x14 */
	paf::Plugin *m_plugin;			/* +0x18 */
	bool m_terminated;			/* +0x1C */
	int m_progressBase;			/* +0x20 */
	bool m_formatPending;			/* +0x24 */
	int m_formatState;			/* +0x28 */

private:
	static SystemUpdateModeCtrl *s_instance;
};

#endif
