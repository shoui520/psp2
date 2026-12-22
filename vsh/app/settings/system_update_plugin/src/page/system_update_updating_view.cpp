/*
 * system_update_updating_view.cpp: page_updating view & reboot/shutdown helpers
 * Covers 0x810cfba8..0x810d083c (CEX).
 */
#include "system_update_updating_view.h"
#include "../system_update_plugin_controller.h"
#include "../system_update_plugin_corectrl.h"
#include "../system_update_plugin_modectrl.h"
#include <std/stdio.h>
#include <common/encoded_string.h>
#include <widget/w_text.h>
#include <updater_core/updater_core.h>
#include <vsh/app/common/src/locale_format/locale_format.h>
#include <vsh/app/shell/src/idu_update_plugin/idu_update_jobs.h>

extern "C" {
int SceShellUtil_636544FB(int value);
}

#define RCO_ID_MSG_COPYING_UPDATEFILE		0x837105F3u
#define RCO_ID_MSG_DOWNLOADING_UPDATEFILE	0xBDB92A3Bu
#define RCO_ID_MSG_DOWNLOADING_COM		0x22CE828Au
#define RCO_ID_TEXT_UPDATING			0x236E9CEBu
#define RCO_ID_PROGRESSBAR_UPDATING		0x81F6AA13u
#define RCO_ID_TEXT_MINUTES			0x6A203912u
#define RCO_ID_MSG_MINUTES_LEFT_VARIABLE	0x1F2827C8u
#define RCO_ID_MSG_SECONDS_LEFT_VARIABLE	0x95954687u

using namespace paf;
using namespace paf::ui;
using namespace paf::common;

static bool s_shuttingDown = false;

SystemUpdateUpdatingView::SystemUpdateUpdatingView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam),
	  m_progressBar(NULL),
	  m_closed(false),
	  m_timerActive(false),
	  m_tickCounter(0)
{
}

SystemUpdateUpdatingView::~SystemUpdateUpdatingView()
{
}

void SystemUpdateUpdatingView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	wstring msg;
	int src = SystemUpdateController::Instance()->GetUpdateSource();
	if (src == 3 || src == 6 || src == 7 || src == 5)
		msg = m_plugin->GetString(IDParam(RCO_ID_MSG_COPYING_UPDATEFILE));
	else
		msg = m_plugin->GetString(IDParam(RCO_ID_MSG_DOWNLOADING_UPDATEFILE));

	if (SystemUpdateController::Instance()->IsComMode())
		msg = m_plugin->GetString(IDParam(RCO_ID_MSG_DOWNLOADING_COM));

	Widget *textW = FindChild(IDParam(RCO_ID_TEXT_UPDATING), 0);
	if (textW != NULL) {
		Text *t = textW->IsInherit(Text::TypeName()) ? static_cast<Text *>(textW) : NULL;
		if (t != NULL)
			t->SetString(msg);
	}

	SceUInt64 segSize = 0;
	SystemUpdateResult res = SystemUpdateCoreCtrl::Instance()->GetSegmentSize(
		SystemUpdateController::GetPupPath(), &segSize);
	if (res.error == 0) {
		SystemUpdateCoreCtrl::Instance()->OnExtractProgress(0, (int)(segSize / 0x700000));
		int weight = SystemUpdateController::Instance()->OnDownloadPhaseCheck();
		SystemUpdateModeCtrl::Instance()->SetDownloadWeight(weight);
	}

	SetTimer(IDParam(RCO_ID_PROGRESSBAR_UPDATING), 1, 200.0f);
	m_timerActive = true;

	Widget *pbW = FindChild(IDParam(RCO_ID_PROGRESSBAR_UPDATING), 0);
	m_progressBar = (pbW != NULL && pbW->IsInherit(ProgressBar::TypeName()))
		? static_cast<ProgressBar *>(pbW) : NULL;
	if (m_progressBar != NULL)
		m_progressBar->SetMaxValue(100);

	Widget *textW2 = FindChild(IDParam(RCO_ID_TEXT_UPDATING), 0);
	if (textW2 != NULL) {
		Text *t = textW2->IsInherit(Text::TypeName()) ? static_cast<Text *>(textW2) : NULL;
		if (t != NULL) {
			t->SetLayoutAttribute(graph::TextLayoutAttribute_LayoutOnly, true);
			t->AddEventListener(0x100004,
				new EventCBListener(OnTextResize, this), true);
		}
	}
}

void SystemUpdateUpdatingView::StopProgressTimer()
{
	if (m_timerActive)
		KillTimer(IDParam(RCO_ID_PROGRESSBAR_UPDATING), 1);
	m_timerActive = false;
}

void SystemUpdateUpdatingView::UpdateProgressUi(int percent, int remainingSec)
{
	if (m_progressBar == NULL)
		return;

	m_progressBar->SetValue(percent, true, ProgressBar::BAR_FORE);

	if (!SystemUpdateController::Instance()->m_hasSpeed &&
	    SystemUpdateController::Instance()->GetUpdateSource() != 5) {
		return;
	}

	if (m_tickCounter == 0) {
		wstring timeText;
		char numBuf[64];
		if (remainingSec >= 120) {
			sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)(remainingSec / 60));
			string numStr(numBuf);
			EncodedString enc;
			enc.Construct(numStr.c_str(), EncodedString::Encoding_Utf8);
			const wchar_t *fmt = GetString(IDParam(RCO_ID_MSG_MINUTES_LEFT_VARIABLE));
			timeText = vshFormatMessage(fmt, enc.GetWideString());
			ScePafMisc_B45A7521(&enc);
		} else {
			sce_paf_snprintf(numBuf, sizeof(numBuf), "%lld", (long long)remainingSec);
			string numStr(numBuf);
			EncodedString enc;
			enc.Construct(numStr.c_str(), EncodedString::Encoding_Utf8);
			const wchar_t *fmt = GetString(IDParam(RCO_ID_MSG_SECONDS_LEFT_VARIABLE));
			timeText = vshFormatMessage(fmt, enc.GetWideString());
			ScePafMisc_B45A7521(&enc);
		}

		Widget *minW = FindChild(IDParam(RCO_ID_TEXT_MINUTES), 0);
		if (minW != NULL) {
			Text *t = minW->IsInherit(Text::TypeName()) ? static_cast<Text *>(minW) : NULL;
			if (t != NULL)
				t->SetString(timeText);
		}
	}

	m_tickCounter++;
	if (m_tickCounter >= 5)
		m_tickCounter = 0;
}

void SystemUpdateUpdatingView::OnCancel(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	if (m_timerActive && !m_closed && m_progressBar != NULL) {
		int percent = 0;
		int remainSec = 0;
		SystemUpdateModeCtrl::Instance()->GetProgress(&percent, &remainSec);
		UpdateProgressUi(percent, remainSec);
	}
}

int SystemUpdateUpdatingView::Close()
{
	m_closed = true;
	if (m_timerActive)
		KillTimer(IDParam(RCO_ID_PROGRESSBAR_UPDATING), 1);
	m_timerActive = false;
	return PageBase::Close();
}

void SystemUpdateUpdatingView::OnTextResize(
	int eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	if (userData == NULL || handler == NULL)
		return;

	Widget *w = static_cast<Widget *>(handler);
	if (!w->IsInherit(Text::TypeName()))
		return;

	Text *t = static_cast<Text *>(w);
	math::v4 sz = *w->GetSize(0);
	uint32_t lineCount = 0;
	t->GetLineCount(lineCount);
	if (lineCount > 5) {
		sz = math::v4(sz.extract_x() + 140.0f, sz.extract_y(),
			      sz.extract_z(), sz.extract_w());
		w->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}
	t->SetLayoutAttribute(graph::TextLayoutAttribute_LayoutOnly, false);
	t->AddEventListener(0x100004, new EventCBListener(NULL, NULL), true);
}

SystemUpdateResult systemUpdateRebootWithMode(int updateMode)
{
	SystemUpdateResult res = { 0, 0 };
	int ret = sceUpdaterSetUpdateMode(updateMode);
	if (ret != 0) {
		res.error = SYSTEM_UPDATE_ERROR_SET_MODE;
		res.detail = ret;
		return res;
	}
	SystemUpdatePupDownloadJob::RemovePupInfoFile();
	SceShellUtil_636544FB(0);
	return res;
}

void systemUpdateSetShuttingDown(bool shuttingDown)
{
	s_shuttingDown = shuttingDown;
}

bool systemUpdateIsShuttingDown(void)
{
	return s_shuttingDown;
}

bool iduUpdateIsShuttingDown(void)
{
	return s_shuttingDown;
}
