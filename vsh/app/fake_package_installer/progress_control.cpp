/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): progress page controller
 * (PGCONT, 0x8100FB4A..0x81011D9E).
 */
#include <scetypes.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <libkernel/libkernel.h>
#include <job/job.h>
#include <plugin.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <timer/timer.h>
#include <widget/w_busyindicator.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "fpkg_common.h"

#define FPKG_WID_TITLE				0xB9446302U
#define FPKG_WID_RESULT_TITLE			0x3014F891U
#define FPKG_WID_DETAIL_1			0x152FD145U
#define FPKG_WID_DETAIL_2			0x43032685U
#define FPKG_WID_DETAIL_3			0x45F554B5U
#define FPKG_WID_TEXT_STATE			0x161ED653U
#define FPKG_WID_COUNTER			0xE42D506FU
#define FPKG_WID_PROGRESS_BAR			0x026B1BB7U
#define FPKG_WID_BUSY_INDICATOR			0xFE1DAB09U

#define FPKG_STR_MSG_COPYING_SAVED_DATA		0x250EB7A0U
#define FPKG_STR_MSG_DELETING_SAVED_DATA	0x2F73D6D1U
#define FPKG_STR_MSG_EXECUTING			0x25C494F5U
#define FPKG_STR_SUCCEEDED			0x1A12CE52U
#define FPKG_STR_SAVEDATA_NOT_FOUND		0x01EB4F15U
#define FPKG_STR_INVALID_SAVEDATA_FORMAT	0xF6D3D8AEU
#define FPKG_STR_USER_NOT_EXIST			0x2236C9A4U
#define FPKG_STR_APP_NOT_INSTALLED		0x53B46102U
#define FPKG_STR_NO_APP_USING_SAVEDATA		0xDF546EB4U
#define FPKG_STR_NO_FREE_SPACE			0x2C5F1D5EU
#define FPKG_STR_COULD_NOT_DELETE_SOME		0x9D777676U

#define FPKG_ERROR_SAVEDATA_PARTIAL_DELETE	((int)0x80101192)
#define FPKG_ERROR_SAVEDATA_BASE		((int)0x80106B20)

#define FPKG_TIMER_PROGRESS_ID			0x02000001
#define FPKG_EVENT_TEXT_READY			0x00100004

static const uint32_t s_progressTextIds[7] = {
	FPKG_WID_TITLE,
	FPKG_WID_RESULT_TITLE,
	FPKG_WID_DETAIL_1,
	FPKG_WID_DETAIL_2,
	FPKG_WID_DETAIL_3,
	FPKG_WID_TEXT_STATE,
	FPKG_WID_COUNTER
};

static paf::common::SharedPtr<Psp2SavedataJob> s_activeProgressJob(
	static_cast<Psp2SavedataJob *>(NULL));

static paf::wstring FormatParamString(const wchar_t *fmt, const wchar_t *value)
{
	paf::wstring out;
	if (fmt == NULL)
		return out;
	const wchar_t *p = fmt;
	while (*p != L'\0') {
		if (p[0] == L'%' && p[1] == L'1') {
			if (value != NULL)
				out += value;
			p += 2;
		} else {
			out.append(1, *p++);
		}
	}
	return out;
}

static void CbTextStateReady(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	(void)data;

	paf::ui::Widget *textWidget = static_cast<paf::ui::Widget *>(self);
	if (textWidget == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid Pointer.\n",
			      "FPKG", "PGCONT", "CbTextStateReady", 147);
		return;
	}

	textWidget->DeleteEventCallback(FPKG_EVENT_TEXT_READY, NULL, NULL);
	paf::math::v4 *size = textWidget->GetSize(0);
	paf::ui::Widget *parent = textWidget->m_parent;
	paf::ui::BusyIndicator *busy = NULL;
	if (parent != NULL) {
		paf::ui::Widget *w = parent->FindChild(paf::IDParam(FPKG_WID_BUSY_INDICATOR), 0);
		if (w != NULL && w->IsInherit(paf::ui::BusyIndicator::TypeName()))
			busy = static_cast<paf::ui::BusyIndicator *>(w);
	}
	if (busy == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid Pointer.\n",
			      "FPKG", "PGCONT", "CbTextStateReady", 163);
		return;
	}

	paf::math::v4 pos(-(size->extract_x() * 0.5f) - 24.0f, 0.0f, 0.0f, 0.0f);
	busy->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	busy->Show(0.0f, 0.0f);
	busy->Start();
}

static void CbUpdateProgressInterval(int type, paf::ui::Handler *self, paf::ui::Event *ev, void *data)
{
	(void)type;
	(void)ev;
	(void)data;

	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(self);
	if (page == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid Ptr.\n",
			      "FPKG", "PGCONT", "CbUpdateProgerssInterval", 46);
		return;
	}
	if (!s_activeProgressJob) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid Ptr.\n",
			      "FPKG", "PGCONT", "CbUpdateProgerssInterval", 52);
		return;
	}

	float progress = 0.0f;
	s_activeProgressJob->GetProgress(&progress);

	paf::ui::Widget *w = page->FindChild(paf::IDParam(FPKG_WID_PROGRESS_BAR), 0);
	if (w != NULL && w->IsInherit(paf::ui::ProgressBar::TypeName())) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(w);
		bar->SetValue(progress, true, paf::ui::ProgressBar::BAR_FORE);
	}
	FpkgBatchNotifyOngoing(static_cast<int>(progress));
}

paf::ui::Widget *FpkgGetProgressPage(void)
{
	return g_fpkgPageProgress;
}

void FpkgProgressReset(void)
{
	if (g_fpkgPageProgress == NULL)
		return;

	for (int i = 0; i < 7; i++) {
		paf::ui::Widget *w = g_fpkgPageProgress->FindChild(
			paf::IDParam(s_progressTextIds[i]), 0);
		if (w != NULL) {
			paf::wstring empty(L"");
			w->SetString(empty);
			w->Hide(0.0f, 0.0f);
		}
	}

	paf::ui::Widget *barW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_PROGRESS_BAR), 0);
	if (barW != NULL && barW->IsInherit(paf::ui::ProgressBar::TypeName())) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(barW);
		bar->SetMaxValue(100.0f);
		bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
		bar->Hide(0.0f, 0.0f);
	}

	paf::ui::Widget *busyW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_BUSY_INDICATOR), 0);
	if (busyW != NULL && busyW->IsInherit(paf::ui::BusyIndicator::TypeName())) {
		paf::ui::BusyIndicator *busy = static_cast<paf::ui::BusyIndicator *>(busyW);
		busy->Stop();
		busy->Hide(0.0f, 0.0f);
	}

	paf::Timer *timer = new paf::Timer(350.0f, 0, 0, -1, NULL);
	g_fpkgPageProgress->Show(timer, static_cast<paf::ui::AnimCB>(NULL), 0.0f);
}

void FpkgProgressSetTitle(const paf::string &title)
{
	if (g_fpkgPageProgress == NULL)
		return;

	paf::ui::Widget *w = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_TITLE), 0);
	if (w == NULL)
		return;

	w->Hide(0.0f, 0.0f);
	paf::wstring wtitle;
	paf::common::Utf8ToUtf16(title, &wtitle, 8);
	w->SetString(wtitle);
	w->Show(0.0f, 0.0f);
}

void FpkgProgressSetState(int state)
{
	if (g_fpkgPageProgress == NULL)
		return;

	paf::ui::Widget *textW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_TEXT_STATE), 0);
	if (textW != NULL && textW->IsInherit(paf::ui::Text::TypeName())) {
		paf::ui::Text *text = static_cast<paf::ui::Text *>(textW);
		text->Hide(0.0f, 0.0f);

		uint32_t strId;
		if (state == 0 || state == 2)
			strId = FPKG_STR_MSG_COPYING_SAVED_DATA;
		else if (state == 1)
			strId = FPKG_STR_MSG_DELETING_SAVED_DATA;
		else
			strId = FPKG_STR_MSG_EXECUTING;

		paf::wstring msg;
		if (g_fpkgPlugin != NULL) {
			const wchar_t *s = g_fpkgPlugin->GetString(paf::IDParam(strId));
			if (s != NULL)
				msg = s;
		}
		if (msg.empty())
			msg = L"Please wait..";
		text->SetString(msg);
		text->AddEventCallback(FPKG_EVENT_TEXT_READY, CbTextStateReady, NULL);
		text->Show(0.0f, 0.0f);
	}

	paf::ui::Widget *barW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_PROGRESS_BAR), 0);
	if (barW != NULL && barW->IsInherit(paf::ui::ProgressBar::TypeName())) {
		paf::ui::ProgressBar *bar = static_cast<paf::ui::ProgressBar *>(barW);
		bar->Hide(0.0f, 0.0f);
		bar->SetValue(0.0f, false, paf::ui::ProgressBar::BAR_FORE);
		bar->Show(0.0f, 0.0f);
	}
}

int FpkgProgressStartTimer(const paf::common::SharedPtr<Psp2SavedataJob> &job)
{
	if (g_fpkgPageProgress == NULL)
		return 0;
	if (g_fpkgPageProgress->m_map_t_listener.find(FPKG_TIMER_PROGRESS_ID) ==
	    g_fpkgPageProgress->m_map_t_listener.end()) {
		s_activeProgressJob = job;
		g_fpkgPageProgress->SetTimerListener(
			FPKG_TIMER_PROGRESS_ID, 1000.0f,
			new paf::ui::EventCBListener(CbUpdateProgressInterval, NULL));
	}
	return 0;
}

void FpkgProgressStopTimer(void)
{
	if (g_fpkgPageProgress == NULL)
		return;
	if (g_fpkgPageProgress->m_map_t_listener.find(FPKG_TIMER_PROGRESS_ID) !=
	    g_fpkgPageProgress->m_map_t_listener.end()) {
		g_fpkgPageProgress->KillTimer(FPKG_TIMER_PROGRESS_ID);
		s_activeProgressJob.reset();
	}
}

void FpkgProgressSetResult(int result)
{
	if (g_fpkgPageProgress == NULL)
		return;

	paf::ui::Widget *textW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_TEXT_STATE), 0);
	if (textW != NULL) {
		textW->Hide(0.0f, 0.0f);
		textW->DeleteEventCallback(FPKG_EVENT_TEXT_READY, NULL, NULL);

		paf::wstring out;
		if (result < 0) {
			paf::wstring msg;
			paf::wstring code;
			FpkgResolveErrorMessage(result, &msg, &code);
			out = msg + L"\n" + code;
		} else if (g_fpkgPlugin != NULL) {
			const wchar_t *s = g_fpkgPlugin->GetString(paf::IDParam(FPKG_STR_SUCCEEDED));
			if (s != NULL)
				out = s;
		} else {
			out = L"Completed !!";
		}
		textW->SetString(out);
		textW->Show(0.0f, 0.0f);
	}

	paf::ui::Widget *barW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_PROGRESS_BAR), 0);
	if (barW != NULL)
		barW->Hide(0.0f, 0.0f);

	paf::ui::Widget *busyW = g_fpkgPageProgress->FindChild(
		paf::IDParam(FPKG_WID_BUSY_INDICATOR), 0);
	if (busyW != NULL && busyW->IsInherit(paf::ui::BusyIndicator::TypeName())) {
		paf::ui::BusyIndicator *busy = static_cast<paf::ui::BusyIndicator *>(busyW);
		busy->Hide(0.0f, 0.0f);
		busy->Stop();
	}
}

int FpkgFormatSavedataResult(int result, const char *detail, void *userData,
			     paf::wstring *outMsg, int *outCode)
{
	(void)result;
	(void)outMsg;
	if (g_fpkgPlugin == NULL)
		return FPKG_ERROR_NO_MEMORY;

	int errCode = *outCode;
	paf::wstring msg;

	if (errCode > FPKG_ERROR_SAVEDATA_BASE) {
		if (errCode > FPKG_ERROR_NO_SPACE)
			return -1;
		switch (errCode) {
		case FPKG_ERROR_DIR_NOT_FOUND: {
			const wchar_t *s = g_fpkgPlugin->GetString(
				paf::IDParam(FPKG_STR_SAVEDATA_NOT_FOUND));
			if (s != NULL)
				msg = s;
			break;
		}
		case FPKG_ERROR_FILE_NOT_FOUND: {
			const wchar_t *s = g_fpkgPlugin->GetString(
				paf::IDParam(FPKG_STR_INVALID_SAVEDATA_FORMAT));
			if (s != NULL)
				msg = s;
			break;
		}
		case FPKG_ERROR_INVALID_UID: {
			wchar_t uidBuf[16];
			sce_paf_memset(uidBuf, 0, sizeof(uidBuf));
			sce_paf_swprintf(uidBuf, 16, L"%02d", *static_cast<int *>(userData));
			const wchar_t *fmt = g_fpkgPlugin->GetString(
				paf::IDParam(FPKG_STR_USER_NOT_EXIST));
			msg = FormatParamString(fmt, uidBuf);
			break;
		}
		case FPKG_ERROR_INVALID_TITLE_ID_SD: {
			paf::string detailStr(detail != NULL ? detail : "");
			paf::wstring detailW;
			paf::common::Utf8ToUtf16(detailStr, &detailW, 8);
			const wchar_t *fmt = g_fpkgPlugin->GetString(
				paf::IDParam(FPKG_STR_APP_NOT_INSTALLED));
			msg = FormatParamString(fmt, detailW.c_str());
			break;
		}
		case FPKG_ERROR_SAVEDATA_NOT_FOUND: {
			paf::string detailStr(detail != NULL ? detail : "");
			paf::wstring detailW;
			paf::common::Utf8ToUtf16(detailStr, &detailW, 8);
			const wchar_t *fmt = g_fpkgPlugin->GetString(
				paf::IDParam(FPKG_STR_NO_APP_USING_SAVEDATA));
			msg = FormatParamString(fmt, detailW.c_str());
			break;
		}
		case FPKG_ERROR_NO_SPACE: {
			const wchar_t *s = g_fpkgPlugin->GetString(
				paf::IDParam(FPKG_STR_NO_FREE_SPACE));
			if (s != NULL)
				msg = s;
			break;
		}
		default:
			return -1;
		}
	} else {
		if (errCode != FPKG_ERROR_SAVEDATA_PARTIAL_DELETE)
			return -1;

		CommonGuiMessageDialogParam param;
		param.type = FPKG_ERROR_SAVEDATA_PARTIAL_DELETE;
		param.buttonType = -2;
		param.buttonCount = 2;
		param.defaultButton = 2;
		param.cancelButton = 2;
		param.messageId = 0;
		param.modal = true;

		paf::wstring errorCodeStr;
		SceCommonGuiDialog_6FF8219B(&param, &msg, &errorCodeStr);
		const wchar_t *prefix = g_fpkgPlugin->GetString(
			paf::IDParam(FPKG_STR_COULD_NOT_DELETE_SOME));
		if (prefix != NULL)
			msg = paf::wstring(prefix) + errorCodeStr;
	}

	if (outMsg != NULL)
		*outMsg = msg;
	return 0;
}

int FpkgProgressSetCounter(uint32_t current, uint32_t total)
{
	if (g_fpkgPageProgress == NULL)
		return 0;

	paf::ui::Text *w = g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_COUNTER), 0) != NULL &&
		g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_COUNTER), 0)->IsInherit(paf::ui::Text::TypeName())
		? static_cast<paf::ui::Text *>(g_fpkgPageProgress->FindChild(paf::IDParam(FPKG_WID_COUNTER), 0)) : NULL;
	if (w == NULL)
		return 0;

	w->Hide(0xff, static_cast<paf::Timer *>(NULL), static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	char buf[32];
	sceClibMemset(buf, 0, sizeof(buf));
	if (current != 0 && total != 0) {
		sceClibSnprintf(buf, sizeof(buf), "(%u/%u)", current, total);
		paf::string s(buf);
		paf::wstring ws;
		paf::common::Utf8ToUtf16(s, &ws, 8);
		w->SetString(ws);
	}
	w->Show(0xff, new paf::Timer(350.0f), static_cast<paf::ui::AnimCB>(NULL), 0.0f);
	return 0;
}

void FpkgProgressFinish(void)
{
	FpkgProgressStopTimer();
}

void FpkgFormatWideMessage(const wchar_t *fmt, const char *arg, paf::string *out)
{
	if (out == NULL)
		return;
	paf::string argStr(arg != NULL ? arg : "");
	paf::wstring warg;
	paf::common::Utf8ToUtf16(argStr, &warg, 8);

	paf::wstring formatted;
	const wchar_t *p = (fmt != NULL) ? fmt : L"";
	while (*p != L'\0') {
		if (p[0] == L'%' && p[1] == L'1') {
			formatted.append(warg.c_str(), warg.size());
			p += 2;
		} else {
			formatted.append(p, 1);
			p++;
		}
	}
	paf::common::Utf16ToUtf8(formatted, out);
}
