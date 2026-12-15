/*
 * SceCommonDialogMain's exports: what the dialog plugins call on the common
 * dialog's work area (a slot by its dialog type), and the paths and dimmer
 * they share. The 11 namespace CommonDialogMain functions are Sony's verified
 * C++ names; the remaining 4 keep <Library>_<NID> placeholder names.
 */
#ifndef CDLG_MAIN_COMMON_DIALOG_MAIN_H
#define CDLG_MAIN_COMMON_DIALOG_MAIN_H

#include <scetypes.h>
#include "../cdlg_mgr/common_dialog_mgr.h"

#ifdef __cplusplus
extern "C" {
#endif

/* closes the dialog: unloads its plugin once it runs */
int SceCommonDialogMain_05EFC635(int dialogType);
/* whether the dialog's parameter is ready */
bool SceCommonDialogMain_75F10F83(int dialogType);
/* sets and gets the dialog's user data */
int SceCommonDialogMain_68330971(int dialogType, int userData);
int SceCommonDialogMain_E33EFFA5(int dialogType);

#ifdef __cplusplus
}

namespace CommonDialogMain {

/* the dialog's parameter, as libcdlg keeps it */
void *GetWorkMemory(CommonDialogType dialogType);
/* the dialog's plugin */
CommonDialogPlugin *GetPlugin(CommonDialogType dialogType);
/* locks, tries to lock and unlocks the dialog's mutex */
int LockSharedMutex(CommonDialogType dialogType);
int TryLockSharedMutex(CommonDialogType dialogType);
int UnlockSharedMutex(CommonDialogType dialogType);
/* the path of a dialog's resource and of its module (the plugins pass true as the option, which
   neither reads) */
int GetResourceFilePath(char *path, SceSize size, const char *name, bool option);
int GetModuleFilePath(char *path, SceSize size, const char *name, bool option);
/* the system's language as the paf Locale */
int GetSystemLocale(void);
/* shows and hides the dimmer behind the dialogs, on the main thread */
void ShowDimmer(void);
void HideDimmer(void);
/* gives the info bar the application's state */
void ShowInfobar(void);

}
#endif

#endif
