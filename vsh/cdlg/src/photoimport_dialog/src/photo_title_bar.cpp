/*
 * ScePhotoImportDialogPlugin: PopupListDialog (0x8100A4F0..0x8100A7DB),
 * PhotoTitleBar (0x81004E18..0x81005887), and PhotoSelectBar (0x81005888..0x81005EF3).
 */
#include <stddef.h>
#include <scetypes.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include "popup_list_view.h"
#include "photo_title_bar.h"

namespace paf {
template<> __attribute__((noinline))
list<PhotoTitleItem, allocator<PhotoTitleItem> >::~list()
{
	PAF_LIST_DESTROY_ALL
}

template<> __attribute__((noinline)) void
list<PhotoTitleItem, allocator<PhotoTitleItem> >::clear()
{
	if (head != NULL) {
		_Node *node = head->next;
		if (node != head) {
			do {
				_Node *next = node->next;
				destroy(&node->value);
				PAF_NODE_FREE(node);
				node = next;
			} while (node != head);
		}
		head->prev = head;
		head->next = head;
		count = 0;
	}
}
}

using namespace paf;

static const uint32_t kTitleBgPlaneHash = 0x88C69069u;
static const uint32_t kTitleDefaultTemplateHash = 0xC1B56018u;
static const uint32_t kTitleRootWidgetHash = 0x0869DE74u;
static const uint32_t kTitleTextWidgetHash = 0xE0F4A49Eu;
static const uint32_t kTitleButtonWidgetHash = 0x3672F0CFu;
static const int32_t kEventButtonDecide = 0x10000008;

/* ===== PopupListDialog ===== */

/* 0x8100A4F0 */
__attribute__((noinline))
PopupListDialog::PopupListDialog()
	: EventDispatcher(),
	  m_param()
{
}

/* 0x8100A528 / 0x8100A5B2 */
PopupListDialog::~PopupListDialog()
{
}

/* 0x8100A5C2 */
SceInt32 PopupListDialog::Open(const PopupListDialogParam &param)
{
	PopupListViewConfig cfg;
	cfg.topLimit = 240.0f;
	cfg.bottomLimit = -240.0f;
	cfg.leftLimit = -480.0f;
	cfg.rightLimit = 480.0f;
	cfg.plugin = param.plugin;
	cfg.titleText = param.title;
	cfg.legacyLabels = param.items;
	if (cfg.legacyLabels.size() == 0)
		cfg.itemCount = param.itemCount;
	cfg.initialSelectIndex = param.initialSelectIndex;
	cfg.leftPad = 100.0f;
	cfg.rightPad = 50.0f;

	PopupListViewSetCloseCallback(&cfg, CloseCB, this);
	m_param = param;
	return PopupListViewOpen(cfg, 0, 0);
}

/* 0x8100A782 */
SceInt32 PopupListDialog::Close()
{
	PopupListViewPopTo(0);
	return 0;
}

/* 0x8100A78E */
void PopupListDialog::OnOpened()
{
}

/* 0x8100A790 */
void PopupListDialog::OnClosed(SceInt32 selectedIndex)
{
	SceInt32 idx = selectedIndex;
	Notify(selectedIndex >= 0 ? 1 : 0, &idx);
}

/* 0x8100A7C0 */
void PopupListDialog::CloseCB(SceInt32 selectedIndex, void *userdata)
{
	if (userdata != NULL)
		static_cast<PopupListDialog *>(userdata)->OnClosed(selectedIndex);
}

/* ===== PhotoTitleBar ===== */

/* 0x81004E18 */
PhotoTitleBar::PhotoTitleBar()
	: EventListener(),
	  m_plugin(NULL),
	  m_parent(NULL),
	  m_items(),
	  m_popup()
{
}

/* 0x81004E54 / 0x81004E9C */
PhotoTitleBar::~PhotoTitleBar()
{
}

/* 0x81005874 */
void PhotoTitleBar::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	(void)sender;
	(void)event;
	(void)arg;
}

/* 0x81004EE8 */
void PhotoTitleBar::Init(Plugin *plugin, ui::Widget *parent, const IDParam &bgTemplateId)
{
	m_popup.AddListener(this);
	if (m_plugin != NULL)
		return;

	Plugin::TemplateOpenParam openParam;
	if (plugin->TemplateOpen(parent, bgTemplateId, openParam) == 0) {
		m_plugin = plugin;
		m_parent = parent;
		ui::Widget *bg = parent->FindChild(IDParam(kTitleBgPlaneHash), 2);
		if (bg != NULL)
			bg->SetParent(bg->m_parent, NULL, 6);
	}
}

/* 0x81004FBA */
void PhotoTitleBar::Finalize()
{
	for (list<PhotoTitleItem>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
		if (it->widget != NULL)
			it->widget->DestroyWidget();
	}
	m_items.clear();
	m_plugin = NULL;
	m_parent = NULL;
	m_popup.RemoveListener(this);
}

/* 0x81004FFE */
void PhotoTitleBar::AnimateShow(PhotoTitleItem &item)
{
	if (item.widget == NULL)
		return;

	Timer *alphaTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetMetaAlpha(1.0f, alphaTimer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	Timer *posTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetPos(zero, posTimer, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
}

/* 0x8100513E */
ui::Widget *PhotoTitleBar::CreateTitleWidget(ui::Widget *parent, PhotoTitleItem &item)
{
	Plugin::TemplateOpenParam openParam;
	if (m_plugin->TemplateOpen(parent, item.templateId, openParam) != 0)
		return NULL;

	ui::Widget *root = parent->FindChild(IDParam(kTitleRootWidgetHash), 2);
	if (root == NULL)
		return NULL;

	root->m_name.SetID(string(""));
	root->SetParent(root->m_parent, NULL, 6);
	item.widget = root;

	ui::Widget *textWidget = root->FindChild(IDParam(kTitleTextWidgetHash), 2);
	if (textWidget != NULL && textWidget->IsInherit(ui::Text::TypeName()))
		textWidget->SetString(item.title);

	ui::Widget *btnWidget = root->FindChild(IDParam(kTitleButtonWidgetHash), 0);
	if (btnWidget != NULL && btnWidget->IsInherit(ui::Button::TypeName()))
		btnWidget->Hide(0.0f, 0.0f);

	return root;
}

/* 0x81005550 */
void PhotoTitleBar::AnimateHide(PhotoTitleItem &item, const math::v4 &targetPos,
				void (*animCb)(Timer *, ui::AnimListener *, void *, void *, void *))
{
	if (item.widget == NULL)
		return;

	Timer *alphaTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetMetaAlpha(0.0f, alphaTimer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	Timer *posTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetPos(targetPos, posTimer, ui::Widget::ANIM_MOVE, 0, 0.0f, animCb, this);
}

/* 0x81005660 */
void PhotoTitleBar::Push(const PhotoTitleItem &item)
{
	if (m_plugin == NULL)
		return;

	PhotoTitleItem copy = item;
	copy.widget = NULL;
	if (copy.templateId.m_idhash == 0)
		copy.templateId.m_idhash = kTitleDefaultTemplateHash;

	if (m_items.size() != 0) {
		math::v4 leftOff(-400.0f, 0.0f, 0.0f, 0.0f);
		AnimateHide(m_items.front(), leftOff, NULL);
	}

	ui::Widget *created = CreateTitleWidget(m_parent, copy);
	if (created != NULL) {
		math::v4 startPos = (m_items.size() != 0)
			? math::v4(400.0f, 0.0f, 0.0f, 0.0f)
			: math::v4(0.0f, 0.0f, 0.0f, 0.0f);
		created->SetPos(startPos, NULL, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		AnimateShow(copy);
		m_items.push_front(copy);
	}
}

/* 0x810057FA */
void PhotoTitleBar::Pop()
{
	if (m_plugin == NULL || m_items.size() == 0)
		return;

	math::v4 rightOff(400.0f, 0.0f, 0.0f, 0.0f);
	AnimateHide(m_items.front(), rightOff, DestroyWidgetCB);
	m_items.pop_front();

	if (m_items.size() != 0)
		AnimateShow(m_items.front());
}

/* 0x81005876 */
void PhotoTitleBar::DestroyWidgetCB(Timer *timer, ui::AnimListener *listener,
				    void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)argA;
	(void)userdata;
	(void)argC;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

/* ===== PhotoSelectBar ===== */

const math::v4 PhotoSelectBar::s_hiddenPos(0.0f, -272.0f, 0.0f, 0.0f);

/* 0x81005888 */
PhotoSelectBar::PhotoSelectBar(Plugin *plugin, const IDParam &templateId, const IDParam &barId)
	: EventDispatcher(),
	  m_plugin(plugin),
	  m_templateId(templateId),
	  m_barId(barId),
	  m_parent(NULL),
	  m_flags(0)
{
}

/* 0x810058E8 / 0x81005936 */
PhotoSelectBar::~PhotoSelectBar()
{
}

/* 0x8100598A */
SceInt32 PhotoSelectBar::Init(ui::Widget *parent)
{
	m_flags = 0;
	Plugin::TemplateOpenParam openParam;
	SceInt32 ret = m_plugin->TemplateOpen(parent, m_templateId, openParam);
	if (ret == 0)
		m_parent = parent;
	return ret;
}

/* 0x810059DA */
void PhotoSelectBar::RegisterButton(const IDParam &buttonId)
{
	if (m_parent == NULL)
		return;

	ui::Widget *bar = m_parent->FindChild(m_barId, 2);
	if (bar == NULL)
		return;

	ui::Widget *btn = bar->FindChild(buttonId, 0);
	if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
		btn->AddEventCallback(kEventButtonDecide, ButtonDecideCB, this);
}

/* 0x81005A7A */
void PhotoSelectBar::Show()
{
	if ((m_flags & 1u) != 0)
		return;

	if (m_parent != NULL) {
		ui::Widget *bar = m_parent->FindChild(m_barId, 0);
		if (bar != NULL) {
			math::v4 size = *bar->GetSize(0);
			math::v4 showPos(s_hiddenPos.extract_x(),
					 s_hiddenPos.extract_y() + size.extract_y(),
					 s_hiddenPos.extract_z(),
					 s_hiddenPos.extract_w());
			paf::Timer *posTimer = new paf::Timer(200.0f, 0, false, -1, NULL);
			bar->SetPos(showPos, posTimer, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

			paf::Timer *showTimer = new paf::Timer(200.0f, 0, false, -1, NULL);
			bar->Show(0xFFu, showTimer, NULL, 0.0f);
		}
	}
	m_flags |= 1u;
}

/* 0x81005C00 */
void PhotoSelectBar::Hide()
{
	if ((m_flags & 1u) == 0)
		return;

	if (m_parent != NULL) {
		ui::Widget *bar = m_parent->FindChild(m_barId, 0);
		if (bar != NULL) {
			paf::Timer *posTimer = new paf::Timer(200.0f, 0, false, -1, NULL);
			bar->SetPos(s_hiddenPos, posTimer, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

			paf::Timer *hideTimer = new paf::Timer(200.0f, 0, false, -1, NULL);
			bar->Hide(0xFFu, hideTimer, NULL, 0.0f);
		}
	}
	m_flags &= ~1u;
}

/* 0x81005D7A */
void PhotoSelectBar::EnableButton(const IDParam &buttonId)
{
	if (m_parent == NULL)
		return;

	ui::Widget *bar = m_parent->FindChild(m_barId, 2);
	if (bar == NULL)
		return;

	ui::Widget *btn = bar->FindChild(buttonId, 0);
	if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
		static_cast<ui::ButtonBase *>(btn)->Enable(false);
}

/* 0x81005DD6 */
void PhotoSelectBar::DisableButton(const IDParam &buttonId)
{
	if (m_parent == NULL)
		return;

	ui::Widget *bar = m_parent->FindChild(m_barId, 2);
	if (bar == NULL)
		return;

	ui::Widget *btn = bar->FindChild(buttonId, 0);
	if (btn != NULL && btn->IsInherit(ui::Button::TypeName()))
		static_cast<ui::ButtonBase *>(btn)->Disable(false);
}

/* 0x81005E34 */
void PhotoSelectBar::OnButtonDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	if (handler == NULL)
		return;

	IDParam id = static_cast<ui::Widget *>(handler)->m_name;
	Notify(0, &id);
}

/* 0x81005EC2 */
void PhotoSelectBar::ButtonDecideCB(int32_t type, ui::Handler *handler,
				    ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<PhotoSelectBar *>(userdata)->OnButtonDecide(type, handler, event);
}
