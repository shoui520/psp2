/*
 * content_manager_dialogs.h: CommonGuiDialog wrappers for error, notice, waiting,
 * list, and PS Plus dialogs in SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x810032b8..0x810039d8, 0x81003ee2..0x8100405a).
 */
#ifndef CONTENT_MANAGER_DIALOGS_H
#define CONTENT_MANAGER_DIALOGS_H

#include <scetypes.h>
#include <std/string>

class CommonGuiMessageDialogParam;

#define CM_ERROR_CONNECT_INTERNET	((SceInt32)0x80540016u)
#define CM_ERROR_CONNECT_SERVER		((SceInt32)0x80540017u)
#define CM_ERROR_SERVER_TIMEOUT		((SceInt32)0x80540018u)
#define CM_ERROR_SERVER_MAINTENANCE	((SceInt32)0x80540019u)
#define CM_ERROR_WAIT_VERSION		((SceInt32)0x8054001Du)
#define CM_ERROR_UPDATE_HOST_REQUIRED	((SceInt32)0x8054001Eu)
#define CM_ERROR_PC_DISCONNECTED	((SceInt32)0x8054001Fu)
#define CM_ERROR_PS3_DISCONNECTED	((SceInt32)0x80540020u)
#define CM_ERROR_HOST_REJECTED		((SceInt32)0x80540021u)
#define CM_ERROR_HOST_DB_ERROR		((SceInt32)0x80540022u)
#define CM_ERROR_UPDATE_CMA_REQUIRED	((SceInt32)0x80540026u)
#define CM_ERROR_UPDATE_PS3_REQUIRED	((SceInt32)0x80540027u)
#define CM_ERROR_HOST_CONNECT_FAILED	((SceInt32)0x80540028u)
#define CM_ERROR_PC_CONNECT_FAILED	((SceInt32)0x8054002Au)
#define CM_ERROR_COPY_READ_ONLY		((SceInt32)0x8054002Du)
#define CM_ERROR_HOST_STORAGE_ERROR	((SceInt32)0x8054002Eu)
#define CM_ERROR_COPY_READ_ONLY_ALT	((SceInt32)0x80540039u)
#define CM_ERROR_UPDATE_NASNE_REQUIRED	((SceInt32)0x80540042u)
#define CM_ERROR_NASNE_CONNECT_FAILED	((SceInt32)0x80540043u)
#define CM_ERROR_NASNE_DISCONNECTED	((SceInt32)0x80540044u)

extern SceInt32 g_cmActiveDialogId;
extern SceInt32 g_cmPsPlusDialogId;

int cmShowMessageDialogParam(const paf::wstring &message, const void *buttonTable, const char *name);
#if FW_TYPE_TOOL
void cmShowTestKitDialog(void);
#endif
int cmShowMessageDialog(const paf::wstring &message);
void cmCloseActiveDialog(void);
int cmMapErrorToMessage(SceInt32 error, int hostType, CommonGuiMessageDialogParam *param);
int cmShowErrorDialog(SceInt32 error, int hostType);
int cmShowErrorDialogWithMessage(SceInt32 error, int hostType, const paf::wstring &message);
int cmShowSimpleMessageDialog(const paf::wstring &message);
int cmShowWaitDialog(void);
int cmShowWaitDialogWithCallback(const paf::wstring &message, void (*cb)(int));
int cmShowYesNoDialog(const paf::wstring &message);
int cmShowBackupDetailDialog(const paf::wstring &detail);
int cmShowInfoListDialog(const paf::wstring &heading, const paf::wstring &itemText);
int cmOpenPsPlusDialog(void (*onClosed)(int));
bool cmHasActiveDialog(SceInt32 dialogId);
void cmClosePsPlusDialog(void);
void cmCloseDialog(SceInt32 dialogId);

#endif /* CONTENT_MANAGER_DIALOGS_H */
