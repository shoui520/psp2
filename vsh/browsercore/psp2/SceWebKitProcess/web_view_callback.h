/*
 * The pages and the channel to the web UI process that made them. BG::WebViewCallback is Sony's
 * name, from its log; SendMessage is too. The other names are ours.
 */
#ifndef SCEWEBKITPROCESS_WEB_VIEW_CALLBACK_H
#define SCEWEBKITPROCESS_WEB_VIEW_CALLBACK_H

#include <string>
#include <vector>
#include <kernel.h>
#include "web_ipc.h"
#include "web_page.h"

namespace BG {

/* the pages' mutex, made and deleted with its owner */
class WebPageListMutex {
public:
	WebPageListMutex()
	{
		sceKernelCreateLwMutex(&m_work, "SceWebCoreBg",
			SCE_KERNEL_LW_MUTEX_ATTR_TH_PRIO | SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);
	}

	~WebPageListMutex()
	{
		sceKernelDeleteLwMutex(&m_work);
	}

	SceKernelLwMutexWork m_work;
};

class WebViewCallback : public WebIpcListener {
public:
	/* the processes' channels are both named with the postfix */
	WebViewCallback(const char *postfix);
	virtual ~WebViewCallback();

	virtual void OnConnect();
	virtual void OnDisconnect();
	virtual void OnPacket(WebIpcPacket *packet);
	virtual void OnRequest(WebIpcPacket *packet);

	static WebViewCallback *GetInstance();
	static void Destroy();

	WebPage *FindPageByWebView(WebView *webView);
	bool HasPage(WebPage *page);
	WebPage *CreatePage(int id);
	void RemovePage(WebPage *page);
	void ClearPages();
	WebPage *FindPageById(int id);

	/* the message sent to the view; sent and answered; an answer */
	int SendMessage(WebIpcMessage *message, int viewId);
	int RequestMessage(WebIpcMessage *message, int viewId);
	int PostMessage(WebIpcMessage *message, int viewId);
	/* every view told that no memory is left */
	void SendProcessExit();

	/* what WebKit calls back, for the page of its view */
	static bool OnWebKitCallback(WebView *webView, void *userData, CallbackType type,
		const CallbackData *in, CallbackData *out);

	std::vector<WebPage *> m_pages;
	WebIpcChannel *m_channel;
	WebPageListMutex m_mutex;	/* m_pages' */
	std::string m_postfix;
};

}

#endif
