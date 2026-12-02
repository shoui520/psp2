/*
 * SceTelRegMain (vs0:app/NPXS10021/eboot.bin): telephony registration host
 * process declarations.
 */
#ifndef VSH_APP_TELEPHONY_REG_TEL_REG_MAIN_H
#define VSH_APP_TELEPHONY_REG_TEL_REG_MAIN_H

#include <stdint.h>
#include <scetypes.h>
#include <plugin.h>
#include "app_common_message_dialog_listener.h"

extern AppCommonMessageDialogListener g_messageDialogListener;

class TelRegPluginLoader {
public:
	TelRegPluginLoader(paf::Plugin::LoadFinishCallback onLoaded,
			   paf::Plugin::UnloadCallback onUnloaded,
			   paf::Plugin::NotifyCallback onNotify);
	~TelRegPluginLoader();

	void LoadPlugin();
	void UnloadPlugin();
	void SetPendingUnload(bool pending);
	bool IsPendingUnload() const;

private:
	paf::Plugin::LoadFinishCallback m_onLoaded;
	paf::Plugin::UnloadCallback m_onUnloaded;
	paf::Plugin::NotifyCallback m_onNotify;
	bool m_pendingUnload;
};

void telRegMainOnSetParam(paf::Plugin::InitParam2 *param);
void telRegMainOnInit(paf::Plugin *plugin);
void telRegMainOnStart(paf::Plugin *plugin);
void telRegMainOnStop(paf::Plugin *plugin);
void telRegMainOnExit(paf::Plugin *plugin);

int telClientGetProductTargetOperator(int *outOperator);
int telClientStartApnListDownload(void);

#endif
