/*
 * SceNpMessageDialogPlugin (vs0:sys/external/libcdlg_np_message.suprx):
 * plugin entry, work memory layout, and sub-plugin loader declarations.
 */
#ifndef NP_MESSAGE_DIALOG_PLUGIN_H
#define NP_MESSAGE_DIALOG_PLUGIN_H

#include <scetypes.h>
#include <common_dialog.h>
#include <np/np_message.h>
#include <np_message_dialog.h>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <common/job_slots.h>
#include "../cdlg_mgr/common_dialog_mgr.h"
#include "../cdlg_main/common_dialog_main.h"

#define NP_MESSAGE_DIALOG_ERROR_NO_WORK_MEMORY	(-2146431454)	/* 0x80100E22 */

/*
 * Shared work memory layout matching vsh/cdlg/src/cdlg_mgr/np_message_dialog.cpp (2756 bytes).
 */
struct CommonDialogNpMessageParam {
	SceNpMessageDialogParam param;
	SceNpMessageDialogResult result;
	SceInt32 dialogStatus;
	SceNpId sendNpIds[SCE_NP_MESSAGE_DIALOG_MAX_RECIPIENTS];
	SceUInt32 sendNpIdCount;
	SceUInt8 pluginState[1608];
	SceInt32 drawPriority;
	SceCommonDialogColor bgColor;
	char apiName[64];
};

enum NpMessageDialogStatus {
	NP_MSG_STATUS_DONE = 1,
	NP_MSG_STATUS_FRIEND_SELECT = 2,
	NP_MSG_STATUS_CONTACTS_LIST = 3,
	NP_MSG_STATUS_PARTY_MEMBER_LIST = 4
};

enum NpMessagePluginLoadKind {
	NP_MSG_JOB_LOAD_IMPL = 1,
	NP_MSG_JOB_UNLOAD_IMPL = 2,
	NP_MSG_JOB_LOAD_CONTACTS = 3,
	NP_MSG_JOB_UNLOAD_CONTACTS = 4,
	NP_MSG_JOB_LOAD_PARTY_MEMBERS = 5,
	NP_MSG_JOB_UNLOAD_PARTY_MEMBERS = 6,
	NP_MSG_JOB_LOAD_FRIEND_SELECT = 7,
	NP_MSG_JOB_UNLOAD_FRIEND_SELECT = 8
};

typedef void (*NpMessagePluginLoadCallback)(SceInt32 result,
					    paf::common::SharedPtr<paf::job::JobItem> item,
					    void *userData);

class ScePsmJobPluginLoad : public paf::common::SlotJobItem {
public:
	explicit ScePsmJobPluginLoad(SceInt32 kind);
	virtual ~ScePsmJobPluginLoad();

	virtual void Cancel();
	void SetCallback(NpMessagePluginLoadCallback callback, void *userData);
	void InvokeCallback(SceInt32 result);
	void SetSelf(const paf::common::SharedPtr<paf::job::JobItem> &self);
	SceInt32 ReleaseSelf();
	bool ExecuteLoadUnload(SceInt32 kind);
	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	SceInt32 m_kind;
	bool m_succeeded;
	NpMessagePluginLoadCallback m_callback;
	void *m_userData;
	paf::common::SharedPtr<paf::job::JobItem> m_self;
};

#endif /* NP_MESSAGE_DIALOG_PLUGIN_H */
