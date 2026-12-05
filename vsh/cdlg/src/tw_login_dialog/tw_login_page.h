/*
 * SceTwLoginDialogPlugin: TwDialogInterface and TwLoginPage declarations.
 */
#ifndef TW_LOGIN_PAGE_H
#define TW_LOGIN_PAGE_H

#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <std/string>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/core/event.h>
#include "tw_dialog_common.h"

/* Page and widget IDParam hashes */
#define TW_PAGE_LOGIN_ID		0x92E70FC2U
#define TW_WIDGET_USERNAME_BOX_ID	0x8D70E8EBU
#define TW_WIDGET_PASSWORD_BOX_ID	0x1B200227U
#define TW_WIDGET_CANCEL_BTN_ID		0x32677CFBU
#define TW_WIDGET_LOGIN_BTN_ID		0xDB8B2F06U
#define TW_WIDGET_LABEL_TITLE_ID	0xD9D61E4EU
#define TW_WIDGET_LABEL_USER_ID		0xFE740444U
#define TW_WIDGET_LABEL_PASS_ID		0xABDF9993U
#define TW_WIDGET_LABEL_DESC_ID		0xA0B92597U
#define TW_WIDGET_BG_PLANE_ID		0x95FE8E53U
#define TW_WIDGET_HEADER_PLANE_ID	0xE2A94158U
#define TW_TEX_BG_ID			0x3167BD32U
#define TW_STR_WAIT_LOGIN_ID		0x632B9313U

#define TW_EV_BUTTON_DECIDE		0x10000008
#define TW_EV_TEXTBOX_CHANGE		0x1000000B

/* Base interface for dialog app (vtable 0x8101145C) */
class TwDialogInterface {
public:
	virtual void FinishDialog(SceInt32 resultCode) = 0;
	virtual void OpenPage(uint32_t pageIdHash) = 0;
	virtual void ClosePage(uint32_t pageIdHash) = 0;
	virtual void OpenPageWithEffect(uint32_t pageIdHash, float dur, int type) = 0;
	virtual void ClosePageWithEffect(uint32_t pageIdHash, float dur, int type) = 0;
	virtual void OpenPageWithAnim(uint32_t pageIdHash, int type) = 0;
	virtual void ClosePageWithAnim(uint32_t pageIdHash, int type) = 0;
	virtual paf::intrusive_ptr<paf::graph::Surface> GetTexture(uint32_t texIdHash) = 0;
	virtual const wchar_t *GetString(const paf::IDParam &id) = 0;
	virtual void OnDialogHook0() = 0;
	virtual void OnDialogHook1() = 0;
	virtual void OnDialogHook2() = 0;
	virtual int OnDialogHook3() = 0;
	virtual ~TwDialogInterface() {}
};

class TwLoginDialogApp;

/* Login page controller */
class TwLoginPage : public TwJobController {
public:
	TwLoginPage();
	virtual ~TwLoginPage();

	void OnPageInit(paf::ui::Widget *pageWidget);
	void OnUsernameChanged();
	void OnPasswordChanged();
	void ResetPassword();

	static void OnCancelClick(int event, paf::ui::Handler *handler, paf::ui::Event *ev,
				  void *userData);
	static void OnLoginClick(int event, paf::ui::Handler *handler, paf::ui::Event *ev,
				 void *userData);

	TwDialogInterface *m_app;
	paf::ui::Widget *m_pageWidget;
	paf::string m_username;
	paf::string m_password;
	TwLoginDialogApp *m_appBackRef;
	SceInt32 m_mode;
	SceCommonDialogColor m_bgColor;
	SceCommonDialogColor m_textColor;
	uint32_t m_bgTextureId;
	SceInt32 m_dimHeader;
	SceInt32 m_colorFlag;
};

/* Login page init handler (vtable 0x810115F4) */
class TwLoginPageHandler : public TwPageHandlerBase {
public:
	__attribute__((noinline)) TwLoginPageHandler() : m_pageWidget(NULL), m_loginPage(NULL) {}
	virtual void OnPageInit(paf::ui::Widget *pageWidget)
	{
		m_pageWidget = pageWidget;
		if (pageWidget != NULL && pageWidget->m_name.GetIDHash() == TW_PAGE_LOGIN_ID &&
		    m_loginPage != NULL)
			m_loginPage->OnPageInit(pageWidget);
	}
	virtual ~TwLoginPageHandler() {}

	paf::ui::Widget *m_pageWidget;
	TwLoginPage *m_loginPage;
};

/* Base dialog application (vtable 0x810114A0) */
class TwLoginDialogBase : public TwDialogInterface {
public:
	TwLoginDialogBase();
	virtual void FinishDialog(SceInt32 resultCode);
	virtual void OpenPage(uint32_t pageIdHash) { m_pageMgr.OpenPage(pageIdHash); }
	virtual void ClosePage(uint32_t pageIdHash) { m_pageMgr.ClosePage(pageIdHash); }
	virtual void OpenPageWithEffect(uint32_t pageIdHash, float dur, int type)
	{
		m_pageMgr.OpenPageWithEffect(pageIdHash, dur, type);
	}
	virtual void ClosePageWithEffect(uint32_t pageIdHash, float dur, int type)
	{
		m_pageMgr.ClosePageWithEffect(pageIdHash, dur, type);
	}
	virtual void OpenPageWithAnim(uint32_t pageIdHash, int type)
	{
		m_pageMgr.OpenPageWithAnim(pageIdHash, type);
	}
	virtual void ClosePageWithAnim(uint32_t pageIdHash, int type)
	{
		m_pageMgr.ClosePageWithAnim(pageIdHash, type);
	}
	virtual paf::intrusive_ptr<paf::graph::Surface> GetTexture(uint32_t texIdHash);
	virtual const wchar_t *GetString(const paf::IDParam &id);
	virtual void OnDialogHook0() {}
	virtual void OnDialogHook1() {}
	virtual void OnDialogHook2() {}
	virtual int OnDialogHook3() { return 0; }
	virtual ~TwLoginDialogBase();

	void OnLoad(paf::Plugin *plugin);
	void OnStart();
	void OnStop();
	void OnUnload();

	static void OnUpdate(void *arg);
	static void OnCancelJobsDone(void *arg);

	TwPageManager m_pageMgr;
	SceInt32 m_dialogMode;
	TwLoginPageHandler m_pageHandler;
	TwLoginPage m_loginPage;
	TwWaitDialog m_waitDialog;
	TwErrorDialog m_errorDialog;
};

/* Concrete Twitter login dialog application */
class TwLoginDialogApp : public TwLoginDialogBase {
public:
	TwLoginDialogApp();
	virtual ~TwLoginDialogApp();

	void ShowWaitDialog();

	static void OnJobStart(void *userData, void *ctx);
	static int OnJobRun(void *userData, TwJobItem *job, void *ctx);
	static void OnJobComplete(int result, void *userData, void *ctx);
	static void OnErrorDialogClosed(int buttonId, void *userData);
};

#endif /* TW_LOGIN_PAGE_H */
