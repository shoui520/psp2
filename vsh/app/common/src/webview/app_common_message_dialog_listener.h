/*
 * Shared paf::ui::MessageDialogListener implementation for VSH WebView
 * applications (JS alert/confirm/prompt, navigation warnings, SSL certificate
 * errors & details, HTTP Basic Auth, geolocation permission, and general
 * dialogs backed by SceCommonGuiDialog).
 */
#ifndef VSH_APP_COMMON_WEBVIEW_APP_COMMON_MESSAGE_DIALOG_LISTENER_H
#define VSH_APP_COMMON_WEBVIEW_APP_COMMON_MESSAGE_DIALOG_LISTENER_H

#include <stdint.h>
#include <std/string>
#include <plugin.h>
#include <widget/wutil.h>

class AppCommonMessageDialogListener : public paf::ui::MessageDialogListener {
public:
	AppCommonMessageDialogListener();
	virtual ~AppCommonMessageDialogListener();

	virtual void PluginOnStart(paf::Plugin *plugin);
	virtual void *Method3();
	virtual void Method4(bool value);
	virtual bool Method5();
	virtual void Method6(const paf::wstring &text);
	virtual const paf::wstring *Method7(int index);
	virtual bool Method8();
	virtual int Method9(paf::ui::MessageDialogParam *param);
	virtual int Method10(paf::ui::MessageDialogParam *param);
	virtual int Method11(paf::ui::MessageDialogParam *param);
	virtual int Method12(paf::ui::MessageDialogParam *param);
	virtual int Method13(paf::ui::MessageDialogParam *param, void *texts, int arg);
	virtual int Method14(paf::ui::MessageDialogParam *param,
			     const paf::ui::MessageDialogTexts &texts);
	virtual int Method15(paf::ui::MessageDialogParam *param,
			     const paf::common::String &origin);
	virtual int Method16(paf::ui::MessageDialogParam *param);
	virtual int Method17(paf::ui::MessageDialogParam *param);

private:
	static void OnDialogButton(SceInt32 dialogId, SceInt32 result, void *userData);
	static void OnTextBoxEvent(int32_t type, paf::ui::Handler *self,
				   paf::ui::Event *event, void *userData);
	static void OnTextBoxInput0(int32_t type, paf::ui::Handler *self,
				    paf::ui::Event *event, void *userData);
	static void OnTextBoxInput1(int32_t type, paf::ui::Handler *self,
				    paf::ui::Event *event, void *userData);

protected:
	paf::Plugin *m_plugin;

private:
	void *m_owner;
	bool m_dontShowAgain;
	paf::wstring m_inputs[2];
	int32_t m_dialogKind;
	int32_t m_activeInputIndex;
	bool m_isOpen;
	int32_t m_dialogId;
};

#endif
