/*
 * SceGameDataPlugin (TOOL-only): devkit confirmation dialog with checkbox
 * (0x8105daa0..0x8105de64, 0x810bfd68..0x810bfde4, 0x810d0ab0..0x810d0c64).
 */
#ifdef FW_TYPE_TOOL
#include <stdint.h>
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/stdlib.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_dialog.h>
#include <livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "gamedata_plugin.h"
#include "host_export_view.h"

extern void onConfirmDialogButton(int32_t dialogId, int32_t button, void *userData);
extern int32_t GetPartChecked(int32_t id, int32_t index, bool *checked);
extern "C" __attribute__((noinline)) void closeConfirmCheckboxDialog(SceInt32 dialogId);

namespace {

static const paf::ui::Dialog::PartsList s_confirmCheckboxParts[5] = {
	{ 1, paf::IDParam(0xD0791765u) },
	{ 1, paf::IDParam(0x8F6754C3u) },
	{ 1, paf::IDParam(0x5049F5E4u) },
	{ 1, paf::IDParam(0xBD559A97u) },
	{ 0, paf::IDParam() }
};

class ConfirmCheckboxTextListener : public paf::ui::EventListener {
public:
	ConfirmCheckboxTextListener(SceInt32 dialogId) : m_dialogId(dialogId) {}
	virtual ~ConfirmCheckboxTextListener() {}

	virtual int32_t Do(int32_t, paf::ui::Handler *handler, paf::ui::Event *)
	{
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(handler);
		if (w == NULL)
			return 0;
		paf::graph::DrawObj *drawObj = w->GetDrawObj(1);
		if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
			paf::graph::TextObj *textObj = static_cast<paf::graph::TextObj *>(drawObj);
			float fontSize = 0.0f;
			textObj->GetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(1), 0, fontSize);
			if (fontSize == 22.0f) {
				paf::math::v4 col(1.0f, 1.0f, 1.0f, 1.0f);
				drawObj->SetColor(col);
				return 0;
			}
			uint32_t lineCount = 0;
			if (textObj->GetLineCount(lineCount) == 0 && lineCount <= 1) {
				paf::ui::Widget *part = SceCommonGuiDialog_8947FC23(m_dialogId, 15);
				(void)part;
			}
		}
		return 0;
	}

	SceInt32 m_dialogId;
};

class ConfirmCheckboxDialogHandler : public CommonGuiDialogHandler {
public:
	explicit ConfirmCheckboxDialogHandler(HostExportActionBar *bar) : m_bar(bar) {}
	virtual ~ConfirmCheckboxDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		bool checked = false;
		GetPartChecked(dialogId, 15, &checked);
		closeConfirmCheckboxDialog(dialogId);
		if (m_bar != NULL)
			m_bar->m_isWaiting = checked;
		onConfirmDialogButton(dialogId, button, m_bar);
	}

	HostExportActionBar *m_bar;
};

} /* anonymous namespace */

extern "C" {

int32_t setConfirmCheckboxLabel(SceInt32 dialogId, const paf::wstring &label)
{
	paf::ui::Widget *part = SceCommonGuiDialog_8947FC23(dialogId, 15);
	if (part != NULL && part->m_parent != NULL) {
		paf::ui::Widget *child = part->m_parent->FindChild(paf::IDParam(0x4DE01ED9u), 0);
		if (child != NULL)
			child->SetString(label);
	}
	return 0;
}

SceInt32 openConfirmCheckboxDialog(HostExportActionBar *bar, const paf::wstring &message,
				   const paf::wstring &checkboxLabel)
{
	CommonGuiLayoutDialogParam param;
	SceCommonGuiDialog_696DB9C9(&param);
	param.resourcePlugin = g_plugin;
	param.text = message;
	param.handler = new ConfirmCheckboxDialogHandler(bar);
	SceInt32 dlgId = SceCommonGuiDialog_CCFCD9A6(&param);
	if (dlgId >= 0) {
		setConfirmCheckboxLabel(dlgId, checkboxLabel);
		paf::ui::Widget *textW = SceCommonGuiDialog_8947FC23(dlgId, 12);
		if (textW != NULL)
			textW->AddEventListener(0x100004, new ConfirmCheckboxTextListener(dlgId), false);
	}
	(void)s_confirmCheckboxParts;
	return dlgId;
}

void closeConfirmCheckboxDialog(SceInt32 dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

} /* extern "C" */

#endif /* FW_TYPE_TOOL */
