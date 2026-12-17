/*
 * SceGameDataPlugin: Item error dialog
 * (0x81067b9c..0x81067f70).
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

static const CommonGuiDialogPage s_page0 = { { 0x3A918C2Cu, 0x438C7285u, 0x296EC7DCu } };
static const CommonGuiDialogPage s_page1 = { { 0x3A918C2Cu, 0x438C7285u, 0xA542AFB2u } };
static const CommonGuiDialogPage s_page2 = { { 0x3A918C2Cu, 0x438C7285u, 0xF6F33907u } };
static const CommonGuiDialogPage s_page3 = { { 0x3A918C2Cu, 0x438C7285u, 0x40E1ED86u } };
static const CommonGuiDialogPage s_page4 = { { 0x3A918C2Cu, 0x438C7285u, 0xA09C3011u } };

static const CommonGuiDialogButton s_buttonsOk[] = {
	{ 12, 0x805BECA6u, 2, 0x20413274u },
	{ 0, 0, 0, 0 },
};

static const CommonGuiDialogButton s_buttonsRetryCancel[] = {
	{ 12, 0xA060AED9u, 5, 0xC17D7980u },
	{ 13, 0x18A9DA04u, 4, 0x20413274u },
	{ 0, 0, 0, 0 },
};

static paf::ui::Dialog::PartsList s_parts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 2,  paf::IDParam(0x66EA7A2Fu) },
	{ 24, paf::IDParam(0x2A35777Au) },
	{ 6,  paf::IDParam(0x34B37956u) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 13, paf::IDParam(0xBD559A97u) },
	{ 0,  paf::IDParam() },
};

static const CommonGuiDialogLayout s_layout0 = { &s_page0, s_parts, s_buttonsRetryCancel };
static const CommonGuiDialogLayout s_layout1 = { &s_page1, s_parts, s_buttonsOk };
static const CommonGuiDialogLayout s_layout2 = { &s_page2, s_parts, s_buttonsOk };
static const CommonGuiDialogLayout s_layout3 = { &s_page3, s_parts, s_buttonsOk };
static const CommonGuiDialogLayout s_layout4 = { &s_page4, s_parts, s_buttonsOk };

class ItemErrorButtonTextListener : public paf::ui::EventListener {
public:
	ItemErrorButtonTextListener(int32_t dialogId)
		: m_dialogId(dialogId)
	{
	}

	virtual ~ItemErrorButtonTextListener()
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
			float fontSize = 0.0f;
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

} /* anonymous namespace */

int32_t gamedataOpenItemErrorDialog(ItemErrorDialogParam *param, bool isHost)
{
	CommonGuiLayoutDialogParam layoutParam;
	CopyDialogParam(&layoutParam, param);
	layoutParam.heading = param->title;
	layoutParam.text = param->header;
	layoutParam.handler = param->handler;

	switch (param->contentType) {
	case 0:
		layoutParam.layout = s_layout0;
		break;
	case 1:
		layoutParam.layout = isHost ? s_layout1 : s_layout2;
		break;
	case 3:
		layoutParam.layout = s_layout3;
		break;
	case 4:
		layoutParam.layout = s_layout4;
		break;
	default:
		layoutParam.layout = s_layout2;
		break;
	}

	int32_t dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId < 0)
		return dialogId;

	paf::ui::Widget *w;
	w = SceCommonGuiDialog_8947FC23(dialogId, 24);
	if (w != NULL)
		w->SetTexture(param->icon);

	w = SceCommonGuiDialog_8947FC23(dialogId, 2);
	if (w != NULL)
		w->SetString(param->message);

	for (uint32_t i = 12; i <= 14; i++) {
		paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(dialogId, i);
		if (btn != NULL) {
			paf::graph::DrawObj *d = btn->GetDrawObj(1);
			if (d != NULL) {
				paf::math::v4 color = d->GetColor();
				color.set_w(0.0f);
				d->SetColor(color);
				btn->AddEventListener(0x100004,
						      new ItemErrorButtonTextListener(dialogId), false);
			}
		}
	}

	return dialogId;
}

void gamedataCloseItemErrorDialog(int32_t dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}
