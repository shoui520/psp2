/*
 * paf::ui::Environment, as far as it is converted: the display area scale the
 * root surface shows at. The rest of its functions are still ScePafWidget's.
 */
#include <../src/graphics/arl/arl_defines.h>
#include <graphics/color.h>
#include <graphics/drawobj/effect_path.h>
#include <widget/core/environment.h>
#include <std/algorithm>
#include <inputdevice/touchscreen.h>
#include <inputdevice/pad.h>
#include <inputdevice/hidkeyboard.h>
#include <inputdevice/inputdevice.h>
#include <std/math.h>
#include <inputdevice/inputlistener.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/draw_env.h>
#include <graphics/surface/surface_display.h>
#include <graphics/gutil.h>
#include <../src/graphics/arl/gxm/gxm_arl_frontend.h>
#include <graphics/drawobj/wave_switch.h>
#include <graphics/drawobj/custom_trail.h>
#include <graphics/drawobj/screen_copy.h>
#include <graphics/drawobj/page_turn_obj.h>
#include <graphics/drawobj/draw_env_flush.h>
#include <graphics/drawobj/draw_env_begin.h>
#include <system/system.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include <widget/core/uiinputlistener.h>

#ifdef PAF_BUILD_2014
PAF_LIST_NOINLINE_PUSH_BACK_TYPE(paf::ui::Event)
#endif
#include <widget/core/show_held.h>
#include <widget/w_camera.h>
#include <widget/w_scene.h>
#ifndef PAF_BUILD_2014
#include <widget/w_pageturn.h>
#endif
#include <widget/w_scroll_view_base.h>
#include <widget/w_supplier.h>
#ifdef PAF_BUILD_2014
#include <widget/w_plane.h>
#endif

extern "C" int sceAppMgrGetRecommendedScreenOrientation(int32_t *orientation);
extern "C" int sceAppMgrSetShellScreenOrientation(int32_t orientation);
extern "C" int sceAppMgrSetRecommendedScreenOrientationActivated(int32_t activated);
extern "C" int vshMotionNoiseFilterIsAvailable(void);

namespace paf {
namespace common {

#ifndef PAF_BUILD_2014
/* Sony's Environment constructor calls the input listeners' assignment out of line. */
template<>
inline __attribute__((noinline)) SharedPtr<inputdevice::InputListener> &
SharedPtr<inputdevice::InputListener>::operator=(const SharedPtr &src)
{
	inputdevice::InputListener *ptr = src.m_ptr;
	RefCounter *counter = src.m_ref_counter;

	if (m_ptr != ptr) {
		Release();
		m_ptr = ptr;
		m_ref_counter = counter;
		if (m_ptr != NULL)
			sceAtomicIncrement32AcqRel(&m_ref_counter->m_counter);
	}
	return *this;
}
#endif

}


/* Sony has the lookup in the scene entries inline. */
template<>
inline __attribute__((always_inline)) _Tree<_Tmap_traits<int32_t, ui::Widget *, less<int32_t> > >::iterator
_Tree<_Tmap_traits<int32_t, ui::Widget *, less<int32_t> > >::find(const int32_t &key)
{
	return iterator(_Find(key));
}

#ifndef PAF_BUILD_2014
/* Sony has the lookup in the widget groups inline too. */
template<>
inline __attribute__((always_inline)) _Tree<_Tmap_traits<uint32_t, ui::ModalWidgetList, less<uint32_t> > >::iterator
_Tree<_Tmap_traits<uint32_t, ui::ModalWidgetList, less<uint32_t> > >::find(const uint32_t &key)
{
	return iterator(_Find(key));
}
#endif

/* Sony has the unlinking of a texture request inline. */
template<>
inline __attribute__((always_inline)) list<ui::TextureRequest>::iterator
list<ui::TextureRequest>::erase(iterator where)
{
	_Node *node = where.node;
	_Node *next = node->next;

	node->next->prev = node->prev;
	node->prev->next = node->next;
	destroy(&node->value);
	operator delete(node);
	--count;
	return iterator(next);
}

#ifndef PAF_BUILD_2014
/* Sony's AddSceneEntry calls the pending list's push_back rather than inlining it. */
template<>
inline __attribute__((noinline)) void list<ui::EntryRequest>::push_back(const ui::EntryRequest &val)
{
	if (head == NULL)
		return;

	_Node *node = (_Node *)operator new(sizeof(_Node));

	if (node == NULL)
		ScePafStdc_D608246A();
	if (node != NULL)
		PAF_PLACEMENT_NEW_COPY(&node->value, ui::EntryRequest, val);
	else
		node = head;
	if (node != head) {
		node->prev = head->prev;
		node->next = head;
		head->prev->next = node;
		head->prev = node;
		++count;
	}
}
#endif

/* Sony's EventLoop and FlushDelayedEvents have the unlinking of the first event inline. */
template<>
inline __attribute__((always_inline)) void list<ui::Event>::pop_front()
{
	if (count != 0 && head != NULL) {
		_Node *node = head->next;

		node->next->prev = node->prev;
		node->prev->next = node->next;
		destroy(&node->value);
		operator delete(node);
		--count;
	}
}

/* Sony's OnUpdatePre and UpdateWidgetGroups have the removal by key inline. */
template<>
inline __attribute__((always_inline)) void
_Tree<_Tmap_traits<int32_t, ui::Widget *, less<int32_t> > >::erase(const int32_t &key)
{
	_Node *node = _Find(key);

	if (node != NULL && !node->isnil)
		_Erase(node);
}

#ifndef PAF_BUILD_2014
template<>
inline __attribute__((always_inline)) void
_Tree<_Tmap_traits<uint32_t, ui::ModalWidgetList, less<uint32_t> > >::erase(const uint32_t &key)
{
	_Node *node = _Find(key);

	if (node != NULL && !node->isnil)
		_Erase(node);
}
#endif

#ifndef PAF_BUILD_2014
/* Sony's Environment constructor calls its lists' and maps' constructors out of line. */
#define PAF_ENV_LIST_CTOR(T) \
	template<> \
	inline __attribute__((noinline)) list<T>::list(const allocator<T> &al) : alloc(al) \
	{ \
		count = 0; \
\
		_Node *node = (_Node *)operator new(sizeof(_Node)); \
\
		if (node == NULL) \
			ScePafStdc_D608246A(); \
		head = node; \
		if (head != NULL) { \
			head->prev = head; \
			head->next = head; \
		} \
	}

PAF_ENV_LIST_CTOR(ui::Event)
PAF_ENV_LIST_CTOR(ui::EntryRequest)
PAF_ENV_LIST_CTOR(ui::TextureRequest)
PAF_ENV_LIST_CTOR(ui::Scene *)
PAF_ENV_LIST_CTOR(ui::HitInfo)
PAF_ENV_LIST_CTOR(ui::Widget *)

#undef PAF_ENV_LIST_CTOR

template<>
inline __attribute__((noinline)) map<int32_t, ui::Widget *>::map(const allocator_type &al)
{
}

template<>
inline __attribute__((noinline)) map<uint32_t, ui::ModalWidgetList>::map(const allocator_type &al)
{
}

/* Sony's UpdateRestructScene calls the scene list's push_back rather than inlining it. */
template<>
inline __attribute__((noinline)) void list<ui::Scene *>::push_back(ui::Scene *const &val)
{
	if (head == NULL)
		return;

	_Node *node = (_Node *)operator new(sizeof(_Node));

	if (node == NULL)
		ScePafStdc_D608246A();
	if (node != NULL)
		PAF_PLACEMENT_NEW_COPY(&node->value, ui::Scene *, val);
	else
		node = head;
	if (node != head) {
		node->prev = head->prev;
		node->next = head;
		head->prev->next = node;
		head->prev = node;
		++count;
	}
}
#endif

#ifdef PAF_HAS_WEBVIEW
namespace graph {
extern void UpdateMapLayers();
extern void FlushMapLayers();
}
#endif

namespace ui {

#ifndef PAF_BUILD_2014
enum {
	/* the system setting the display area scale is in, in billionths (name ours) */
	SYSTEM_PARAM_DISPLAY_AREA_SCALE = 3137460
};

/* without the setting, the display area is 86.5% of the screen */
#define DISPLAY_AREA_SCALE_DEFAULT	0.865f

/*
 * The scale from the system settings: the whole screen at 1, the display area
 * otherwise, a little under the setting. The root surface shows either.
 */
static inline void ReadDisplayAreaSettings(Environment *env)
{
	float scale = DISPLAY_AREA_SCALE_DEFAULT;
	int value;

	if (sceRegMgrSystemParamGetInt(SYSTEM_PARAM_DISPLAY_AREA_SCALE, &value) == 0)
		scale = (float)(uint32_t)value / 1000000000.0f;
	if (scale != env->m_display_area_scale) {
		graph::DisplaySurface *surface = Screen::s_root_surface;

		if (scale == 1.0f) {
			env->m_display_area_scale = 1.0f;
			surface->SetFullDisplay();
		} else {
			env->m_display_area_scale = scale - 0.0005f;
			surface->SetDisplayArea();
		}
		env->m_display_area_changed = true;
	}
}

void Environment::UpdateDisplayAreaSettings()
{
	ReadDisplayAreaSettings(this);
}
#endif

int32_t Environment::ReleaseTouchCapture(TouchCapture *capture)
{
	if (capture->m_widget == NULL)
		return -1;
	capture->m_port = -1;
	capture->m_id = -1;
	capture->m_widget = NULL;
	capture->m_touch = NULL;
	return 0;
}

extern "C" DragState *ScePafWidget_DE6905E2(Environment *env, TouchCapture *capture)
{
	if (capture == NULL)
		return NULL;
	if (capture->m_widget == NULL)
		return NULL;

	DragState *state = &env->m_drag_state[capture->m_port][capture->m_id];

	if (state->m_widget != NULL)
		return NULL;
	state->Reset();
	state->m_port = capture->m_port;
	state->m_id = capture->m_id;
	state->m_widget = capture->m_widget;
	state->m_capture = capture;
	return state;
}

#ifdef PAF_BUILD_2014
void Environment::UpdateOrderedTop()
{
	vector<OrderEntry> &entries = m_ordered_lists[m_ordered_buf_index];

	if (m_ordered_unsorted) {
		if (entries.size() != 0)
			sort(entries.begin(), entries.end());
		m_ordered_unsorted = false;
	}
	m_display_area_scene = NULL;
	m_second_modal_widget = NULL;
	for (vector<OrderEntry>::iterator it = entries.begin(); it != entries.end(); ++it) {
		Widget *widget = it->m_widget;

		if (widget->IsInputTarget() &&
		    (widget->m_color_alpha * widget->m_meta_a_sum) * widget->m_show_a_sum >= 0.95f) {
			m_second_modal_widget = widget;
			m_display_area_scene = widget->m_scene;
			break;
		}
	}
}

void Environment::UpdateModalWidgets()
{
	vector<OrderEntry> &entries = m_modal_lists[m_modal_buf_index];

	if (m_modal_unsorted) {
		if (entries.size() != 0)
			sort(entries.begin(), entries.end());
		m_modal_unsorted = false;
	}

	bool cancel_found = false;
	bool top_found = false;

	for (vector<OrderEntry>::iterator it = entries.begin(); it != entries.end(); ++it) {
		Widget *widget = it->m_widget;

		if (widget->IsInputTarget() || widget->m_show_a_sum >= 0.02f ||
		    widget->m_transition_in || widget->m_transition_out) {
			if (it->m_mark == 0) {
				if (m_top_modal_widget == NULL)
					inputdevice::touchscreen::Lock(1);
				m_top_modal_widget = it->m_widget;
				top_found = true;
				break;
			}
			if (it->m_mark == 1 && !cancel_found) {
				m_cancel_widget = widget;
				cancel_found = true;
			}
		}
	}
	if (!top_found && m_top_modal_widget != NULL) {
		inputdevice::touchscreen::Unlock(1);
		m_top_modal_widget = NULL;
	}
	if (!cancel_found && m_cancel_widget != NULL)
		m_cancel_widget = NULL;
}

void Environment::OnUpdatePre()
{
	sce_paf_memcpy(m_touch_hit_last, m_touch_hit, sizeof(m_touch_hit));
	for (list<EntryRequest>::iterator it = m_pending.begin(); it != m_pending.end(); ++it) {
		Scene *scene = static_cast<Scene *>(it->m_scene);

		scene->SetEnvironment(this);
		scene->SetEntry(it->m_entry);
	}
	m_pending.clear();
	Widget::UpdateRestruct();
	ScePafWidget_D2E7815D();
	ScePafWidget_CEA2BE4E();
	for (map<int32_t, Widget *>::iterator it = m_scene_entries.begin();
	     it != m_scene_entries.end();) {
		Widget *root = it->second;

		root->UpdateDestroy();
		if (root->m_children.size() == 0) {
			delete root;
			m_scene_entries.erase(it++);
		} else {
			++it;
		}
	}
	UpdateModalWidgets();
	UpdateRestructScene();
	UpdateScreenResolution();
	UpdateTextureRequests();
}
#else
void Environment::ReleaseFocusBeyond(Widget *widget)
{
	if (!m_release_focus_beyond)
		return;

	uint32_t group = 0xffffffff;

	if (widget != NULL)
		group = widget->m_scene->m_entry;

	OrderEntry *it = m_focus_candidates.m_entries.ptr;

	while (it != m_focus_candidates.m_entries.ptr + m_focus_candidates.m_entries.count) {
		if (it->m_widget != NULL) {
			if ((uint32_t)it->m_group >= group)
				return;

			Widget *root = ScePafWidget_CFA1EB7A(it->m_widget);

			if (root != NULL && root->m_focus_root != NULL && root->m_focus_root->m_state != 0)
				((Widget *)root->m_focus_root->m_state)->ReleaseFocus();
		}
		it++;
	}
}

void Environment::UpdateOrderedTop()
{
	OrderEntry *begin = m_ordered_widgets.m_entries.ptr;
	int32_t count = m_ordered_widgets.m_entries.count;

	if (m_ordered_widgets.m_unsorted && count != 0)
		sort(m_ordered_widgets.m_entries.begin(), m_ordered_widgets.m_entries.end());
	begin = m_ordered_widgets.m_entries.ptr;
	m_ordered_widgets.m_unsorted = false;
	m_display_area_scene = NULL;
	m_second_modal_widget = NULL;
	for (OrderEntry *it = begin; it != m_ordered_widgets.m_entries.ptr + m_ordered_widgets.m_entries.count;
	     ++it) {
		Widget *widget = it->m_widget;

		if (widget->IsInputTarget() &&
		    !((widget->m_color_alpha * widget->m_meta_a_sum) * widget->m_show_a_sum < 0.95f)) {
			m_display_area_scene = widget->m_scene;
			m_second_modal_widget = widget;
			m_ordered_widgets.m_widget = widget;
			break;
		}
	}
}

void Environment::UpdateModalWidgets()
{
	OrderEntry *begin = m_modal_widgets.m_entries.ptr;
	int32_t count = m_modal_widgets.m_entries.count;

	if (m_modal_widgets.m_unsorted && count != 0)
		sort(m_modal_widgets.m_entries.begin(), m_modal_widgets.m_entries.end());
	begin = m_modal_widgets.m_entries.ptr;
	m_modal_widgets.m_unsorted = false;

	bool cancel_found = false;

	for (vector<OrderEntry>::iterator it = begin; it != m_modal_widgets.m_entries.end(); ++it) {
		Widget *widget = it->m_widget;

		if (widget->IsInputTarget() || widget->m_show_a_sum >= 0.02f || widget->m_transition_in ||
		    widget->m_transition_out) {
			int32_t mark = it->m_mark;

			if (mark == 0) {
				Widget *top = m_top_modal_widget;

				if (top == NULL) {
					inputdevice::touchscreen::Lock(1);
					widget = it->m_widget;
					top = m_top_modal_widget;
				}
				if (top != widget) {
					ReleaseTouchesBehind(widget);
					widget = it->m_widget;
				}
				m_top_modal_widget = widget;
				m_modal_widgets.m_widget = widget;
				goto done;
			}
			if (mark == 1 && !cancel_found) {
				m_cancel_widget = widget;
				cancel_found = true;
				m_modal_widgets.m_widget = widget;
			}
		}
	}
	if (m_top_modal_widget != NULL) {
		inputdevice::touchscreen::Unlock(1);
		m_top_modal_widget = NULL;
		m_modal_widgets.m_widget = NULL;
	}
done:
	if (!cancel_found && m_cancel_widget != NULL) {
		m_cancel_widget = NULL;
		m_modal_widgets.m_widget = NULL;
	}
}

void Environment::OnUpdatePre()
{
	sce_paf_memcpy(m_touch_hit_last, m_touch_hit, sizeof(m_touch_hit));
	for (list<EntryRequest>::iterator it = m_pending.begin(); it != m_pending.end(); it++) {
		Scene *scene = static_cast<Scene *>(it->m_scene);

		scene->SetEnvironment(this);
		scene->SetEntry(it->m_entry);
	}
	m_pending.clear();
	Widget::UpdateRestruct();
	ScePafWidget_D2E7815D();
	ScePafWidget_CEA2BE4E();
	for (map<int32_t, Widget *>::iterator it = m_scene_entries.begin();
	     it != m_scene_entries.end();) {
		Widget *root = it->second;
		int32_t destroyed = root->UpdateDestroy();

		if (destroyed == 0 && root->m_children.size() == 0) {
			delete root;
			destroyed = 1;
		}
		if (destroyed != 0)
			m_scene_entries.erase(it++);
		else
			++it;
	}
	UpdateRestructScene();
	UpdateModalWidgets();
	UpdateWidgetGroups();
	UpdateFocus(NULL, NULL);
	UpdateScreenOrientation();
	UpdateTextureRequests();
}
#endif

int32_t Environment::AddTextureRequest(Widget *widget, const intrusive_ptr<TextureSource> *source,
				       int32_t obj, int32_t bit)
{
	if (widget == NULL || widget->m_hold_count > 0)
		return -1;

	TextureRequest request;

	request.m_source = *source;
	request.m_widget = widget;
	request.m_obj = obj;
	request.m_bit = bit;
	if (m_texture_requests_busy)
		m_texture_requests_add.push_back(request);
	else
		m_texture_requests.push_back(request);
	return 0;
}

int32_t Environment::RemoveTextureRequest(Widget *widget, int32_t obj, int32_t bit)
{
	if (widget == NULL)
		return -1;

	if (m_texture_requests_busy) {
		for (list<TextureRequest>::iterator it = m_texture_requests_add.begin();
		     it != m_texture_requests_add.end(); ++it) {
			if (it->m_widget == widget && it->m_obj == obj && it->m_bit == bit) {
				m_texture_requests_add.erase(it);
				return 0;
			}
		}
	}
	for (list<TextureRequest>::iterator it = m_texture_requests.begin(); it != m_texture_requests.end();
	     ++it) {
		if (it->m_widget == widget && it->m_obj == obj && it->m_bit == bit) {
			if (m_texture_requests_busy) {
				TextureRequest removed;

				removed.m_widget = widget;
				removed.m_obj = obj;
				removed.m_bit = bit;
				m_texture_requests_remove.push_back(removed);
			} else {
				m_texture_requests.erase(it);
			}
			return 0;
		}
	}
	return -1;
}

intrusive_ptr<TextureSource> Environment::FindTextureRequest(Widget *widget, int32_t obj, int32_t bit)
{
	if (widget == NULL || m_texture_requests.size() == 0)
		return intrusive_ptr<TextureSource>();

	for (list<TextureRequest>::iterator it = m_texture_requests.begin(); it != m_texture_requests.end();
	     ++it) {
		if (it->m_widget == widget && it->m_obj == obj && it->m_bit == bit)
			return it->m_source;
	}
	if (m_texture_requests_busy) {
		for (list<TextureRequest>::iterator it = m_texture_requests_add.begin();
		     it != m_texture_requests_add.end(); ++it) {
			if (it->m_widget == widget && it->m_obj == obj && it->m_bit == bit)
				return it->m_source;
		}
	}
	return intrusive_ptr<TextureSource>();
}

int32_t Environment::RemoveTextureRequests(Widget *widget)
{
	if (widget != NULL) {
		if (m_texture_requests_busy) {
			list<TextureRequest>::iterator it = m_texture_requests_add.begin();

			while (it != m_texture_requests_add.end()) {
				if (it->m_widget == widget)
					it = m_texture_requests_add.erase(it);
				else
					++it;
			}
		}

		list<TextureRequest>::iterator it = m_texture_requests.begin();

		while (it != m_texture_requests.end()) {
			if (it->m_widget == widget) {
				if (m_texture_requests_busy) {
					TextureRequest removed;

					removed.m_widget = widget;
					removed.m_obj = it->m_obj;
					removed.m_bit = it->m_bit;
					m_texture_requests_remove.push_back(removed);
					++it;
				} else {
					it = m_texture_requests.erase(it);
				}
			} else {
				++it;
			}
		}
	}
	return -1;
}

#ifndef PAF_BUILD_2014
void Environment::ApplyResize()
{
	if (m_resize_pending && Screen::s_root_surface != NULL) {
		graph::Surface *surface = m_screen->m_surface.get();

		if (m_resize_width != surface->GetWidth() || m_resize_height != surface->GetHeight()) {
			bool resized = Screen::s_root_surface->Resize(m_resize_width, m_resize_height) == 0;

			surface = m_screen->m_surface.get();
			if (resized)
				m_display_area_changed = true;
			m_resize_width = surface->GetWidth();
			m_resize_height = surface->GetHeight();
		}
		m_resize_pending = false;
	}
}
#endif

void Environment::UpdateTextureRequests()
{
	if (m_texture_requests.size() == 0 && m_texture_requests_add.size() == 0)
		return;

	m_texture_requests_busy = true;

	list<TextureRequest>::iterator it = m_texture_requests.begin();

	while (it != m_texture_requests.end()) {
		if (it->m_source.get() != NULL && it->m_source->GetType() == 2) {
			int32_t result = it->m_widget->OnTextureSource(&it->m_source, it->m_obj, it->m_bit);

			if (result != 0 && result != (int32_t)0x80AF5022) {
				++it;
			} else {
				it->m_source = intrusive_ptr<TextureSource>();
				it = m_texture_requests.erase(it);
			}
		} else {
			++it;
		}
	}
	m_texture_requests_busy = false;

	while (m_texture_requests_remove.size() != 0) {
		TextureRequest request = m_texture_requests_remove.front();

		RemoveTextureRequestOf(request);
		m_texture_requests_remove.erase(m_texture_requests_remove.begin());
	}
	while (m_texture_requests_add.size() != 0) {
		TextureRequest request = m_texture_requests_add.front();

		m_texture_requests.push_back(request);
		m_texture_requests_add.erase(m_texture_requests_add.begin());
	}
}

int32_t Environment::RemoveTextureRequestOf(const TextureRequest &request)
{
	for (list<TextureRequest>::iterator it = m_texture_requests.begin(); it != m_texture_requests.end();
	     ++it) {
		if (it->m_widget == request.m_widget && it->m_obj == request.m_obj &&
		    it->m_bit == request.m_bit) {
			m_texture_requests.erase(it);
			return 0;
		}
	}
	return -1;
}

#ifdef PAF_BUILD_2014
void FocusInfo::Hide()
{
	m_enabled = false;
	if (m_cursor != NULL) {
		m_cursor->Hide(0xff, new Timer(100.0f), NULL, 0.0f);
		m_cursor->SetMetaAlpha(1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_cursor->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL, Widget::ANIM_COLOR, 0,
				   0.0f, NULL, NULL);
	}
}

void FocusInfo::AddFocusHistory(Widget *widget, Widget *next, uint32_t dir)
{
	if (widget != next) {
		uint32_t count = m_history_count;

		if (count == 5) {
			for (uint32_t i = 0; i < 4; i++)
				m_history[i] = m_history[i + 1];
			count = m_history_count - 1;
		}
		m_history_count = count + 1;
		m_history[count].m_widget = widget;
		m_history[count].m_next = next;
		m_history[count].m_dir = dir;
	}
}

void FocusInfo::RemoveFocusHistory(Widget *widget)
{
	uint32_t count = m_history_count;

	if (count != 0) {
		if (widget != NULL) {
			History *begin = &m_history[0];
			History *end = begin + count;
			History *found = end;

			if (end != begin) {
				while (found[-1].m_widget != widget && found[-1].m_next != widget) {
					found--;
					if (found == begin)
						return;
				}

				History *from = found;
				History *to = begin;

				if (found != end) {
					do {
						*to = *from;
						from++;
						to++;
					} while (from != end);
					count = m_history_count;
				}
				m_history_count = count - (found - begin);
			}
		} else {
			m_history_count = 0;
		}
	}
}

Widget *FocusInfo::FindFocusHistory(Widget *widget, uint32_t dir)
{
	const uint32_t opposite[4][2] = { { 1, 2 }, { 2, 1 }, { 3, 4 }, { 4, 3 } };
	Widget *result = NULL;

	if (m_history_count != 0) {
		int32_t i = 0;

		while (opposite[i][0] != dir) {
			i++;
			if (i >= 4)
				return result;
		}

		uint32_t want = opposite[i][1];

		if (want != 0) {
			History *begin = &m_history[0];
			History *entry = begin + m_history_count;

			if (entry != begin) {
				while (entry[-1].m_next != widget || want != entry[-1].m_dir) {
					entry--;
					if (entry == begin)
						return result;
				}
				result = entry[-1].m_widget;
				m_history_count = m_history_count - (begin + m_history_count - entry);
			}
		}
	}
	return result;
}

void Environment::Init()
{
	for (int32_t port = 0; port < 2; port++) {
		for (int32_t id = 0; id < 8; id++) {
			m_touch_state[port][id].m_id = id;
			m_touch_state[port][id].m_port = port;
		}
	}
	m_scene_entries.clear();
	for (int32_t i = 0; i < 2; i++) {
		if (m_modal_lists[i].ptr != NULL) {
			operator delete(m_modal_lists[i].ptr);
			m_modal_lists[i].ptr = NULL;
			m_modal_lists[i].count = 0;
			m_modal_lists[i].limit = 0;
		}
	}
	for (int32_t i = 0; i < 2; i++) {
		if (m_ordered_lists[i].ptr != NULL) {
			operator delete(m_ordered_lists[i].ptr);
			m_ordered_lists[i].ptr = NULL;
			m_ordered_lists[i].count = 0;
			m_ordered_lists[i].limit = 0;
		}
	}
	for (int32_t i = 0; i < 2; i++) {
		if (m_modal_lists[i].limit < 8)
			m_modal_lists[i].reserve(8);
	}
	for (int32_t i = 0; i < 2; i++) {
		if (m_ordered_lists[i].limit < 8)
			m_ordered_lists[i].reserve(8);
	}
	m_ev_doevent.clear();
	m_ev_subrouting.clear();
	m_ev_queue.Clear();
	m_touch_region_mask = 0;
	m_touch_region_mask_pre = 0;
	sce_paf_memset(m_touch_region, 0, sizeof(m_touch_region));
	Widget::SetBaseDestroyCount(2);
}

Environment::Environment(SceneResolution *resolutions, int32_t resolution_num,
			 int32_t resolution_id)
	: m_bg_color_enabled(false), m_bg_color(0.0f, 0.0f, 0.0f, 0.0f),
	  m_scene_restruct(false), m_texture_requests_busy(false),
	  m_resolutions(resolutions), m_cur_resolution(NULL), m_resolution_num(resolution_num),
	  m_resolution_id(resolution_id), m_next_resolution_id(-1), m_orientation_timer(NULL),
	  m_root_widget(NULL), m_root_camera(NULL), m_camera_roll_mode(0),
	  m_next_camera_roll_mode(0), m_frame_state(0), m_draw_frame(false),
	  m_term_requested(false), m_suspended(false), m_sound_callback(NULL),
	  m_sound_callback_data(NULL), m_create_widget_callback(NULL),
	  m_create_widget_callback_data(NULL), m_cancel_widget(NULL), m_top_modal_widget(NULL),
	  m_modal_buf_index(0), m_modal_unsorted(false), m_display_area_scene(NULL),
	  m_second_modal_widget(NULL), m_ordered_buf_index(0), m_ordered_unsorted(false),
	  m_ev_queue(32), m_screen(NULL)
{
	m_resolution_act_table[0] = NULL;
	m_resolution_act_table[1] = NULL;
	m_resolution_act_table[2] = NULL;
	m_resolution_act_table[3] = NULL;

	Init();
	SetScreen(new Screen());

	if (resolutions != NULL && resolution_num != 0) {
		SceneResolution *cur = NULL;

		for (int32_t i = 0; i < resolution_num; i++) {
			if ((int32_t)resolutions[i].m_id == resolution_id) {
				cur = &resolutions[i];
				m_resolution_id = resolution_id;
				m_cur_resolution = cur;
				break;
			}
		}

		m_resolution_act_table[0] = new SceneResolutionAct[resolution_num];
		m_resolution_act_table[1] = new SceneResolutionAct[resolution_num];
		m_resolution_act_table[2] = new SceneResolutionAct[resolution_num];
		m_resolution_act_table[3] = new SceneResolutionAct[resolution_num];
		for (int32_t i = 0; i < resolution_num; i++) {
			int32_t id = (int32_t)resolutions[i].m_id;

			m_resolution_act_table[0][i].id = id;
			m_resolution_act_table[0][i].roll = 1;
			m_resolution_act_table[0][i].morph = 1;

			m_resolution_act_table[1][i].id = id;
			m_resolution_act_table[1][i].roll = 1;
			m_resolution_act_table[1][i].morph = 0;

			m_resolution_act_table[2][i].id = id;
			m_resolution_act_table[2][i].roll = 0;
			m_resolution_act_table[2][i].morph = 1;

			m_resolution_act_table[3][i].id = id;
			m_resolution_act_table[3][i].roll = 0;
			m_resolution_act_table[3][i].morph = 0;
		}
		if (cur != NULL) {
			m_screen->vp = math::rect(0.0f, 0.0f, (float)cur->m_viewport_width,
						  (float)cur->m_viewport_height);
			m_screen->sp = math::rect(0.0f, 0.0f, (float)cur->m_scissor_width,
						  (float)cur->m_scissor_height);
		}
	}

	m_pad_gesture_listener =
		common::SharedPtr<inputdevice::InputListener>(new UIPadListener(this));
	m_touch_gesture_listener_front =
		common::SharedPtr<inputdevice::InputListener>(new UITouchListener(this, 0));
	m_touch_gesture_listener_rear =
		common::SharedPtr<inputdevice::InputListener>(new UITouchRearListener(this));
	m_motion_gesture_listener =
		common::SharedPtr<inputdevice::InputListener>(new UIMotionListener(this));
	m_btrm_gesture_listener =
		common::SharedPtr<inputdevice::InputListener>(new UIBtrmListener(this));
	inputdevice::AddInputListener(m_touch_gesture_listener_front);

	m_root_widget = new Scene(this, 0, NULL);

	Scene *root = static_cast<Scene *>(m_root_widget);

	root->m_screen->vp = math::rect(Screen::s_root_screen->vp);
	root->m_screen->sp = math::rect(Screen::s_root_screen->sp);
	root->m_scissor_to_scene = false;
	m_root_widget->m_name = IDParam(string("env_top_screen"));
	m_root_camera = new Camera(m_root_widget, NULL);

	m_debug_texture = intrusive_ptr<graph::Surface>(new graph::Surface(
		gutil::GetDefaultSurfacePool(), 8, 8, ImageMode_RGBA8888, ImageOrder_Linear, 1, 1,
		false));

	uint32_t *pixels = (uint32_t *)m_debug_texture->Lock(0);

	sce_paf_memset(pixels, 0xFF, m_debug_texture->GetPageSize());
	for (int32_t y = 2; y < 6; y++) {
		for (int32_t x = 2; x < 6; x++)
			pixels[y * 8 + x] = 0x00FFFFFF;
	}
	m_debug_texture->Unlock();
	m_debug_texture->SetDivideMode(3);

	for (int32_t port = 0; port < 2; port++) {
		Plane *cursor = new Plane(m_root_widget, NULL);

		m_focus_cursor[port].m_cursor = cursor;
		cursor->m_hit_detect_mode = 2;
		cursor->m_hit_detect_b_mode = 2;
		cursor->Hide(0xff, NULL, NULL, 0.0f);
		cursor->SetTexture(m_debug_texture, 0, 0);
	}
}

Environment::~Environment()
{
	inputdevice::DelInputListener(m_pad_gesture_listener);
	inputdevice::DelInputListener(m_touch_gesture_listener_front);
	inputdevice::DelInputListener(m_touch_gesture_listener_rear);
	inputdevice::DelInputListener(m_motion_gesture_listener);
	inputdevice::DelInputListener(m_btrm_gesture_listener);

	delete m_screen;

	m_ev_doevent.clear();
	m_ev_subrouting.clear();
	m_ev_queue.Clear();

	for (int32_t i = 0; i < 4; i++) {
		if (m_resolution_act_table[i] != NULL)
			delete[] m_resolution_act_table[i];
	}
}

SceneResolution *Environment::FindResolution(SceneResolution *res, int32_t num, int32_t id)
{
	if (res == NULL)
		return NULL;
	for (int32_t i = 0; i < num; i++) {
		if ((int32_t)res[i].m_id == id)
			return &res[i];
	}
	return NULL;
}

int32_t Environment::FindResolutionIdByResource(SceneResolution *res, int32_t num,
						const IDParam &id)
{
	if (res == NULL)
		return -1;
	for (int32_t i = 0; i < num; i++) {
		if (res[i].m_resource.m_idhash == id.m_idhash)
			return (int32_t)res[i].m_id;
		if (res[i].m_base_resource.m_idhash == id.m_idhash)
			return (int32_t)res[i].m_base_id;
	}
	return -1;
}

IDParam Environment::GetResolutionResource(SceneResolution *res, int32_t num, int32_t id)
{
	if (res != NULL) {
		for (int32_t i = 0; i < num; i++) {
			if ((int32_t)res[i].m_id == id)
				return res[i].m_resource;
			if ((int32_t)res[i].m_base_id == id)
				return res[i].m_base_resource;
		}
	}
	return IDParam();
}

int32_t Environment::SetBgColor(const math::v4 *color)
{
	if (color != NULL) {
		m_bg_color_enabled = true;
		m_bg_color = *color;
	}
	return 0;
}
#else
void Environment::Init()
{
	for (int32_t port = 0; port < 2; port++) {
		for (int32_t id = 0; id < 8; id++) {
			m_touch_state[port][id].m_id = id;
			m_touch_state[port][id].m_port = port;
		}
	}
	m_scene_entries.clear();
	sce_paf_memset(m_pad_capture_dir, 0, 20);
	sce_paf_memset(m_pad_capture_button, 0, 20);
	if (m_focus_candidates.m_entries.limit < 16)
		m_focus_candidates.m_entries.reserve(16);
	m_ev_doevent.clear();
	m_ev_subrouting.clear();
	m_ev_queue.Clear();
	m_delayed_events.clear();
	m_touch_region_mask = 0;
	m_touch_region_mask_pre = 0;
	sce_paf_memset(m_touch_region, 0, 24);
	Widget::SetBaseDestroyCount(2);
	if (m_entry_ranges.limit < 4)
		m_entry_ranges.reserve(4);
}

Environment::Environment(Resolution *env_param, int32_t screen_orientation_mode)
	: m_focus_history_on(true), m_gesture_simulated(false), m_scene_restruct(false),
	  m_layer_weight_changed(false), m_display_area_scale(1.0f), m_display_area_applied(false),
	  m_display_area_changed(false), m_texture_requests_busy(false),
	  m_orientation_timer(NULL), m_screen_orientation_mode(screen_orientation_mode), m_orientation(4),
	  m_env_param(env_param), m_extra_env_flag(false), m_root_widget(NULL),
	  m_root_camera(NULL), m_camera_roll_mode(0), m_next_camera_roll_mode(0), m_frame_state(0),
	  m_draw_frame(false), m_term_requested(false), m_suspended(false),
	  m_draw_when_suspended(false), m_env_option(true), m_sound_callback(NULL),
	  m_sound_callback_data(NULL), m_create_widget_callback(NULL), m_cancel_widget(NULL),
	  m_top_modal_widget(NULL), m_display_area_scene(NULL), m_second_modal_widget(NULL),
	  m_focus_widget(NULL), m_focus_mode(0), m_focus_auto_off(false), m_release_focus_beyond(true),
	  m_focus_enabled(true), m_ev_queue(32), m_screen(NULL), m_analog_scroll(false),
	  m_reserved_flag_b(true), m_finish_after_draw(false), m_reserved_word_a(1),
	  m_motion_noise_filter(false)
{
	m_reserved_flag_c[0] = false;
	m_reserved_flag_c[1] = false;
	m_reserved_flag_c[2] = false;
	m_reserved_flag_c[3] = false;
	m_pre_draw = NULL;
	m_post_draw = NULL;

	Init();
	thread::ThreadIDCache::SetCurrentType(thread::ThreadIDCache::Type_Main);
	SetScreen(new Screen());

	uint32_t resolution = SelectResolution();
	SceneResolution *res = ScePafWidget_CDC90BA2(m_env_param, resolution);

	if (res != NULL) {
		m_screen->vp = math::rect(0.0f, 0.0f, (float)res->m_viewport_width,
					  (float)res->m_viewport_height);
		m_screen->sp = math::rect(0.0f, 0.0f, (float)res->m_scissor_width,
					  (float)res->m_scissor_height);
	}

	/* the input listeners: pad, both touch panels, motion, the Bluetooth and HID remotes, and a
	   plain listener of type 10 */
	m_pad_gesture_listener = common::SharedPtr<inputdevice::InputListener>(new UIPadListener(this));
	m_touch_gesture_listener_front =
		common::SharedPtr<inputdevice::InputListener>(new UITouchListener(this, 0));
	m_touch_gesture_listener_rear =
		common::SharedPtr<inputdevice::InputListener>(new UITouchRearListener(this));
	m_motion_gesture_listener =
		common::SharedPtr<inputdevice::InputListener>(new UIMotionListener(this));
	m_btrm_gesture_listener =
		common::SharedPtr<inputdevice::InputListener>(new UIBtrmListener(this));
	m_hidrm_gesture_listener =
		common::SharedPtr<inputdevice::InputListener>(new UIHidrmListener(this));
	m_keyboard_listener = common::SharedPtr<inputdevice::InputListener>(new inputdevice::InputListener());
	m_keyboard_listener->m_type = 10;
	inputdevice::AddInputListener(m_touch_gesture_listener_front);

	/* the root scene, of the root screen's size, and its camera */
	m_root_widget = new Scene(this, 0, NULL, m_env_param, 128);

	Scene *root = (Scene *)m_root_widget;

	root->m_screen->vp = math::rect(Screen::s_root_screen->vp);
	((Scene *)m_root_widget)->m_screen->sp = math::rect(Screen::s_root_screen->sp);
	root = (Scene *)m_root_widget;
	root->m_scissor_to_scene = false;
	root->m_display_area_mode = 2;
	ScePafWidget_83AD517E(root->m_camera, root->m_camera);
	m_root_widget->m_name = IDParam(string("env_top_screen"));
	m_root_widget->ChangeResolution_core(resolution, true, true);
	if (!m_root_widget->m_drag_begun)
		m_root_widget->m_focus_target = false;
	m_root_camera = new Camera(m_root_widget, NULL);
	m_root_camera->SetRollScreen(0.0f, NULL);

	/* the debug texture: 8 by 8, white, with a clear 4 by 4 middle */
	m_debug_texture = intrusive_ptr<graph::Surface>(new graph::Surface(
		gutil::GetDefaultSurfacePool(), 8, 8, ImageMode_RGBA8888, ImageOrder_Linear, 1, 1,
		false));

	uint32_t *pixels = (uint32_t *)m_debug_texture->Lock(0);

	sce_paf_memset(pixels, 0xFF, m_debug_texture->GetPageSize());
	for (int32_t y = 2; y < 6; y++) {
		for (int32_t x = 2; x < 6; x++)
			pixels[y * 8 + x] = 0x00FFFFFF;
	}
	m_debug_texture->Unlock();
	m_debug_texture->SetDivideMode(3);

	for (int32_t port = 0; port < 2; port++)
		(&m_focus_cursor)[port].CreateCursor(m_root_widget);
	m_motion_noise_filter = vshMotionNoiseFilterIsAvailable() != 0;
	sce_paf_printf_dummy();
}

/* the GPU waited for, the focus frame textures and the input listeners given up, the screen
   deleted and the event and callback lists emptied; the members then end in their order */
Environment::~Environment()
{
	ScePafGraphics_E7B32741(graph::arl::Gl());
	ScePafWidget_B6C64486(intrusive_ptr<graph::Surface>(), 0);

	inputdevice::DelInputListener(m_pad_gesture_listener);
	inputdevice::DelInputListener(m_touch_gesture_listener_front);
	inputdevice::DelInputListener(m_touch_gesture_listener_rear);
	inputdevice::DelInputListener(m_motion_gesture_listener);
	inputdevice::DelInputListener(m_btrm_gesture_listener);
	inputdevice::DelInputListener(m_hidrm_gesture_listener);
	inputdevice::DelInputListener(m_keyboard_listener);

	delete m_screen;

	m_ev_doevent.clear();
	m_ev_subrouting.clear();
	m_ev_queue.Clear();
	m_delayed_events.clear();
}
#endif

#ifndef PAF_BUILD_2014
extern "C" int32_t ScePafWidget_094DF388(Environment *env, const EntryRange *range)
{
	uint32_t first = range->m_first;
	uint32_t last = range->m_last;

	if (first > 0xFFFF || last > 0xFFFF || last < first)
		return 0x80AF410F;
	for (vector<EntryRange>::iterator it = env->m_entry_ranges.begin(); it != env->m_entry_ranges.end(); ++it) {
		if (first >= it->m_first && first <= it->m_last)
			return 0x80AF410F;
		if (last >= it->m_first && last <= it->m_last)
			return 0x80AF410F;
		if (first <= it->m_first && last >= it->m_last)
			return 0x80AF410F;
	}
	env->m_entry_ranges.push_back(*range);
	for (vector<OrderEntry>::iterator entry = env->m_focus_candidates.m_entries.begin();
	     entry != env->m_focus_candidates.m_entries.end(); ++entry) {
		uint32_t priority = entry->m_widget->m_scene->m_scene_priority;
		uint32_t group = priority;

		for (vector<EntryRange>::iterator it = env->m_entry_ranges.begin(); it != env->m_entry_ranges.end();
		     ++it) {
			if (priority >= it->m_first && priority <= it->m_last) {
				group = it->m_first;
				break;
			}
		}
		entry->m_group = group;

		list<Widget *>::iterator top = NULL;
		list<Widget *>::iterator end = NULL;

		env->GetSceneTop(entry->m_widget->m_scene->m_scene_priority, top);
		env->GetSceneEnd(entry->m_widget->m_scene->m_scene_priority, end);
		for (; top != end; ++top)
			static_cast<Scene *>(*top)->m_entry = entry->m_group;
	}
	return 0;
}

extern "C" int32_t ScePafWidget_E8F38C84(Environment *env, uint16_t width, uint16_t height)
{
	graph::DisplaySurface *root = Screen::s_root_surface;

	if (root == NULL)
		return 0x80AF0001;
	if (root->m_frame_buffer_mode == 4 || root->m_frame_buffer_mode == 2)
		return 0x80AF0004;
	if (!((float)width <= (float)root->m_max_width) || !((float)height <= (float)root->m_max_height))
		return 0x80AF008F;
	env->m_resize_width = width;
	env->m_resize_height = height;
	env->m_resize_pending = true;
	return 0;
}
#endif

extern "C" int32_t ScePafWidget_E6D215ED(Environment *env, Widget *scene, int32_t entry)
{
	if (entry < 0 || entry > 0xFFFF)
		return 0x80AF410F;

	env->m_pending.push_back(EntryRequest(entry, scene));
	if (env->m_scene_entries.find(entry) == env->m_scene_entries.end()) {
		Widget *root = new Widget(NULL, NULL);

		env->m_scene_entries[entry] = root;
		root->SetEnvironment(env);
		root->m_name.SetID(string("root_widget"));
	}
	return 0;
}

#ifndef PAF_BUILD_2014
extern "C" int32_t ScePafWidget_F5842A6B(Environment *env, uint32_t priority, const EntryRange **range)
{
	for (vector<EntryRange>::iterator it = env->m_entry_ranges.begin(); it != env->m_entry_ranges.end(); ++it) {
		if (priority >= it->m_first && priority <= it->m_last) {
			*range = &*it;
			return 0;
		}
	}
	return 0x80AF008F;
}

int32_t Environment::SelectResolution()
{
	if (m_env_param == NULL)
		m_env_param = new Resolution((vector<uint32_t> *)NULL);

	Resolution *param = m_env_param;
	Screen *screen = m_screen;
	int32_t count = param->GetResolutionIdHD(screen->m_surface->GetWidth(),
						 screen->m_surface->GetHeight(), 0) != 255;
	uint32_t found = param->GetResolutionIdHD(screen->m_surface->GetWidth(),
						  screen->m_surface->GetHeight(), 2);

	if (found != 255)
		count++;
	if (param->GetResolutionIdHD(screen->m_surface->GetWidth(), screen->m_surface->GetHeight(), 1) !=
	    255)
		count++;
	if (param->GetResolutionIdHD(screen->m_surface->GetWidth(), screen->m_surface->GetHeight(), 3) !=
	    255)
		count++;
	if (count > 1)
		sceAppMgrSetRecommendedScreenOrientationActivated(1);

	int32_t orientation;

	if (m_screen_orientation_mode == 4) {
		int32_t recommended = 1;
		int32_t mode;

		sceAppMgrGetRecommendedScreenOrientation(&recommended);
		if (recommended > 2) {
			if (recommended <= 3)
				mode = 2;
			else if (recommended <= 4)
				mode = 3;
			else
				mode = 4;
		} else if (recommended > 0) {
			mode = recommended > 1;
		} else {
			mode = 4;
		}
		m_screen_orientation_mode = mode;
		orientation = recommended;
	} else {
		int32_t mode = m_screen_orientation_mode;

		if (mode <= 1) {
			if (mode >= 0)
				orientation = mode <= 0 ? 1 : 2;
			else
				orientation = -1;
		} else if (mode <= 2) {
			orientation = 3;
		} else if (mode > 3) {
			orientation = -1;
		} else {
			orientation = 4;
		}
	}

	uint32_t id = param->GetResolutionIdHD(m_screen->m_surface->GetWidth(),
					       m_screen->m_surface->GetHeight(),
					       m_screen_orientation_mode);

	if (id == 255) {
		id = m_env_param->GetResolutionIdHD(m_screen->m_surface->GetWidth(),
						    m_screen->m_surface->GetHeight(), 0);
		if (id != 255) {
			m_screen_orientation_mode = 0;
			orientation = 1;
		} else {
			id = m_env_param->GetResolutionIdHD(m_screen->m_surface->GetWidth(),
							    m_screen->m_surface->GetHeight(), 2);
			if (id != 255) {
				m_screen_orientation_mode = 2;
				orientation = 3;
			} else {
				id = m_env_param->GetResolutionIdHD(m_screen->m_surface->GetWidth(),
								    m_screen->m_surface->GetHeight(), 1);
				if (id != 255) {
					m_screen_orientation_mode = 1;
					orientation = 2;
				} else {
					id = m_env_param->GetResolutionIdHD(
						m_screen->m_surface->GetWidth(),
						m_screen->m_surface->GetHeight(), 3);
					if (id != 255) {
						m_screen_orientation_mode = 3;
						orientation = 4;
					} else {
						common_internal::on_error();
						switch (m_screen_orientation_mode) {
						case 0:
							orientation = 1;
							id = 255;
							break;
						case 1:
							orientation = 2;
							id = 255;
							break;
						case 2:
							orientation = 3;
							id = 255;
							break;
						case 3:
							orientation = 4;
							id = 255;
							break;
						default:
							orientation = -1;
							id = 255;
							break;
						}
					}
				}
			}
		}
	}
	sceAppMgrSetShellScreenOrientation(orientation);
	return id;
}

void Environment::UpdateOrientation()
{
	int32_t recommended = 1;
	int32_t orientation;

	sceAppMgrGetRecommendedScreenOrientation(&recommended);
	if (recommended > 2) {
		if (recommended <= 3)
			orientation = 2;
		else if (recommended <= 4)
			orientation = 3;
		else
			orientation = 4;
	} else if (recommended <= 0) {
		orientation = 4;
	} else {
		orientation = recommended > 1;
	}

	for (map<int32_t, Widget *>::iterator it = m_scene_entries.begin(); it != m_scene_entries.end();
	     ++it) {
		Widget *entry = it->second;

		for (list<Widget *>::iterator child = entry->m_children.begin();
		     child != entry->m_children.end(); ++child) {
			if ((*child)->m_scene->IsOrientationAvailable(orientation)) {
				sceAppMgrSetShellScreenOrientation(recommended);
				m_orientation = orientation;
				m_next_camera_roll_mode = 0;
				return;
			}
		}
	}
}

int32_t Environment::ReleaseTouchesBehind(Widget *widget)
{
	if (widget == NULL)
		return -1;
	ScePafWidget_ABF05727(this, 1, false, NULL);

	OrderEntry limit;
	OrderEntry entry;

	limit.Init(widget, 0);
	for (int32_t i = 0; i < 8; i++) {
		Widget *held = m_touch_capture[0][i].m_widget;

		if (held != NULL) {
			entry.Init(held, 0);
			if (limit < entry)
				ScePafWidget_931AD41E(held, true);
		}
	}
	return 0;
}

void Environment::UpdateDisplayArea()
{
	graph::DisplaySurface *surface = Screen::s_root_surface;

	if (surface != NULL && surface->m_frame_buffer_mode == gutil::FrameBuffer_Given) {
		if (surface->UsesDisplayArea()) {
			if (!m_display_area_applied) {
				m_display_area_applied = true;
				ReadDisplayAreaSettings(this);
			}
		} else {
			float scale = m_display_area_scale;

			m_display_area_applied = false;
			if (scale != 1.0f) {
				m_display_area_scale = 1.0f;
				Screen::s_root_surface->SetFullDisplay();
				m_display_area_changed = true;
			}
		}
	}
	if (m_display_area_changed) {
		for (list<Scene *>::iterator it = m_scenes_onupdate.begin(); it != m_scenes_onupdate.end();
		     ++it) {
			Scene *scene = static_cast<Scene *>(*it);

			if (scene != m_root_widget)
				scene->UpdateScreenSize(NULL);
		}
		m_display_area_changed = false;
	}
}

void Environment::ApplyDisplayAreaSettings()
{
	if (!m_display_area_applied) {
		m_display_area_applied = true;
		ReadDisplayAreaSettings(this);
	}
}
#endif


enum {
	/* no such scene entry, and the error the touch device regions give when all six are used
	   (0x80AF410F; name ours) */
#ifdef PAF_BUILD_2014
	ENV_ERROR_NO_ENTRY = -1
#else
	ENV_ERROR_NO_ENTRY = -2135998193
#endif
};

int32_t Environment::RegisterTouchDeviceRegion(Widget *widget)
{
	uint32_t mask = m_touch_region_mask;
	int32_t i = 0;
	uint32_t bit = 1;

	do {
		if ((mask & bit) == 0) {
			m_touch_region[i] = widget;
			m_touch_region_mask = mask | bit;
			return 0;
		}
		i++;
		bit *= 2;
	} while (i < 6);
	return ENV_ERROR_NO_ENTRY;
}

int32_t Environment::RemoveTouchDeviceRegion(Widget *widget)
{
	uint32_t mask = m_touch_region_mask;

	if (mask != 0) {
		int32_t i = 0;
		uint32_t bit = 1;

		do {
			if ((mask & bit) != 0 && m_touch_region[i] == widget) {
				mask &= ~bit;
				m_touch_region[i] = NULL;
				m_touch_region_mask = mask;
			}
			i++;
			bit *= 2;
		} while (i < 6);
	}
	return 0;
}

void Environment::ClearHitInfo(Widget *widget)
{
	for (int32_t port = 0; port < 2; port++) {
		for (int32_t id = 0; id < 8; id++) {
			if (m_touch_hit[port][id].m_widget == widget)
				m_touch_hit[port][id].m_widget = NULL;
			if (m_touch_hit_last[port][id].m_widget == widget)
				m_touch_hit_last[port][id].m_widget = NULL;
		}
	}
}

int32_t Environment::AddHitStack(uint32_t port, uint32_t id, HitInfo *hit, bool front)
{
	if (hit == NULL)
		return -1;

	hit->m_port = port;
	hit->m_touch_id = id;
	if (front)
		m_touch_hits.push_front(*hit);
	else
		m_touch_hits.push_back(*hit);

	Widget *widget = hit->m_widget;

	if (widget != NULL) {
		Widget *w = widget;

		do {
			Widget *parent = w->m_parent;

			if (parent == NULL)
				break;
			w = parent;
			m_hit_stack.remove(w);
			m_hit_stack.push_back(w);
		} while (w != widget);
	}
	return 0;
}

int32_t Environment::AddScene(Widget *scene, int32_t entry, Widget *before)
{
	if (scene == NULL)
		return -1;
	if (entry < 0 || entry > 0xFFFF)
		return -1;

	map<int32_t, Widget *>::iterator it = m_scene_entries.find(entry);
	Widget *root;

	if (it == m_scene_entries.end()) {
		root = new Widget(NULL, NULL);
		m_scene_entries[entry] = root;
		root->SetEnvironment(this);
		root->m_name.SetID(string("root_widget"));
	} else {
		root = it->second;
	}
	scene->SetParent_core(root, before);
#ifndef PAF_BUILD_2014
	Scene *added = static_cast<Scene *>(scene);
	uint32_t priority = added->m_scene_priority;
	uint32_t group = priority;

	for (vector<EntryRange>::iterator range = m_entry_ranges.begin(); range != m_entry_ranges.end();
	     ++range) {
		if (priority >= range->m_first && priority <= range->m_last) {
			group = range->m_first;
			break;
		}
	}
	added->m_entry = group;
#endif
	m_scene_restruct = true;
	return 0;
}

int32_t Environment::RemoveScene(Widget *scene)
{
	int32_t entry = static_cast<Scene *>(scene)->m_scene_priority;

	if (entry < 0)
		return ENV_ERROR_NO_ENTRY;

	map<int32_t, Widget *>::iterator it = m_scene_entries.find(entry);

	if (it == m_scene_entries.end()) {
		for (it = m_scene_entries.begin(); it != m_scene_entries.end(); ++it) {
			if (it->second->FindChild(scene, 2) != NULL) {
				it->second->RemoveChild(scene);
				m_scene_restruct = true;
				return 0;
			}
		}
#ifdef PAF_BUILD_2014
		return -1;
#else
		return -2135998204;
#endif
	}
	it->second->RemoveChild(scene);
	m_scene_restruct = true;
	return 0;
}

int32_t Environment::GetSceneNum(int32_t entry)
{
	map<int32_t, Widget *>::iterator it = m_scene_entries.find(entry);

	if (it == m_scene_entries.end())
		return ENV_ERROR_NO_ENTRY;
	return it->second->m_children.size();
}

int32_t Environment::GetSceneTop(int32_t entry, list<Widget *>::iterator &top)
{
	map<int32_t, Widget *>::iterator it = m_scene_entries.find(entry);

	if (it == m_scene_entries.end())
		return ENV_ERROR_NO_ENTRY;
	top = it->second->m_children.begin();
	return 0;
}

int32_t Environment::GetSceneEnd(int32_t entry, list<Widget *>::iterator &end)
{
	map<int32_t, Widget *>::iterator it = m_scene_entries.find(entry);

	if (it == m_scene_entries.end())
		return ENV_ERROR_NO_ENTRY;
	end = it->second->m_children.end();
	return 0;
}

int32_t Environment::ShowSceneEntry(int32_t entry)
{
	map<int32_t, Widget *>::iterator it = m_scene_entries.find(entry);

	if (it == m_scene_entries.end())
		return ENV_ERROR_NO_ENTRY;

	Widget *scene = it->second;

	if (!scene->m_transition_complete) {
#ifndef PAF_BUILD_2014
		scene->m_transition = 0xFF;
#endif
		scene->m_transition_complete = true;
		scene->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(scene, NULL, 2, 0.0f, NULL);
	return 0;
}

int32_t Environment::HideSceneEntry(int32_t entry)
{
	map<int32_t, Widget *>::iterator it = m_scene_entries.find(entry);

	if (it == m_scene_entries.end())
		return ENV_ERROR_NO_ENTRY;

	Widget *scene = it->second;

	scene->m_transition_complete = false;
#ifndef PAF_BUILD_2014
	scene->m_transition = 0xFF;
#endif
	scene->DoTransitionReverse_core(0.0f, true);
	ScePafWidget_4588699E(scene, NULL, 2, 0.0f, NULL);
	return 0;
}

int32_t Environment::RegisterTouchDeviceRegion(uint32_t index, Widget *widget)
{
	if (index >= 6)
		return ENV_ERROR_NO_ENTRY;
	m_touch_region_mask |= 1U << index;
	m_touch_region[index] = widget;
	return 0;
}

int32_t Environment::GetHitStack(HitInfo *info, Widget *widget)
{
	list<HitInfo>::iterator it = m_touch_hits.begin();

	while (it != m_touch_hits.end()) {
		if (it->m_widget == widget) {
			*info = *it;
			return 0;
		}
		++it;
	}
	return -1;
}

int32_t Environment::GetLastHitStack(HitInfo *info)
{
	if (m_touch_hits.begin() == m_touch_hits.end())
		return -1;
	*info = m_touch_hits.back();
	return 0;
}

extern "C" void ScePafWidget_28D590B6(Environment *env, Event *e);
#ifndef PAF_BUILD_2014
static void FlushDelayedEvents(int32_t type, Handler *self, Event *e, void *data);

/* the event kept for the widget it is for, whose interval timer 0x8000 (0 seconds, made where it
   has none) moves it to the queue: -1 where it is for none (name ours) */
static int32_t DelayEvent(Environment *env, Event *e)
{
	Handler *target = e->m_target;

	if (target == NULL)
		return -1;
	env->m_delayed_events.push_back(*e);
	if (target->m_map_t_listener.find(Handler::CB_INTERVAL | 0x8000) ==
	    target->m_map_t_listener.end())
		target->SetIntervalEvent(0x8000, 0.0f, FlushDelayedEvents, env);
	return 0;
}

/* the gesture of the type made on the widget, or on the uppermost widget a scene's touch hits at
   the position where it is NULL: the touch press and release (or a key's where the focus cursor
   is shown), then the gesture event, which a flick (3) sends with its two touch moves through the
   widget's timer; a page turn (26) gets its own two events instead (name ours) */
static int32_t SimulateGesture(Environment *env, int32_t type, Widget *widget,
			       const GestureParam *param)
{
	if (widget != NULL) {
		if (type == 0) {
			if ((widget->m_touch_gesture_mask & 1) == 0)
				return 0x80AF4071;
		} else if (type == 2) {
			if ((widget->m_touch_gesture_mask & 2) == 0)
				return 0x80AF4071;
		} else if (type == 4) {
			if ((widget->m_touch_gesture_mask & 4) == 0)
				return 0x80AF4071;
		} else if (type == 3) {
			if (!widget->IsInherit(ScrollViewBase::TypeName()))
				return 0x80AF4071;
#ifndef PAF_BUILD_2014
		} else if (type == 26) {
			if (!widget->IsInherit(PageTurn::TypeName()))
				return 0x80AF4071;
#endif
		} else {
			return 0x80AF4072;
		}
	}

	Event ev(0x41, Event::MODE_BROADCAST, Event::ROUTE_FORWARD, 0);
	math::v2 pos(0.0f, 0.0f);

	ev.m_detail = 0xd0000;
	if (widget != NULL) {
		math::v4 at = widget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		pos = math::v2(at.extract_x(), at.extract_y());
		if (type == 26) {
			math::v4 *size = widget->GetSize(0);

			pos = math::v2(pos.extract_x() + size->extract_x() * 0.5f - 60.0f,
				       pos.extract_y() + size->extract_y() * 0.5f - 60.0f);
		}
	}
	if (param != NULL) {
		if (param->m_x != 0x7fffffff)
			pos.set_x((float)param->m_x);
		if (param->m_y != 0x7fffffff)
			pos.set_y((float)param->m_y);
	}
	ev.m_data[0] = (int32_t)pos.extract_x();
	ev.m_data[1] = (int32_t)pos.extract_y();

	if (env->m_scenes_onupdate.size() != 0) {
		list<Scene *>::iterator it = env->m_scenes_onupdate.end();

		while (it != env->m_scenes_onupdate.begin()) {
			--it;

			Scene *scene = static_cast<Scene *>(*it);

			if (scene->m_camera == NULL)
				continue;
			ScePafWidget_EB1D1CBC(scene, &ev);

			HitInfo hit;

			env->GetLastHitStack(&hit);

			Widget *hit_widget = hit.m_widget;

			if (widget == NULL) {
				if (hit_widget == NULL)
					continue;
				/* asked, and the answer not used, as in Sony's code */
				hit_widget->IsInherit(Supplier::TypeName());
				hit_widget = hit.m_widget;
				widget = hit_widget;
			}
			if (hit_widget == NULL)
				continue;
			if (hit_widget != widget &&
			    !(hit_widget->IsInherit(Supplier::TypeName()) && hit.m_widget != NULL &&
			      static_cast<Supplier *>(hit.m_widget)->m_target == widget) &&
			    (!widget->IsInherit(ScrollViewBase::TypeName()) ||
			     env->GetHitStack(&hit, widget) != 0))
				return 0x80AF4074;
			goto found;
		}
	}
	return 0x80AF4073;

found:
	ScePafWidget_28D590B6(env, &ev);
	if (env->m_ev_subrouting.size() == 0)
		return 0x80AF4075;
	inputdevice::pad::Lock();
	inputdevice::pad::Unlock();
	ScePafWidget_ABF05727(env, 0, true, 0);
	ScePafWidget_ABF05727(env, 1, true, 0);
	env->m_gesture_simulated = true;
	env->m_ev_subrouting.clear();
	ev.Term();
	ev.SetTarget(widget);
	if (param != NULL && param->m_keycode != 0xff &&
	    (env->m_focus_enabled || ScePafMisc_862C8916()) && env->m_focus_cursor.m_enabled) {
		ev.m_detail = (uint8_t)param->m_keycode;
		widget->DoEvent(0x10001, &ev);
		widget->DoEvent(0x10002, &ev);
	} else {
		widget->DoEvent(0x1000b, &ev);
		widget->DoEvent(0x1000c, &ev);
	}
#ifndef PAF_BUILD_2014
	if (type == 26) {
		if (widget == NULL || !widget->IsInherit(PageTurn::TypeName()))
			return 0x80AF4074;
		widget->DoEvent(0x10000001, &ev);
		widget->DoEvent(0x10000003, &ev);
		return 0;
	}
#endif

	Event gesture(0x80, widget, Event::ROUTE_TERM, 0);
	int32_t flick_x = 3000;
	int32_t flick_y = 3000;

	gesture.m_detail = 0xd0000;
	if (param != NULL) {
		if (param->m_flick_x != 0x7fffffff)
			flick_x = param->m_flick_x;
		if (param->m_flick_y != 0x7fffffff)
			flick_y = param->m_flick_y;
	}
	if (type == 3) {
		ev.m_type = (ev.m_type & 0xffff0000) | 0x41;
		ev.m_type = (ev.m_type & 0xfff0ffff) | Event::ROUTE_FORWARD;
		env->m_ev_queue.PushBack(ev);
	}
	gesture.m_detail = (gesture.m_detail & 0xffff80ff) | ((type & 0x7f) << 8);
	gesture.m_data[0] = ev.m_data[0];
	gesture.m_data[1] = ev.m_data[1];
	if (type == 3) {
		union {
			float f;
			int32_t i;
		} fx, fy;

		fx.f = (float)flick_x;
		fy.f = (float)flick_y;
		gesture.m_data[2] = fx.i;
		gesture.m_data[3] = fy.i;
	} else {
		gesture.m_data[2] = type == 2 ? 2 : 1;
	}
	if (type == 3) {
		DelayEvent(env, &gesture);
		ev.m_type = (ev.m_type & 0xffff0000) | 0x42;
		ev.m_type = (ev.m_type & 0xfff0ffff) | Event::ROUTE_FORWARD;
		DelayEvent(env, &ev);
	} else {
		env->m_ev_queue.PushBack(gesture);
	}
	return 0;
}

extern "C" int32_t ScePafWidget_8AD528C7(Environment *env, int32_t type, const IDParam &id,
					 const GestureParam *param)
{
	list<Scene *>::iterator end = env->m_scenes_onupdate.end();
	list<Scene *>::iterator it = env->m_scenes_onupdate.begin();
	Widget *widget = NULL;

	if (id != IDParam()) {
		for (; it != end; ++it) {
			widget = (*it)->FindChild(id, 0);
			if (widget != NULL)
				break;
		}
		if (widget == NULL)
			return 0x80AF4071;
	}
	return SimulateGesture(env, type, widget, param);
}

/* the interval timer of DelayEvent: the kept events moved to the queue, the timer ended (name
   ours) */
static void FlushDelayedEvents(int32_t type, Handler *self, Event *e, void *data)
{
	Environment *env = static_cast<Environment *>(data);

	while (env->m_delayed_events.size() != 0) {
		Event delayed = env->m_delayed_events.front();

		env->m_ev_queue.PushBack(delayed);
		env->m_delayed_events.pop_front();
	}
	self->KillIntervalEvent(0x8000);
}
#endif

bool Environment::IsHitStackParent(Widget *widget)
{
	list<Widget *>::iterator it = m_hit_stack.begin();

	while (it != m_hit_stack.end()) {
		if (*it == widget)
			return true;
		++it;
	}

	HitInfo info;

	return GetHitStack(&info, widget) == 0;
}

/* the touch hits and hit stack dropped, the routed events cleared and the touch ID's last hit
   cleared (inline in Sony's 28D590B6; name ours) */
static inline void ResetTouchHits(Environment *env, uint32_t id)
{
	env->m_touch_hits.clear();
	env->m_hit_stack.clear();
	env->m_ev_subrouting.clear();
	if (id < 8)
		sce_paf_memset(&env->m_touch_hit[0][id], 0, sizeof(HitInfo));
}

#ifdef PAF_BUILD_2014
static inline __attribute__((always_inline)) bool IsInHitStack2014(Environment *env, Widget *widget)
{
	list<Widget *>::iterator it = env->m_hit_stack.begin();

	while (it != env->m_hit_stack.end()) {
		if (*it == widget)
			return true;
		++it;
	}

	HitInfo info;

	return env->GetHitStack(&info, widget) == 0;
}

extern "C" void ScePafWidget_28D590B6(Environment *env, Event *e)
{
	vector<OrderEntry> &entries = env->m_modal_lists[env->m_modal_buf_index];

	if (entries.size() == 0)
		return;

	Widget *top = env->m_top_modal_widget;

	if (top == NULL && env->m_cancel_widget == NULL)
		return;

	uint32_t detail = e->m_detail;
	uint32_t port = (detail >> 20) & 0xf;
	uint32_t touch_id = (uint8_t)detail;

	if (port < 2 && touch_id < 8 && env->m_touch_capture[port][touch_id].m_widget != NULL)
		return;

	uint32_t type = e->m_type;

	switch (type & 0xffff) {
	case 0x42:
	case 0x22:
		e->m_type = (type & 0xffff0000) | 0x1009;
		break;
	case 0x41:
	case 0x21:
		e->m_type = (type & 0xffff0000) | 0x1008;
		break;
	}

	uint32_t order = 0xffff;

	if (touch_id < 8) {
		HitInfo *hit = &env->m_touch_hit[0][touch_id];

		if (hit->m_widget != NULL)
			order = (uint32_t)hit->m_widget->m_scene->m_scene_priority;
	}
	if (top != NULL && env->m_cancel_widget == NULL) {
		if (((type & 0x40) == 0 || port != 1) &&
		    order >= (uint32_t)top->m_scene->m_scene_priority &&
		    !IsInHitStack2014(env, top)) {
			uint32_t id = (uint8_t)e->m_detail;

			e->SetTarget(env->m_top_modal_widget);
			ResetTouchHits(env, id);

			Event cancel(0x44, Event::MODE_DISPATCH, Event::ROUTE_FORWARD, 0, 0, 0, 0, 0);

			env->m_ev_queue.Cancel(cancel, 1);
			cancel.m_type = (cancel.m_type & 0xffff0000) | 0x25;
			env->m_ev_queue.Cancel(cancel, 1);
			env->m_ev_queue.PushFront(*e);
		}
		return;
	}
	for (vector<OrderEntry>::iterator it = entries.begin();
	     it != env->m_modal_lists[env->m_modal_buf_index].end(); ++it) {
		Widget *widget = it->m_widget;

		if (!widget->IsInputTarget() || ((type & 0x40) != 0 && port == 1))
			continue;
		if (order < (uint32_t)widget->m_scene->m_scene_priority)
			break;
		if (IsInHitStack2014(env, widget))
			break;

		uint32_t id = (uint8_t)e->m_detail;

		e->SetTarget(it->m_widget);
		if (it->m_mark == 0)
			ResetTouchHits(env, id);
		env->m_ev_queue.PushBack(*e);
		if (it->m_mark == 0)
			break;
	}
}
#else
/* the order of the widget's scene: its scene priority over 255 less its priority (inline in
   Sony's 28D590B6, as in OrderEntry::Init; name ours) */
static inline uint32_t SceneOrder(Widget *widget)
{
	Scene *scene = widget->m_scene;

	return (uint8_t)(255 - scene->m_priority) | (scene->m_scene_priority << 8);
}

extern "C" void ScePafWidget_28D590B6(Environment *env, Event *e)
{
	uint32_t count = env->m_modal_widgets.m_entries.count;

	if (count == 0)
		return;

	Widget *top = env->m_top_modal_widget;

	if (top == NULL && env->m_cancel_widget == NULL)
		return;

	uint32_t detail = e->m_detail;
	uint32_t port = (detail >> 20) & 0xf;

	if (port < 2 && (uint8_t)detail < 8 && env->m_touch_capture[port][(uint8_t)detail].m_widget != NULL)
		return;

	uint32_t type = e->m_type;

	switch (type & 0xffff) {
	case 0x42:
	case 0x22:
		e->m_type = (type & 0xffff0000) | 0x100a;
		break;
	case 0x41:
	case 0x21:
		e->m_type = (type & 0xffff0000) | 0x1009;
		break;
	}

	uint32_t order = 0xffff;

	if ((uint8_t)detail < 8) {
		HitInfo *hit = &env->m_touch_hit[0][(uint8_t)detail];

		if (hit != NULL && hit->m_widget != NULL)
			order = SceneOrder(hit->m_widget);
	}
	if (top == NULL || env->m_cancel_widget != NULL) {
		for (OrderEntry *it = env->m_modal_widgets.m_entries.ptr;
		     it != env->m_modal_widgets.m_entries.ptr + env->m_modal_widgets.m_entries.count;
		     it++) {
			Widget *widget = it->m_widget;

			if (!widget->IsInputTarget() || ((type & 0x40) != 0 && port == 1))
				continue;
			if (order < SceneOrder(widget))
				break;
			if (env->IsHitStackParent(widget))
				break;

			uint32_t id = (uint8_t)e->m_detail;

			e->SetTarget(it->m_widget);
			if (it->m_mark == 0)
				ResetTouchHits(env, id);
			env->m_ev_queue.PushBack(*e);
			if (it->m_mark == 0)
				break;
		}
	} else if (((type & 0x40) == 0 || port != 1) && order >= SceneOrder(top) &&
		   !env->IsHitStackParent(top)) {
		uint32_t id = (uint8_t)e->m_detail;

		e->SetTarget(env->m_top_modal_widget);
		ResetTouchHits(env, id);

		Event cancel(0x44, Event::MODE_DISPATCH, Event::ROUTE_FORWARD, 0, 0, 0, 0, 0);

		env->m_ev_queue.Cancel(cancel, 1);
		cancel.m_type = (cancel.m_type & 0xffff0000) | 0x25;
		env->m_ev_queue.Cancel(cancel, 1);
		env->m_ev_queue.PushFront(*e);
	}
}
#endif

bool Environment::IsTermAvailable()
{
	return m_scene_entries.size() == 0 && m_pending.size() == 0 && m_term_requested;
}

int32_t Environment::RequestTerm()
{
	if (m_scene_entries.size() != 0 || m_pending.size() != 0 || !m_term_requested) {
		m_ev_doevent.clear();
		m_ev_subrouting.clear();
		m_ev_queue.Clear();
#ifndef PAF_BUILD_2014
		m_delayed_events.clear();
#endif
		for (map<int32_t, Widget *>::iterator it = m_scene_entries.begin();
		     it != m_scene_entries.end(); ++it) {
			Widget *scene = it->second;

			list<Widget *>::iterator child = scene->m_children.begin();

			while (child != scene->m_children.end()) {
				Widget *widget = *child;

				child++;
				widget->DestroyWidget();
			}
		}
		m_term_requested = true;
		m_suspended = true;
		return 1;
	}
	return m_term_requested;
}


#ifndef PAF_BUILD_2014
int32_t Environment::SetScreen(Screen *screen)
{
	Screen *old = m_screen;

	if (old != NULL && old->is_auto_delete)
		delete old;
	m_screen = screen;
	if (screen != NULL)
		screen->is_auto_delete = false;
	return 0;
}
#endif

#ifdef PAF_BUILD_2014
void Environment::OnUpdateTouchDeviceRegion()
{
	uint32_t mask = m_touch_region_mask;

	if (mask == 0 && m_touch_region_mask_pre == 0)
		return;

	uint32_t bit = 1;

	for (uint32_t i = 0; i < 6; i++, bit *= 2) {
		Widget *widget = m_touch_region[i];

		if ((mask & bit) != 0) {
			if (widget->m_show_a_sum >= 0.02f) {
				math::rect hit = widget->CalcHitRect();

				inputdevice::touchscreen::SetRegion(0, i, hit);
				inputdevice::touchscreen::ActivateRegion(0, i, true);
			} else {
				inputdevice::touchscreen::ActivateRegion(0, i, false);
			}
			mask = m_touch_region_mask;
		} else if ((m_touch_region_mask_pre & bit) != 0) {
			inputdevice::touchscreen::ActivateRegion(0, i, false);
			mask = m_touch_region_mask;
		}
	}
	m_touch_region_mask_pre = mask;
}

void Environment::UpdateFocusCursor(int32_t port, float time)
{
	if (m_term_requested)
		return;

	const math::v4 white(1.0f, 1.0f, 1.0f, 1.0f);

	for (int32_t i = 0; i < 2; i++) {
		if (port >= 0 && port != i)
			continue;

		Widget *cursor = m_focus_cursor[i].m_cursor;

		if (cursor == NULL)
			continue;
		if (cursor->m_hold_count > 0) {
			m_focus_cursor[i].m_cursor = NULL;
			continue;
		}
		if (!m_focus_cursor[i].m_enabled)
			continue;

		Widget *target = m_focus_cursor[i].m_target;

		if (target == NULL || target->GetTypeName() == Scene::TypeName()) {
			cursor->Hide(0xff, new Timer(100.0f), NULL, 0.0f);
			cursor->SetMetaAlpha(1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL,
					     NULL);
			cursor->SetColor(white, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
			continue;
		}
		if (cursor->m_show_a_sum < 0.02f) {
			cursor->Show(0xff, new Timer(100.0f), NULL, 0.0f);
			cursor->SetMetaAlpha(1.0f, new Timer(600.0f, Timer::FUNC_QUAD_OUT),
					     Widget::ANIM_META_ALPHA | 0x10000000, 0, 0.0f, NULL,
					     NULL);
			cursor->SetMetaAlpha(0.3f, new Timer(600.0f, Timer::FUNC_QUAD_IN),
					     Widget::ANIM_META_ALPHA | 0x10000000, 0, 0.0f, NULL,
					     NULL);
			cursor->SetColor(math::v4(1.0f, 0.3f, 0.2f, 1.0f), new Timer(1200.0f),
					 Widget::ANIM_COLOR | 0x10000000, 0, 0.0f, NULL, NULL);
			cursor->SetColor(math::v4(0.2f, 1.0f, 0.3f, 1.0f), new Timer(1200.0f),
					 Widget::ANIM_COLOR | 0x10000000, 0, 0.0f, NULL, NULL);
			cursor->SetColor(math::v4(0.2f, 3.0f, 1.0f, 1.0f), new Timer(1200.0f),
					 Widget::ANIM_COLOR | 0x10000000, 0, 0.0f, NULL, NULL);
		}
		if ((target->m_update_flag & 7) != 0)
			target->UpdateMatrix();

		math::v4 pos = target->m_world_matrix.w();

		pos.set_w(1.0f);

		math::v4 size = *target->GetSize(0);

		if (!(pos == m_focus_cursor[i].m_target_pos)) {
			if (time > 0.0f)
				cursor->SetPos(pos, new Timer(100.0f, Timer::FUNC_QUAD_OUT),
					       Widget::ANIM_MOVE, 1, 0.0f, NULL, NULL);
			else
				cursor->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			m_focus_cursor[i].m_target_pos = pos;
		}
		if (!(size == m_focus_cursor[i].m_target_size)) {
			if (time > 0.0f)
				cursor->SetSize(size, new Timer(100.0f, Timer::FUNC_QUAD_OUT),
						Widget::ANIM_SIZE, 1, 0.0f, NULL, NULL);
			else
				cursor->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			m_focus_cursor[i].m_target_size = size;
		}
	}
}

void Environment::OnUpdatePost()
{
	for (list<Scene *>::iterator it = m_scenes_onupdate.begin(); it != m_scenes_onupdate.end();
	     ++it)
		(*it)->OnUpdate();
	graph::DrawObj::SetDirtyCount(2);
	UpdateRestructScene();
	UpdateFocusCursor(-1, 0.0f);
	for (list<Scene *>::iterator it = m_scenes_onupdate.begin(); it != m_scenes_onupdate.end();
	     ++it)
		(*it)->OnUpdatePost();
	OnUpdateTouchDeviceRegion();
	graph::DrawObj::SetDirtyCount(1);
}

Widget *Environment::GetFocusWidget(int32_t port)
{
	if (port < 0 || port > 2)
		port = 0;
	return m_focus_cursor[port].m_target;
}

void Environment::HideFocus(int32_t port)
{
	if (port <= 2) {
		if (port >= 0) {
			m_focus_cursor[port].Hide();
		} else {
			m_focus_cursor[0].Hide();
			m_focus_cursor[1].Hide();
		}
	}
}

int32_t Environment::ReleaseFocusWidget(Widget *w)
{
	if (w == NULL)
		return -1;

	int32_t port = 0;

	for (; port < 2; port++) {
		if (m_focus_cursor[port].m_target == w)
			break;
	}
	if (port == 2)
		return -1;
	w->SetFocusState(false);
	m_focus_cursor[port].m_target = NULL;

	Event e;

	e.m_target = w;
	e.m_type = (e.m_type & 0xFF0FFFFF) | Event::MODE_DO;
	e.m_dotype = 0x40002;
	m_ev_doevent.push_back(e);
	return 0;
}

int32_t Environment::SetFocusWidget(Widget *w, int32_t port)
{
	if (port < 0)
		port = 0;
	else if (port >= 2)
		return -1;

	Widget *old = m_focus_cursor[port].m_target;

	if (old != NULL)
		ReleaseFocusWidget(old);
	m_focus_cursor[port].m_target = w;
	if (w != NULL) {
		w->SetFocusState(true);
		UpdateFocusCursor(-1, 0.0f);

		Event e;

		e.m_target = w;
		e.m_type = (e.m_type & 0xFF0FFFFF) | Event::MODE_DO;
		e.m_dotype = 0x40001;
		m_ev_doevent.push_back(e);
	}
	return 0;
}

void Environment::EventLoop()
{
	Widget::SetBaseDestroyCount(1);

	Event e;
	bool touched = false;

	while (true) {
		if (m_ev_doevent.size() != 0) {
			e = m_ev_doevent.front();
			m_ev_doevent.pop_front();
		} else if (m_ev_subrouting.size() != 0) {
			e = m_ev_subrouting.front();
			m_ev_subrouting.pop_front();
		} else if (m_ev_queue.PopFront(e) != 0) {
			break;
		}

		uint32_t type = e.m_type;

		if ((type & Event::MODE_DISPATCH) != 0) {
			Widget *w = static_cast<Widget *>(e.m_target);

			if (w == NULL) {
				uint32_t port = e.m_detail >> 28;

				if (port > 2)
					port = 0;
				w = m_focus_cursor[port].m_target;
			}
			if (w != NULL) {
				e.m_type = (e.m_type & 0xFFF0FFFF) | Event::ROUTE_TERM;
				w->EventExecDispatch(&e);
			}
			inputdevice::UpdateGesture(true);
		} else if ((type & Event::MODE_BROADCAST) != 0 && m_scenes_onupdate.size() != 0) {
			list<Scene *>::iterator it = m_scenes_onupdate.end();
			int32_t result = 0;

			while (it != m_scenes_onupdate.begin()) {
				--it;

				Event ev(e);
				Scene *scene = static_cast<Scene *>(*it);

				if ((e.m_type & 0x20) != 0 || (e.m_type & 0x40) != 0) {
					Camera *cam = scene->GetCamera();

					if (cam != NULL) {
						float roll = cam->GetRollScreen(0);

						if (__builtin_fabsf(roll) >= 0.001f) {
							float x = (float)e.m_data[0];
							float y = (float)e.m_data[1];
							float c = sce_paf_cosf(roll);
							float s = sce_paf_sinf(roll);

							ev.m_data[0] = (int32_t)(x * c - y * s);
							ev.m_data[1] = (int32_t)(y * c + x * s);
						}
					}
				}
				result = scene->EventExecBroadcast(&ev);
				if (result > 0)
					break;
			}
			if ((e.m_type & 0x20) != 0 || (e.m_type & 0x40) != 0) {
				touched = true;
				ScePafWidget_28D590B6(this, &e);
				if (it == m_scenes_onupdate.begin() && result == 0) {
					uint32_t detail = e.m_detail;
					HitInfo hit;

					hit.m_hit_valid = 0;
					hit.m_widget = NULL;
					ScePafWidget_08CE1C4B(*it, &e, (detail >> 20) & 0xF,
							      (uint8_t)detail, &hit);
				}
			}
			inputdevice::UpdateGesture(true);
		} else if ((type & Event::MODE_DIRECT) != 0) {
			if (e.m_target != NULL) {
				static_cast<Widget *>(e.m_target)->EventExecDirect(&e);
				inputdevice::UpdateGesture(true);
			}
		} else if ((type & Event::MODE_DO) != 0) {
			if (e.m_target != NULL) {
				static_cast<Widget *>(e.m_target)->EventExecDo(&e);
				inputdevice::UpdateGesture(true);
			}
		} else {
			inputdevice::UpdateGesture(true);
		}
	}
	if (!touched)
		sce_paf_memset(m_touch_hit, 0, sizeof(m_touch_hit));
	Widget::SetBaseDestroyCount(2);
}

#ifdef PAF_BUILD_2014
__attribute__((noinline))
#endif
int32_t Environment::CalcOrderEntry(OrderEntry *out, Widget *widget,
				    vector<OrderEntry>::iterator begin,
				    vector<OrderEntry>::iterator end)
{
	Scene *scene = widget->m_scene;

	if (scene == NULL)
		return -1;

	int32_t priority = scene->m_scene_priority;
	map<int32_t, Widget *>::iterator map_it = m_scene_entries.find(priority);

	if (map_it != m_scene_entries.end() && map_it->second->m_children.size() == 0)
		return -1;

	out->m_widget = widget;
	out->m_scene_priority = priority;
	out->m_scene_index = 0;
	out->m_nested_order = 255;

	list<Widget *>::iterator top;

	GetSceneTop(priority, top);

	list<Widget *>::iterator child_it;

	map_it = m_scene_entries.find(priority);
	if (map_it != m_scene_entries.end())
		child_it = map_it->second->m_children.end();

	--child_it;

	int32_t index = 0;
	bool found = false;

	for (;;) {
		if (*child_it == scene) {
			found = true;
			break;
		}
		if (child_it == top)
			break;
		--child_it;
		index++;
	}
	if (!found)
		return -1;

	out->m_scene_index = index;

	uint32_t base_key = ((uint32_t)index << 8) + ((uint32_t)out->m_scene_priority << 16);
	int32_t nested_order = 255;

	for (vector<OrderEntry>::iterator it = begin; it != end; ++it) {
		if (it->m_widget == widget)
			return -1;

		uint32_t diff = it->m_key - base_key;

		if (diff < 0x100) {
			nested_order = (diff != 0) ? (int32_t)(diff - 1) : 0;
			break;
		}
	}
	out->m_nested_order = nested_order;
	out->m_key = base_key + (uint32_t)nested_order;
	return (int32_t)out->m_key;
}

int32_t Environment::AddOrderedWidget(Widget *widget)
{
	if (widget == NULL)
		return -1;

	vector<OrderEntry> &entries = m_ordered_lists[m_ordered_buf_index];

	if (m_ordered_unsorted && entries.size() != 0)
		sort(entries.begin(), entries.end());

	OrderEntry entry;

	if (CalcOrderEntry(&entry, widget, entries.begin(), entries.end()) < 0)
		return -1;
	entries.push_back(entry);
	m_ordered_unsorted = true;
	return 0;
}

#ifdef PAF_BUILD_2014
__attribute__((noinline))
#endif
int32_t Environment::AddModalWidget(Widget *widget, int32_t mark)
{
	vector<OrderEntry> &entries = m_modal_lists[m_modal_buf_index];

	if (m_modal_unsorted && entries.size() != 0)
		sort(entries.begin(), entries.end());

	OrderEntry entry;
	int32_t key = CalcOrderEntry(&entry, widget, entries.begin(), entries.end());

	if (key >= 0) {
		entry.m_mark = mark;
		entries.push_back(entry);
		m_modal_unsorted = true;
	}
	return key;
}

int32_t Environment::RegisterModalWidget(Widget *widget, uint32_t mode)
{
	if (mode >= 2 || widget == NULL)
		return -1;

	int32_t key = AddModalWidget(widget, (int32_t)mode);

	if (key < 0)
		return -1;

	vector<OrderEntry> &entries = m_modal_lists[m_modal_buf_index];

	sort(entries.begin(), entries.end());
	m_modal_unsorted = false;
	if ((int32_t)entries[0].m_key == key)
		widget->SetFocus(true, 0);
	return 0;
}

int32_t Environment::RemoveModalWidget(Widget *widget)
{
	if (widget == NULL)
		return -1;

	vector<OrderEntry> &entries = m_modal_lists[m_modal_buf_index];

	if (entries.size() == 0)
		return -1;
	for (vector<OrderEntry>::iterator it = entries.begin(); it != entries.end(); ++it) {
		if (it->m_widget == widget) {
			entries.erase(it, it + 1);
			m_modal_unsorted = true;
			return 0;
		}
	}
	return -1;
}

int32_t Environment::RemoveOrderedWidget(Widget *widget)
{
	if (widget == NULL)
		return -1;

	vector<OrderEntry> &entries = m_ordered_lists[m_ordered_buf_index];

	if (entries.size() == 0)
		return -1;
	for (vector<OrderEntry>::iterator it = entries.begin(); it != entries.end(); ++it) {
		if (it->m_widget == widget) {
			entries.erase(it, it + 1);
			m_ordered_unsorted = true;
			return 0;
		}
	}
	return -1;
}

void Environment::UpdateRestructScene()
{
	Widget::UpdateRestruct();
	if (!m_scene_restruct)
		return;

	int32_t bg_priority = 100;
	int32_t priority = 300;

	m_scenes_onupdate.clear();
	for (map<int32_t, Widget *>::iterator entry = m_scene_entries.end();
	     entry != m_scene_entries.begin();) {
		--entry;

		Widget *root = entry->second;

		for (list<Widget *>::iterator it = root->m_children.begin();
		     it != root->m_children.end(); ++it) {
			Scene *scene = static_cast<Scene *>(*it);

			m_scenes_onupdate.push_back(scene);

			graph::DrawLayer *layer = scene->m_layer;

			if (layer != NULL)
				graph::DrawCalls()->SetPriority(layer, priority++);
			layer = scene->m_bg_layer;
			if (layer != NULL)
				graph::DrawCalls()->SetPriority(layer, bg_priority++);
		}
	}

	int32_t old_modal = m_modal_buf_index;

	m_modal_buf_index = (old_modal + 1) & 1;
	for (vector<OrderEntry>::iterator it = m_modal_lists[old_modal].begin();
	     it != m_modal_lists[old_modal].end(); ++it)
		AddModalWidget(it->m_widget, it->m_mark);
	if (m_modal_lists[old_modal].ptr != NULL) {
		operator delete(m_modal_lists[old_modal].ptr);
		m_modal_lists[old_modal].ptr = NULL;
		m_modal_lists[old_modal].count = 0;
		m_modal_lists[old_modal].limit = 0;
	}

	int32_t old_ordered = m_ordered_buf_index;

	m_ordered_buf_index = (old_ordered + 1) & 1;
	for (vector<OrderEntry>::iterator it = m_ordered_lists[old_ordered].begin();
	     it != m_ordered_lists[old_ordered].end(); ++it)
		AddOrderedWidget(it->m_widget);
	if (m_ordered_lists[old_ordered].ptr != NULL) {
		operator delete(m_ordered_lists[old_ordered].ptr);
		m_ordered_lists[old_ordered].ptr = NULL;
		m_ordered_lists[old_ordered].count = 0;
		m_ordered_lists[old_ordered].limit = 0;
	}
	m_scene_restruct = false;
}

void Environment::UpdateScreenResolution()
{
	if (m_orientation_timer != NULL) {
		if (m_orientation_timer->IsFinished()) {
			delete m_orientation_timer;
			m_orientation_timer = NULL;

			Event e(0x2001, 0x200000, 0x40000, 0, 0, 0, 0, 0);

			e.m_data[0] = 1;
			e.m_data[1] = m_resolution_id;
			m_ev_queue.PushBack(e);
		}
		if (m_orientation_timer != NULL) {
			m_orientation_timer->DoTick();
			return;
		}
	}

	int32_t next_id = m_next_resolution_id;

	if (next_id < 0)
		return;
	m_next_resolution_id = -1;
	if (m_resolutions == NULL)
		return;

	int32_t old_id = m_resolution_id;

	if (old_id == next_id)
		return;

	SceneResolution *found = FindResolution(m_resolutions, m_resolution_num, next_id);

	if (found == NULL)
		return;

	uint8_t old_roll_mode = m_camera_roll_mode;

	m_resolution_id = next_id;
	m_cur_resolution = found;
	m_camera_roll_mode = m_next_camera_roll_mode;

	Event e(0x2001, 0x200000, 0x40000, 0, 0, 0, 0, 0);

	e.m_data[0] = 0;
	e.m_data[1] = m_resolution_id;
	e.m_data[2] = old_id;
	e.m_data[3] = 500;
	m_ev_queue.PushBack(e);

	m_orientation_timer = new Timer(500.0f);
	if (m_root_camera != NULL) {
		if (m_camera_roll_mode == 1)
			m_root_camera->SetRollScreen(found->m_roll,
						     new Timer(500.0f, Timer::FUNC_ANGULAR));
		else if (m_camera_roll_mode == 0 && old_roll_mode != 0)
			m_root_camera->SetRollScreen(0.0f,
						     new Timer(500.0f, Timer::FUNC_ANGULAR));
	}
	for (map<int32_t, Widget *>::iterator entry = m_scene_entries.end();
	     entry != m_scene_entries.begin();) {
		--entry;

		Widget *root = entry->second;

		for (list<Widget *>::iterator it = root->m_children.begin();
		     it != root->m_children.end(); ++it) {
			Scene *scene = static_cast<Scene *>(*it);

			if (scene->m_camera != m_root_camera) {
				scene->ResetCameraRoll(500.0f);
				if (scene->IsResolutionActMorph(m_resolution_id))
					ScePafWidget_11D537AF(
						scene, (uint32_t)m_resolution_id,
						new Timer(500.0f, Timer::FUNC_ANGULAR), true);
				else
					scene->ChangeResolution_core((uint32_t)m_resolution_id,
								     true, false);
			}
		}
	}
}
#else
void Environment::OnUpdateTouchDeviceRegion()
{
	uint32_t mask = m_touch_region_mask;

	if (mask == 0 && m_touch_region_mask_pre == 0)
		return;

	uint32_t bit = 1;

	for (uint32_t i = 0; i < 6; i++, bit *= 2) {
		Widget *widget = m_touch_region[i];

		if ((mask & bit) != 0) {
			if (widget->m_show_a_sum >= 0.02f) {
				math::rect clip = widget->CalcClipRect();

				inputdevice::touchscreen::SetRegion(0, i, clip, true,
								    widget->m_touch_region_option);
				mask = m_touch_region_mask;
				continue;
			}
			inputdevice::touchscreen::SetRegion(0, i, *(const math::rect *)NULL, false,
							    false);
			mask = m_touch_region_mask;
		} else if ((m_touch_region_mask_pre & bit) != 0) {
			inputdevice::touchscreen::SetRegion(0, i, *(const math::rect *)NULL, false,
							    false);
			mask = m_touch_region_mask;
		}
	}
	m_touch_region_mask_pre = mask;
}

void Environment::OnUpdatePost()
{
	for (list<Scene *>::iterator it = m_scenes_onupdate.begin(); it != m_scenes_onupdate.end(); it++)
		(*it)->OnUpdate();
	graph::DrawObj::SetDirtyCount(2);
	UpdateRestructScene();
	if (m_scene_entries.size() != 0 || m_pending.size() != 0 || !m_term_requested) {
		m_focus_cursor.Update(0.0f);
		m_focus_cursor_rear.Update(0.0f);
	}
	UpdateDisplayArea();
	for (list<Scene *>::iterator it = m_scenes_onupdate.begin(); it != m_scenes_onupdate.end(); it++)
		(*it)->OnUpdatePost();
	OnUpdateTouchDeviceRegion();
	graph::DrawObj::SetDirtyCount(1);
}

void Environment::HideFocus(int32_t port)
{
	if ((m_focus_enabled || ScePafMisc_862C8916()) && m_focus_cursor.m_enabled && port < 2) {
		if (port >= 0) {
			(&m_focus_cursor)[port].Hide();
		} else {
			m_focus_cursor.Hide();
			m_focus_cursor_rear.Hide();
		}

		Event e(0x2004, 0x200000, 0x40000, 0, 0, 0, 0, 0);

		e.m_data[0] = 1;
		m_ev_queue.PushBack(e);
	}
}

void Environment::ShowFocus(int32_t port)
{
	if ((m_focus_enabled || ScePafMisc_862C8916()) && m_focus_cursor.m_enabled && port < 2) {
		if (port >= 0) {
			(&m_focus_cursor)[port].Show();
		} else {
			m_focus_cursor.Show();
			m_focus_cursor_rear.Show();
		}

		Event e(0x2004, 0x200000, 0x40000, 0, 0, 0, 0, 0);

		e.m_data[0] = 0;
		m_ev_queue.PushBack(e);
	}
}

/* a key pressed while the focus may show and no cursor is shown: a direction key (1 to 4) or
   27 with no widget group of its own shows the focus; unless its target is being dragged, the
   touch masks of the uncaptured touches that hit are set, the pad captures of both ports let
   go, and the key consumed where the cursor of its port moves with its animation; any other key
   of a widget group only shows the focus (0x8113e3ea; name ours) */
static void ShowFocusOnKey(Environment *env, Event *e)
{
	if (!(env->m_focus_enabled || ScePafMisc_862C8916()) || !env->m_focus_cursor.m_enabled)
		return;
	for (int32_t i = 0; i < 2; i++) {
		if ((&env->m_focus_cursor)[i].m_shown)
			return;
	}
	if ((e->m_type & 0x10) == 0)
		return;

	uint32_t id = (uint8_t)e->m_detail;

	if ((uint16_t)e->m_type != 0x11)
		return;

	Widget *target = env->m_focus_cursor.m_target;

	if ((id == 1 || id == 2 || id == 3 || id == 4 || id == 27) && ScePafWidget_0775F78F(env, id) == NULL) {
		env->ShowFocus(-1);
		if (target == NULL || target->m_drag_begun)
			return;
		if (id == 27) {
			inputdevice::pad::Lock();
			inputdevice::pad::Unlock();
		}
		for (int32_t port = 0; port < 2; port++) {
			for (int32_t i = 0; i < 8; i++) {
				Widget *capture = NULL;

				if ((uint32_t)port < 2 && (uint32_t)i < 8)
					capture = env->m_touch_capture[port][i].m_widget;
				if (capture == NULL && (uint32_t)i < 8) {
					HitInfo *hit = &env->m_touch_hit[port][i];

					if (hit != NULL && ((uint32_t)i < 8 ? hit : (HitInfo *)NULL)->m_widget != NULL)
						inputdevice::touchscreen::SetMask(port, 1 << i);
				}
			}
		}
		ScePafWidget_ABF05727(env, 0, true, NULL);
		ScePafWidget_ABF05727(env, 1, true, NULL);

		uint32_t port = e->m_detail >> 28;

		if (port < 2) {
			FocusInfo *cursor = &(&env->m_focus_cursor)[port];

			if (cursor != NULL && !cursor->IsMoveImmediate())
				e->m_type = (e->m_type & 0xF0FFFFFF) | Event::STATE_CONSUME;
		}
	} else if (ScePafWidget_0775F78F(env, id) != NULL) {
		env->ShowFocus(-1);
	}
}

void Environment::EventLoop()
{
	Widget::SetBaseDestroyCount(1);

	Event e;
	bool touched = false;
	bool key_down = false;

	while (true) {
		if (m_ev_doevent.size() != 0) {
			e = m_ev_doevent.front();
			m_ev_doevent.pop_front();
		} else if (m_ev_subrouting.size() != 0) {
			e = m_ev_subrouting.front();
			m_ev_subrouting.pop_front();
		} else if (m_ev_queue.PopFront(e) != 0) {
			break;
		}

		uint32_t type = e.m_type;

		if ((type & Event::MODE_DISPATCH) != 0) {
			/* a key: to its target, a widget group's widget or the focused widget */
			bool focus = false;

			if (m_focus_enabled || (ScePafMisc_862C8916() && ((e.m_detail >> 25) & 7) == 1))
				focus = true;
			else if (m_focus_mode != 2)
				continue;

			Widget *w = static_cast<Widget *>(e.m_target);

			if (w == NULL) {
				if ((e.m_type & 0x10) != 0) {
					w = ScePafWidget_0775F78F(this, (uint8_t)e.m_detail);
					if (w != NULL) {
						e.m_detail |= 0x1000000;
						ShowFocusOnKey(this, &e);
					}
				}
				if (w == NULL && focus) {
					uint32_t port = e.m_detail >> 28;

					w = port < 2 ? (&m_focus_cursor)[port].m_target : NULL;
					if (w != NULL)
						ShowFocusOnKey(this, &e);
				}
			}
			if (w != NULL)
				w->EventExecDispatch(&e);
			if ((uint16_t)e.m_type == 0x11)
				key_down = true;
		} else if ((type & Event::MODE_BROADCAST) != 0 && m_scenes_onupdate.size() != 0 &&
			   e.m_target == NULL) {
			/* to the scenes from the top one down until one takes it; a touch is turned and
			   scaled into each scene's screen first */
			list<Scene *>::iterator it = m_scenes_onupdate.end();
			int32_t result = 0;

			while (it != m_scenes_onupdate.begin()) {
				--it;

				Event ev(e);
				Scene *scene = static_cast<Scene *>(*it);

				if (((e.m_type & 0x20) != 0 || (e.m_type & 0x40) != 0) && scene->m_camera != NULL) {
					float roll = scene->m_camera->GetRollScreen(0);

					if (__builtin_fabsf(roll) >= 0.001f) {
						float x = (float)e.m_data[0];
						float y = (float)e.m_data[1];
						float c = sce_paf_cosf(roll);
						float s = sce_paf_sinf(roll);

						ev.m_data[0] = (int32_t)(x * c - y * s);
						ev.m_data[1] = (int32_t)(y * c + x * s);
					}

					int32_t vp_x, vp_y;
					uint32_t vp_width, vp_height;

					inputdevice::touchscreen::GetScreenViewport(vp_x, vp_y, vp_width, vp_height);
					scene = static_cast<Scene *>(*it);
					if (scene->m_scene != NULL && scene->m_scene->m_screen != NULL) {
						math::rect vp(scene->m_scene->m_screen->vp);
						float center_x = vp.center_x();

						ev.m_data[0] = (int32_t)((float)ev.m_data[0] * vp.width() /
									 (float)(vp_width - vp_x) +
									 center_x);

						float center_y = vp.center_y();

						ev.m_data[1] = (int32_t)((float)ev.m_data[1] * vp.height() /
									 (float)(vp_height - vp_y) +
									 center_y);
						scene = static_cast<Scene *>(*it);
					}
				}
				result = scene->EventExecBroadcast(&ev);
				if (result > 0)
					break;
			}
			if ((e.m_type & 0x20) != 0 || (e.m_type & 0x40) != 0) {
				if ((uint16_t)e.m_type != 0x47)
					touched = true;
				ScePafWidget_28D590B6(this, &e);
				if (it == m_scenes_onupdate.begin() && result == 0) {
					/* nothing took the touch: the hit change sent with no hit */
					uint32_t detail = e.m_detail;
					HitInfo hit;

					hit.m_hit_valid = 0;
					hit.m_widget = NULL;
					ScePafWidget_08CE1C4B(*it, &e, (detail >> 20) & 0xF, (uint8_t)detail, &hit);
				}
			}
		} else if ((type & Event::MODE_BROADCAST) != 0 && e.m_target != NULL) {
			static_cast<Widget *>(e.m_target)->RouteTouchEvent(&e);
		} else if ((type & Event::MODE_DIRECT) != 0) {
			if (e.m_target == NULL)
				continue;
			static_cast<Widget *>(e.m_target)->EventExecDirect(&e);
		} else if ((type & Event::MODE_DO) != 0) {
			if (e.m_target == NULL)
				continue;
			static_cast<Widget *>(e.m_target)->EventExecDo(&e);
		}
		inputdevice::UpdateGesture(true);
	}
	if (!touched)
		sce_paf_memset(m_touch_hit, 0, sizeof(m_touch_hit));
	if ((m_scene_entries.size() != 0 || m_pending.size() != 0 || !m_term_requested) &&
	    (m_focus_enabled || ScePafMisc_862C8916()) && m_focus_cursor.m_enabled) {
		/* a shown cursor hidden after a touch with no key, or after both the pad and the
		   keyboard are idle for ten seconds */
		for (int32_t i = 0; i < 2; i++) {
			if ((&m_focus_cursor)[i].m_shown) {
				if (m_focus_mode != 1) {
					if (touched && !key_down)
						HideFocus(-1);
					if (inputdevice::pad::GetIdleTime() > 10000.0f) {
						if (!ScePafMisc_862C8916() ||
						    inputdevice::hidkeyboard::GetIdleTime() > 10000.0f)
							HideFocus(-1);
					}
				}
				break;
			}
		}
	}
	m_gesture_simulated = false;
	Widget::SetBaseDestroyCount(2);
}

int32_t OrderEntry::Init(Widget *widget, int32_t mark)
{
	if (widget == NULL) {
		m_order = -1;
		m_group = -1;
		m_depth = -1;
		return -1;
	}

	Scene *scene = widget->m_scene;
	uint64_t depth = -1;

	m_widget = widget;
	m_mark = mark;
	m_order = (255 - scene->m_priority) | (scene->m_scene_priority << 8);
	if (scene != NULL && widget->m_parent != NULL)
		depth = -1 - widget->GetLayerDepth();
	m_depth = depth;
	m_group = widget->m_scene->m_entry;
	return m_order;
}

int32_t ModalWidgetList::Remove(Widget *widget)
{
	if (widget == NULL)
		return -1;
	if (m_entries.count == 0)
		return -1;

	vector<OrderEntry>::iterator it = m_entries.begin();
	vector<OrderEntry>::iterator end = m_entries.end();

	for (; it != end; ++it) {
		if (it->m_widget == widget) {
			vector<OrderEntry>::iterator next = it;

			if (next.m_ptr != NULL)
				next = it + 1;
			m_entries.erase(it, next);
			m_unsorted = true;
			return 0;
		}
	}
	return -1;
}

OrderEntry *ModalWidgetList::Add(Widget *widget, int32_t mark)
{
	OrderEntry entry;

	if (widget != NULL) {
		entry.m_mark = mark;
		if (entry.Init(widget, mark) >= 0) {
			m_entries.push_back(entry);
			m_unsorted = true;
			return &m_entries[m_entries.count - 1];
		}
	}
	return NULL;
}

void ModalWidgetList::Refresh()
{
	for (vector<OrderEntry>::iterator it = m_entries.begin(); it != m_entries.end(); ++it)
		it->Init(it->m_widget, it->m_mark);
	if (m_entries.count != 0) {
		m_unsorted = true;
		sort(m_entries.begin(), m_entries.end());
	}
	m_unsorted = false;
}

int32_t Environment::RefreshOrderLists(bool force)
{
	if (force || m_layer_weight_changed) {
		m_modal_widgets.Refresh();
		m_ordered_widgets.Refresh();
		m_focus_candidates.Refresh();
		if (m_widget_groups.size() != 0) {
			for (map<uint32_t, ModalWidgetList>::iterator it = m_widget_groups.begin();
			     it != m_widget_groups.end(); ++it)
				it->second.Refresh();
		}
		m_layer_weight_changed = false;
		return 0;
	}
	return m_layer_weight_changed;
}

void ModalWidgetList::Sort()
{
	if (m_unsorted && m_entries.count != 0)
		sort(m_entries.begin(), m_entries.end());
	m_unsorted = false;
}

/* the end of the focus candidates, taken from the list again each time as Sony's code does */
#define End()	(m_focus_candidates.m_entries.ptr + m_focus_candidates.m_entries.count)

bool Environment::IsInFrontOfModal(Widget *widget)
{
	if (m_top_modal_widget == NULL && m_second_modal_widget == NULL)
		return true;

	OrderEntry limit;

	if (m_top_modal_widget != NULL)
		limit.Init(m_top_modal_widget, 0);
	if (m_second_modal_widget != NULL) {
		OrderEntry other;

		other.Init(m_second_modal_widget, 0);
		if (other < limit)
			limit = other;
	}

	OrderEntry entry;

	entry.Init(widget, 0);
	return !(limit < entry);
}

int32_t Environment::RegisterModalWidget(Widget *widget, uint32_t mode)
{
	if (mode < 2) {
		if (m_modal_widgets.Add(widget, mode) != NULL) {
			if (m_modal_widgets.m_unsorted && m_modal_widgets.m_entries.count != 0)
				sort(m_modal_widgets.m_entries.begin(), m_modal_widgets.m_entries.end());
			m_modal_widgets.m_unsorted = false;
			return 0;
		}
	}
	return -1;
}

void Environment::UpdateFocus(Widget *prefer, Widget *drop)
{
	Widget *previous = m_focus_widget;

	if (!(m_focus_enabled || ScePafMisc_862C8916()) || !m_focus_cursor.m_enabled)
		return;
	if (m_focus_candidates.m_unsorted && m_focus_candidates.m_entries.count != 0)
		sort(m_focus_candidates.m_entries.begin(), m_focus_candidates.m_entries.end());
	m_focus_candidates.m_unsorted = false;
	m_focus_widget = NULL;
	if (m_focus_auto_off)
		return;

	int32_t prefer_group = -1;
	OrderEntry best;

	if (prefer != NULL)
		prefer_group = prefer->m_scene->m_entry;
	if (m_top_modal_widget != NULL)
		best.Init(m_top_modal_widget, 0);
	if (m_second_modal_widget != NULL) {
		OrderEntry other;

		other.Init(m_second_modal_widget, 0);
		if (other < best)
			best = other;
	}

	OrderEntry *it = m_focus_candidates.m_entries.ptr;
	OrderEntry *chosen = it + m_focus_candidates.m_entries.count;
	OrderEntry *begin = it;

	if (drop != NULL) {
		for (OrderEntry *e = begin; e != chosen; e++) {
			if (e->m_widget == drop) {
				e->m_mark = 0;
				break;
			}
		}
	}

	int32_t chosen_group = -1;

	for (; it != End(); it++) {
		Widget *widget = it->m_widget;

		if (widget->IsInputTarget()) {
			Widget *root = ScePafWidget_CFA1EB7A(widget);
			Widget *state = root != NULL && root->m_focus_root != NULL ?
				(Widget *)root->m_focus_root->m_state : NULL;

			if (ScePafWidget_DB0FFD33(state) && !(best < *it)) {
				if (m_focus_widget == NULL) {
					m_focus_widget = it->m_widget;
					chosen_group = it->m_group;
					chosen = it;
				}
				break;
			}
		}
	}
	if (it != End()) {
		for (;;) {
			if (it == End()) {
				chosen->m_mark = 0x0f0f0f0f;
				break;
			}
			if (chosen_group != it->m_group) {
				chosen->m_mark = 0x0f0f0f0f;
				break;
			}
			if (!(best < *it)) {
				Widget *root = ScePafWidget_CFA1EB7A(it->m_widget);
				Widget *state = root != NULL && root->m_focus_root != NULL ?
					(Widget *)root->m_focus_root->m_state : NULL;

				if (ScePafWidget_DB0FFD33(state)) {
					Widget *widget = it->m_widget;

					if (prefer != NULL && prefer_group == chosen_group) {
						if (prefer == widget) {
							m_focus_widget = widget;
							it->m_mark = 0x0f0f0f0f;
							break;
						}
					} else if (previous == widget) {
						if (it->m_mark == 0x0f0f0f0f) {
							m_focus_widget = widget;
							break;
						}
					} else {
						it++;
						continue;
					}
				}
			}
			it->m_mark = 0;
			it++;
		}
	}
	if (m_focus_widget != NULL) {
		Widget *root = ScePafWidget_CFA1EB7A(m_focus_widget);

		if (root != NULL && root->m_focus_root != NULL && root->m_focus_root->m_state != 0)
			m_focus_cursor.SetTarget((Widget *)root->m_focus_root->m_state);
		else
			m_focus_cursor.SetTarget(m_focus_widget);

		FocusRoot *focus_root = m_focus_widget->m_focus_root;

		if (focus_root != NULL && focus_root->m_pending)
			focus_root->m_pending = false;
	} else {
		m_focus_cursor.ClearTarget(NULL);
		m_focus_cursor_rear.ClearTarget(NULL);
	}
}

void Environment::UpdateWidgetGroups()
{
	if (m_widget_groups.size() == 0)
		return;

	OrderEntry limit;

	if (m_top_modal_widget != NULL)
		limit.Init(m_top_modal_widget, 0);
	if (m_second_modal_widget != NULL) {
		OrderEntry second;

		second.Init(m_second_modal_widget, 0);
		if (second < limit)
			limit = second;
	}

	for (map<uint32_t, ModalWidgetList>::iterator it = m_widget_groups.begin();
	     it != m_widget_groups.end();) {
		ModalWidgetList &group = it->second;
		Widget *current = group.m_widget;

		if (group.m_unsorted && group.m_entries.count != 0)
			sort(group.m_entries.begin(), group.m_entries.end());
		group.m_unsorted = false;
		group.m_widget = NULL;
		for (vector<OrderEntry>::iterator e = group.m_entries.begin(); e != group.m_entries.end();
		     ++e) {
			if (!e->m_widget->m_keycode_capture && !ScePafWidget_DB0FFD33(e->m_widget))
				continue;

			Widget *widget = e->m_widget;

			if (widget->m_transition_in || widget->m_transition_out ||
			    widget->m_destroy_protected || widget->m_hold_count > 0 || IsShowHeld(widget))
				continue;
			if (!(limit < *e)) {
				group.m_widget = e->m_widget;
				break;
			}
		}
		if (group.m_widget != current) {
			if (current != NULL)
				current->SetGroupCurrent(false);
			if (group.m_widget != NULL)
				group.m_widget->SetGroupCurrent(true);
		}
		if (group.m_entries.count != 0)
			++it;
		else
			m_widget_groups.erase(it++);
	}
}

#undef End

/* the restructures of the widgets done; where scenes were taken out of the entries, the scenes
   listed again from the entries (the last first), their layers given priorities from 300 and
   their background layers from 100 in that order and the order lists made again; the scenes'
   layer weights made again either way (0x8113be56) */
void Environment::UpdateRestructScene()
{
	Widget::UpdateRestruct();
	if (m_scene_restruct) {
		int32_t bg_priority = 100;
		int32_t priority = 300;

		m_scenes_onupdate.clear();
		for (map<int32_t, Widget *>::iterator entry = m_scene_entries.end();
		     entry != m_scene_entries.begin();) {
			--entry;

			Widget *root = entry->second;

			for (list<Widget *>::iterator it = root->m_children.begin();
			     it != root->m_children.end(); it++) {
				Scene *scene = static_cast<Scene *>(*it);

				m_scenes_onupdate.push_back(scene);

				graph::DrawLayer *layer = scene->m_layer;

				if (layer != NULL)
					graph::DrawCalls()->SetPriority(layer, priority++);
				layer = scene->m_bg_layer;
				if (layer != NULL)
					graph::DrawCalls()->SetPriority(layer, bg_priority++);
				scene->UpdateLayerWeight();
			}
		}
		RefreshOrderLists(true);
		m_scene_restruct = false;
	} else {
		for (list<Scene *>::iterator it = m_scenes_onupdate.begin(); it != m_scenes_onupdate.end();
		     it++)
			static_cast<Scene *>(*it)->UpdateLayerWeight();
		RefreshOrderLists(false);
	}
}
#endif

#ifdef PAF_BUILD_2014
extern "C" void ScePafWidget_DC1B19DB(Environment *env)
{
	env->UpdateRestructScene();
	env->UpdateOrderedTop();

	bool in_area = env->m_display_area_scene != NULL;

	if (!env->m_draw_frame)
		return;
	if (env->m_root_camera != NULL) {
		graph::arl::ArlInstance *gl = graph::arl::Gl();

		gl->Projection().Load(env->m_root_camera->m_projection);
		gl->View().Load(env->m_root_camera->m_inv_view);
		gl->m_model.LoadIdentity();
	}
	ScePafGraphics_4EF30D15();
	ScePafGraphics_4E038C05()->m_ptr->Update();
#ifdef PAF_HAS_WEBVIEW
	graph::UpdateMapLayers();
#endif
	ScePafGraphics_1612A18D();
	ScePafGraphics_0C2B6324();
	graph::UpdatePanelLayers();
	graph::DrawCalls()->BeginFrame(false);

	list<Scene *>::iterator it;

	for (it = env->m_scenes_onupdate.begin(); it != env->m_scenes_onupdate.end(); ++it) {
		Scene *scene = static_cast<Scene *>(*it);

		if (scene->m_bg_layer == NULL)
			continue;
		ScePafWidget_687B21CA(scene, scene->m_parent == NULL ||
						     !(scene->m_parent->m_show_a_sum >= 0.02f) ||
						     in_area);
	}
#ifdef PAF_HAS_WEBVIEW
	graph::FlushMapLayers();
#endif
	graph::FlushPanelReflections();
	for (it = env->m_scenes_onupdate.begin(); it != env->m_scenes_onupdate.end(); ++it) {
		Scene *scene = static_cast<Scene *>(*it);

		if (in_area && scene == env->m_display_area_scene)
			in_area = false;
		scene->DrawScene(scene->m_parent == NULL || !(scene->m_parent->m_show_a_sum >= 0.02f) ||
				 in_area);
	}
	graph::FlushPanelLayers();
	ScePafGraphics_E7B32741(graph::arl::Gl());
	ScePafGraphics_67C25F27();
	graph::ScreenCopy::Draw();
	gutil::debug::CallDebugGuiFuncs();
}
#else
/* whether the display area scene was set and the frame drawn the frame before (names ours) */
static bool s_last_drawn;
static bool s_last_area;

/* a frame's scenes drawn: the restructures done, the display area scene chosen, the root surface
   told to hold or blank its page as the area scene comes and goes, the root camera's matrices
   loaded, the renderer and the panels updated, the scenes' background layers and then the scenes
   drawn (hidden without a parent, while their entry's root is all but transparent, or until the
   area scene where there is one) and the screen copies and the debug GUI drawn last */
extern "C" void ScePafWidget_DC1B19DB(Environment *env)
{
	env->UpdateRestructScene();
	env->UpdateOrderedTop();

	bool area = env->m_display_area_scene != NULL;
	bool draw = env->m_draw_frame;
	graph::DisplaySurface *surface = Screen::s_root_surface;

	if (surface != NULL && (surface->m_frame_buffer_mode == gutil::FrameBuffer_Normal ||
				surface->m_frame_buffer_mode == gutil::FrameBuffer_Shared_Create)) {
		if (draw) {
			if (!area && s_last_area) {
				if (s_last_drawn) {
					surface->m_hold_page = true;
					surface->m_blank = false;
				} else {
					surface->m_hold_page = false;
					surface->m_blank = true;
				}
			} else {
				surface->m_hold_page = false;
				surface->m_blank = false;
			}
		} else {
			surface->m_blank = true;
			surface->m_hold_page = true;
		}
		s_last_area = area;
		s_last_drawn = draw;
	}
	if (!draw) {
		graph::DrawCalls()->BeginFrame(false);
		return;
	}

	bool in_area = env->m_display_area_scene != NULL;

	if (in_area)
		graph::SetWaveHold();
	else
		graph::ReleaseWaveHold();
	if (env->m_root_camera != NULL) {
		graph::arl::ArlInstance *gl = graph::arl::Gl();

		gl->Projection().Load(env->m_root_camera->m_projection);
		gl->View().Load(env->m_root_camera->m_inv_view);
		gl->m_model.LoadIdentity();
	}
	ScePafGraphics_4EF30D15();
	ScePafGraphics_4E038C05()->m_ptr->Update();
	if (env->m_pre_draw != NULL)
		env->m_pre_draw();
	ScePafGraphics_1612A18D();
	ScePafGraphics_0C2B6324();
	graph::UpdatePanelLayers();
	graph::DrawCalls()->BeginFrame(false);

	list<Scene *>::iterator it;

	for (it = env->m_scenes_onupdate.begin(); it != env->m_scenes_onupdate.end(); it++) {
		Scene *scene = static_cast<Scene *>(*it);

		if (scene->m_bg_layer == NULL)
			continue;
		ScePafWidget_687B21CA(scene, scene->m_parent == NULL ||
						     !(scene->m_parent->m_show_a_sum >= 0.02f) ||
						     in_area);
	}
	if (env->m_post_draw != NULL)
		env->m_post_draw();
	graph::FlushPanelReflections();
	for (it = env->m_scenes_onupdate.begin(); it != env->m_scenes_onupdate.end(); it++) {
		Scene *scene = static_cast<Scene *>(*it);

		if (in_area && scene == env->m_display_area_scene)
			in_area = false;
		scene->DrawScene(scene->m_parent == NULL || !(scene->m_parent->m_show_a_sum >= 0.02f) ||
				 in_area);
	}
	graph::FlushPanelLayers();
	ScePafGraphics_67C25F27();
	graph::ScreenCopy::Draw();
	gutil::debug::CallDebugGuiFuncs();
}
#endif

/* a frame drawn on the root surface: begun, the scenes drawn, ended (0x8113c31c) */
void Environment::OnDraw()
{
#ifdef PAF_BUILD_2014
	ScePafWidget_9D4A5A0E(this);
	ScePafWidget_DC1B19DB(this);
	ScePafWidget_851911CB(this);
#else
	graph::DisplaySurface *surface = Screen::s_root_surface;
	int32_t state = 0;

	if (surface != NULL) {
		surface->StartFrame();
		state = surface->m_frame_state;
	}

	bool suspended = m_suspended;

	m_frame_state = state;
	m_draw_frame = state == 1;
	if (suspended && !m_draw_when_suspended)
		m_draw_frame = false;

	ScePafWidget_DC1B19DB(this);

	graph::arl::ArlInstance *gl = graph::arl::Gl();

	ScePafGraphics_E7B32741(gl);
	if (m_draw_frame) {
		ScePafGraphics_47F42806();
		ScePafGraphics_3AFA1144();
		ScePafGraphics_9409C495();
	}

	surface = Screen::s_root_surface;
	state = 0;
	if (surface != NULL) {
		surface->EndFrame();
		surface->Swap();
		state = surface->m_frame_state;
	}
	m_frame_state = state;
	ApplyResize();
	if (m_finish_after_draw)
		ScePafGraphics_E4B3B1D2(graph::arl::Gl());
	ScePafWidget_BA5195CA(this);
#endif
}

#ifndef PAF_BUILD_2014
void Environment::UpdateScreenOrientation()
{
	if (m_orientation_timer != NULL) {
		if (m_orientation_timer->IsFinished()) {
			delete m_orientation_timer;
			m_orientation_timer = NULL;

			Event e(0x2001, 0x200000, 0x40000, 0, 0, 0, 0, 0);

			e.m_data[0] = 1;
			e.m_data[1] = m_screen_orientation_mode;
			m_ev_queue.PushBack(e);
		}
		if (m_orientation_timer != NULL) {
			m_orientation_timer->DoTick();
			return;
		}
	}

	int32_t orientation = m_orientation;

	if (orientation == 4)
		return;

	int32_t old = m_screen_orientation_mode;

	m_orientation = 4;
	if (old == orientation)
		return;

	uint8_t roll_mode = m_camera_roll_mode;
	Camera *camera = m_root_camera;
	float roll = GetOrientationRoll(orientation);

	m_screen_orientation_mode = orientation;
	m_camera_roll_mode = m_next_camera_roll_mode;
	if (camera != NULL) {
		if (m_camera_roll_mode == 1)
			camera->SetRollScreen(roll, new Timer(500.0f, Timer::FUNC_ANGULAR));
		else if (m_camera_roll_mode == 0 && roll_mode != 0)
			camera->SetRollScreen(0.0f, new Timer(500.0f, Timer::FUNC_ANGULAR));
	}

	graph::Surface *surface = m_screen->m_surface.get();
	uint32_t id = static_cast<Scene *>(m_root_widget)
			      ->m_env_param->GetResolutionIdHD(surface->GetWidth(), surface->GetHeight(),
							       orientation);

	if (id != 255)
		m_root_widget->ChangeResolution_core(id, true, true);

	bool turning = false;

	for (map<int32_t, Widget *>::iterator entry = m_scene_entries.end();
	     entry != m_scene_entries.begin();) {
		--entry;

		Widget *root = entry->second;

		for (list<Widget *>::iterator it = root->m_children.begin(); it != root->m_children.end();
		     it++) {
			Scene *scene = static_cast<Scene *>(*it);

			if (scene->m_camera != m_root_camera && !scene->ChangeOrientation(orientation, 500.0f))
				turning = true;
		}
	}
	if (turning) {
		m_orientation_timer = new Timer(500.0f);
		ScePafGraphics_4E038C05()->m_ptr->SetRoll(roll);

		Event e(0x2001, 0x200000, 0x40000, 0, 0, 0, 0, 0);

		e.m_data[0] = 0;
		e.m_data[1] = m_screen_orientation_mode;
		e.m_data[2] = old;
		e.m_data[3] = 500;
		m_ev_queue.PushBack(e);
	}
}

extern "C" bool ScePafWidget_A6B659BB(Environment *env, int32_t port)
{
	if (!env->m_focus_enabled && !ScePafMisc_862C8916())
		return false;
	if ((uint32_t)port < 2)
		return (&env->m_focus_cursor)[port].m_enabled;
	return false;
}

extern "C" bool ScePafWidget_529FB877(Environment *env, int32_t port)
{
	if (port >= 2)
		return false;
	if (port >= 0)
		return (&env->m_focus_cursor)[port].m_shown;

	bool shown = false;

	for (int32_t i = 0; i < 2; i++) {
		if ((&env->m_focus_cursor)[i].m_shown)
			return true;
	}
	return shown;
}
#endif

extern "C" {

#ifdef PAF_BUILD_2014
void ScePafWidget_9D4A5A0E(Environment *env)
{
	graph::DisplaySurface *surface = Screen::s_root_surface;
	int32_t state = 0;

	if (surface != NULL) {
		surface->StartFrame();
		state = surface->m_frame_state;
	}
	env->m_frame_state = state;
	env->m_draw_frame = state == 1;
	if (env->m_suspended) {
		if (env->m_screen != NULL) {
			env->m_screen->OnTarget();
			env->m_screen->OnFinish();
		}
		env->m_draw_frame = false;
	}
}

void ScePafWidget_BA5195CA(Environment *env)
{
	vector<Screen *> &targets = Screen::s_target_list;

	if (targets.ptr != NULL) {
		operator delete(targets.ptr);
		targets.ptr = NULL;
		targets.count = 0;
		targets.limit = 0;
	}

	Screen *root = Screen::s_root_screen;

	if (root != NULL && root->OnTarget() == 0) {
		graph::DisplaySurface *display = Screen::s_root_surface;

		if (display->m_frame_buffer_mode <= 1) {
			if (ScePafGraphics_DD2002B4() && env->m_draw_frame)
				display->MarkCleared();
			else
				root->OnClear();
		}
		root->OnFinish();
	}
	if (env->m_draw_frame) {
		ScePafGraphics_BE4C5403();

		graph::DrawEnv *draw_env = graph::DrawCalls().get();

		draw_env->m_counted = false;
		draw_env->m_count++;
	}
	ScePafGraphics_E7B32741(graph::arl::Gl());
	env->m_draw_frame = false;
}

void ScePafWidget_851911CB(Environment *env)
{
	if (env->m_draw_frame) {
		ScePafGraphics_47F42806();
		ScePafGraphics_3AFA1144();
		ScePafGraphics_9409C495();
	}

	graph::DisplaySurface *surface = Screen::s_root_surface;
	int32_t state = 0;

	if (surface != NULL) {
		surface->EndFrame();
		surface->Swap();
		state = surface->m_frame_state;
	}
	env->m_frame_state = state;
	ScePafWidget_BA5195CA(env);
}
#else
void ScePafWidget_9D4A5A0E(Environment *env)
{
	graph::DisplaySurface *surface = Screen::s_root_surface;
	int32_t state = 0;

	if (surface != NULL) {
		surface->StartFrame();
		state = surface->m_frame_state;
	}

	bool suspended = env->m_suspended;

	env->m_frame_state = state;
	env->m_draw_frame = state == 1;
	if (suspended && !env->m_draw_when_suspended)
		env->m_draw_frame = false;
}

void ScePafWidget_BA5195CA(Environment *env)
{
	vector<Screen *> &targets = Screen::s_target_list;

	if (targets.ptr != NULL) {
		operator delete(targets.ptr);
		targets.ptr = NULL;
		targets.count = 0;
		targets.limit = 0;
	}

	Screen *root = Screen::s_root_screen;

	if (root != NULL) {
		graph::arl::ArlInstance *gl = graph::arl::Gl();

		intrusive_ptr<graph::Surface> scene_surface = root->m_surface;

		gl->SetSceneData(scene_surface);

		graph::DisplaySurface *display = Screen::s_root_surface;

		if (display->m_frame_buffer_mode <= 1) {
			if (ScePafGraphics_DD2002B4()) {
				if (env->m_draw_frame)
					display->MarkCleared();
			} else {
				Widget *scene = env->m_display_area_scene;
				bool scaled = scene != NULL;

				if (scene != NULL && env->m_display_area_applied &&
				    env->m_display_area_scale != 1.0f &&
				    static_cast<Scene *>(scene)->IsDisplayAreaScaled())
					scaled = false;
				if (env->m_env_option && !scaled) {
					intrusive_ptr<graph::Surface> surface = root->m_surface;
					bool dirty = surface->IsDirty();

					if (dirty) {
						if (root->OnTarget() == 0)
							root->OnClear();
						root->OnFinish();
					} else {
						intrusive_ptr<graph::Surface> target = root->m_surface;

						target->MarkCleared();
					}
				} else {
					intrusive_ptr<graph::Surface> target = root->m_surface;

					target->MarkCleared();
				}
			}
		}
	}
	if (env->m_draw_frame)
		ScePafGraphics_BE4C5403();

	graph::DrawEnv *draw_env = graph::DrawCalls().get();

	draw_env->m_counted = false;
	draw_env->m_count++;
	env->m_draw_frame = false;
}

void ScePafWidget_851911CB(Environment *env)
{
	graph::arl::ArlInstance *gl = graph::arl::Gl();

	ScePafGraphics_E7B32741(gl);
	if (env->m_draw_frame) {
		ScePafGraphics_47F42806();
		ScePafGraphics_3AFA1144();
		ScePafGraphics_9409C495();
	}

	graph::DisplaySurface *surface = Screen::s_root_surface;
	int32_t state = 0;

	if (surface != NULL) {
		surface->EndFrame();
		surface->Swap();
		state = surface->m_frame_state;
	}
	env->m_frame_state = state;
	env->ApplyResize();
	if (env->m_finish_after_draw)
		ScePafGraphics_E4B3B1D2(graph::arl::Gl());
	ScePafWidget_BA5195CA(env);
}
#endif

static inline inputdevice::InputGestureListener *GestureListenerOf(Environment *env, uint32_t port)
{
	if (port == 0 || port == 1)
		return static_cast<inputdevice::InputGestureListener *>(
			env->GetTouchGestureListener(port).get());
	return NULL;
}

int32_t ScePafWidget_ABF05727(Environment *env, uint32_t port, bool release, Widget *keep)
{
	if (port >= 2)
		return -1;
	for (uint32_t id = 0; id < 8; id++) {
		Widget *holder = env->m_touch_capture[port][id].m_widget;

		if (holder != NULL && holder != keep) {
			inputdevice::InputGestureListener *listener = GestureListenerOf(env, port);

			if (listener != NULL)
				ScePafMisc_CB4DB658(listener, id, holder);
			ScePafWidget_5ABB3393(holder, port, id, release);
		}
	}
	return 0;
}

int32_t ScePafWidget_364E6985(Environment *env, uint32_t port, uint32_t id, bool apply)
{
	if (port >= 2 || id >= 8)
		return -1;

	Widget *holder = env->m_touch_capture[port][id].m_widget;

	if (holder == NULL)
		return -1;

	inputdevice::InputGestureListener *listener = GestureListenerOf(env, port);

	if (listener != NULL)
		ScePafMisc_CB4DB658(listener, id, holder);
	return ScePafWidget_5ABB3393(holder, port, id, apply);
}

TouchCapture *ScePafWidget_451DE355(Environment *env, uint32_t port, uint32_t id, Widget *widget)
{
	if (widget == NULL)
		return NULL;
	if (port >= 2 || id >= 8)
		return NULL;

	TouchCapture *capture = &env->m_touch_capture[port][id];
	Widget *old = capture->m_widget;

	if (old != NULL && old != widget) {
		inputdevice::InputGestureListener *listener = GestureListenerOf(env, port);

		if (listener != NULL)
			ScePafMisc_CB4DB658(listener, id, old);
		ScePafWidget_5ABB3393(old, port, id, false);
	}
	capture->m_port = -1;
	capture->m_id = -1;
	capture->m_widget = NULL;
	capture->m_touch = &env->m_touch_state[port][id];
	capture->m_port = capture->m_touch->m_port;
	capture->m_id = capture->m_touch->m_id;
	capture->m_widget = widget;
	return capture;
}

#ifndef PAF_BUILD_2014
Widget *ScePafWidget_0775F78F(Environment *env, uint32_t id)
{
	if (env->m_widget_groups.size() == 0)
		return NULL;

	map<uint32_t, ModalWidgetList>::iterator it = env->m_widget_groups.find(id);

	if (it == env->m_widget_groups.end())
		return NULL;
	return it->second.m_widget;
}

int32_t ScePafWidget_D131E927(Environment *env, uint32_t id, Widget *widget)
{
	map<uint32_t, ModalWidgetList>::iterator it = env->m_widget_groups.find(id);

	if (it == env->m_widget_groups.end())
		return 0;

	int32_t result = 0;

	if (widget != NULL)
		result = it->second.Remove(widget);
	else
		it->second.m_entries.clear();
	if (widget != NULL && widget->m_hold_count < 0 && it->second.m_widget == widget)
		it->second.m_widget = NULL;
	return result;
}

int32_t ScePafWidget_66960CBF(Environment *env, uint32_t id, Widget *widget)
{
	if (widget == NULL)
		return -1;

	map<uint32_t, ModalWidgetList>::iterator it = env->m_widget_groups.find(id);

	if (it == env->m_widget_groups.end()) {
		env->m_widget_groups[id] = ModalWidgetList();
		it = env->m_widget_groups.find(id);
	}
	it->second.Sort();
	return it->second.Add(widget, -1) != NULL ? 0 : -1;
}

graph::Renderer *ScePafWidget_1955B85D(Environment *env, const DrawHookParam *param)
{
	env->m_pre_draw = param->m_pre_draw;
	env->m_post_draw = param->m_post_draw;

	graph::Renderer *renderer = ScePafGraphics_4E038C05()->m_ptr;

	if (renderer != NULL)
		renderer->m_effect_renderer_factory = param->m_effect_renderer_factory;
	return renderer;
}

graph::Renderer *ScePafWidget_CE744F88(Environment *env, const uint32_t *factory)
{
	graph::Renderer *renderer = ScePafGraphics_4E038C05()->m_ptr;

	if (renderer != NULL)
		renderer->m_custom_renderer_factory = (graph::CustomRenderer *(*)())factory[0];
	return renderer;
}

void ScePafWidget_B4A4660B(Environment *env, bool enable, int32_t port, bool release_beyond)
{
	common::SharedPtr<inputdevice::InputListener> pad = env->m_pad_gesture_listener;
	common::SharedPtr<inputdevice::InputListener> keyboard = env->m_keyboard_listener;

	if (enable) {
		inputdevice::AddInputListener(pad);
#ifndef PAF_BUILD_2014
		if (!env->m_analog_scroll && env->m_reserved_flag_b == true)
			pad->SetMode(0, 0);
#endif
		inputdevice::AddInputListener(keyboard);
	} else {
		inputdevice::DelInputListener(pad);
#ifndef PAF_BUILD_2014
		pad->SetMode(1, 0);
#endif
		inputdevice::DelInputListener(keyboard);
	}
	if (port >= 2)
		return;
	if (port >= 0) {
		FocusInfo *focus = &(&env->m_focus_cursor)[port];

		if (enable) {
			focus->m_enabled = true;
		} else {
			focus->Hide();
			focus->m_enabled = false;
		}
	} else {
		FocusInfo *focus = &env->m_focus_cursor;

		for (int32_t i = 0; i < 2; i++, focus++) {
			if (enable) {
				focus->m_enabled = true;
			} else {
				focus->Hide();
				focus->m_enabled = false;
			}
		}
	}
	if (enable && env->m_focus_mode == 1)
		env->ShowFocus(port);
	env->m_release_focus_beyond = release_beyond;
	env->m_focus_widget = NULL;
	env->UpdateFocus(NULL, NULL);
	if (!env->IsTermAvailable()) {
		env->m_focus_cursor.Update(0.0f);
		env->m_focus_cursor_rear.Update(0.0f);
	}
}

void ScePafWidget_75FB31F1(Environment *env, bool enable)
{
	env->m_focus_enabled = enable;
	env->m_focus_widget = NULL;
	env->UpdateFocus(NULL, NULL);
	if (!env->IsTermAvailable()) {
		env->m_focus_cursor.Update(0.0f);
		env->m_focus_cursor_rear.Update(0.0f);
	}
}
#endif

int32_t ScePafWidget_F67517A0(Environment *env)
{
	int32_t result;

	ScePafMisc_4357D271();
	if (Screen::s_root_screen == NULL)
		return -1;
	if (Screen::s_root_screen->m_whandle.width > 0) {
		result = ScePafGraphics_27416D74(Screen::s_root_screen->m_whandle.width,
						 Screen::s_root_screen->m_whandle.height,
						 Screen::s_root_screen->m_whandle.callback);
		if (result < 0)
			return result;
	}
	if (Screen::s_root_surface == NULL)
		return -1;
	Screen::s_root_surface->WaitFrame();
	return 0;
}

void ScePafWidget_8E61FE0C(Environment *env)
{
	ScePafGraphics_C5504119();
	ScePafMisc_EF1C440B();
}

}

int32_t Environment::Term()
{
	Widget::SetBaseDestroyCount(2);
	RequestTerm();
	while (!IsTermAvailable()) {
		OnUpdatePre();
		OnUpdatePost();
		OnDraw();
		ScePafMisc_4357D271();
		if (Screen::s_root_screen != NULL) {
			if (Screen::s_root_screen->m_whandle.width <= 0 ||
			    ScePafGraphics_27416D74(Screen::s_root_screen->m_whandle.width,
						    Screen::s_root_screen->m_whandle.height,
						    Screen::s_root_screen->m_whandle.callback) >= 0) {
				if (Screen::s_root_surface != NULL)
					Screen::s_root_surface->WaitFrame();
			}
		}
		ScePafGraphics_C5504119();
		ScePafMisc_EF1C440B();
	}
	return m_term_requested;
}

#ifndef PAF_BUILD_2014
int32_t Environment::SetPadCaptureHigh(uint32_t port, Widget *widget)
{
	if (port >= 5)
		return -1;

	Widget *old = m_pad_capture_button[port];

	if (old != NULL)
		old->ReleasePadCaptureButton(255, true);
	m_pad_capture_button[port] = widget;
	return 0;
}

int32_t Environment::ReleasePadCaptureHigh(uint32_t port)
{
	if (port >= 5)
		return -1;

	Widget *widget = m_pad_capture_button[port];

	if (widget != NULL)
		return widget->ReleasePadCaptureButton(255, true);
	return -1;
}

int32_t Environment::SetPadCaptureLow(uint32_t port, Widget *widget)
{
	if (port >= 5)
		return -1;

	Widget *old = m_pad_capture_dir[port];

	if (old != NULL)
		old->ReleasePadCaptureDir(255, true);
	m_pad_capture_dir[port] = widget;
	return 0;
}

int32_t Environment::ReleasePadCaptureLow(uint32_t port)
{
	if (port >= 5)
		return -1;

	Widget *widget = m_pad_capture_dir[port];

	if (widget != NULL)
		return widget->ReleasePadCaptureDir(255, true);
	return -1;
}
#endif

bool Environment::IsDrawSkipped()
{
	return m_orientation_timer != NULL &&
	       m_orientation_timer->m_state != Timer::State_Finished;
}

float Environment::GetRollScreen()
{
	if (m_root_camera != NULL)
		return m_root_camera->GetRollScreen(0);
	return 0.0f;
}

#ifndef PAF_BUILD_2014
float Environment::GetOrientationRoll(int32_t orientation)
{
	float roll = 0.0f;

	if (orientation != 0) {
		if (orientation == 2)
			roll = 1.5707964f;
		else if (orientation == 1)
			roll = 3.1415927f;
		else if (orientation == 3)
			roll = -1.5707964f;
	}
	return roll;
}
#endif

}
}
