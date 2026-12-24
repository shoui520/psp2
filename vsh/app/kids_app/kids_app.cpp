/*
 * KidsApp (kids_app.h): sets up what the application uses, and starts its pages.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <std/string>
#include <kernel/modulemgr.h>
#include <kernel/sysmodule.h>
#include <common/job_slots.h>
#include <job/job.h>
#include <widget/w_file_list.h>
#include "kids_app.h"
#include "kids_app_features.h"
#include "kids_app_job_queue.h"
#include "kids_app_ratings.h"
#include "shell_util.h"

using namespace paf;

#define LOCATION_PERMISSION_MODULE	"vs0:vsh/shell/liblocation_permission.suprx"

/* the slot's job as the application comes back; the work is done as it finishes */
class ProcessResumeJob : public common::SlotJobItem {
public:
	ProcessResumeJob() : common::SlotJobItem("SceKidsAppProcessResumeJob", NULL)
	{
	}

	virtual ~ProcessResumeJob()
	{
	}

	virtual int Run()
	{
		return 0;
	}
};

KidsApp::KidsApp(Plugin *plugin)
	: PluginApp(plugin), m_controller(plugin), m_command(""), m_reserved(NULL),
	  m_locationPermission(0)
{
	m_jobSlots.Grow(JOB_SLOT_COUNT);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
}

KidsApp::~KidsApp()
{
}

void KidsApp::Initialize(Plugin *plugin)
{
	const SceUInt32 modules[] = {
		SCE_SYSMODULE_INTERNAL_SQLITE_VSH, SCE_SYSMODULE_INTERNAL_DBUTIL,
		SCE_SYSMODULE_NP_UTILITY
	};

	for (uint32_t i = 0; i < sizeof(modules) / sizeof(modules[0]); ++i)
		sceSysmoduleLoadModuleInternal(modules[i]);

	int status = 0;

	m_locationPermission = sceKernelLoadStartModule(LOCATION_PERMISSION_MODULE, 0, NULL, 0, NULL,
							&status);
	ParentalControlInitialize();
	m_controller.Initialize(plugin);
	m_controller.AddListener(this);
	m_messageDialog.AddListener(this);
}

int KidsApp::Init(Plugin *plugin)
{
	ui::filelist::Manager::Initialize(ui::filelist::Manager::InitParam(string()));
	KidsAppJobQueueInitialize(KidsAppJobQueueOption());
	XuiShellUtilInitialize();
	Initialize(plugin);
	return 0;
}

int32_t KidsApp::Launch(const string &command)
{
	if (m_jobSlots.Contains(JOB_SLOT_LAUNCH))
		m_jobSlots.Cancel(JOB_SLOT_LAUNCH);
	if (m_jobSlots.Contains(JOB_SLOT_RESUME))
		m_jobSlots.Cancel(JOB_SLOT_RESUME);
	m_controller.SetCommand(command);

	common::SharedPtr<job::JobItem> item(new ProcessResumeJob());

	m_jobSlots.Enqueue(JOB_SLOT_RESUME, KidsAppJobQueueGetDefault(), item);
	return 0;
}

int KidsApp::Start(Plugin *plugin)
{
	Launch(m_command);
	return 0;
}

int32_t KidsApp::Relaunch(const string &command)
{
	m_command = command;
	m_controller.SetCommand(command);
	return 0;
}

int KidsApp::Stop(Plugin *plugin)
{
	m_controller.Close();
	return 0;
}

int KidsApp::Exit(Plugin *plugin)
{
	m_messageDialog.RemoveListener(this);
	m_controller.RemoveListener(this);
	m_controller.Terminate(plugin);
	XuiShellUtilTerminate();
	KidsAppJobQueueTerminate();
	ui::filelist::Manager::Finalize();
	ParentalControlTerminate();

	int status = 0;

	sceKernelStopUnloadModule(m_locationPermission, 0, NULL, 0, NULL, &status);
	return 0;
}

void KidsApp::Resume()
{
	m_controller.Resume();
}

void KidsApp::Suspend()
{
}

void KidsApp::OnSystemEvent()
{
}

void KidsApp::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_controller) {
	} else if (sender == &m_messageDialog) {
		switch (event) {
		case GUI_DIALOG_EVENT_CLOSED:
		case 0:
			Notify(1);
			break;
		default:
			break;
		}
	}
}

void KidsApp::JobRemovedCB(uint32_t slot, common::SharedPtr<job::JobItem> item, void *userdata)
{
	KidsApp *app = (KidsApp *)userdata;

	app->OnJobRemoved(slot, item);
}

void KidsApp::OnJobRemoved(uint32_t slot, common::SharedPtr<job::JobItem> item)
{
	switch (slot) {
	case JOB_SLOT_LAUNCH:
		if (item.get() != NULL)
			Launch(m_command);
		break;
	case JOB_SLOT_RESUME:
		if (item.get() != NULL)
			m_controller.Open();
		break;
	default:
		break;
	}
}
