/*
 * system_update_plugin_viewctrl.h: dialogs, debug PUP list view factory, and
 * IPMI SceSystemUpdate client for system_update_plugin (size 0x40).
 */
#ifndef SYSTEM_UPDATE_PLUGIN_VIEWCTRL_H
#define SYSTEM_UPDATE_PLUGIN_VIEWCTRL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <widget/core/widget.h>
#include <system_update/system_update_job.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

namespace IPMI { class Client; }

class SystemUpdateWizardScenario;

/* IPMI client for SceSystemUpdate background service (0x810c9950..0x810c9bd0) */
class SystemUpdateIpmiClient {
public:
	SystemUpdateIpmiClient() : m_client(NULL), m_reserved(-1), m_buf(NULL), m_connected(false) {}

	int Connect(const char *clientName);
	int Disconnect();
	int NotifyUpdateStarted(const char *arg);
	int SuspendBgdl();
	int ResumeBgdl(bool flag);

	IPMI::Client *m_client;		/* +0x00 */
	int m_reserved;			/* +0x04 */
	unsigned char *m_buf;		/* +0x08 */
	bool m_connected;		/* +0x0C */
};

class SystemUpdateViewCtrl {
public:
	SystemUpdateViewCtrl() : m_downloadedVersionText() {}
	~SystemUpdateViewCtrl() {}

	static bool Create();
	static void Destroy();
	static SystemUpdateViewCtrl *Instance() { return s_instance; }

	bool Init(paf::Plugin *plugin, SystemUpdateWizardScenario *scenario);
	int CloseAllDialogs();
	int Term();

	void ShowDialog(paf::wstring message, int dialogType, bool flag);
	SystemUpdateResult CheckAlreadyDownloaded(paf::Plugin *plugin, bool *outShown);
	int OpenErrorDialog(const CommonGuiMessageDialogParam &param, int err, int detail);
	void ShowError(int err, int detail);
	void SetupDebugListView(paf::ui::Widget *root);
	paf::string GetDebugSelectedPath(paf::ui::Widget *button);

	bool m_batteryFlag;			/* +0x00 */
	int m_batteryDialogType;		/* +0x04 */
	SystemUpdateWizardScenario *m_scenario;	/* +0x08 */
	int m_errorDialogId;			/* +0x0C */
	int m_cancelDialogId;			/* +0x10 */
	int m_batteryDialogId;			/* +0x14 */
	int m_closeAppDialogId;			/* +0x18 */
	int m_downloadedDialogId;		/* +0x1C */
	int m_infoDialogId;			/* +0x20 */
	int m_mobileNetDialogId;		/* +0x24 */
	paf::wstring m_downloadedVersionText;	/* +0x28 (12B) */
	paf::Plugin *m_plugin;			/* +0x34 */
	bool m_errorDialogOpen;			/* +0x38 */
	bool m_cancelDialogOpen;		/* +0x39 */
	bool m_batteryDialogOpen;		/* +0x3A */
	bool m_closeAppDialogOpen;		/* +0x3B */
	bool m_downloadedDialogOpen;		/* +0x3C */
	bool m_infoDialogOpen;			/* +0x3D */
	bool m_mobileNetDialogOpen;		/* +0x3E */

private:
	static SystemUpdateViewCtrl *s_instance;
};

#endif
