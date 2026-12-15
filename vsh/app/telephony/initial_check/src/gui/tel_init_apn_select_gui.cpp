/*
 * tel_init_apn_select_gui.cpp: TelInitApnSelectGui ("SceTelInitApnSelectGui")
 * (3.650.011-CEX: 0x81003ccc..0x81005753).
 */
#define TEL_OBSERVABLE_IMPL_NOINLINE_CTOR
#include <stddef.h>
#include <stdint.h>
#include <std/map>
#include <std/new>
#include <std/string>
#include <std/vector>
#include <common/string_util.h>
#include <plugin.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include <widget/w_dialog.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "src/tel_init_gui.h"

using namespace telephony;
using namespace telephony::gui::common;
using namespace telephony::initial_check;

namespace {

static const CommonGuiDialogPage s_apnSelectPage = {
	{ 0x3195C269, 0x00000000, 0x00000000 }
};

static const paf::ui::Dialog::PartsList s_apnSelectParts[] = {
	{ 0x18, paf::IDParam(0x8462FBDF) },
	{ 0x0B, paf::IDParam(0xD635CD6F) },
	{ 0x0C, paf::IDParam(0x5049F5E4) },
	{ 0, paf::IDParam(0u) }
};

static const CommonGuiDialogButton s_apnSelectButtons[] = {
	{ 0x0C, 0x00000000, 2, 0x20413274 },
	{ 0, 0, 0, 0 }
};

static const CommonGuiDialogLayout s_apnSelectLayout = {
	&s_apnSelectPage,
	s_apnSelectParts,
	s_apnSelectButtons
};

class TelInitApnSelectItemFactory : public paf::ui::listview::ItemFactory {
public:
	__attribute__((noinline)) TelInitApnSelectItemFactory(
		paf::Plugin *plugin,
		const TelObjectList<TelOperatorApnInfo> &apnList,
		int *selectedIndex,
		paf::ui::Widget *okButton)
		: m_plugin(plugin),
		  m_apnList(apnList),
		  m_selectedIndex(selectedIndex),
		  m_okButton(okButton),
		  m_lastButtonId(0),
		  m_maxTextWidth(0.0f)
	{
		if (m_okButton != NULL)
			m_okButton->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
						     OnOkButtonDecideCallback, this);
	}

	virtual ~TelInitApnSelectItemFactory();

	virtual paf::ui::ListItem *Create(CreateParam &param)
	{
		paf::Plugin::TemplateOpenParam openParam;
		int32_t ret = m_plugin->TemplateOpen(
			param.m_parent, paf::IDParam(0x6204FDF1), openParam);

		if (ret != 0)
			return NULL;

		paf::ui::ListItem *item =
			(param.m_parent->FindChild(paf::IDParam(0xBA9973E9), 0) != NULL &&
			 param.m_parent->FindChild(paf::IDParam(0xBA9973E9), 0)
				 ->IsInherit(paf::ui::ListItem::TypeName()))
				? static_cast<paf::ui::ListItem *>(
					  param.m_parent->FindChild(paf::IDParam(0xBA9973E9), 0))
				: NULL;

		if (item == NULL)
			return NULL;

		paf::ui::Text *text =
			(item->FindChild(paf::IDParam(0xC398AC1E), 0) != NULL &&
			 item->FindChild(paf::IDParam(0xC398AC1E), 0)
				 ->IsInherit(paf::ui::Text::TypeName()))
				? static_cast<paf::ui::Text *>(
					  item->FindChild(paf::IDParam(0xC398AC1E), 0))
				: NULL;

		if (text != NULL) {
			const paf::vector<TelOperatorApnInfo> &list = m_apnList.GetItems();
			paf::wstring label;

			if (param.m_cell < static_cast<int>(list.size())) {
				label = TelApnInfoListUtil::GetContractName(
					list[param.m_cell], m_plugin);
			} else {
				const wchar_t *otherStr =
					m_plugin->GetString(paf::IDParam(0x52D634ED));
				if (otherStr != NULL)
					label = otherStr;
			}
			text->SetString(label);
		}

		paf::ui::Button *btn =
			(item->FindChild(paf::IDParam(0x23BCE8C9), 0) != NULL &&
			 item->FindChild(paf::IDParam(0x23BCE8C9), 0)
				 ->IsInherit(paf::ui::Button::TypeName()))
				? static_cast<paf::ui::Button *>(
					  item->FindChild(paf::IDParam(0x23BCE8C9), 0))
				: NULL;

		if (btn != NULL)
			btn->AddEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE,
					      OnItemButtonDecideCallback, this);

		paf::ui::Plane *check =
			(item->FindChild(paf::IDParam(0xE7E507B2), 0) != NULL &&
			 item->FindChild(paf::IDParam(0xE7E507B2), 0)
				 ->IsInherit(paf::ui::Plane::TypeName()))
				? static_cast<paf::ui::Plane *>(
					  item->FindChild(paf::IDParam(0xE7E507B2), 0))
				: NULL;

		if (check != NULL) {
			if (m_selectedIndex != NULL && *m_selectedIndex == param.m_cell)
				check->Show(0xff, NULL, NULL, 0.0f);
			else
				check->Hide(0.0f, 0.0f);
		}

		if (text != NULL)
			m_textMap[text] = false;
		return item;
	}

	static void OnItemButtonDecideCallback(int32_t type, paf::ui::Handler *self,
					       paf::ui::Event *event, void *userdata)
	{
		if (userdata != NULL)
			static_cast<TelInitApnSelectItemFactory *>(userdata)->OnItemButtonDecide(
				type, self, event, userdata);
	}

	virtual void OnItemButtonDecide(int32_t type, paf::ui::Handler *self,
					paf::ui::Event *event, void *userdata)
	{
		(void)type;
		(void)event;
		(void)userdata;
		paf::ui::Widget *btn = static_cast<paf::ui::Widget *>(self);

		if (btn == NULL)
			return;

		int idx = 0;

		for (paf::map<paf::ui::Widget *, bool>::iterator it = m_textMap.begin();
		     it != m_textMap.end(); ++it, ++idx) {
			paf::ui::Widget *textWidget = it->first;
			paf::ui::Widget *item = (textWidget != NULL) ? textWidget->m_parent : NULL;

			if (item == NULL)
				continue;

			paf::ui::Button *itemBtn =
				(item->FindChild(paf::IDParam(0x23BCE8C9), 0) != NULL &&
				 item->FindChild(paf::IDParam(0x23BCE8C9), 0)
					 ->IsInherit(paf::ui::Button::TypeName()))
					? static_cast<paf::ui::Button *>(
						  item->FindChild(paf::IDParam(0x23BCE8C9), 0))
					: NULL;
			paf::ui::Plane *check =
				(item->FindChild(paf::IDParam(0xE7E507B2), 0) != NULL &&
				 item->FindChild(paf::IDParam(0xE7E507B2), 0)
					 ->IsInherit(paf::ui::Plane::TypeName()))
					? static_cast<paf::ui::Plane *>(
						  item->FindChild(paf::IDParam(0xE7E507B2), 0))
					: NULL;

			if (itemBtn == btn) {
				if (m_selectedIndex != NULL)
					*m_selectedIndex = idx;
				if (check != NULL)
					check->Show(0xff, NULL, NULL, 0.0f);
			} else if (check != NULL) {
				check->Hide(0.0f, 0.0f);
			}
		}

		if (m_okButton != NULL &&
		    m_okButton->IsInherit(paf::ui::ButtonBase::TypeName())) {
			static_cast<paf::ui::ButtonBase *>(m_okButton)->Enable(false);
		}
	}

	virtual void OnOkButtonDecide(int32_t type, paf::ui::Handler *self,
				      paf::ui::Event *event, void *userdata)
	{
		(void)type;
		(void)self;
		(void)event;
		(void)userdata;
	}

	static void OnOkButtonDecideCallback(int32_t type, paf::ui::Handler *self,
					     paf::ui::Event *event, void *userdata)
	{
		if (userdata != NULL)
			static_cast<TelInitApnSelectItemFactory *>(userdata)->OnOkButtonDecide(
				type, self, event, userdata);
	}

	virtual void OnTextResize(int32_t type, paf::ui::Handler *self,
				  paf::ui::Event *event, void *userdata)
	{
		(void)type;
		(void)event;
		(void)userdata;
		paf::ui::Widget *w = static_cast<paf::ui::Widget *>(self);

		if (w == NULL || !w->IsInherit(paf::ui::Text::TypeName()))
			return;

		paf::math::v4 size = *w->GetSize(0);
		float width = size.extract_x();

		if (width > m_maxTextWidth)
			m_maxTextWidth = width;
		if (m_maxTextWidth > 550.0f)
			m_maxTextWidth = 550.0f;

		paf::ui::Widget *btn = (w->m_parent != NULL) ? w->m_parent->m_parent : NULL;

		if (btn == NULL || !btn->IsInherit(paf::ui::Button::TypeName()))
			return;

		if (m_textMap[w]) {
			paf::Timer *timer = new (telGetAllocator()) paf::Timer(200.0f);

			btn->Show(0xff, timer, NULL, 0.0f);
		} else if (btn->m_name.GetIDHash() == m_lastButtonId) {
			for (paf::map<paf::ui::Widget *, bool>::iterator it = m_textMap.begin();
			     it != m_textMap.end(); ++it) {
				if (!it->second) {
					paf::math::v4 newSize = *it->first->GetSize(0);

					newSize.set_x(m_maxTextWidth);

					it->first->SetSize(newSize, NULL, 0x10004, 0, 0.0f,
							   NULL, NULL);
					it->first->SetAdjust(0, 1, 0);
					it->second = true;
				}
			}
		}
	}

private:
	paf::Plugin *m_plugin;
	TelObjectList<TelOperatorApnInfo> m_apnList;
	int *m_selectedIndex;
	paf::ui::Widget *m_okButton;
	uint32_t m_lastButtonId;
	float m_maxTextWidth;
	paf::map<paf::ui::Widget *, bool> m_textMap;
};

__attribute__((noinline)) TelInitApnSelectItemFactory::~TelInitApnSelectItemFactory()
{
}

class TelInitApnSelectOpenHandler : public CommonGuiLayoutDialogOpenHandler {
public:
	__attribute__((noinline)) TelInitApnSelectOpenHandler(
		paf::Plugin *plugin,
		int *selectedIndex,
		const TelObjectList<TelOperatorApnInfo> &apnList)
		: m_plugin(plugin),
		  m_selectedIndex(selectedIndex),
		  m_apnList(apnList)
	{
	}

	virtual ~TelInitApnSelectOpenHandler();

	virtual void operator()(SceInt32 id)
	{
		paf::ui::Widget *okBtn = SceCommonGuiDialog_8947FC23(id, 12);

		if (okBtn != NULL) {
			static_cast<paf::ui::ButtonBase *>(okBtn)->Disable(false);
			paf::ui::Widget *parent = okBtn->m_parent;

			if (parent != NULL) {
				paf::ui::Widget *topDivider =
					parent->FindChild(paf::IDParam(0x1BCD9CA1), 0);
				if (topDivider != NULL)
					topDivider->Hide(0.0f, 0.0f);
				paf::ui::Widget *bottomDivider =
					parent->FindChild(paf::IDParam(0x85A75B2E), 0);
				if (bottomDivider != NULL)
					bottomDivider->Hide(0.0f, 0.0f);
			}
		}

		paf::ui::Widget *listWidget = SceCommonGuiDialog_8947FC23(id, 11);

		if (listWidget != NULL && listWidget->IsInherit(paf::ui::ListView::TypeName())) {
			paf::ui::ListView *listView = static_cast<paf::ui::ListView *>(listWidget);
			TelInitApnSelectItemFactory *factory = new (telGetAllocator())
				TelInitApnSelectItemFactory(m_plugin, m_apnList,
							    m_selectedIndex, okBtn);

			listView->SetItemFactory(factory);
			listView->InsertSegment(0, 1);

			paf::math::v4 cellSize(760.0f, 64.0f, 0.0f, 0.0f);

			listView->SetCellSizeDefault(0, cellSize);
			unsigned int count = m_apnList.GetItems().size() + 1;

			listView->InsertCell(0, 0, static_cast<int>(count));
			float margin = 760.0f * static_cast<float>(count);
			paf::math::v2 generateMargin(margin, margin);

			listView->SetGenerateMargin(generateMargin);
		}

		paf::ui::Widget *titleWidget = SceCommonGuiDialog_8947FC23(id, 24);

		if (titleWidget != NULL && titleWidget->IsInherit(paf::ui::Text::TypeName())) {
			const wchar_t *title = m_plugin->GetString(paf::IDParam(0x33D0B25C));

			if (title != NULL) {
				paf::wstring titleStr(title);
				static_cast<paf::ui::Text *>(titleWidget)->SetString(titleStr);
			}
		}
	}

private:
	paf::Plugin *m_plugin;
	int *m_selectedIndex;
	TelObjectList<TelOperatorApnInfo> m_apnList;
};

__attribute__((noinline)) TelInitApnSelectOpenHandler::~TelInitApnSelectOpenHandler()
{
}

} /* namespace */

TelInitApnSelectGui::TelInitApnSelectGui()
	: TelObservableImpl<TelInitApnSelectObservable>("SceTelInitApnSelectGui"),
	  m_selectedIndex(-1),
	  m_dialogId(-1)
{
}

TelInitApnSelectGui::~TelInitApnSelectGui()
{
}

static const paf::IDParam s_apnSelectPageId(0x3195C269);

paf::IDParam TelInitApnSelectGui::GetPageId() const
{
	return s_apnSelectPageId;
}

const TelInitGuiEventPage<TelInitApnSelectGui>::EventHandler *TelInitApnSelectGui::GetEventTable()
{
	static const EventHandler s_table[] = {
		{ 0, 0, NULL, NULL }
	};
	return s_table;
}

TelInitApnSelectGui *TelInitApnSelectGui::GetEventTarget()
{
	return this;
}

TelephonyResult TelInitApnSelectGui::Open(const TelObjectList<TelOperatorApnInfo> &apnList)
{
	TelephonyResult ret;

	m_apnList = apnList;
	m_selectedIndex = -1;

	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = GetPlugin();
	param.layout = s_apnSelectLayout;
	param.handler = this;
	param.openHandler = new (telGetAllocator())
		TelInitApnSelectOpenHandler(GetPlugin(), &m_selectedIndex, m_apnList);

	paf::thread::RMutex::main_thread_mutex.Lock();
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
	paf::thread::RMutex::main_thread_mutex.Unlock();

	if (m_dialogId < 0)
		ret.SetCode(m_dialogId);
	return ret;
}

void TelInitApnSelectGui::OnEnter()
{
}

void TelInitApnSelectGui::OnLeave()
{
}

void TelInitApnSelectGui::operator()(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	const paf::vector<TelOperatorApnInfo> &list = m_apnList.GetItems();

	if (m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(list.size())) {
		TelOperatorApnInfoEvent ev(TEL_INIT_EVENT_APN_SELECTED, 1, -1);

		ev.SetData(list[m_selectedIndex]);
		NotifyObservers(ev);
	} else {
		TelOperatorApnInfoEvent ev(TEL_INIT_EVENT_APN_SELECTED, 0, -1);

		NotifyObservers(ev);
	}
}
