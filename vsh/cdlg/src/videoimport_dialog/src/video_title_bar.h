/*
 * SceVideoImportDialogPlugin: VideoPopupListDialog (0x8100BF4C..0x8100C257),
 * VideoTitleBar (0x8100A358..0x8100B3D7), and VideoSelectBar (0x8100B3D8..0x8100B807).
 */
#ifndef VIDEOIMPORT_VIDEO_TITLE_BAR_H
#define VIDEOIMPORT_VIDEO_TITLE_BAR_H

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

struct VideoPopupListDialogParam {
	VideoPopupListDialogParam()
		: plugin(NULL),
		  parentWidget(NULL),
		  title(),
		  items(),
		  itemCount(0),
		  initialSelectIndex(-1),
		  position(0.0f, 0.0f, 0.0f, 0.0f)
	{
	}

	paf::Plugin *plugin;
	paf::ui::Widget *parentWidget;
	paf::wstring title;
	paf::vector<paf::wstring> items;
	SceInt32 itemCount;
	SceInt32 initialSelectIndex;
	paf::math::v4 position;
};

/* EventDispatcher wrapper over PopupListView with anchor position (0x8100BF4C..0x8100C257). */
class VideoPopupListDialog : public EventDispatcher {
public:
	VideoPopupListDialog();
	virtual ~VideoPopupListDialog();

	virtual SceInt32 Open(const VideoPopupListDialogParam &param);
	virtual SceInt32 Close();
	virtual void OnOpened();
	virtual void OnClosed(SceInt32 selectedIndex);

private:
	static void CloseCB(SceInt32 selectedIndex, void *userdata);

	VideoPopupListDialogParam m_param;
};

typedef void (*VideoSortChangedCallback)(SceInt32 sortOrder, void *userdata);

struct VideoTitleItem {
	VideoTitleItem()
		: title(),
		  sortMode(0),
		  sortOrder(1),
		  sortCallback(NULL),
		  sortCallbackArg(NULL),
		  templateId(),
		  widget(NULL)
	{
	}

	paf::wstring title;
	SceInt32 sortMode;
	SceInt32 sortOrder;
	VideoSortChangedCallback sortCallback;
	void *sortCallbackArg;
	paf::IDParam templateId;
	paf::ui::Widget *widget;
};

/* Animated sliding title stack bar with sort dropdown (0x8100A358..0x8100B3D7). */
class VideoTitleBar : public EventListener {
public:
	VideoTitleBar();
	virtual ~VideoTitleBar();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);

	void Init(paf::Plugin *plugin, paf::ui::Widget *parent, const paf::IDParam &bgTemplateId);
	void Finalize();
	void Push(const VideoTitleItem &item);
	void Pop();

private:
	paf::ui::Widget *CreateTitleWidget(paf::ui::Widget *parent, VideoTitleItem &item);
	void AnimateShow(VideoTitleItem &item);
	void AnimateHide(VideoTitleItem &item, const paf::math::v4 &targetPos,
			 void (*animCb)(paf::Timer *, paf::ui::AnimListener *, void *, void *, void *));
	void OnSortButtonDecide();
	void OnPopupEvent(int32_t event, const SceInt32 *selectedIndex);

	static void SortButtonDecideCB(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userdata);
	static void DestroyWidgetCB(paf::Timer *timer, paf::ui::AnimListener *listener,
				    void *argA, void *userdata, void *argC);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parent;
	paf::list<VideoTitleItem> m_items;
	VideoPopupListDialog m_popup;
	paf::math::v4 m_popupPos;
};

/* Bottom slide-up multi-select action bar (0x8100B3D8..0x8100B807). */
class VideoSelectBar : public EventDispatcher {
public:
	VideoSelectBar(paf::Plugin *plugin, const paf::IDParam &templateId, const paf::IDParam &barId);
	virtual ~VideoSelectBar();

	virtual void OnButtonDecide(int32_t type, paf::ui::Handler *handler, paf::ui::Event *event);

	SceInt32 Init(paf::ui::Widget *parent);
	void RegisterButton(const paf::IDParam &buttonId);
	void Hide();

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

#endif /* VIDEOIMPORT_VIDEO_TITLE_BAR_H */
