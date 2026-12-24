/*
 * Widget helpers shared by the mail views (0x8102C630..0x81032764): look a widget
 * up by its ID below a root and change it, and build the parts the views have in
 * common (group header, sender, message balloon, popup menu).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_WIDGET_UTIL_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_WIDGET_UTIL_H

#include <stdint.h>
#include <std/map>
#include <std/memory>
#include <std/string>
#include <std/vector>
#include <common/ref_obj.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_progress_bar.h>
#include <widget/w_text.h>
#include <vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.h>
#include "common/include/mail_types.h"
#include "view/include/rco_id.h"

PAF_VECTOR_NOINLINE_DTOR_TYPE(PopupListItemData)
PAF_VECTOR_NOINLINE_PUSH_BACK(PopupListItemData, paf::allocator<PopupListItemData>)

namespace mail {

class GroupInfo;
class MessageInfo;

/* the layout events the views listen to: a text laid out, and a plane's children */
enum {
	EVENT_TEXT_LAYOUT = 0x100004,
	EVENT_MEMBER_LAYOUT = 0x100008
};

/* the marks of the platforms a message or a player is for */
enum {
	ID_VITA_ICON = 0x8056142D,
	ID_PS4_ICON = 0xC35130EC
};

/* The popup menu's caller: told as each item is made, one is chosen and the menu closes */
class PopupMenuListener {
public:
	PopupMenuListener();
	virtual ~PopupMenuListener();
	virtual void OnMenuItemBind(paf::ui::Widget *anchor, paf::ui::Widget *item,
				    int32_t index, const PopupListItemData *data) = 0;
	virtual void OnMenuItemSelect(paf::ui::Widget *anchor, int32_t index,
				      const PopupListItemData *data) = 0;
	virtual void OnMenuClose(paf::ui::Widget *anchor, int32_t index, int32_t value) = 0;
};

/* A widget's place, kept so that it can be put back */
struct WidgetLayout {
	paf::math::v4 pos;
	paf::math::v4 size;
};

typedef paf::map<paf::IDParam, WidgetLayout> WidgetLayoutMap;

/* An RGBA8 color's four parts, 0 to 1 */
inline paf::math::v4 GetColorVector(const uint32_t &rgba)
{
	uint16x8_t parts = vmovl_u8(vreinterpret_u8_u32(vld1_dup_u32(&rgba)));

	return paf::math::v4(sce::Vectormath::Simd::Aos::Vector4(
		vmulq_f32(vcvtq_f32_u32(vmovl_u16(vget_low_u16(parts))),
			  vdupq_n_f32(1.0f / 255.0f))));
}

template<class T>
inline T *WidgetCast(paf::ui::Widget *widget)
{
	return widget != NULL && widget->IsInherit(T::TypeName()) ? static_cast<T *>(widget) :
								    NULL;
}

template<class T>
inline T *FindWidget(paf::ui::Widget *root, const paf::IDParam &id)
{
	return WidgetCast<T>(root->FindChild(id, 0));
}

template<class T>
inline paf::math::v4 GetWidgetPos(paf::ui::Widget *root, const paf::IDParam &id)
{
	if (root != NULL && root->FindChild(id, 0) != NULL &&
	    root->FindChild(id, 0)->IsInherit(T::TypeName())) {
		paf::ui::Widget *widget = root->FindChild(id, 0);
		if (widget != NULL)
			return widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	}
	return paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
}

inline void SetPlaneTexture(paf::ui::Widget *root, const paf::IDParam &id,
			    paf::intrusive_ptr<paf::graph::Surface> texture)
{
	paf::ui::Plane *plane = FindWidget<paf::ui::Plane>(root, id);
	if (plane != NULL)
		plane->SetTexture(texture, 0, 0);
}

inline void SetPlaneSize(paf::ui::Widget *root, const paf::IDParam &id, const paf::math::v4 &size)
{
	if (root != NULL) {
		paf::ui::Plane *plane = FindWidget<paf::ui::Plane>(root, id);
		if (plane != NULL)
			plane->SetSize(size);
	}
}

template<class T>
void SetWidgetString(paf::ui::Widget *root, const paf::IDParam &id, const paf::wstring &text)
{
	if (root != NULL) {
		T *widget = FindWidget<T>(root, id);
		if (widget != NULL)
			widget->SetString(text);
	}
}

template<class T>
void HideWidgetOf(paf::ui::Widget *root, const paf::IDParam &id, bool enable,
			 float time = 0.0f, float delay = 0.0f)
{
	if (root != NULL) {
		T *widget = FindWidget<T>(root, id);
		if (widget != NULL && enable)
			widget->Hide(time, delay);
	}
}

template<class T>
inline void SetWidgetSizeOf(paf::ui::Widget *root, const paf::IDParam &id,
			    const paf::math::v4 &size)
{
	if (root != NULL) {
		T *widget = FindWidget<T>(root, id);
		if (widget != NULL)
			widget->SetSize(size);
	}
}

template<class T>
inline paf::math::v4 GetWidgetSizeOf(paf::ui::Widget *root, const paf::IDParam &id)
{
	if (root != NULL) {
		T *widget = FindWidget<T>(root, id);
		if (widget != NULL)
			return *widget->GetSize(0);
	}
	return paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f);
}

template<class T>
paf::graph::DrawObj *GetDrawObjOf(paf::ui::Widget *root, const paf::IDParam &id, int32_t obj)
{
	if (root == NULL)
		return NULL;

	T *widget = FindWidget<T>(root, id);
	return widget != NULL ? widget->GetDrawObj(obj) : NULL;
}

template<class T>
int32_t SetWidgetTextureOf(paf::ui::Widget *root, const paf::IDParam &id,
			   paf::intrusive_ptr<paf::graph::Surface> texture)
{
	if (root == NULL)
		return MAIL_ERROR_GENERIC;

	T *widget = FindWidget<T>(root, id);
	return widget != NULL ? widget->SetTexture(texture, 0, 0) : MAIL_ERROR_GENERIC;
}

inline void SetWidgetFocusDirectionOff(paf::ui::Widget *widget, bool off)
{
	if (!widget->m_drag_begun)
		widget->SetFocusDirectionOff(off);
}

inline void DisableButton(paf::ui::Widget *root, const paf::IDParam &id)
{
	if (root != NULL) {
		paf::ui::Button *button = FindWidget<paf::ui::Button>(root, id);
		if (button != NULL)
			button->Disable(false);
	}
}

void ClosePopupMenu();
void OpenPopupMenu(PopupMenuListener *listener, paf::ui::Widget *anchor,
		   const paf::vector<PopupListItemData> &items, int32_t style,
		   const paf::wstring &title, int32_t selectedIndex, float anchorRadius,
		   uint32_t dirMask);

int32_t SetProgressBarValue(paf::ui::Widget *root, const paf::IDParam &id, int32_t value,
			    bool anim, paf::ui::ProgressBar::BarId bar);
int32_t GetTextLength(paf::ui::Widget *root, const paf::IDParam &id, uint32_t &length);
int32_t BeginTextEdit(paf::ui::Widget *root, const paf::IDParam &id);
bool IsTextEditing(paf::ui::Widget *root, const paf::IDParam &id);
void EndTextEdit(paf::ui::Widget *root, const paf::IDParam &id);
paf::ui::ListItem *FindParentListItem(paf::ui::Widget *widget);
void StartBusyIndicator(paf::ui::Widget *root, const paf::IDParam &id);
void StopBusyIndicator(paf::ui::Widget *root, const paf::IDParam &id);
void StartUpdateIndicator(paf::ui::Widget *root, const paf::IDParam &planeId,
			  const paf::IDParam &buttonId);
void StopUpdateIndicator(paf::ui::Widget *root, const paf::IDParam &planeId,
			 const paf::IDParam &buttonId);
int32_t SetWidgetInterval(paf::ui::Widget *root, const paf::IDParam &id, int32_t timerId,
			  float interval, paf::ui::HandlerCB func, void *data);
int32_t KillWidgetInterval(paf::ui::Widget *root, const paf::IDParam &id, int32_t timerId);
paf::graph::DrawObj *GetWidgetDrawObj(paf::ui::Widget *root, const paf::IDParam &id, int32_t obj);
void AddToExclusiveList(paf::ui::Widget *root, const paf::IDParam &boxId,
			const paf::IDParam &id);
void DeleteFromExclusiveList(paf::ui::Widget *root, const paf::IDParam &boxId,
			     const paf::IDParam &id);
void DestroyChildWidget(paf::ui::Widget *root, const paf::IDParam &id);
void AddWidgetEventListener(paf::ui::Widget *root, const paf::IDParam &id, int32_t type,
			    paf::ui::EventListener *listener);
void SetCheckBoxState(paf::ui::Widget *root, const paf::IDParam &id, bool on, float time,
		      bool anim);
void ShowWidget(paf::ui::Widget *root, const paf::IDParam &id, bool enable, float time = 0.0f,
		float delay = 0.0f);
void HideWidget(paf::ui::Widget *root, const paf::IDParam &id, bool enable, float time = 0.0f,
		float delay = 0.0f);
void SetWidgetVisible(paf::ui::Widget *root, const paf::IDParam &id, bool visible,
		      float time = 0.0f, float delay = 0.0f);
void EnableButton(paf::ui::Widget *root, const paf::IDParam &id, bool enable);
void EnableButtonEvent(paf::ui::Widget *root, const paf::IDParam &id, bool enable,
		       uint32_t mask);
void SetWidgetText(paf::ui::Widget *root, const paf::IDParam &id, const paf::string &text);
void SetWidgetText(paf::ui::Widget *root, const paf::IDParam &id, const paf::wstring &text);
void SetButtonText(paf::ui::Widget *root, const paf::IDParam &id, const paf::wstring &text);
void SetWidgetTextPoint(paf::ui::Widget *root, const paf::IDParam &id, const paf::wstring &text,
			paf::graph::TextStyleAttribute attr, uint32_t index, uint32_t length,
			float point);
void SetWidgetTextPoint(paf::ui::Widget *root, const paf::IDParam &id,
			paf::graph::TextStyleAttribute attr, uint32_t index, uint32_t length,
			float point);
void SetWidgetColor(paf::ui::Widget *root, const paf::IDParam &id, const paf::math::v4 &color);
void SetWidgetMetaAlpha(paf::ui::Widget *root, const paf::IDParam &id, float alpha,
			paf::Timer *timer = NULL,
			int32_t animId = paf::ui::Widget::ANIM_META_ALPHA, int32_t opt = 0,
			float delay = 0.0f, paf::ui::AnimCB func = NULL, void *data = NULL);
int32_t SetWidgetSize(paf::ui::Widget *root, const paf::IDParam &id, const paf::math::v4 &size,
		      paf::Timer *timer = NULL, int32_t animId = paf::ui::Widget::ANIM_SIZE,
		      int32_t opt = 0, float delay = 0.0f, paf::ui::AnimCB func = NULL,
		      void *data = NULL);
int32_t SetWidgetSize(paf::ui::Widget *root, const paf::IDParam &id, float x, float y, float z,
		      paf::Timer *timer = NULL, int32_t animId = paf::ui::Widget::ANIM_SIZE,
		      int32_t opt = 0, float delay = 0.0f, paf::ui::AnimCB func = NULL,
		      void *data = NULL);
paf::math::v4 GetWidgetSize(paf::ui::Widget *root, const paf::IDParam &id, int32_t opt = 0);
paf::math::v4 GetWidgetWorldPos(paf::ui::Widget *root, const paf::IDParam &id);
int32_t SetWidgetAdjustX(paf::ui::Widget *root, const paf::IDParam &id, uint32_t adjust);
int32_t SetWidgetAdjustY(paf::ui::Widget *root, const paf::IDParam &id, uint32_t adjust);
int32_t SetWidgetAlignX(paf::ui::Widget *root, const paf::IDParam &id, uint32_t align,
			paf::Timer *timer = NULL);
int32_t SetWidgetAnchorX(paf::ui::Widget *root, const paf::IDParam &id, uint32_t anchor,
			 paf::Timer *timer = NULL);
float GetScrollBarBottomMargin(int32_t mode);
void SetScrollBarMargin(paf::ui::ScrollViewBase *view, float x, float y, float z);
int32_t SetWidgetTexture(paf::ui::Widget *root, const paf::IDParam &id,
			 paf::intrusive_ptr<paf::graph::Surface> surface);
int32_t SetWidgetPos(paf::ui::Widget *widget, const paf::math::v4 &pos, paf::Timer *timer = NULL,
		     int32_t animId = paf::ui::Widget::ANIM_MOVE, int32_t opt = 0,
		     float delay = 0.0f, paf::ui::AnimCB func = NULL, void *data = NULL);
int32_t SetWidgetPos(paf::ui::Widget *root, const paf::IDParam &id, const paf::math::v4 &pos,
		     paf::Timer *timer = NULL, int32_t animId = paf::ui::Widget::ANIM_MOVE,
		     int32_t opt = 0, float delay = 0.0f, paf::ui::AnimCB func = NULL,
		     void *data = NULL);
int32_t MoveWidget(paf::ui::Widget *root, const paf::IDParam &id, const paf::math::v4 &offset,
		   float time);

void SetGroupTitleWidget(paf::ui::Widget *plane, paf::intrusive_ptr<GroupInfo> group);
void LayoutMemberNames(paf::ui::Widget *plane, uint32_t memberCount, int32_t childCount,
		       uint32_t maxMembers);
void SetTextWidth(paf::ui::Text *text, float width);
void SetTitleWidth(paf::ui::Widget *plane, float width);
void SaveWidgetLayout(paf::ui::Widget *widget, WidgetLayoutMap &layouts, bool includeSelf);
void AddButtonListener(paf::ui::Widget *root, paf::ui::EventListener *listener, int32_t type);
void DeleteButtonListener(paf::ui::Widget *root, paf::ui::EventListener *listener, int32_t type);
void EndAllTextEdits(paf::ui::Widget *root);
void SetupListView(paf::ui::ListView *list, paf::ui::listview::ItemFactory *factory,
		   const paf::math::v2 &margin, const paf::math::v4 &cellSize, int32_t viewId);
void SetWidgetInputEnabled(paf::ui::Widget *widget, bool enabled);
int32_t OpenTemplate(paf::ui::Widget *parent, const paf::IDParam &id);

int32_t OpenAvatarHeader(paf::ui::Widget *header);
int32_t OpenAvatarHeaderButton(paf::ui::Widget *header, paf::intrusive_ptr<GroupInfo> group);
bool IsHeaderMembersChanged(paf::ui::Widget *header, paf::intrusive_ptr<GroupInfo> group,
			    int32_t viewId);
void SetAvatarImage(paf::ui::Widget *widget, int32_t urlId, paf::intrusive_ptr<MessageInfo> msg);
int32_t SetHeaderMembers(paf::ui::Widget *header, paf::intrusive_ptr<GroupInfo> group,
			 int32_t viewId);
paf::ui::Widget *CreateGroupHeader(paf::intrusive_ptr<GroupInfo> group, int32_t viewId,
				   paf::ui::EventListener *listener);
void UpdateGroupHeader(paf::intrusive_ptr<GroupInfo> group, int32_t viewId,
		       paf::ui::Widget *&header, paf::ui::EventListener *listener);
int32_t UpdateMemberAvatar(paf::ui::Widget *plane, paf::intrusive_ptr<Address> member,
			   paf::intrusive_ptr<GroupInfo> group);
int32_t UpdateHeaderAvatars(paf::ui::Widget *header, paf::intrusive_ptr<GroupInfo> group);
int32_t UpdateHeaderAvatar(paf::ui::Widget *header, paf::intrusive_ptr<Address> member,
			   paf::intrusive_ptr<GroupInfo> group);
bool IsSenderSelectable(paf::intrusive_ptr<MessageInfo> msg, paf::intrusive_ptr<Address> sender);
int32_t UpdateMessageSender(paf::ui::Widget *item, paf::intrusive_ptr<Address> address,
			    paf::intrusive_ptr<MessageInfo> msg);
int32_t SetAddressItem(paf::ui::Widget *item, paf::intrusive_ptr<Address> address,
		       const paf::IDParam &buttonId);
void SetMessageSenderText(paf::ui::Widget *root, const paf::IDParam &id,
			  paf::intrusive_ptr<MessageInfo> msg);
void SetMessageSubjectText(paf::ui::Widget *root, const paf::IDParam &id,
			   paf::intrusive_ptr<MessageInfo> msg, int32_t maxLines);
void SetMessageBodyText(paf::ui::Widget *root, const paf::IDParam &id,
			paf::intrusive_ptr<MessageInfo> msg, int32_t maxLines);
void SetMessageDateText(paf::ui::Widget *root, const paf::IDParam &id,
			paf::intrusive_ptr<MessageInfo> msg);
int32_t OpenHeaderTitle(paf::ui::Widget *header, const paf::IDParam &textId, bool enlarge);
int32_t LaunchAppByTitleId(const paf::string &titleId);
void SetupMessageBalloon(paf::ui::Widget *item, paf::intrusive_ptr<MessageInfo> msg,
			 bool isSent, bool hasClip, bool loadPanel);
void SetPlatformIcons(paf::intrusive_ptr<MessageInfo> msg, paf::ui::Widget *root);

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_WIDGET_UTIL_H */
