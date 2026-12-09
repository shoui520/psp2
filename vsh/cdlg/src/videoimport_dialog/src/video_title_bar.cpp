/*
 * SceVideoImportDialogPlugin: VideoTitleBar (0x8100A358..0x8100B3D7),
 * VideoSelectBar (0x8100B3D8..0x8100B807), and VideoPopupListDialog (0x8100BF4C..0x8100C257).
 */
#include <stddef.h>
#include <scetypes.h>
#include <framework.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include "popup_list_view.h"
#include "video_title_bar.h"

namespace paf {
template<> __attribute__((noinline))
list<VideoTitleItem, allocator<VideoTitleItem> >::~list()
{
	PAF_LIST_DESTROY_ALL
}

template<> __attribute__((noinline)) void
list<VideoTitleItem, allocator<VideoTitleItem> >::clear()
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

struct VideoSortOption {
	IDParam labelId;
	SceInt32 sortOrder;
};

static VideoSortOption s_sortOptions[3] = {
	{ IDParam((uint32_t)0x0BB94ACAu), 1 },
	{ IDParam((uint32_t)0x1EE4ACAFu), 4 },
	{ IDParam((uint32_t)0x29C686ECu), 6 }
};

/* ===== VideoPopupListDialog ===== */

/* 0x8100BF4C */
__attribute__((noinline))
VideoPopupListDialog::VideoPopupListDialog()
	: EventDispatcher(),
	  m_param()
{
}

/* 0x8100BF90 / 0x8100C01A */
VideoPopupListDialog::~VideoPopupListDialog()
{
}

/* 0x8100C02A */
SceInt32 VideoPopupListDialog::Open(const VideoPopupListDialogParam &param)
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
	cfg.leftPad = 32.0f;
	cfg.rightPad = 32.0f;
	cfg.position = param.position;
	cfg.style = 3;
	cfg.dirMask = 32;

	PopupListViewSetCloseCallback(&cfg, CloseCB, this);
	m_param = param;
	return PopupListViewOpen(cfg, 0, 0);
}

/* 0x8100C208 */
SceInt32 VideoPopupListDialog::Close()
{
	PopupListViewPopTo(0);
	return 0;
}

/* 0x8100C214 */
void VideoPopupListDialog::OnOpened()
{
}

/* 0x8100C216 */
void VideoPopupListDialog::OnClosed(SceInt32 selectedIndex)
{
	SceInt32 idx = selectedIndex;
	Notify(selectedIndex >= 0 ? 1 : 0, &idx);
}

/* 0x8100C246 */
void VideoPopupListDialog::CloseCB(SceInt32 selectedIndex, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoPopupListDialog *>(userdata)->OnClosed(selectedIndex);
}

/* ===== VideoTitleBar ===== */

/* 0x8100A358 */
VideoTitleBar::VideoTitleBar()
	: EventListener(),
	  m_plugin(NULL),
	  m_parent(NULL),
	  m_items(),
	  m_popup(),
	  m_popupPos(0.0f, 0.0f, 0.0f, 0.0f)
{
}

/* 0x8100A3A0 / 0x8100A3E8 */
inline VideoTitleBar::~VideoTitleBar()
{
}

/* 0x8100A434 */
void VideoTitleBar::Init(Plugin *plugin, ui::Widget *parent, const IDParam &bgTemplateId)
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

/* 0x8100A506 */
void VideoTitleBar::Finalize()
{
	for (list<VideoTitleItem>::iterator it = m_items.begin(); it != m_items.end(); ++it) {
		if (it->widget != NULL)
			it->widget->DestroyWidget();
	}
	m_items.clear();
	m_plugin = NULL;
	m_parent = NULL;
	m_popup.RemoveListener(this);
}

/* 0x8100A54A */
void VideoTitleBar::AnimateShow(VideoTitleItem &item)
{
	if (item.widget == NULL)
		return;

	Timer *alphaTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetMetaAlpha(1.0f, alphaTimer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	Timer *posTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetPos(zero, posTimer, ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
}

/* 0x8100A68A */
ui::Widget *VideoTitleBar::CreateTitleWidget(ui::Widget *parent, VideoTitleItem &item)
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
	if (btnWidget != NULL && btnWidget->IsInherit(ui::Button::TypeName())) {
		math::v4 btnPos = btnWidget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		m_popupPos = math::v4(btnPos.extract_x() - 128.0f, btnPos.extract_y() - 32.0f,
				      btnPos.extract_z(), btnPos.extract_w());
		btnWidget->Hide(0.0f, 0.0f);

		SceInt32 foundIdx = -1;
		if (item.sortMode == 1) {
			for (SceInt32 i = 0; i < 3; ++i) {
				if (s_sortOptions[i].sortOrder == item.sortOrder) {
					foundIdx = i;
					break;
				}
			}
		}

		if (foundIdx >= 0) {
			const wchar_t *label = m_plugin->GetString(s_sortOptions[foundIdx].labelId);
			wstring labelStr(label != NULL ? label : L"");
			btnWidget->SetString(labelStr);
			btnWidget->Show(0xFFu, NULL, NULL, 0.0f);
			btnWidget->AddEventCallback(kEventButtonDecide, SortButtonDecideCB, this);
		}
	}

	return root;
}

/* 0x8100AC28 */
void VideoTitleBar::AnimateHide(VideoTitleItem &item, const math::v4 &targetPos,
				void (*animCb)(Timer *, ui::AnimListener *, void *, void *, void *))
{
	if (item.widget == NULL)
		return;

	Timer *alphaTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetMetaAlpha(0.0f, alphaTimer, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	Timer *posTimer = new Timer(200.0f, 0, false, -1, NULL);
	item.widget->SetPos(targetPos, posTimer, ui::Widget::ANIM_MOVE, 0, 0.0f, animCb, this);
}

/* 0x8100AD38 */
void VideoTitleBar::Push(const VideoTitleItem &item)
{
	if (m_plugin == NULL)
		return;

	VideoTitleItem copy = item;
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

/* 0x8100AED2 */
void VideoTitleBar::Pop()
{
	if (m_plugin == NULL || m_items.size() == 0)
		return;

	math::v4 rightOff(400.0f, 0.0f, 0.0f, 0.0f);
	AnimateHide(m_items.front(), rightOff, DestroyWidgetCB);
	m_items.pop_front();

	if (m_items.size() != 0)
		AnimateShow(m_items.front());
}

/* 0x8100AF4E */
void VideoTitleBar::OnSortButtonDecide()
{
	Framework::Instance()->PlayCommonSE(1, 1.0f, 0);

	VideoTitleItem &top = m_items.front();
	if (top.sortMode != 1)
		return;

	VideoPopupListDialogParam param;
	param.plugin = m_plugin;
	param.parentWidget = top.widget;
	param.position = m_popupPos;
	param.itemCount = 0;
	param.initialSelectIndex = -1;

	for (SceInt32 i = 0; i < 3; ++i) {
		const wchar_t *label = m_plugin->GetString(s_sortOptions[i].labelId);
		wstring labelStr(label != NULL ? label : L"");
		param.items.push_back(labelStr);
		if (top.sortOrder == s_sortOptions[i].sortOrder)
			param.initialSelectIndex = i;
	}

	m_popup.Open(param);
}

/* 0x8100B0C6 */
void VideoTitleBar::SortButtonDecideCB(int32_t type, ui::Handler *handler,
				       ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	if (userdata != NULL)
		static_cast<VideoTitleBar *>(userdata)->OnSortButtonDecide();
}

/* 0x8100B0D8 */
void VideoTitleBar::DestroyWidgetCB(Timer *timer, ui::AnimListener *listener,
				    void *argA, void *userdata, void *argC)
{
	(void)timer;
	(void)argA;
	(void)userdata;
	(void)argC;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

/* 0x8100B0E4 */
void VideoTitleBar::OnPopupEvent(int32_t event, const SceInt32 *selectedIndex)
{
	if (event == 1 && selectedIndex != NULL) {
		VideoTitleItem &top = m_items.front();
		SceUInt32 idx = static_cast<SceUInt32>(*selectedIndex);
		if (top.sortMode == 1) {
			SceInt32 newOrder = (idx < 3u) ? s_sortOptions[idx].sortOrder : 0;
			if (top.sortOrder != newOrder) {
				top.sortOrder = newOrder;
				ui::Widget *btn = top.widget->FindChild(IDParam(kTitleButtonWidgetHash), 0);
				if (btn != NULL && btn->IsInherit(ui::Button::TypeName())) {
					const wchar_t *label = m_plugin->GetString(s_sortOptions[idx].labelId);
					wstring labelStr(label != NULL ? label : L"");
					btn->SetString(labelStr);
				}
				if (top.sortCallback != NULL && newOrder != 0)
					top.sortCallback(newOrder, top.sortCallbackArg);
			}
		}
	}
	m_popup.Close();
}

/* 0x8100B33E */
void VideoTitleBar::OnEvent(EventDispatcher *sender, int32_t event, void *arg)
{
	if (sender == &m_popup)
		OnPopupEvent(event, static_cast<const SceInt32 *>(arg));
}

/* ===== VideoSelectBar ===== */

const math::v4 VideoSelectBar::s_hiddenPos(0.0f, -272.0f, 0.0f, 0.0f);

/* 0x8100B3D8 */
VideoSelectBar::VideoSelectBar(Plugin *plugin, const IDParam &templateId, const IDParam &barId)
	: EventDispatcher(),
	  m_plugin(plugin),
	  m_templateId(templateId),
	  m_barId(barId),
	  m_parent(NULL),
	  m_flags(0)
{
}

/* 0x8100B438 / 0x8100B486 */
VideoSelectBar::~VideoSelectBar()
{
}

/* 0x8100B4DA */
SceInt32 VideoSelectBar::Init(ui::Widget *parent)
{
	m_flags = 0;
	Plugin::TemplateOpenParam openParam;
	SceInt32 ret = m_plugin->TemplateOpen(parent, m_templateId, openParam);
	if (ret == 0)
		m_parent = parent;
	return ret;
}

/* 0x8100B52A */
void VideoSelectBar::RegisterButton(const IDParam &buttonId)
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

/* 0x8100B5CC */
void VideoSelectBar::Hide()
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

/* 0x8100B748 */
void VideoSelectBar::OnButtonDecide(int32_t type, ui::Handler *handler, ui::Event *event)
{
	(void)type;
	(void)event;
	if (handler == NULL)
		return;
	ui::Widget *widget = static_cast<ui::Widget *>(handler);
	IDParam id = widget->m_name;
	Notify(0, &id);
}

/* 0x8100B7D6 */
void VideoSelectBar::ButtonDecideCB(int32_t type, ui::Handler *handler,
				    ui::Event *event, void *userdata)
{
	if (userdata != NULL)
		static_cast<VideoSelectBar *>(userdata)->OnButtonDecide(type, handler, event);
}
