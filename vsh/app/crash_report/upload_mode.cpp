/*
 * upload_mode.cpp: Progress dialog mode driving the CorefileUploader background task.
 */
#include "crash_report.h"
#include "corefile_uploader.h"

#include <std/stdio.h>
#include <std/string.h>
#include <framework.h>
#include <widget/w_progress_bar.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <msg_dialog_util.h>

using namespace paf;

extern "C" int SceNetCtl_2792E1B6(void);

const char *UploadMode::s_className = "UploadMode";

static ICorefileUploader *s_uploader = NULL;

namespace {

class UploadDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~UploadDialogHandler() {}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (button == 3) {
			if (s_uploader != NULL)
				s_uploader->Cancel();
			CrashReportDeleteAndExit();
		}
	}
};

class UploadUpdateHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	virtual ~UploadUpdateHandler() {}

	virtual void operator()(SceInt32 dialogId)
	{
		if (s_uploader == NULL)
			return;

		UploadStatus status;
		s_uploader->GetStatus(&status);

		switch (status.state) {
		case UPLOAD_STATE_UPLOADING: {
			ui::Widget *bar = SceCommonGuiDialog_8947FC23(dialogId, 18);
			if (bar != NULL)
				((ui::ProgressBar *)bar)->SetValue((float)status.progress, true, ui::ProgressBar::BAR_FORE);
			ui::Widget *label = SceCommonGuiDialog_8947FC23(dialogId, 19);
			if (label != NULL) {
				uint32_t rem = status.remainingSec;
				uint32_t msgHash = (rem < 60) ? 0x9594DC97u : 0x1F27FBE8u;
				wstring fmt(g_modeManager->m_plugin->GetString(IDParam(msgHash)));
				wchar_t numBuf[32];
				uint32_t val = (rem < 60) ? rem : (rem / 60);
				sce_paf_swprintf(numBuf, 32, L"%d", val);
				wstring formatted = MsgDialogFormat(fmt.c_str(), numBuf);
				label->SetString(formatted);
			}
			break;
		}
		case UPLOAD_STATE_ERROR:
			ResultMode::SetResult(2, status.errorCode);
			g_modeManager->ChangeMode(CRASH_REPORT_MODE_RESULT);
			break;
		case UPLOAD_STATE_DONE: {
			ui::Widget *bar = SceCommonGuiDialog_8947FC23(dialogId, 18);
			if (bar != NULL)
				((ui::ProgressBar *)bar)->SetValue((float)status.progress, true, ui::ProgressBar::BAR_FORE);
			ui::Widget *label = SceCommonGuiDialog_8947FC23(dialogId, 19);
			if (label != NULL) {
				uint32_t rem = status.remainingSec;
				wstring fmt(g_modeManager->m_plugin->GetString(IDParam(0x9594DC97u)));
				wchar_t numBuf[32];
				sce_paf_swprintf(numBuf, 32, L"%d", rem);
				wstring formatted = MsgDialogFormat(fmt.c_str(), numBuf);
				label->SetString(formatted);
			}
			ResultMode::SetResult(3, 0);
			g_modeManager->ChangeMode(CRASH_REPORT_MODE_RESULT);
			break;
		}
		default:
			break;
		}
	}
};

}

const char *UploadMode::GetName()
{
	return s_className;
}

UploadMode::UploadMode()
{
	int uploaderType = (CrashReportGetUploaderMode() == 0) ? 1 : 2;
	s_uploader = CreateCorefileUploader(uploaderType);
	if (s_uploader == NULL) {
		ResultMode::SetResult(2, (int)0x80105300);
		g_modeManager->ChangeMode(CRASH_REPORT_MODE_RESULT);
		return;
	}

	UploadRequest req;
	if (CrashReportIsCafMode() != 0) {
		req.corefilePath = NULL;
		req.titleId = NULL;
	} else {
		req.corefilePath = CrashReportGetCorefilePath();
		req.titleId = CrashReportGetTitleId();
		if (req.corefilePath == NULL) {
			ResultMode::SetResult(2, (int)0x80105301);
			g_modeManager->ChangeMode(CRASH_REPORT_MODE_RESULT);
			return;
		}
	}

	const string &comment = CrashReportGetComment();
	req.comment = (comment.size() != 0) ? comment.c_str() : NULL;

	SceNetCtl_2792E1B6();
	s_uploader->Start(&req);

	CommonGuiLayoutDialogParam param;
	param.layout = SceCommonGuiDialog_25BD4084;
	param.resourcePlugin = g_modeManager->m_plugin;
	param.heading = Framework::Instance()->GetCommonString(IDParam(0xB6084B72u));
	param.handler = new UploadDialogHandler();

	int dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (dialogId >= 0) {
		SceCommonGuiDialog_17091699(dialogId, new UploadUpdateHandler(), 1.0f);
	} else {
		CrashReportDeleteAndExit();
	}
}

UploadMode::~UploadMode()
{
	if (s_uploader != NULL) {
		delete s_uploader;
		s_uploader = NULL;
	}
}
