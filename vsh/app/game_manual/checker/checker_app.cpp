#include <common_gui_dialog/common_gui_dialog.h>
#include <livespace_db/lsdb_keys.h>
#include <widget/w_scene.h>
#include "checker.h"

using namespace paf;

#define CHECKER_DIALOG_BUTTON_YES	4

static CheckerApp *s_app;

/* calls a function when a dialog's button is pressed */
class CheckerDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (*Callback)(int32_t id, int32_t button, void *userdata);

	CheckerDialogHandler(Callback callback, void *userdata)
		: m_callback(callback), m_userdata(userdata)
	{
	}
	virtual ~CheckerDialogHandler()
	{
	}

	virtual void operator()(SceInt32 id, SceInt32 button)
	{
		if (m_callback != NULL)
			m_callback(id, button, m_userdata);
	}

	Callback m_callback;
	void *m_userdata;
};

void CheckerApp::ShowError(int32_t error, int32_t event)
{
	IDParam message(static_cast<uint32_t>(0));

	m_errorDialog->Show(error, message);
}

int32_t CheckerApp::Enqueue(int32_t event, const string &name)
{
	m_job = common::SharedPtr<job::JobItem>(new CheckerJob(event, name, this));
	return job::JobQueue::default_queue->Enqueue(m_job);
}

int32_t CheckerApp::Open()
{
	m_errorDialog = new CheckerErrorDialog(this);
	if (m_errorDialog == NULL)
		return CHECKER_ERROR_NO_MEMORY;

	m_viewer = new CheckerViewer(this);
	if (m_viewer == NULL) {
		ShowError(CHECKER_ERROR_NO_MEMORY, CHECKER_EVENT_EXIT);
		return 0;
	}
	m_viewer->Open(m_plugin->PageRoot(IDParam(CHECKER_ID_PAGE_MAIN)));

	m_checker = new Checker(this);
	if (m_checker == NULL) {
		ShowError(CHECKER_ERROR_NO_MEMORY, CHECKER_EVENT_EXIT);
		return 0;
	}

	int32_t ret = Enqueue(CHECKER_EVENT_START, "");
	if (ret < 0)
		ShowError(ret, CHECKER_EVENT_EXIT);
	return 0;
}

int32_t CheckerApp::InitArgument()
{
	m_argument = string(static_cast<string>(m_plugin->GetArg("check_arg", NULL)));
	return 0;
}

int32_t CheckerApp::Release()
{
	if (m_job.get() != NULL) {
		m_job->Cancel();
		m_job.reset();
	}
	if (m_checker != NULL)
		delete m_checker;
	m_checker = NULL;
	if (m_viewer != NULL)
		delete m_viewer;
	m_viewer = NULL;
	if (m_errorDialog != NULL)
		delete m_errorDialog;
	m_errorDialog = NULL;
	return 0;
}

inline void CheckerApp::Terminate()
{
	if (m_initialized) {
		m_initialized = false;
		Release();
		m_plugin = NULL;
		m_argument.clear();
	}
}

inline int32_t CheckerApp::Initialize(Plugin *plugin)
{
	Terminate();

	m_plugin = plugin;
	m_initialized = true;
	m_argument.clear();

	int32_t ret = InitArgument();
	if (ret < 0)
		return ret;
	ret = Open();
	if (ret < 0)
		return ret;
	return 0;
}

int32_t CheckerApp::Start(Plugin *plugin)
{
	s_app = new CheckerApp();
	if (s_app == NULL)
		return CHECKER_ERROR_NO_MEMORY;

	int32_t ret = s_app->Initialize(plugin);
	if (ret < 0)
		return ret;
	return 0;
}

CheckerApp::~CheckerApp()
{
	Terminate();
}

void CheckerApp::Stop()
{
	if (s_app != NULL) {
		s_app->Terminate();
		if (s_app != NULL)
			delete s_app;
		s_app = NULL;
	}
}

void CheckerApp::OnEvent(int32_t event, int32_t result)
{
	switch (event) {
	case CHECKER_EVENT_START:
		if (result == 0) {
			int32_t ret = Enqueue(CHECKER_EVENT_CHECK, "");

			if (ret < 0)
				ShowError(ret, CHECKER_EVENT_EXIT);
		} else if (result == 1) {
			CommonGuiLayoutDialogParam param;

			param.resourcePlugin = m_plugin;
			param.layout = SceCommonGuiDialog_6CD802FC;
			param.handler = new CheckerDialogHandler(OnDialog, this);
			param.text = L"delete logs?";

			int32_t ret = SceCommonGuiDialog_CCFCD9A6(&param);
			if (ret < 0)
				return;
			m_dialogId = ret;
		} else {
			ShowError(0, CHECKER_EVENT_EXIT);
		}
		break;
	case CHECKER_EVENT_DELETE_LOGS:
	{
		if (m_dialogId != -1) {
			SceCommonGuiDialog_BC311DC0(m_dialogId);
			m_dialogId = -1;
		}

		int32_t ret = Enqueue(CHECKER_EVENT_CHECK, "");
		if (ret < 0)
			ShowError(ret, CHECKER_EVENT_EXIT);
		break;
	}
	case CHECKER_EVENT_CHECK:
		if (result < 0) {
			if (result == CHECKER_ERROR_CANCELED)
				Plugin::UnloadAsync("checker_plugin", NULL,
						    Plugin::LoadUnloadOption_None);
			else
				ShowError(result, CHECKER_EVENT_EXIT);
			break;
		}
		m_viewer->ShowResult();
		break;
	case CHECKER_EVENT_EXIT:
		Plugin::UnloadAsync("checker_plugin", NULL, Plugin::LoadUnloadOption_None);
		break;
	}
}

void CheckerApp::OnFinish(int32_t event, const string &name, int32_t result)
{
	m_job.reset();
	OnEvent(event, result);
}

void CheckerApp::OnDialog(int32_t id, int32_t button, void *userdata)
{
	CheckerApp *app = static_cast<CheckerApp *>(userdata);

	if (id != -1) {
		SceCommonGuiDialog_BC311DC0(id);
		app->m_dialogId = -1;
	}
	if (button == CHECKER_DIALOG_BUTTON_YES) {
		CommonGuiLayoutDialogParam param;

		param.resourcePlugin = app->m_plugin;
		param.text = L"deleting logs...";
		param.layout = SceCommonGuiDialog_7AEA192C;

		int32_t ret = SceCommonGuiDialog_CCFCD9A6(&param);
		if (ret < 0) {
			app->m_dialogId = -1;
			return;
		}
		app->m_dialogId = ret;

		ret = app->Enqueue(CHECKER_EVENT_DELETE_LOGS, "");
		if (ret < 0) {
			app->ShowError(ret, CHECKER_EVENT_EXIT);
			return;
		}
	} else {
		int32_t ret = app->Enqueue(CHECKER_EVENT_CHECK, "");

		if (ret < 0)
			app->ShowError(ret, CHECKER_EVENT_EXIT);
	}
}

int CheckerJob::Run()
{
	switch (m_event) {
	case CHECKER_EVENT_START:
	case CHECKER_EVENT_DELETE_LOGS:
	case CHECKER_EVENT_CHECK:
		return m_app->m_checker->Run(this, m_event);
	}
	return 0;
}

void CheckerJob::Finish(int result)
{
	m_app->OnFinish(m_event, m_param, result);
}
