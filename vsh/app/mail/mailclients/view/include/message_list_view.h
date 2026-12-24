/*
 * MessageListView: a group's messages, with the panel the next one is written on
 * (view 7, 0x8100ACA4..0x8101A4B0).
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGE_LIST_VIEW_H
#define VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGE_LIST_VIEW_H

#include <std/memory>
#include <std/string>
#include <std/vector>
#include <math/using_vectormath/v4.h>
#include <versatileparam/idparam.h>
#include <widget/w_button_base.h>
#include <widget/w_list_view.h>
#include "controller/include/task_mgr.h"
#include "data/include/message_info.h"
#include "manager/include/mailto_parser.h"
#include "manager/include/network_mgr.h"
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

namespace mail {

class MessageListView : public MailView, public PopupMenuListener {
public:
	enum {
		VIEW_ID = 7
	};

	enum Mode {
		MODE_NORMAL = 0,
		MODE_SELECT = 1		/* the messages are checked to be deleted */
	};

	typedef ValueBox<MailtoParser> LaunchParam;

	MessageListView();
	virtual ~MessageListView();

	virtual uint32_t GetViewId() const { return VIEW_ID; }
	virtual int32_t OnEvent(paf::intrusive_ptr<MailEvent> event);
	virtual paf::ui::Widget *GetHeaderWidget() { return m_header; }
	virtual int32_t Do(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev);
	virtual int32_t OnOpen(uint32_t prevViewId, int64_t param,
			       paf::intrusive_ptr<paf::common::RefObj> data);
	virtual void OnOpenDone();
	virtual int32_t OnClose(uint32_t nextViewId);
	virtual void OnCloseDone();
	virtual paf::intrusive_ptr<ViewTransition> CreateTransition(uint32_t fromId,
								    uint32_t toId);

	virtual void OnMenuItemBind(paf::ui::Widget *anchor, paf::ui::Widget *item, int32_t index,
				    const PopupListItemData *data);
	virtual void OnMenuItemSelect(paf::ui::Widget *anchor, int32_t index,
				      const PopupListItemData *data);
	virtual void OnMenuClose(paf::ui::Widget *anchor, int32_t index, int32_t value);

	void KeepList(bool keep);
	paf::string GetAttachmentPath() const { return m_attachmentPath; }

private:
	/* an item of the list and whether it is checked */
	struct Item {
		enum {
			FLAG_CHECKED = 1
		};

		Item() : message() {}

		void SetChecked(bool checked)
		{
			if (checked)
				flags |= FLAG_CHECKED;
			else
				flags &= ~FLAG_CHECKED;
		}

		paf::intrusive_ptr<MessageInfo> message;
		uint32_t flags;
	};

	class ItemFactory : public paf::ui::listview::ItemFactory {
	public:
		explicit ItemFactory(MessageListView *view) : m_view(view), m_self() {}
		virtual ~ItemFactory() {}
		virtual paf::ui::ListItem *Create(CreateParam &param);
		virtual void Start(StartParam &) {}
		virtual void Stop(StopParam &) {}
		virtual void Dispose(DisposeParam &param)
		{
			paf::ui::listview::ItemFactory::Dispose(param);
		}

		MessageListView *m_view;
		paf::intrusive_ptr<Address> m_self;
	};
	friend class ItemFactory;

	bool CanWrite()
	{
		return GetCurrentGroup()->IsNormalOrGroup() && !GetCurrentGroup()->IsSelfOnlyGroup();
	}
	bool IsOwnMessage(paf::intrusive_ptr<MessageInfo> msg);
	int32_t FindItem(paf::intrusive_ptr<MessageInfo> msg);

	/* the text box's frame and guide, which blink while there is nothing on the page */
	static void ShowTextBoxFrame(paf::ui::Widget *textBox);
	static void BlinkTextBoxFrame(paf::ui::Widget *textBox);
	static void HideTextBoxGuide(paf::ui::Widget *textBox);
	static void BlinkTextBoxGuide(paf::ui::Widget *textBox);
	static void UpdateTextBoxGuide(paf::ui::Widget *root, const paf::IDParam &id, bool isEmpty);
	static void UpdateTextBoxFrame(paf::ui::Widget *root, const paf::IDParam &id, bool isEmpty);
	static void UpdateClipIcon(paf::intrusive_ptr<MessageInfo> msg, paf::ui::Widget *item);

	void UpdateMessageItem(paf::ui::Widget *item, paf::intrusive_ptr<MessageInfo> msg);
	void UpdateMessageList();
	void UpdateButtons();
	void SetItemsCheckable(bool checkable);
	void SetMode(int32_t mode);
	void ScrollToNewMessage();
	void LinkItemFocus(paf::intrusive_ptr<MessageInfo> msg, paf::ui::Widget *item,
			   uint32_t buttonId);
	void LayoutThumbnail(paf::ui::Widget *item, paf::intrusive_ptr<MessageInfo> msg);
	void UpdateThumbnail(paf::intrusive_ptr<MessageInfo> msg);
	void UpdateMessageAvatar(paf::intrusive_ptr<MessageInfo> msg);
	void LinkMessageFocus(paf::intrusive_ptr<MessageInfo> msg, paf::ui::Widget *item,
			      bool isSenderSelectable);
	void UpdateMember(paf::intrusive_ptr<Address> member);
	int32_t DeleteCheckedMessages();
	void ShowSendingBalloon();
	void StartSendingEffect();
	void OpenAttachedImage();
	void MarkMessagesSeen();
	void SetBalloonPressed(paf::ui::ListItem *item, bool isPressed);
	void EndWriting();
	void BeginWriting();
	void ToggleItem(paf::ui::ListItem *item);
	void OnAvatarDecide(paf::ui::ListItem *item);
	void LayoutClip(paf::ui::Widget *item, paf::intrusive_ptr<MessageInfo> msg);
	void ShowSendingItem(paf::ui::Widget *item);
	void SetButtonsFocusDirectionOff(bool off);
	void RestoreFocus();
	void FinishSending();
	void EndSendingEffect();
	bool MoveSendingBalloon(paf::ui::ListItem *item);
	void UpdateSendingEffect();
	void UpdateAttachment(paf::intrusive_ptr<MessageInfo> msg, paf::ui::Widget *item);

	static void OnSendProgressTimer(int32_t type, paf::ui::Handler *handler, paf::ui::Event *ev,
					void *data);
	static void OnSendingEffectDone(paf::Timer *timer, paf::ui::AnimListener *anim,
					void *widget, void *, void *);
	static void OnFrameBlinkDone(paf::Timer *timer, paf::ui::AnimListener *anim, void *widget,
				     void *, void *);
	static void OnGuideBlinkDone(paf::Timer *timer, paf::ui::AnimListener *anim, void *widget,
				     void *, void *);
	static void OnSendingBalloonTimer(int32_t type, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *data);

	paf::ui::Widget *m_header;				/* +0x20 */
	paf::ui::Widget *m_selectHeader;			/* +0x24 */
	paf::ui::ListView *m_list;				/* +0x28 */
	paf::ui::Widget *m_footer;				/* +0x2C */
	paf::ui::Widget *m_writePanel;				/* +0x30 */
	/* the balloon going up to the list: how long it has, and where it began */
	float m_sendingTime;					/* +0x34 */
	paf::math::v4 m_sendingPos;				/* +0x38 */
	paf::math::v4 m_sendingSize;				/* +0x48 */
	int32_t m_mode;						/* +0x58 */
	/* the page and the writing panel as they were opened */
	WidgetLayoutMap m_layouts;				/* +0x5C */
	int32_t m_scrollIndex;					/* +0x68 */
	/* the list with a writing panel, or the one without */
	uint32_t m_listId;					/* +0x6C */
	uint32_t m_nextViewId;					/* +0x70 */
	paf::vector<Item> m_items;				/* +0x74 */
	paf::IDParam m_progressDialogId;			/* +0x84 */
	paf::ui::ButtonBase *m_deleteMenuItem;			/* +0x94 */
	paf::ui::ButtonBase *m_addMemberMenuItem;		/* +0x98 */
	paf::ui::ButtonBase *m_changeTitleMenuItem;		/* +0x9C */
	paf::string m_attachmentPath;				/* +0xA0 */
	/* what the application was launched to send */
	paf::intrusive_ptr<LaunchParam> m_launchParam;		/* +0xAC */
	/* the message whose picture is being got to be shown */
	paf::intrusive_ptr<MessageInfo> m_viewedMessage;	/* +0xB0 */
	paf::intrusive_ptr<MessageInfo> m_sendingMessage;	/* +0xB4 */
	/* the message opened in the message view, which the focus goes back to */
	paf::intrusive_ptr<MessageInfo> m_openedMessage;	/* +0xB8 */
	bool m_isWritingStarted;				/* +0xBC */
	bool m_isListKept;					/* +0xBD */
	uint32_t m_prevViewId;					/* +0xC0 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_VIEW_MESSAGE_LIST_VIEW_H */
