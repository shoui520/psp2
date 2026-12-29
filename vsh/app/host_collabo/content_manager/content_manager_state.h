/*
 * content_manager_state.h: Application state machine, MTP status monitor,
 * account-bind integration, and host_select_plugin loader for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81006fc4..0x81007240, 0x8100858c..0x81008caa, 0x81009906..0x8100be56).
 */
#ifndef CONTENT_MANAGER_STATE_H
#define CONTENT_MANAGER_STATE_H

#include <scetypes.h>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/core/handler.h>
#include <versatileparam/idparam.h>
#include <std/string>

#include "account_bind_plugin.h"
#include "content_size_manager.h"
#include "mtp_client/mtp_client_lib.h"

class CmMtpStatusMonitor : public MtpClientEventListener {
public:
	CmMtpStatusMonitor();
	virtual ~CmMtpStatusMonitor();
	virtual void onEvent(const void *data);

	int Init(MtpClient *client);
	int Register(void (*onStatus)(bool, const MtpClientStatus *),
		     void (*onRawStatus)(const MtpClientStatus *));
	int Unregister(int id);
	void Shutdown(void);

private:
	MtpClient *m_client;
	bool m_registered;
	int m_lastRawState;
	int m_nextId;
};

extern CmMtpStatusMonitor *g_cmMtpMonitor;
extern paf::thread::RMutex g_cmMtpStatusMutex;
extern MtpClientStatus g_cmCachedMtpStatus;
extern bool g_cmCachedMtpIsError;

enum CmAppState {
	CM_STATE_INIT = 0,
	CM_STATE_SHOW_CONNECT_WAIT = 1,
	CM_STATE_WAIT_CONNECT_DIALOG = 2,
	CM_STATE_CHECK_MEMORY_CARD = 3,
	CM_STATE_CHECK_HOST_VERSION = 4,
	CM_STATE_START_ACCOUNT_BIND = 5,
	CM_STATE_WAIT_ACCOUNT_BIND = 6,
	CM_STATE_START_NET_CHECK_TRANSFER = 7,
	CM_STATE_WAIT_NET_CHECK_TRANSFER = 8,
	CM_STATE_RESET_TO_HOST_SELECT = 9,
	CM_STATE_WAIT_DISCONNECT_DIALOG = 10,
	CM_STATE_ENTER_CONNECTED_PAGE = 11,
	CM_STATE_MONITOR_CONNECTION = 12,
	CM_STATE_HANDLE_DISCONNECT = 13,
	CM_STATE_WAIT_BACKUP_ERROR = 14,
	CM_STATE_LOAD_HOST_SELECT = 15,
	CM_STATE_WAIT_HOST_SELECT = 16,
	CM_STATE_WAIT_HOST_SELECT_UNLOAD = 17,
	CM_STATE_WAIT_NET_CHECK_PSPLUS = 18,
	CM_STATE_PREPARE_PSPLUS_PAGE = 19,
	CM_STATE_CHECK_RETURN_FROM_APP = 20,
	CM_STATE_WAIT_RECONNECT = 21,
	CM_STATE_WAIT_MEDIA_APP_RETURN = 22,
	CM_STATE_NO_MEMORY_CARD = 23,
	CM_STATE_WAIT_GAMEDATA_UNLOAD_HOST = 24,
	CM_STATE_ENTER_ROOT_PAGE = 25,
	CM_STATE_ROOT_IDLE = 26,
	CM_STATE_WAIT_GAMEDATA_UNLOAD_MC = 27,
	CM_STATE_ENTER_STORAGE_MGMT = 28,
	CM_STATE_STORAGE_MGMT_IDLE = 29,
};

struct CmMtpStatusSnapshot {
	bool isConnected;
	int rawState;
	int hostType;
	int hostKind;
	bool isSignedOut;
	bool isBoundFlag;
};

struct CmStorageListContext;

extern int g_cmAppState;
extern int g_cmResumeState;
extern int g_cmPendingAction;
extern int g_cmPendingMediaApp;
extern int g_cmPendingHostType;
extern int g_cmStorageMgmtMode;
extern int g_cmSelectedCategory;
extern bool g_cmStorageListOpen;
extern bool g_cmStorageMgmtPending;
extern bool g_cmMediaAppLaunchMode;
extern bool g_cmAppResumed;
extern bool g_cmConnectedPageOpen;
extern bool g_cmHostSelectLoading;
extern bool g_cmHostSelectDone;
extern bool g_cmHostSelectCancelled;
extern int g_cmHostSelectResult;
extern int g_cmHostSelectMode;
extern int g_cmHostTypeSelected;
extern bool g_cmGamedataLoaded;
extern int g_cmInfoDialogId;
extern bool g_cmSaveScrollOnReturn;
extern float g_cmSavedStorageScrollY;
extern bool g_cmSkipFirstTouchUnlock;
extern paf::IDParam g_cmNextPageId;
extern AccountBindPluginInterface *g_cmAccountBindIface;
extern ContentSizeManager *g_cmSizeManager;
extern void *g_cmGamedataPrivateHeapBase;
extern void *g_cmGamedataPrivateHeap;
extern bool g_cmBindCheckActive;
extern bool g_cmBindCheckOk;
extern bool g_cmBindCheckFailed;
extern bool g_cmBindCheckNeedSignup;
extern int g_cmBindCheckError;
extern int g_cmBindCheckHostKind;

void cmOnMtpStatusEvent(bool isError, const MtpClientStatus *status);
void cmOnMtpDisconnectEvent(const MtpClientStatus *status);
int cmGetMtpStatusSnapshot(CmMtpStatusSnapshot *outSnapshot);
void cmScheduleStateTick(paf::ui::Handler *handler, float delayMs);
int cmHandleAppParam(void);
void cmLoadHostSelectPlugin(int mode);
void cmOnPageReady(int32_t eventType, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
void cmStateTick(int32_t eventType, paf::ui::Handler *self, paf::ui::Event *e, void *userData);
void cmOnSizeUpdated(int category, SceUInt64 size);
void cmOnAccountBindPluginLoaded(paf::Plugin *plugin);
void cmOnAccountBindCheckDone(const AccountBindResult *result, void *userData);

#endif /* CONTENT_MANAGER_STATE_H */
