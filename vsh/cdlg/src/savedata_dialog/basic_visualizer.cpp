/*
 * basic_visualizer.cpp: BasicVisualizer (paf::ui::filelist::Visualizer subclass
 * with template instantiation, async image decoding via BasicImageJob, shadow &
 * checkbox layouters, and event/focus forwarding).
 */
#include "savedata_filelist.h"
#include <std/string.h>
#include <common/string_util.h>
#include <file/file.h>
#include <file/localfile.h>
#include <file/memfile.h>
#include <file/httpfile.h>
#include <file/openurl.h>

namespace filelist {

namespace {

static const char kBasicVisualizerTypeName[] = "basic_visualizer";

static const SceUInt32 kEventFocusIn = 0x2000Du;
static const SceUInt32 kEventFocusOut = 0x2000Fu;
static const SceUInt32 kEventDecide = 0x10001u;
static const SceUInt32 kEventKey = 0x10002u;
static const SceUInt32 kEventCheckBoxChanged = 0x1000000Bu;
static const float kShadowPaddingPx = 32.0f;
static const SceInt32 kSurfaceRetryError = -2135994332; /* 0x80AF5024 */

/* Static widget/template IDs initialized at startup */
static const paf::IDParam kShadowTemplateId("filelist_template_common_shadow");
static const paf::IDParam kShadowWidgetId("filelist_widget_common_shadow");
static const paf::IDParam kShadowBodyId("filelist_widget_common_shadow_body");
static const paf::IDParam kCheckBoxTemplateId("filelist_template_common_check_box");
static const paf::IDParam kCheckBoxWidgetId("filelist_widget_common_check_box");
static const paf::IDParam kCheckBoxBodyId("filelist_widget_common_check_box_body");

/* Layouter that keeps shadow body 32px wider and taller than the shadow container */
class ShadowBodyLayouter : public paf::ui::Layouter {
public:
	explicit ShadowBodyLayouter(paf::ui::Widget *body)
		: paf::ui::Layouter(NULL, NULL),
		  m_body(body)
	{
	}

	virtual ~ShadowBodyLayouter()
	{
	}

	virtual int32_t OnUpdate_core()
	{
		if (m_dirty != 0 && m_widget != NULL && m_body != NULL) {
			paf::math::v4 baseSize = *m_widget->GetSize(0);
			paf::math::v4 shadowSize(baseSize.extract_x() + kShadowPaddingPx,
				baseSize.extract_y() + kShadowPaddingPx,
				baseSize.extract_z(),
				baseSize.extract_w());
			m_body->SetSize(shadowSize, NULL, paf::ui::Widget::ANIM_SIZE,
				0, 0.0f, NULL, NULL);
		}
		return paf::ui::Layouter::OnUpdate_core();
	}

	paf::ui::Widget *m_body;
};

/* Layouter that delegates checkbox placement to BasicVisualizer::LayoutCheckBox */
class CheckBoxLayouter : public paf::ui::Layouter {
public:
	CheckBoxLayouter(BasicVisualizer *visualizer, paf::ui::Widget *checkBox)
		: paf::ui::Layouter(NULL, NULL),
		  m_visualizer(visualizer),
		  m_checkBox(checkBox)
	{
	}

	virtual ~CheckBoxLayouter()
	{
	}

	virtual int32_t OnUpdate_core()
	{
		if (m_dirty != 0 && m_visualizer != NULL)
			m_visualizer->LayoutCheckBox(m_checkBox);
		return paf::ui::Layouter::OnUpdate_core();
	}

	BasicVisualizer *m_visualizer;
	paf::ui::Widget *m_checkBox;
};

/*
 * Asynchronous image decoder job for BasicVisualizer::SetImageFromPathEx (248 bytes, 0xF8).
 */
class BasicImageJob : public paf::common::SlotJobItem {
public:
	BasicImageJob(BasicVisualizer *visualizer, paf::ui::Widget *targetWidget,
		const paf::string &path, SceUInt32 openFlags,
		paf::graph::SurfacePool *pool,
		const paf::graph::Surface::LoadOption *option,
		SceInt32 texIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallback,
		const void *buf, SceSize bufSize)
		: paf::common::SlotJobItem("BasicImageJob", NULL),
		  m_visualizer(visualizer),
		  m_targetWidget(targetWidget),
		  m_openArg(NULL),
		  m_openUrl(NULL),
		  m_path(path),
		  m_openFlags(openFlags),
		  m_surfacePool(pool),
		  m_loadOption(),
		  m_texIndex(texIndex),
		  m_fallbackSurface(fallback),
		  m_loadedSurface(),
		  m_buf(buf),
		  m_bufSize(bufSize)
	{
		if (option != NULL)
			sce_paf_memcpy(&m_loadOption, option, sizeof(m_loadOption));
		m_loadOption.cancel = IsCanceledCallback;
		m_loadOption.cancel_userdata = this;
	}

	virtual ~BasicImageJob()
	{
		if (m_openArg != NULL)
			delete m_openArg;
	}

	static bool IsCanceledCallback(void *userData)
	{
		return static_cast<BasicImageJob *>(userData)->IsCanceled();
	}

	virtual int Run()
	{
		for (int retry = 30; retry >= 0; --retry) {
			paf::common::SharedPtr<paf::File> file;
			int32_t openErr = 0;

			if (m_openArg != NULL) {
				if (m_openArg->file_type == paf::File::Type_Local)
					file.reset(new paf::LocalFile());
				else if (m_openArg->file_type == paf::File::Type_Mem)
					file.reset(new paf::MemFile());
				else if (m_openArg->file_type == paf::File::Type_Http)
					file.reset(new paf::HttpFile());

				if (file.get() != NULL) {
					openErr = file->Open(m_openArg);
					if (openErr < 0)
						file.reset();
				}
			} else if (m_openUrl != NULL) {
				file = m_openUrl->Open(m_path.c_str(), m_openFlags, 0, &openErr);
			} else if ((m_buf == NULL || m_bufSize == 0) && !m_path.empty()) {
				file = paf::LocalFile::Open(m_path.c_str(), m_openFlags, 0, &openErr);
			}

			if (m_buf != NULL && m_bufSize != 0) {
				m_loadedSurface = paf::graph::Surface::Load(m_surfacePool,
					const_cast<void *>(m_buf), (int64_t)m_bufSize,
					&m_loadOption);
				if (m_loadOption.error != kSurfaceRetryError)
					break;
				continue;
			}

			if (file.get() == NULL)
				break;

			m_loadedSurface = paf::graph::Surface::Load(m_surfacePool, file,
				&m_loadOption);
			file->Close();
			if (m_loadOption.error != kSurfaceRetryError)
				break;
		}

		if (m_loadedSurface.get() == NULL || m_loadedSurface->GetMemory() == NULL)
			m_loadedSurface = m_fallbackSurface;

		return 0;
	}

	virtual void Finish(int result)
	{
		paf::common::SlotJobItem::Finish(result);
		if (!IsCanceled() && m_loadedSurface.get() != NULL &&
		    m_loadedSurface->GetMemory() != NULL) {
			m_visualizer->SetIconTexture(m_targetWidget, m_loadedSurface, m_texIndex);
		}
	}

	BasicVisualizer *m_visualizer;
	paf::ui::Widget *m_targetWidget;
	paf::File::OpenArg *m_openArg;
	paf::OpenUrl *m_openUrl;
	paf::string m_path;
	SceUInt32 m_openFlags;
	paf::graph::SurfacePool *m_surfacePool;
	paf::graph::Surface::LoadOption m_loadOption;
	SceInt32 m_texIndex;
	paf::intrusive_ptr<paf::graph::Surface> m_fallbackSurface;
	paf::intrusive_ptr<paf::graph::Surface> m_loadedSurface;
	const void *m_buf;
	SceSize m_bufSize;
};

} /* anonymous namespace */

bool BasicVisualizer::IsInherit(const char *type) const
{
	if (type == kBasicVisualizerTypeName)
		return true;
	return paf::ui::filelist::Visualizer::IsInherit(type);
}

const char *BasicVisualizer::GetTypeName() const
{
	return kBasicVisualizerTypeName;
}

const char *BasicVisualizer::TypeName()
{
	return kBasicVisualizerTypeName;
}

paf::ui::ListItem *BasicVisualizer::CreateListItemWidget(
	paf::ui::Widget *parent,
	const paf::IDParam &templateId,
	const paf::IDParam &itemId)
{
	if (templateId.GetIDHash() == 0)
		return NULL;

	paf::Plugin::TemplateOpenParam openParam;
	m_plugin->TemplateOpen(parent, templateId, openParam);

	paf::ui::Widget *child = parent->FindChild(itemId, 0);
	if (child == NULL)
		return NULL;

	if (!child->IsInherit(paf::ui::ListItem::TypeName())) {
		child->DestroyWidget();
		return NULL;
	}

	paf::ui::ListItem *listItem = static_cast<paf::ui::ListItem *>(child);
	listItem->m_name = paf::IDParam("");
	return listItem;
}

void BasicVisualizer::AttachListItemEvents(paf::ui::ListItem *item)
{
	if (item == NULL)
		return;

	m_listItem = item;
	item->AddEventCallback(kEventFocusIn, FocusInHandler, this);
	item->AddEventCallback(kEventFocusOut, FocusOutHandler, this);
	item->AddEventCallback(kEventDecide, DecideHandler, this);
	item->AddEventCallback(kEventKey, KeyEventHandler, this);
}

BasicVisualizer::BasicVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
	const paf::IDParam &templateId, const paf::IDParam &itemId)
	: m_listItem(NULL),
	  m_plugin(plugin),
	  m_surfacePool(plugin != NULL ? plugin->m_surface_pool : NULL),
	  m_jobSlots()
{
	paf::ui::ListItem *item = CreateListItemWidget(parent, templateId, itemId);
	AttachListItemEvents(item);
}

BasicVisualizer::BasicVisualizer(paf::Plugin *plugin)
	: m_listItem(NULL),
	  m_plugin(plugin),
	  m_surfacePool(plugin != NULL ? plugin->m_surface_pool : NULL),
	  m_jobSlots()
{
}

void BasicVisualizer::SetText(const paf::IDParam &childId, const paf::wstring &text,
	SceInt32 objIndex)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *child = m_listItem->FindChild(childId, 0);
	if (child == NULL)
		return;

	if (objIndex >= 0)
		child->SetString(text, objIndex);
	else
		child->SetString(text);
}

void BasicVisualizer::SetText(const paf::IDParam &childId, const paf::string &utf8Text,
	SceInt32 objIndex)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *child = m_listItem->FindChild(childId, 0);
	if (child == NULL)
		return;

	paf::wstring wideText;
	paf::common::Utf8ToUtf16(utf8Text, &wideText, 0);
	if (objIndex >= 0)
		child->SetString(wideText, objIndex);
	else
		child->SetString(wideText);
}

void BasicVisualizer::SetImageFromPathEx(const paf::IDParam &childId, const paf::string &path,
	SceUInt32 openFlags, paf::graph::SurfacePool *pool,
	const paf::graph::Surface::LoadOption *option, SceInt32 texIndex,
	const paf::intrusive_ptr<paf::graph::Surface> &fallback,
	const void *buf, SceSize bufSize)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *child = m_listItem->FindChild(childId, 0);
	if (child == NULL)
		return;

	paf::graph::SurfacePool *usePool = (pool != NULL) ? pool : m_surfacePool;
	paf::common::SharedPtr<paf::job::JobItem> job(
		new BasicImageJob(this, child, path, openFlags, usePool, option,
			texIndex, fallback, buf, bufSize));
	uint32_t slot = m_jobSlots.FreeIndex();
	paf::job::JobQueue *queue = paf::ui::filelist::Manager::GetJobQueue(
		paf::ui::filelist::Manager::QUEUE_TYPE_SLOW);
	m_jobSlots.Enqueue(slot, queue, job);
}

void BasicVisualizer::SetImageFromPath(const paf::IDParam &childId, const paf::string &path,
	paf::graph::SurfacePool *pool,
	const paf::graph::Surface::LoadOption *option, SceInt32 texIndex,
	const paf::intrusive_ptr<paf::graph::Surface> &fallback,
	const void *buf, SceSize bufSize)
{
	SetImageFromPathEx(childId, path, 1, pool, option, texIndex, fallback, buf, bufSize);
}

void BasicVisualizer::SetImageSurface(const paf::IDParam &childId,
	const paf::intrusive_ptr<paf::graph::Surface> &surf, SceInt32 texIndex)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *child = m_listItem->FindChild(childId, 0);
	if (child == NULL)
		return;

	if (texIndex >= 0)
		child->SetTexture(surf, texIndex, 0);
	else
		child->SetTexture(surf);
}

void BasicVisualizer::AddChildEventCallback(const paf::IDParam &childId, SceInt32 eventId,
	paf::ui::HandlerCB cb, void *userData)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *child = m_listItem->FindChild(childId, 0);
	if (child == NULL)
		return;

	child->AddEventListener(eventId, new paf::ui::EventCBListener(cb, userData), true);
}

#ifdef FILELIST_WITH_DELETE_CHILD_EVENT_CALLBACK
void BasicVisualizer::DeleteChildEventCallback(const paf::IDParam &childId, SceInt32 eventId,
	paf::ui::HandlerCB cb, void *userData)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *child = m_listItem->FindChild(childId, 0);
	if (child == NULL)
		return;

	child->DeleteEventCallback(eventId, cb, userData);
}
#endif

void BasicVisualizer::DestroyShadowCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
	void *widgetArg, void *userdataArg, void *extraArg)
{
	(void)timer;
	(void)widgetArg;
	(void)userdataArg;
	(void)extraArg;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

void BasicVisualizer::SetShadowVisible(bool visible)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *shadow = m_listItem->FindChild(kShadowWidgetId, 2);
	if (visible) {
		if (shadow == NULL) {
			paf::Plugin::TemplateOpenParam openParam;
			m_plugin->TemplateOpen(m_listItem, kShadowTemplateId, openParam);
			shadow = m_listItem->FindChild(kShadowWidgetId, 2);
			if (shadow == NULL)
				return;

			shadow->SetParent(shadow->m_parent, NULL, 5);
			shadow->SetMetaAlpha(0.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA,
				0, 0.0f, NULL, NULL);
			shadow->m_hit_find_mode = 1;
			shadow->m_hit_detect_mode = 3;
			shadow->m_hit_detect_b_mode = 3;

			paf::ui::Widget *shadowBody = shadow->FindChild(kShadowBodyId, 2);
			if (shadowBody != NULL) {
				shadow->SetLayouter(new ShadowBodyLayouter(shadowBody));
				paf::math::v4 baseSize = *shadow->GetSize(0);
				paf::math::v4 shadowSize(baseSize.extract_x() + kShadowPaddingPx,
					baseSize.extract_y() + kShadowPaddingPx,
					baseSize.extract_z(),
					baseSize.extract_w());
				shadowBody->SetSize(shadowSize, NULL, paf::ui::Widget::ANIM_SIZE,
					0, 0.0f, NULL, NULL);
			}
		}

		shadow->KillAnim(paf::ui::Widget::ANIM_META_ALPHA);
		paf::Timer *fadeInTimer = new paf::Timer(0.0f, paf::Timer::FUNC_LINEAR, -1, 0);
		shadow->SetMetaAlpha(1.0f, fadeInTimer, paf::ui::Widget::ANIM_META_ALPHA,
			0, 0.0f, NULL, NULL);
	} else if (shadow != NULL) {
		shadow->KillAnim(paf::ui::Widget::ANIM_META_ALPHA);
		paf::Timer *fadeOutTimer = new paf::Timer(0.0f, paf::Timer::FUNC_LINEAR, -1, 0);
		shadow->SetMetaAlpha(0.0f, fadeOutTimer, paf::ui::Widget::ANIM_META_ALPHA,
			0, 0.0f, DestroyShadowCallback, NULL);
	}
}

void BasicVisualizer::SetCheckBoxState(int checkState, const CheckBoxStateParam &param)
{
	if (m_listItem == NULL)
		return;

	paf::ui::Widget *container = m_listItem->FindChild(kCheckBoxWidgetId, 0);
	if (checkState == -1) {
		if (container != NULL)
			container->DestroyWidget();
		return;
	}

	if (container == NULL) {
		paf::ui::Widget *parent = param.parentWidget;
		if (parent == NULL)
			parent = m_listItem;

		const paf::IDParam &tmpl =
			(param.templateId.GetIDHash() != 0) ? param.templateId : kCheckBoxTemplateId;
		paf::Plugin::TemplateOpenParam openParam;
		m_plugin->TemplateOpen(parent, tmpl, openParam);

		container = m_listItem->FindChild(kCheckBoxWidgetId, 0);
		if (container == NULL)
			return;

		container->m_hit_detect_mode = 3;
		container->m_hit_detect_b_mode = 3;

		paf::ui::Widget *checkWidget = container->FindChild(kCheckBoxBodyId, 2);
		paf::ui::CheckBox *checkBox = NULL;
		if (checkWidget != NULL && checkWidget->IsInherit(paf::ui::CheckBox::TypeName()))
			checkBox = static_cast<paf::ui::CheckBox *>(checkWidget);

		if (checkBox != NULL)
			checkBox->AddEventCallback(kEventCheckBoxChanged,
				CheckBoxValueChangedHandler, this);

		container->SetLayouter(new CheckBoxLayouter(this, checkBox));
		LayoutCheckBox(checkBox);
	}

	paf::ui::Widget *checkWidget = container->FindChild(kCheckBoxBodyId, 2);
	if (checkWidget != NULL && checkWidget->IsInherit(paf::ui::CheckBox::TypeName())) {
		paf::ui::CheckBox *checkBox = static_cast<paf::ui::CheckBox *>(checkWidget);
		checkBox->SetCheck(checkState == 1, 0.0f, param.animate);
	}
}

void BasicVisualizer::HideCheckBox(float time)
{
	paf::ui::Widget *container = m_listItem->FindChild(kCheckBoxWidgetId, 0);
	if (container != NULL)
		container->Hide(time, 0.0f);
}

paf::ui::ListItem *BasicVisualizer::DetachListItem()
{
	paf::ui::ListItem *item = m_listItem;
	if (item != NULL) {
		CheckBoxStateParam clearParam;
		SetCheckBoxState(-1, clearParam);

		item->DeleteEventCallback(kEventFocusIn, FocusInHandler, this);
		item->DeleteEventCallback(kEventFocusOut, FocusOutHandler, this);
		item->DeleteEventCallback(kEventDecide, DecideHandler, this);
		item->DeleteEventCallback(kEventKey, KeyEventHandler, this);
		m_listItem = NULL;
	}
	return item;
}

void BasicVisualizer::CreateOrPopCacheItem(SceUInt32 cacheId, paf::ui::Widget *parent,
	const paf::IDParam &templateId, const paf::IDParam &itemId)
{
	paf::ui::ListItem *item = paf::ui::filelist::Manager::PopCacheItem(cacheId, parent);
	if (item == NULL)
		item = CreateListItemWidget(parent, templateId, itemId);
	AttachListItemEvents(item);
}

void BasicVisualizer::PushCacheItem(SceUInt32 cacheId)
{
	paf::ui::ListItem *item = DetachListItem();
	paf::ui::filelist::Manager::PushCacheItem(cacheId, item);
}

void BasicVisualizer::LayoutCheckBox(paf::ui::Widget *checkBox)
{
	if (checkBox == NULL || checkBox->m_parent == NULL || m_listItem == NULL)
		return;

	if (checkBox->m_parent->m_parent != m_listItem) {
		checkBox->SetAdjust(0, 0, 0);
		checkBox->SetSize(*m_listItem->GetSize(0), NULL, paf::ui::Widget::ANIM_SIZE,
			0, 0.0f, NULL, NULL);

		if (m_listItem->m_inverse_matrix == NULL) {
			m_listItem->m_inverse_matrix = new paf::math::matrix(
				paf::math::matrix::Identity());
			m_listItem->SetUpdateParam(2u);
		}
		if ((m_listItem->m_update_flag & 7) != 0)
			m_listItem->UpdateMatrix();

		paf::math::v4 origin(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 localPos(m_listItem->m_inverse_matrix->Transform(origin.getImpl()));
		checkBox->SetPos(localPos, NULL, paf::ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}
}

void BasicVisualizer::SetIconTexture(paf::ui::Widget *widget,
	const paf::intrusive_ptr<paf::graph::Surface> &surf, int texIndex)
{
	if (texIndex >= 0)
		widget->SetTexture(surf, texIndex, 0);
	else
		widget->SetTexture(surf);
}

void BasicVisualizer::Stop()
{
	m_jobSlots.CancelAll();
	paf::ui::Widget *item = DetachListItem();
	if (item != NULL)
		item->DestroyWidget();
}

paf::ui::ListItem *BasicVisualizer::GetListItem()
{
	return m_listItem;
}

void BasicVisualizer::OnCheckChanged(bool checked)
{
	(void)checked;
}

void BasicVisualizer::FocusInHandler(int eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userdata)
{
	static_cast<BasicVisualizer *>(userdata)->OnFocusIn(eventId, handler, event);
}

void BasicVisualizer::OnFocusIn(int eventId, paf::ui::Handler *handler, paf::ui::Event *event)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SetShadowVisible(true);
}

void BasicVisualizer::FocusOutHandler(int eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userdata)
{
	static_cast<BasicVisualizer *>(userdata)->OnFocusOut(eventId, handler, event);
}

void BasicVisualizer::OnFocusOut(int eventId, paf::ui::Handler *handler, paf::ui::Event *event)
{
	(void)eventId;
	(void)handler;
	(void)event;
	SetShadowVisible(false);
}

void BasicVisualizer::DecideHandler(int eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userdata)
{
	static_cast<BasicVisualizer *>(userdata)->OnDecide(eventId, handler, event);
}

static inline void DispatchFocusEvent(paf::ui::Widget *listItem, paf::ui::Event *event)
{
	if (event == NULL || (event->m_type & paf::ui::Event::ROUTE_TERM) == 0)
		return;

	paf::ui::Widget::FocusSearchInfo searchInfo(255);
	paf::ui::Widget *target = listItem->SetFocusOption(&searchInfo, 1);
	if (target != NULL) {
		paf::ui::Event forwarded(*event);
		forwarded.m_target = target;
		forwarded.m_type = (forwarded.m_type & 0xFF00FFFFu) |
				   paf::ui::Event::MODE_DISPATCH |
				   paf::ui::Event::ROUTE_TERM;
		listItem->m_env->m_ev_queue.PushFront(forwarded);
		event->Consume();
	}
}

void BasicVisualizer::OnDecide(int eventId, paf::ui::Handler *handler, paf::ui::Event *event)
{
	(void)eventId;
	(void)handler;
	DispatchFocusEvent(m_listItem, event);
}

void BasicVisualizer::KeyEventHandler(int eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userdata)
{
	static_cast<BasicVisualizer *>(userdata)->OnKeyEvent(eventId, handler, event);
}

void BasicVisualizer::OnKeyEvent(int eventId, paf::ui::Handler *handler, paf::ui::Event *event)
{
	(void)eventId;
	(void)handler;
	DispatchFocusEvent(m_listItem, event);
}

void BasicVisualizer::CheckBoxValueChangedHandler(int eventId, paf::ui::Handler *handler,
	paf::ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	paf::ui::CheckBox *checkBox = static_cast<paf::ui::CheckBox *>(handler);
	static_cast<BasicVisualizer *>(userdata)->OnCheckChanged(checkBox->IsChecked());
}

#ifdef BASIC_VISUALIZER_HAS_CHECKBOX_VISIBLE
bool BasicVisualizer::IsCheckBoxVisible()
{
	paf::ui::Widget *checkBox = m_listItem->FindChild(kCheckBoxWidgetId, 0);
	return checkBox != NULL && checkBox->m_show_a_sum >= 0.02f;
}
#endif

} /* namespace filelist */
