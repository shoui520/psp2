/*
 * online_storage_join_dialog.cpp: Join/error layout dialog (0x81008EB0..0x810091A8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <plugin.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include <widget/w_dialog.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "online_storage_controller.h"

static const CommonGuiDialogPage s_joinDialogPage = {
	{ 0x3A918C2Cu, 0x438C7285u, 0xA542AFB2u }
};

static const CommonGuiDialogButton s_joinDialogButtons[] = {
	{ 12, 0x805BECA6u, 2, 0x20413274u },
	{ 0, 0, 0, 0 }
};

static const paf::ui::Dialog::PartsList s_joinDialogParts[] = {
	{ 1,  paf::IDParam(0xD0791765u) },
	{ 2,  paf::IDParam(0x66EA7A2Fu) },
	{ 24, paf::IDParam(0x2A35777Au) },
	{ 6,  paf::IDParam(0x34B37956u) },
	{ 12, paf::IDParam(0x5049F5E4u) },
	{ 13, paf::IDParam(0xBD559A97u) },
	{ 0,  paf::IDParam() }
};

/* 0x8103B780 / 0x8103B790 / 0x8103B920 */
class JoinButtonReadyListener : public paf::ui::EventListener {
public:
	explicit JoinButtonReadyListener(int dialogId)
		: m_dialogId(dialogId)
	{
	}

	virtual ~JoinButtonReadyListener()
	{
	}

	virtual int32_t Do(int32_t type, paf::ui::Handler *self, paf::ui::Event *e)
	{
		(void)type;
		(void)e;
		paf::ui::Widget *w = (paf::ui::Widget *)self;
		paf::graph::DrawObj *obj = w->GetDrawObj(1);
		if (obj == NULL || !obj->IsInherit(paf::graph::TextObj::DrawObjType()))
			return 0;
		paf::graph::TextObj *text = (paf::graph::TextObj *)obj;
		float point = 0.0f;
		text->GetStyleAttribute(paf::graph::TextStyleAttribute_Point, 0, point);
		if (point == 22.0f) {
			paf::math::v4 col = text->GetColor();
			col.set_w(1.0f);
			text->SetColor(col);
			return 0;
		}
		uint32_t lines = 0;
		if (text->GetLineCount(lines) != 0)
			return 0;
		if (lines > 1) {
			for (int i = 12; i <= 14; ++i) {
				paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, i);
				if (btn == NULL)
					continue;
				paf::graph::DrawObj *bobj = btn->GetDrawObj(1);
				if (bobj != NULL && bobj->IsInherit(paf::graph::TextObj::DrawObjType())) {
					((paf::graph::TextObj *)bobj)->SetStyleAttribute(
						paf::graph::TextStyleAttribute_Point, 0, 0, 22.0f);
				}
			}
		} else {
			for (int i = 12; i <= 14; ++i) {
				paf::ui::Widget *btn = SceCommonGuiDialog_8947FC23(m_dialogId, i);
				if (btn == NULL)
					continue;
				paf::graph::DrawObj *bobj = btn->GetDrawObj(1);
				if (bobj != NULL) {
					paf::math::v4 col = bobj->GetColor();
					col.set_w(1.0f);
					bobj->SetColor(col);
				}
			}
		}
		return 0;
	}

private:
	int m_dialogId;
};

/* 0x81008EB0 */
int onlineStorageOpenJoinDialog(const OnlineStorageJoinParam *param)
{
	CommonGuiLayoutDialogParam dlg;
	dlg.resourcePlugin = param->base.resourcePlugin;
	dlg.heading = param->heading;
	dlg.text = param->message;
	dlg.layout.page = &s_joinDialogPage;
	dlg.layout.parts = s_joinDialogParts;
	dlg.layout.buttons = s_joinDialogButtons;
	dlg.priority = 33;
	dlg.handler = param->handler;

	int id = SceCommonGuiDialog_CCFCD9A6(&dlg);
	if (id >= 0) {
		paf::ui::Widget *w = SceCommonGuiDialog_8947FC23(id, 24);
		if (w != NULL)
			w->SetTexture(param->icon);
		w = SceCommonGuiDialog_8947FC23(id, 2);
		if (w != NULL)
			w->SetString(param->subText);
		w = SceCommonGuiDialog_8947FC23(id, 12);
		if (w != NULL)
			w->AddEventListener(0x10000010, new JoinButtonReadyListener(id), true);
	}
	return id;
}
