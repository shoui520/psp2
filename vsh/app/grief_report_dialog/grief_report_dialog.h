/*
 * SceGriefReportDialog (vs0:app/NPXS10065/grief_report_dialog.suprx):
 * internal types, input payload layouts, error codes, and subsystem declarations.
 */
#ifndef VSH_APP_GRIEF_REPORT_DIALOG_H
#define VSH_APP_GRIEF_REPORT_DIALOG_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <np/np_common.h>
#include <np.h>
#include <plugin.h>
#include <std/string>
#include <job/job.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

extern "C" {
#include "../common/src/np/np_grief_report/np_grief_report_internal.h"
}

#include "grief_report_input.h"

enum {
	GRIEF_DLG_ERR_ATTACH_SIZE_MISMATCH	= (int)0x80106604,	/* -2146408956 */
	GRIEF_DLG_ERR_INVALID_PARAM		= (int)0x80106641,	/* -2146408895 */
	GRIEF_DLG_ERR_NOT_READY			= (int)0x80106642,	/* -2146408894 */
	GRIEF_DLG_ERR_NO_MEMORY			= (int)0x80106643,	/* -2146408893 */
	GRIEF_DLG_ERR_ACTIVITY_NOT_READY	= (int)0x80106652,	/* -2146408878 */

	GRIEF_IMPS_ERR_ALREADY_BLOCKED		= (int)0x8055050A,	/* -2141911798 */
	GRIEF_IMPS_ERR_BLOCKLIST_FULL		= (int)0x8055081B,	/* -2141911013 */
	GRIEF_IMPS_ERR_SELF_BLOCK		= (int)0x80550B56,	/* -2141910186 */

	/* Export dispatch report type codes (dword_81018DF0) */
	GRIEF_EXPORT_TYPE_GROUP_MESSAGE		= 1,
	GRIEF_EXPORT_TYPE_ACTIVITY		= 2,
	GRIEF_EXPORT_TYPE_GENERAL		= 3,
	GRIEF_EXPORT_TYPE_INVITATION		= 4,
	GRIEF_EXPORT_TYPE_GAME_ALERT		= 5,

	/* Internal GriefReportData category codes (NpGriefReport category) */
	GRIEF_CATEGORY_GENERAL			= 0,
	GRIEF_CATEGORY_GROUP_MESSAGE		= 1,
	GRIEF_CATEGORY_ACTIVITY			= 3,
	GRIEF_CATEGORY_INVITATION		= 4,
	GRIEF_CATEGORY_GAME_ALERT		= 5,

	/* Completion notification status codes */
	GRIEF_NOTIFY_COMPLETE			= 0,
	GRIEF_NOTIFY_CANCEL			= 1,
	GRIEF_NOTIFY_ERROR_SEND			= 3,
	GRIEF_NOTIFY_ERROR_BLOCK		= 4,

	/* Reason count */
	GRIEF_REASON_COUNT			= 13
};

typedef void (*GriefDialogNotifyCallback)(int status, int errCode, void *userArg);

/* Plugin interface table exposed via Plugin::SetInterface(1, ...) */
struct GriefPluginInterface {
	int (*openGeneral)(const GriefInputGeneral *data, GriefDialogNotifyCallback cb, void *arg);
	int (*openGroupMessage)(const GriefInputGroupMessage *data, GriefDialogNotifyCallback cb,
				void *arg);
	int (*openInvitation)(const GriefInputInvitation *data, GriefDialogNotifyCallback cb,
			      void *arg);
	int (*openGameAlert)(const GriefInputGameAlert *data, GriefDialogNotifyCallback cb,
			     void *arg);
	int (*openActivity)(const GriefInputActivity *data, GriefDialogNotifyCallback cb,
			    void *arg);
};

/* Callback handler adapter for CommonGuiDialogHandler */
class GriefDialogCallbackHandler : public CommonGuiDialogHandler {
public:
	GriefDialogCallbackHandler(CommonGuiDialogFunction func, void *arg)
		: m_func(func), m_arg(arg)
	{
	}

	virtual ~GriefDialogCallbackHandler()
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		m_func(value, button, m_arg);
	}

	CommonGuiDialogFunction m_func;
	void *m_arg;
};

/* grief_report_ui.cpp */
void griefPluginOnInit(paf::Plugin *plugin);
void griefPluginOnStart(paf::Plugin *plugin);
void griefPluginOnStop(paf::Plugin *plugin);
void griefPluginOnExit(paf::Plugin *plugin);
void griefPluginOnSetParam(paf::Plugin::InitParam2 *param);

/* grief_report_data.cpp */
class GriefReportData {
public:
	static void Create(GriefDialogNotifyCallback cb, void *arg);
	static void Destroy();
	static inline GriefReportData *GetInstance()
	{
		return s_instance;
	}

	static GriefReportData *s_instance;

	int SetGeneral(const GriefInputGeneral *src);
	int SetGroupMessage(const GriefInputGroupMessage *src);
	int SetActivity(const GriefInputActivity *src);
	int SetInvitation(const GriefInputInvitation *src);
	int SetGameAlert(const GriefInputGameAlert *src);

	NpGriefMsgReportParam *GetGroupMessage();
	NpGriefActivityReportParam *GetActivity();
	NpGriefSimpleReportParam *GetGeneral();
	NpGriefInvitationReportParam *GetInvitation();
	NpGriefGameAlertReportParam *GetGameAlert();

	int Notify(int status, int errCode);
	void SetReason(int index);
	void GetTargetOnlineId(paf::wstring *out);
	void GetAttachPath(paf::string *out);
	void GetTargetNpId(SceNpId *out);

	GriefDialogNotifyCallback m_notifyCb;	/* +0x00 */
	void *m_notifyArg;			/* +0x04 */
	int m_category;				/* +0x08 */
	int m_reason;				/* +0x0C */
	NpGriefMsgReportParam *m_msg;		/* +0x10 */
	NpGriefActivityReportParam *m_activity;	/* +0x14 */
	NpGriefSimpleReportParam *m_general;	/* +0x18 */
	NpGriefInvitationReportParam *m_invite;	/* +0x1C */
	NpGriefGameAlertReportParam *m_alert;	/* +0x20 */
};

/* grief_report_common_dialog.cpp */
class GriefCommonDialog {
public:
	static void Create(paf::Plugin *plugin);
	static void Destroy();
	static GriefCommonDialog *GetInstance();
	static bool IsInitialized();

	void Close();
	void ShowMessage(const paf::IDParam &msgId, const CommonGuiDialogLayout *layout,
			 CommonGuiDialogFunction func, void *arg);
	void ShowError(CommonGuiDialogHandler *handler, uint32_t msgId, int errCode);

private:
	void SetTextStyle(int dialogId, float height);
	static void DefaultDialogCallback(SceInt32 dialogId, SceInt32 button, void *arg);

	paf::Plugin *m_plugin;
	int m_dialogId;
	int m_reserved;
	bool m_open;
};

/* grief_report_jobs.cpp */
typedef void (*GriefJobStatusCallback)(int result, int errCode, void *userArg);
typedef void (*GriefAvatarCallback)(int result, paf::intrusive_ptr<paf::graph::Surface> surface,
				    void *userArg);
typedef void (*GriefBoolJobCallback)(int result, bool flag, void *userArg);
typedef void (*GriefSignOutCallback)(SceNpServiceState state, void *userdata);

int griefNpEnvInit(void);
int griefNpEnvTerm(void);
void griefNpSetSignOutCallback(GriefSignOutCallback cb);
int griefJidToNpId(SceNpId *outNpId, const char *jidStr, bool keepResource);
int griefNpIdToJid(const SceNpId *npId, paf::string *outJid, bool keepResource);

class GriefBlocklistMgr {
public:
	GriefBlocklistMgr(paf::Plugin *plugin, paf::job::JobQueue *queue)
		: m_plugin(plugin), m_queue(queue), m_slots(), m_reqId(-1),
		  m_cb(NULL), m_cbArg(NULL)
	{
		sce_paf_memset(&m_targetNpId, 0, sizeof(m_targetNpId));
	}

	static void Create(paf::Plugin *plugin, paf::job::JobQueue *queue);
	static void Destroy();
	static inline GriefBlocklistMgr *GetInstance()
	{
		return s_instance;
	}

	int Start(const SceNpId *npId, GriefJobStatusCallback cb, void *arg);
	void Cancel();
	static void OnImpsBlockCallback(int result, int reqId, const SceNpId *npId);

	static GriefBlocklistMgr *s_instance;

private:
	int PrepareWaitDialog(GriefJobStatusCallback cb, void *arg);
	void OnAddBlockComplete(int result);
	static void OnSlotRemoved(uint32_t slotId,
				  paf::common::SharedPtr<paf::job::JobItem> item, void *arg);
	static void PollMainThread(void *arg);
	static void OnErrorDialogClosed(SceInt32 value, SceInt32 button, void *arg);

	paf::Plugin *m_plugin;			/* +0x00 */
	paf::job::JobQueue *m_queue;		/* +0x04 */
	paf::common::JobSlots m_slots;		/* +0x08 (24 bytes) */
	int m_reqId;				/* +0x20 */
	SceNpId m_targetNpId;			/* +0x24 (36 bytes) */
	GriefJobStatusCallback m_cb;		/* +0x48 */
	void *m_cbArg;				/* +0x4C */
};

class GriefAvatarMgr {
public:
	GriefAvatarMgr(paf::Plugin *plugin, paf::job::JobQueue *queue)
		: m_plugin(plugin), m_queue(queue), m_slots()
	{
	}

	static void Create(paf::Plugin *plugin, paf::job::JobQueue *queue);
	static void Destroy();
	static inline GriefAvatarMgr *GetInstance()
	{
		return s_instance;
	}

	int Start(const SceNpId *npId, GriefAvatarCallback cb, void *arg);
	void Cancel();

	static GriefAvatarMgr *s_instance;

private:
	paf::Plugin *m_plugin;			/* +0x00 */
	paf::job::JobQueue *m_queue;		/* +0x04 */
	paf::common::JobSlots m_slots;		/* +0x08 */
};

class GriefFriendCheckMgr {
public:
	GriefFriendCheckMgr(paf::Plugin *plugin, paf::job::JobQueue *queue)
		: m_plugin(plugin), m_queue(queue), m_slots()
	{
	}

	static void Create(paf::Plugin *plugin, paf::job::JobQueue *queue);
	static void Destroy();
	static inline GriefFriendCheckMgr *GetInstance()
	{
		return s_instance;
	}

	int Start(const SceNpId *npId, GriefBoolJobCallback cb, void *arg);
	void Cancel();

	static GriefFriendCheckMgr *s_instance;

private:
	paf::Plugin *m_plugin;			/* +0x00 */
	paf::job::JobQueue *m_queue;		/* +0x04 */
	paf::common::JobSlots m_slots;		/* +0x08 */
};

class GriefBlockedCheckMgr {
public:
	GriefBlockedCheckMgr(paf::Plugin *plugin, paf::job::JobQueue *queue)
		: m_plugin(plugin), m_queue(queue), m_slots()
	{
	}

	static void Create(paf::Plugin *plugin, paf::job::JobQueue *queue);
	static void Destroy();
	static inline GriefBlockedCheckMgr *GetInstance()
	{
		return s_instance;
	}

	int Start(const SceNpId *npId, GriefBoolJobCallback cb, void *arg);
	void Cancel();

	static GriefBlockedCheckMgr *s_instance;

private:
	paf::Plugin *m_plugin;			/* +0x00 */
	paf::job::JobQueue *m_queue;		/* +0x04 */
	paf::common::JobSlots m_slots;		/* +0x08 */
};

class GriefSendReportMgr {
public:
	GriefSendReportMgr(paf::Plugin *plugin, paf::job::JobQueue *queue)
		: m_plugin(plugin), m_queue(queue), m_cb(NULL), m_unused(-1), m_cbArg(NULL),
		  m_slots()
	{
	}

	static void Create(paf::Plugin *plugin, paf::job::JobQueue *queue);
	static void Destroy();
	static inline GriefSendReportMgr *GetInstance()
	{
		return s_instance;
	}

	int Start(GriefJobStatusCallback cb, void *arg);
	void Cancel();

	static GriefSendReportMgr *s_instance;

private:
	int PrepareWaitDialog(GriefJobStatusCallback cb, void *arg);
	static void OnSlotRemoved(uint32_t slotId,
				  paf::common::SharedPtr<paf::job::JobItem> item, void *arg);
	static void OnErrorDialogClosed(SceInt32 value, SceInt32 button, void *arg);

	paf::Plugin *m_plugin;			/* +0x00 */
	paf::job::JobQueue *m_queue;		/* +0x04 */
	GriefJobStatusCallback m_cb;		/* +0x08 */
	int m_unused;				/* +0x0C */
	void *m_cbArg;				/* +0x10 */
	paf::common::JobSlots m_slots;		/* +0x14 */
};

/* store_checkout_helper.cpp */
class StoreCheckoutHelper {
public:
	static void Create();
	static void Destroy();
	static StoreCheckoutHelper *GetInstance();

	bool IsLoaded();
	void OpenTermsPage(void (*onUnload)(const char *name));

private:
	static void OnStoreCheckoutFinished();
	static void OnPluginLoaded(paf::Plugin *plugin);

	void (*m_onUnload)(const char *name);
};

#endif /* VSH_APP_GRIEF_REPORT_DIALOG_H */
