/*
 * SceNpSnsFacebookDialogPlugin: declarations for all 13 FbViewBase subclasses.
 */
#ifndef NP_SNS_FB_DIALOG_VIEWS_H
#define NP_SNS_FB_DIALOG_VIEWS_H

#include <stdint.h>
#include <scetypes.h>
#include <std/vector>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "fb_dialog_view_mgr.h"
#include "fb_dialog_input_base.h"

class FbBgView : public FbViewBase {
public:
	FbBgView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbBgView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int SetBgColor(const paf::math::v4 &color);
	virtual int OnBgAction();

	bool m_hasColor;
	paf::math::v4 m_color;
};

class FbLoginView : public FbInputBaseView {
public:
	FbLoginView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbLoginView();
	virtual int Open();
	virtual int Resume();
	virtual void SetTitleName(const void *ptr);
	virtual void OnCancelButton();
	virtual void OnOkButton();

	char m_titleName[128];
};

class FbInputShortView : public FbInputBaseView {
public:
	FbInputShortView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbInputShortView();
	virtual void OnCancelButton();
	virtual void OnOkButton();
};

class FbInputLongView : public FbInputBaseView {
public:
	FbInputLongView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbInputLongView();
	virtual void OnCancelButton();
	virtual void OnOkButton();
};

class FbPermissionView : public FbViewBase {
public:
	FbPermissionView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbPermissionView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual void SetPermissionList(const void *ptr);
	virtual void SetTitleName(const void *ptr);

	static void CancelCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);
	static void AcceptCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);

	const paf::vector<FbPermissionDesc> *m_permList;
	char m_titleName[128];
};

class FbConfirmBindView : public FbViewBase {
public:
	FbConfirmBindView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbConfirmBindView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual void SetTitleName(const void *ptr);

	static void CancelCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);
	static void AcceptCb(int32_t ev, paf::ui::Handler *self, paf::ui::Event *e, void *ud);

	char m_titleName[128];
};

class FbWaitView : public FbViewBase {
public:
	class Handler : public CommonGuiDialogHandler {
	public:
		Handler(FbWaitView *view);
		virtual ~Handler();
		virtual void operator()(SceInt32 value, SceInt32 button);

		FbWaitView *m_view;
	};

	FbWaitView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbWaitView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int IsOverlay() const;

	int m_dialogId;
	int m_canceled;
	int m_closing;
};

class FbErrorView : public FbViewBase {
public:
	class Handler : public CommonGuiDialogHandler {
	public:
		Handler(FbErrorView *view);
		virtual ~Handler();
		virtual void operator()(SceInt32 value, SceInt32 button);

		FbErrorView *m_view;
	};

	FbErrorView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbErrorView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int IsDismissed() const;
	virtual int IsOverlay() const;
	virtual void SetDialogCode(int value);

	int m_dialogId;
	int m_error;
};

class FbRetryServerView : public FbViewBase {
public:
	class Handler : public CommonGuiDialogHandler {
	public:
		Handler(FbRetryServerView *view);
		virtual ~Handler();
		virtual void operator()(SceInt32 value, SceInt32 button);

		FbRetryServerView *m_view;
	};

	FbRetryServerView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbRetryServerView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int IsDismissed() const;
	virtual int IsOverlay() const;
	virtual void SetDialogCode(int value);
	virtual void SetSubCode(int value);

	int m_dialogId;
	int m_error;
	int m_subCode;
};

class FbFeedConfirmView : public FbViewBase {
public:
	class Handler : public CommonGuiDialogHandler {
	public:
		Handler(FbFeedConfirmView *view);
		virtual ~Handler();
		virtual void operator()(SceInt32 value, SceInt32 button);

		FbFeedConfirmView *m_view;
	};

	FbFeedConfirmView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbFeedConfirmView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int IsDismissed() const;
	virtual int IsOverlay() const;
	virtual void SetDialogCode(int value);
	virtual void SetSubCode(int value);

	int m_dialogId;
	int m_error;
	int m_step;
};

class FbRetryAuthView : public FbViewBase {
public:
	class Handler : public CommonGuiDialogHandler {
	public:
		Handler(FbRetryAuthView *view);
		virtual ~Handler();
		virtual void operator()(SceInt32 value, SceInt32 button);

		FbRetryAuthView *m_view;
	};

	FbRetryAuthView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbRetryAuthView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int IsDismissed() const;
	virtual int IsOverlay() const;
	virtual void SetDialogCode(int value);
	virtual void SetSubCode(int value);

	int m_dialogId;
	int m_error;
	int m_subCode;
};

class FbChatRestrictView : public FbViewBase {
public:
	class Handler : public CommonGuiDialogHandler {
	public:
		Handler(FbChatRestrictView *view);
		virtual ~Handler();
		virtual void operator()(SceInt32 value, SceInt32 button);

		FbChatRestrictView *m_view;
	};

	FbChatRestrictView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbChatRestrictView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int IsDismissed() const;
	virtual int IsOverlay() const;
	virtual void SetDialogCode(int value);

	int m_dialogId;
	int m_error;
};

class FbNoticeView : public FbViewBase {
public:
	class Handler : public CommonGuiDialogHandler {
	public:
		Handler(FbNoticeView *view);
		virtual ~Handler();
		virtual void operator()(SceInt32 value, SceInt32 button);

		FbNoticeView *m_view;
	};

	FbNoticeView(FbEventBus *bus, paf::Plugin *plugin);
	virtual ~FbNoticeView();
	virtual int Open();
	virtual int Resume();
	virtual int Close();
	virtual int IsDismissed() const;
	virtual int IsOverlay() const;
	virtual void SetDialogCode(int value);
	virtual void SetSubCode(int value);

	int m_dialogId;
	int m_error;
	int m_subCode;
};

#endif /* NP_SNS_FB_DIALOG_VIEWS_H */
