/*
 * SceCommonGuiDialog singleton wrapper for SceGriefReportDialog
 * (0x81005738..0x81005bbb).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <plugin.h>
#include <math/math.h>
#include <versatileparam/idparam.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "grief_report_dialog.h"

using namespace paf;

namespace {

GriefCommonDialog *s_commonDialog = NULL;
bool s_commonDialogInit = false;

} /* namespace */

void GriefCommonDialog::SetTextStyle(int dialogId, float height)
{
	ui::Widget *widget = SceCommonGuiDialog_8947FC23(dialogId, 1);
	if (widget != NULL && widget->IsInherit(ui::Text::TypeName())) {
		ui::Text *text = (ui::Text *)widget;
		wstring str;
		text->GetString(str);
		scePafWidgetSetFontSize(text, 24.0f, (graph::TextStyleAttribute)1, 0, str.size());
		math::v4 size(700.0f, height, 0.0f, 0.0f);
		text->SetSize(size);
	}
}

GriefCommonDialog *GriefCommonDialog::GetInstance()
{
	return s_commonDialog;
}

void GriefCommonDialog::Close()
{
	m_open = false;
	if (m_dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
}

void GriefCommonDialog::ShowMessage(const IDParam &msgId, const CommonGuiDialogLayout *layout,
				    CommonGuiDialogFunction func, void *arg)
{
	if (m_open)
		s_commonDialog->Close();

	wstring msg(m_plugin->GetString(msgId));
	CommonGuiDialogFunction cb = func;
	if (cb == NULL)
		cb = DefaultDialogCallback;

	int dialogId = SceCommonGuiDialog_6CE14F66(m_plugin, wstring(), msg, layout, cb, arg);
	m_dialogId = dialogId;
	SetTextStyle(dialogId, 300.0f);
}

void GriefCommonDialog::ShowError(CommonGuiDialogHandler *handler, uint32_t msgId, int errCode)
{
	s_commonDialog->Close();

	CommonGuiMessageDialogParam param;
	param.resourcePlugin = m_plugin;
	param.type = errCode;
	param.defaultButton = 2;
	param.messageId = 0;
	param.handler = handler;
	if (msgId != 0)
		param.message = m_plugin->GetString(IDParam(s_empty_name, msgId));

	SceCommonGuiDialog_20B141F1(&param);
}

void GriefCommonDialog::Create(Plugin *plugin)
{
	if (s_commonDialog == NULL) {
		GriefCommonDialog *dlg = new GriefCommonDialog;
		if (dlg != NULL) {
			dlg->m_plugin = plugin;
			dlg->m_reserved = 0;
			dlg->m_dialogId = -1;
			dlg->m_open = false;
		}
		s_commonDialog = dlg;
		s_commonDialogInit = (dlg != NULL);
	}
}

void GriefCommonDialog::Destroy()
{
	GriefCommonDialog *dlg = s_commonDialog;
	if (dlg != NULL) {
		dlg->Close();
		delete dlg;
		s_commonDialog = NULL;
	}
}

bool GriefCommonDialog::IsInitialized()
{
	return s_commonDialogInit;
}

void GriefCommonDialog::DefaultDialogCallback(SceInt32 dialogId, SceInt32 button, void *arg)
{
	(void)button;
	(void)arg;
	GriefCommonDialog *dlg = s_commonDialog;
	IDParam unusedId(s_empty_name, (uint32_t)dialogId);
	dlg->m_open = false;
	SceCommonGuiDialog_BC311DC0(dialogId);
}
