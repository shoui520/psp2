/*
 * Exported SceGriefReportDialog entry points and asynchronous plugin loader
 * (0x81000000..0x810004ba).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string.h>
#include <plugin.h>
#include <job/job.h>
#include <common/job_slots.h>
#include "grief_report_dialog.h"

using namespace paf;

const char paf::s_empty_name[] = "";

extern "C" void *__dso_handle;
void *__dso_handle;

namespace {

GriefDialogNotifyCallback s_notifyCb = NULL;
void *s_notifyArg = NULL;
job::JobQueue *s_exportJobQueue = NULL;

int s_pendingReportType = 0;
GriefInputGroupMessage s_groupMessageBuf;
GriefInputInvitation s_invitationBuf;
GriefInputGameAlert s_gameAlertBuf;
GriefInputActivity s_activityBuf;
GriefInputGeneral s_generalBuf;

int s_unloadStatus = 0;
int s_unloadErrCode = 0;
common::JobSlots s_exportJobSlots;

void onPluginUnloaded(const char *name)
{
	(void)name;
	if (s_notifyCb != NULL)
		s_notifyCb(s_unloadStatus, s_unloadErrCode, s_notifyArg);
}

void onPluginLoaded(Plugin *plugin)
{
	if (plugin == NULL)
		return;

	GriefPluginInterface *iface = (GriefPluginInterface *)plugin->GetInterface(1);
	if (iface == NULL)
		return;

	switch (s_pendingReportType) {
	case GRIEF_EXPORT_TYPE_GROUP_MESSAGE:
		iface->openGroupMessage(&s_groupMessageBuf, s_notifyCb, s_notifyArg);
		break;
	case GRIEF_EXPORT_TYPE_ACTIVITY:
		iface->openActivity(&s_activityBuf, s_notifyCb, s_notifyArg);
		break;
	case GRIEF_EXPORT_TYPE_GENERAL:
		iface->openGeneral(&s_generalBuf, s_notifyCb, s_notifyArg);
		break;
	case GRIEF_EXPORT_TYPE_INVITATION:
		iface->openInvitation(&s_invitationBuf, s_notifyCb, s_notifyArg);
		break;
	case GRIEF_EXPORT_TYPE_GAME_ALERT:
		iface->openGameAlert(&s_gameAlertBuf, s_notifyCb, s_notifyArg);
		break;
	default:
		break;
	}
}

void loadGriefReportPlugin()
{
	Plugin::InitParam param;
	param.name = "grief_report_dialog_general_plugin";
	param.resource_file = "vs0:app/NPXS10065/grief_report_dialog_general_plugin.rco";
	param.caller_name = "__grief_report_dialog_prx__";
	param.set_param_func = griefPluginOnSetParam;
	param.init_func = griefPluginOnInit;
	param.start_func = griefPluginOnStart;
	param.stop_func = griefPluginOnStop;
	param.exit_func = griefPluginOnExit;
	param.draw_priority = 145;
	param.unload_callback = (Plugin::UnloadCallback)onPluginUnloaded;

	Plugin::LoadAsync(param, onPluginLoaded, 0);
}

} /* namespace */

extern "C" {

int SceGriefReportDialog_4747BB9E(void)
{
	sce_paf_memset(&s_groupMessageBuf, 0, sizeof(s_groupMessageBuf));
	sce_paf_memset(&s_activityBuf, 0, sizeof(s_activityBuf));
	sce_paf_memset(&s_generalBuf, 0, sizeof(s_generalBuf));
	sce_paf_memset(&s_invitationBuf, 0, sizeof(s_invitationBuf));
	sce_paf_memset(&s_gameAlertBuf, 0, sizeof(s_gameAlertBuf));

	s_notifyCb = NULL;
	s_notifyArg = NULL;

	job::JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = thread::GetPriority()->high;
	opt.stackSize = 0x4000;
	s_exportJobQueue = new job::JobQueue("SceGriefReportDialog", &opt);
	return 0;
}

int SceGriefReportDialog_439CCBC9(void)
{
	if (s_exportJobQueue != NULL) {
		delete s_exportJobQueue;
		s_exportJobQueue = NULL;
	}
	return 0;
}

void SceGriefReportDialog_CFDBDC8B(void)
{
}

int SceGriefReportDialog_01AF3028(const GriefInputGeneral *src,
				  GriefDialogNotifyCallback cb, void *arg)
{
	sce_paf_memcpy(&s_generalBuf, src, sizeof(s_generalBuf));
	s_notifyCb = cb;
	s_notifyArg = arg;
	s_pendingReportType = GRIEF_EXPORT_TYPE_GENERAL;
	loadGriefReportPlugin();
	return 0;
}

int SceGriefReportDialog_67FFAAFD(void)
{
	return 0;
}

int SceGriefReportDialog_1FC01F49(const GriefInputGroupMessage *src,
				  GriefDialogNotifyCallback cb, void *arg)
{
	sce_paf_memcpy(&s_groupMessageBuf, src, sizeof(s_groupMessageBuf));
	s_notifyCb = cb;
	s_notifyArg = arg;
	s_pendingReportType = GRIEF_EXPORT_TYPE_GROUP_MESSAGE;
	loadGriefReportPlugin();
	return 0;
}

int SceGriefReportDialog_69FC8188(const GriefInputInvitation *src,
				  GriefDialogNotifyCallback cb, void *arg)
{
	sce_paf_memcpy(&s_invitationBuf, src, sizeof(s_invitationBuf));
	s_notifyCb = cb;
	s_notifyArg = arg;
	s_pendingReportType = GRIEF_EXPORT_TYPE_INVITATION;
	loadGriefReportPlugin();
	return 0;
}

int SceGriefReportDialog_DF1C6A13(const GriefInputGameAlert *src,
				  GriefDialogNotifyCallback cb, void *arg)
{
	sce_paf_memcpy(&s_gameAlertBuf, src, sizeof(s_gameAlertBuf));
	s_notifyCb = cb;
	s_notifyArg = arg;
	s_pendingReportType = GRIEF_EXPORT_TYPE_GAME_ALERT;
	loadGriefReportPlugin();
	return 0;
}

int SceGriefReportDialog_CBF4F0CB(const GriefInputActivity *src,
				  GriefDialogNotifyCallback cb, void *arg)
{
	sce_paf_memcpy(&s_activityBuf, src, sizeof(s_activityBuf));
	s_notifyCb = cb;
	s_notifyArg = arg;
	s_pendingReportType = GRIEF_EXPORT_TYPE_ACTIVITY;
	loadGriefReportPlugin();
	return 0;
}

} /* extern "C" */
