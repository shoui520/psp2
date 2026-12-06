/*
 * ScePhotoImportDialogPlugin: PopupListDialog (0x8100A4F0..0x8100A7DB),
 * PhotoTitleBar (0x81004E18..0x81005887), and PhotoSelectBar (0x81005888..0x81005EF3).
 */
#ifndef PHOTOIMPORT_PHOTO_TITLE_BAR_H
#define PHOTOIMPORT_PHOTO_TITLE_BAR_H

#include <scetypes.h>
#include <std/list>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/math.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include <widget/core/animlistener.h>
#include "event_dispatcher.h"

struct PopupListDialogParam {
	PopupListDialogParam()
		: plugin(NULL),
		  reserved(0),
		  title(),
		  items(),
		  itemCount(0),
		  initialSelectIndex(-1)
	{
	}

	paf::Plugin *plugin;
	SceInt32 reserved;
	paf::wstring title;
	paf::vector<paf::wstring> items;
	SceInt32 itemCount;
	SceInt32 initialSelectIndex;
};

/* EventDispatcher wrapper over PopupListView (0x8100A4F0..0x8100A7DB). */
class PopupListDialog : public EventDispatcher {
public:
	PopupListDialog();
	virtual ~PopupListDialog();

	virtual SceInt32 Open(const PopupListDialogParam &param);
	virtual SceInt32 Close();
	virtual void OnOpened();
	virtual void OnClosed(SceInt32 selectedIndex);

private:
	static void CloseCB(SceInt32 selectedIndex, void *userdata);

	PopupListDialogParam m_param;
};

struct PhotoTitleItem {
	PhotoTitleItem()
		: title(),
		  menuMode(0),
		  menuCount(0),
		  menuSelected(0),
		  menuFlags(0),
		  templateId(),
		  widget(NULL)
	{
	}

	paf::wstring title;
	SceInt32 menuMode;
	SceInt32 menuCount;
	SceInt32 menuSelected;
	SceUInt32 menuFlags;
	paf::IDParam templateId;
	paf::ui::Widget *widget;
};

/* Animated sliding title stack bar (0x81004E18..0x81005887). */
class PhotoTitleBar : public EventListener {
public:
	PhotoTitleBar();
	virtual ~PhotoTitleBar();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	void Init(paf::Plugin *plugin, paf::ui::Widget *parent, const paf::IDParam &bgTemplateId);
	void Finalize();
	void Push(const PhotoTitleItem &item);
	void Pop();

private:
	paf::ui::Widget *CreateTitleWidget(paf::ui::Widget *parent, PhotoTitleItem &item);
	void AnimateShow(PhotoTitleItem &item);
	void AnimateHide(PhotoTitleItem &item, const paf::math::v4 &targetPos,
			 void (*animCb)(paf::Timer *, paf::ui::AnimListener *, void *, void *, void *));
	static void DestroyWidgetCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				    void *argA, void *userdata, void *argC);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parent;
	paf::list<PhotoTitleItem> m_items;
	PopupListDialog m_popup;
};

/* Bottom slide-up multi-select action bar (0x81005888..0x81005EF3). */
class PhotoSelectBar : public EventDispatcher {
public:
	PhotoSelectBar(paf::Plugin *plugin, const paf::IDParam &templateId, const paf::IDParam &barId);
	virtual ~PhotoSelectBar();

	virtual void OnButtonDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);

	SceInt32 Init(paf::ui::Widget *parent);
	void RegisterButton(const paf::IDParam &buttonId);
	void Show();
	void Hide();
	void EnableButton(const paf::IDParam &buttonId);
	void DisableButton(const paf::IDParam &buttonId);

private:
	static void ButtonDecideCB(int32_t type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userdata);

	static const paf::math::v4 s_hiddenPos;

	paf::Plugin *m_plugin;
	paf::IDParam m_templateId;
	paf::IDParam m_barId;
	paf::ui::Widget *m_parent;
	SceUInt32 m_flags;
};

#endif /* PHOTOIMPORT_PHOTO_TITLE_BAR_H */
