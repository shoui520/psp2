/*
 * A page: one WebKit view, made for a view of the web UI process and known to both by its ID. It
 * carries out the view's messages and tells it what WebKit's callbacks report. The names are
 * ours.
 */
#ifndef SCEWEBKITPROCESS_WEB_PAGE_H
#define SCEWEBKITPROCESS_WEB_PAGE_H

#include <string>
#include <vector>
#include <kernel.h>
#include "web_ipc_message.h"

namespace BG {

/* a touch message's action */
enum {
	WEB_TOUCH_PRESS = 0x41,
	WEB_TOUCH_RELEASE = 0x42,
	WEB_TOUCH_MOVE = 0x43,
	WEB_TOUCH_STAY = 0x44
};

/* a finger on the page */
struct WebTouch {
	int m_action;		/* WEB_TOUCH_* */
	int m_x;
	int m_y;
	int m_port;
};

class WebPage {
public:
	WebPage(int id);
	~WebPage();

	bool HasWebView(WebView *webView);
	bool HasId(int id);

	/* the message sent to the view, as a WEB_IPC_KIND_* */
	int SendMessage(WebIpcMessage *message, int kind);

	/* WebKit's callbacks */
	void OnSetTexture(void *texture, int size);
	void OnUpdateDrawing();
	void OnTitle(const std::string &title);
	void OnUrl(const std::string &url);
	void OnShowPopupMenu(int itemCount, int selectedItem, bool multiple);
	void OnShowPopupMenuItem(const std::string &text, bool selected, bool enabled);
	void OnLoadStarted();
	void OnLoadFinished();
	void OnLoadSecure(int status);
	void OnLoadProgress(float progress);
	void OnLoadFailed(int error, const std::string &domain, const std::string &url,
		const std::string &description);
	void OnAlert(const std::string &text);
	bool OnConfirm(const std::string &text);
	bool OnPrompt(const std::string &text, std::string &result);
	void OnFocusText(const std::string &name, const std::string &title,
		const std::string &text, int x, int y, int width, int height, bool multiple);
	void OnBlurText();
	void OnContentsSize(int width, int height);
	void OnViewport(float initialScale, float maximumScale, float minimumScale,
		bool userScalable);
	void OnHistory(bool canGoBack, bool canGoForward);
	void OnEndComposition();
	void OnCompositionSelection(int start, int end);
	void OnDownloadStart(const std::string &url, const std::string &mimeType);
	void OnUploadRequest();
	void OnHitTestResult(const WebViewHitTestResult &hit, int type, bool show);
	void OnDefaultPrevented(bool prevented);
	void OnScrollRequested(int x, int y);
	void OnCloseWindow();
	bool OnNavigationConfirm(const std::string &url, int navigationType);
	void OnUnsupportedScheme(const std::string &url);
	bool OnHttpAuth(const std::string &siteUrl, const std::string &message, std::string &user,
		std::string &password);
	bool OnNavigationWarning(int warningType);
	bool OnCertificateVerify(int error, const std::string &subject, const std::string &issuer,
		float notBefore, float notAfter, const std::string &url);
	void OnJavaScriptCall(WebViewJavaScriptObjectDelegate *delegate, JavaScriptArg *result);
	WebView *OnCreateWindow(const std::string &url, int width, int height, bool script);
	void OnWebViewCreated(WebView *webView);
	void OnCursorPosition(int x, int y);
	void OnCursorType(int type);
	void OnImageStart(const char *url, int size);
	void OnImageData(const char *data, int size);
	void OnImageEnd(bool finished);
	void OnKeyEvent(bool handled, int eventType, int keyType);
	void OnGeolocationRequest(const std::string &origin);
	void OnGeolocationCancel(const std::string &origin);
	void OnGeolocationStart();
	void OnGeolocationStop();

	/* WebKit's view made, at once or by its thread (OnWebViewCreated then), and destroyed */
	void CreateWebView(int width, int height, void *param, bool secure, bool async);
	void DestroyWebView();

	/* the view's messages: the page's packet carried out, and the longer ones */
	void OnPacket(const WebIpcPacket *packet);
	void OnLoadData(const WebIpcLoadData &message);
	void OnSetUserAgent(const WebIpcSetUserAgent &message);
	void OnTouch(const WebIpcTouch &message);
	void OnHitTest(int x, int y, int type);

	std::string GetSystemVersion();
	/* WebKit's own user agent with the console's name in place of "Manx", and the text added
	   to it or used instead */
	std::string GetUserAgent(const std::string &text, bool append);
	/* with "Silk/3.2" added, and with "VTE/" and the system version too */
	std::string GetSilkUserAgent();
	/* inline in Sony's build */
	inline std::string GetVteVersion();
	std::string GetVteUserAgent();

	WebView *GetWebView()
	{
		sceKernelLockLwMutex(&m_mutex, 1, NULL);

		WebView *webView = m_webView;

		sceKernelUnlockLwMutex(&m_mutex, 1);
		return webView;
	}

	void SetWebView(WebView *webView)
	{
		sceKernelLockLwMutex(&m_mutex, 1, NULL);
		m_webView = webView;
		sceKernelUnlockLwMutex(&m_mutex, 1);
	}

	WebView *m_webView;
	int m_reserved;			/* only cleared, as is m_unused */
	char *m_workDir;		/* never written; sent with WEB_IPC_PAGE_CREATED */
	int m_unused;
	std::string m_userAgent;	/* WebKit's */
	std::vector<WebTouch> m_touches;
	int m_id;
	SceKernelLwMutexWork m_mutex;	/* m_webView's */
};

}

#endif
