/*
 * SceGameDataPlugin: Overwrite confirmation dialog
 * (0x8105d8b0..0x8105e06c).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_dialog.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>

#include "layouts.h"
#include "dialog.h"
#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

namespace {

static const CommonGuiDialogPage s_page0 = { { 0x45B8012Fu, 0x438C7285u, 0x0B55113Au } };
static const CommonGuiDialogPage s_page1 = { { 0x45B8012Fu, 0x438C7285u, 0x23F6EE67u } };
static const CommonGuiDialogPage s_page2 = { { 0x45B8012Fu, 0x438C7285u, 0x98E4E157u } };
static const CommonGuiDialogPage s_page3 = { { 0x45B8012Fu, 0x438C7285u, 0x47C964BAu } };

static const CommonGuiDialogButton s_buttons[] = {
	{ 12, 0x813136D5u, 10, 0x20413274u },
	{ 13, 0x9B260EEFu, 12, 0xC17D7980u },
	{ 0, 0, 0, 0 },
};

static paf::ui::Dialog::PartsList s_parts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 24, paf::IDParam(0x2A35777Au) },
	{ 25, paf::IDParam(0x6649ECD9u) },
	{ 26, paf::IDParam(0x0AD90632u) },
	{ 27, paf::IDParam(0x86707EFBu) },
	{ 28, paf::IDParam(0x89736D7Eu) },
	{ 29, paf::IDParam(0x9B015082u) },
	{ 30, paf::IDParam(0xEFE5EEDEu) },
	{ 15, paf::IDParam(0x8F6754C3u) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 13, paf::IDParam(0xBD559A97u) },
	{ 0,  paf::IDParam() },
};

static const CommonGuiDialogLayout s_layout0 = { &s_page0, s_parts, s_buttons };
static const CommonGuiDialogLayout s_layout1 = { &s_page1, s_parts, s_buttons };
static const CommonGuiDialogLayout s_layout2 = { &s_page2, s_parts, s_buttons };
static const CommonGuiDialogLayout s_layout3 = { &s_page3, s_parts, s_buttons };

class OverwriteButtonTextListener : public paf::ui::EventListener {
public:
	OverwriteButtonTextListener(int32_t dialogId)
		: m_dialogId(dialogId)
	{
	}

	virtual ~OverwriteButtonTextListener()
	{
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *widget = (paf::ui::Widget *)self;
		paf::graph::DrawObj *drawObj = widget->GetDrawObj(1);
		if (drawObj != NULL && drawObj->IsInherit(paf::graph::TextObj::DrawObjType())) {
			paf::graph::TextObj *textObj = (paf::graph::TextObj *)drawObj;
			float fontSize;
			textObj->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, fontSize);
			if (fontSize == 22.0f) {
				paf::math::v4 color = textObj->GetColor();
				color.set_w(1.0f);
				textObj->SetColor(color);
				return 0;
			}
			uint32_t lineCount = 0;
			if (textObj->GetLineCount(lineCount) == 0) {
				if (lineCount > 1) {
					for (uint32_t i = 12; i <= 14; i++) {
						paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, i);
						if (btn != NULL) {
							paf::graph::DrawObj *d = btn->GetDrawObj(1);
							if (d != NULL && d->IsInherit(paf::graph::TextObj::DrawObjType())) {
								((paf::graph::TextObj *)d)->SetStyleAttribute(
									paf::graph::TextStyleAttribute_Point, 0, 0, 22.0f);
							}
						}
					}
				} else {
					for (uint32_t i = 12; i <= 14; i++) {
						paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, i);
						if (btn != NULL && btn->m_state != 0)
							return 0;
					}
					for (uint32_t i = 12; i <= 14; i++) {
						paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, i);
						if (btn != NULL) {
							paf::graph::DrawObj *d = btn->GetDrawObj(1);
							if (d != NULL) {
								paf::math::v4 color = d->GetColor();
								color.set_w(1.0f);
								d->SetColor(color);
							}
						}
					}
				}
			}
		}
		return 0;
	}

	int32_t m_dialogId;
};

static void OnCheckBoxEvent(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	int32_t dialogId = (int32_t)(intptr_t)userData;
	paf::ui::Widget *part = SceCommonGuiDialog_8947FC23(dialogId, 0x4DE01ED9);
	if (part == NULL || part->m_scene == NULL)
		return;
	paf::ui::Widget *box = part->m_scene->FindChild(paf::IDParam(0xAA64FEBFu), 0);
	if (box == NULL)
		return;
	paf::ui::Widget *root = ScePafWidget_CFA1EB7A(box);
	if (root != NULL && root->m_focus_root != NULL && root->m_focus_root->m_state != 0)
		part->SetFocusDirectionWidget(3, (paf::ui::Widget *)(uintptr_t)root->m_focus_root->m_state);
}

} /* anonymous namespace */

void gamedataGetOverwriteConfirmCheckState(int32_t dialogId, bool *outChecked)
{
	GetPartChecked(dialogId, 15, outChecked);
}

int32_t gamedataOpenOverwriteConfirmDialog(OverwriteConfirmDialogParam *param)
{
	CommonGuiLayoutDialogParam layoutParam;
	CopyDialogParam(&layoutParam, param);
	layoutParam.heading = param->titleText;
	layoutParam.text = param->promptText;

	switch (param->dialogType) {
	case 1:
		layoutParam.layout = s_layout1;
		break;
	case 2:
		layoutParam.layout = s_layout3;
		break;
	case 3:
		layoutParam.layout = s_layout2;
		break;
	default:
		layoutParam.layout = s_layout0;
		break;
	}
	layoutParam.handler = param->handler;

	int32_t dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId < 0)
		return dialogId;

	paf::ui::Widget *w;
	w = SceCommonGuiDialog_8947FC23(dialogId, 25);
	if (w != NULL)
		w->SetDrawObjMaskBit(&param->extraObj, 0, 0);

	w = SceCommonGuiDialog_8947FC23(dialogId, 24);
	if (w != NULL)
		w->SetTexture(param->icon);

	w = SceCommonGuiDialog_8947FC23(dialogId, 25);
	if (w != NULL)
		w->SetTexture(param->srcIcon);

	w = SceCommonGuiDialog_8947FC23(dialogId, 26);
	if (w != NULL)
		w->SetString(param->srcLabel);

	w = SceCommonGuiDialog_8947FC23(dialogId, 27);
	if (w != NULL)
		w->SetString(param->srcDetail);

	w = SceCommonGuiDialog_8947FC23(dialogId, 28);
	if (w != NULL)
		w->SetTexture(param->dstIcon);

	w = SceCommonGuiDialog_8947FC23(dialogId, 29);
	if (w != NULL)
		w->SetString(param->dstLabel);

	w = SceCommonGuiDialog_8947FC23(dialogId, 30);
	if (w != NULL)
		w->SetString(param->dstDetail);

	paf::ui::Widget *checkbox = SceCommonGuiDialog_8947FC23(dialogId, 15);
	if (checkbox != NULL) {
		if (param->checkBoxState)
			ShowWidget(checkbox, NULL);
		else
			HideWidget(checkbox, NULL);

		if (checkbox->m_parent != NULL) {
			paf::ui::Widget *label = checkbox->m_parent->FindChild(paf::IDParam(0x4DE01ED9u), 0);
			if (label != NULL) {
				if (param->checkBoxState)
					ShowWidget(label, NULL);
				else
					HideWidget(label, NULL);
			}
		}

		if (param->checkBoxState && checkbox->m_scene != NULL) {
			paf::ui::Widget *box = checkbox->m_scene->FindChild(paf::IDParam(0xAA64FEBFu), 0);
			if (box != NULL) {
				ScePafWidget_00AA6519(box);
				paf::ui::EventListener *cb =
					new paf::ui::EventCBListener(OnCheckBoxEvent,
								     (void *)(intptr_t)dialogId);
				checkbox->AddEventListener(0x40001, cb, false);
				box->SetFocusDirectionWidget(2, checkbox);
			}
		}
	}

	for (uint32_t i = 12; i <= 14; i++) {
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(dialogId, i);
		if (btn != NULL) {
			paf::graph::DrawObj *d = btn->GetDrawObj(1);
			if (d != NULL) {
				paf::math::v4 color = d->GetColor();
				color.set_w(0.0f);
				d->SetColor(color);
				btn->AddEventListener(0x100004,
						      new OverwriteButtonTextListener(dialogId), false);
			}
		}
	}

	return dialogId;
}

void gamedataCloseOverwriteConfirmDialog(int32_t dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}
