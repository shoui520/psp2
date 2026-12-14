/*
 * result_mode.cpp: Completion / error result dialog mode for SceCrashReport.
 */
#include "crash_report.h"
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

using namespace paf;

const char *ResultMode::s_className = "ResultMode";

static int s_resultStatus = 0;
static int s_resultError = 0;

namespace {

class ResultDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~ResultDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button == 2)
			CrashReportDeleteAndExit();
	}
};

}

const char *ResultMode::GetName()
{
	return s_className;
}

void ResultMode::SetResult(int status, int errorCode)
{
	s_resultStatus = status;
	s_resultError = errorCode;
}

ResultMode::ResultMode()
{
	sce_paf_printf_dummy();
	Plugin *plugin = g_modeManager->m_plugin;
	int ret;

	if (s_resultStatus == 3) {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = plugin;
		param.heading = L"";
		param.text = plugin->GetString(IDParam(0xBC4ED6F9u));
		param.handler = new ResultDialogHandler();
		ret = SceCommonGuiDialog_CCFCD9A6(&param);
	} else {
		CommonGuiMessageDialogParam param;
		int err = s_resultError;
		if (s_resultError == (int)0xFF000001) {
			param.resourcePlugin = plugin;
			param.messageId = 0x59D5D3DFu;
			err = (int)0x80105302;
		}
		param.type = err;
		param.handler = new ResultDialogHandler();
		ret = SceCommonGuiDialog_20B141F1(&param);
	}

	if (ret < 0)
		CrashReportDeleteAndExit();
}

ResultMode::~ResultMode()
{
}
