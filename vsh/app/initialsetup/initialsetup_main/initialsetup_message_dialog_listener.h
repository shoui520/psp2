/*
 * initialsetup's message dialog listener: the shared WebView application listener, with the
 * dialogs initial setup does not show answered -1 and the telephony registration plugin's
 * dialogs owned by tel_reg_plugin. (The class's and file's names are ours: no record names
 * them.)
 */
#ifndef VSH_APP_INITIALSETUP_INITIALSETUP_MAIN_INITIALSETUP_MESSAGE_DIALOG_LISTENER_H
#define VSH_APP_INITIALSETUP_INITIALSETUP_MAIN_INITIALSETUP_MESSAGE_DIALOG_LISTENER_H

#include "app_common_message_dialog_listener.h"

class InitialSetupMessageDialogListener : public AppCommonMessageDialogListener {
public:
	InitialSetupMessageDialogListener();
	virtual ~InitialSetupMessageDialogListener();

	virtual int Method9(paf::ui::MessageDialogParam *param);
	virtual int Method10(paf::ui::MessageDialogParam *param);
	virtual int Method11(paf::ui::MessageDialogParam *param);
	virtual int Method12(paf::ui::MessageDialogParam *param);
	virtual int Method13(paf::ui::MessageDialogParam *param, void *texts, int arg);
	virtual int Method14(paf::ui::MessageDialogParam *param,
			     const paf::ui::MessageDialogTexts &texts);
	virtual int Method16(paf::ui::MessageDialogParam *param);
};

#endif
