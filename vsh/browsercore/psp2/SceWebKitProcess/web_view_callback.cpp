#include <stdio.h>
#include <string.h>
#include <kernel.h>
#include "web_view_callback.h"

/* the channels: ours, and the one of the process we work for */
#define WEBKIT_PROCESS_NAME	"SceWebKitProcess"
#define WEBUI_PROCESS_NAME	"SceWebUIProcess"

namespace BG {

static WebViewCallback *s_instance = NULL;

WebPage *WebViewCallback::FindPageByWebView(WebView *webView)
{
	sceKernelLockLwMutex(&m_mutex.m_work, 1, NULL);
	for (std::vector<WebPage *>::iterator it = m_pages.begin(); it != m_pages.end(); ++it) {
		if ((*it)->HasWebView(webView)) {
			WebPage *page = *it;

			sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
			return page;
		}
	}
	sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
	return NULL;
}

bool WebViewCallback::HasPage(WebPage *page)
{
	bool found = false;

	sceKernelLockLwMutex(&m_mutex.m_work, 1, NULL);
	for (std::vector<WebPage *>::iterator it = m_pages.begin(); it != m_pages.end(); ++it) {
		if (*it == page) {
			found = true;
			break;
		}
	}
	sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
	return found;
}

WebViewCallback *WebViewCallback::GetInstance()
{
	return s_instance;
}

WebViewCallback::WebViewCallback(const char *postfix) : m_channel(NULL)
{
	s_instance = this;
	WebViewManager::init(true, OnWebKitCallback, NULL);
	m_postfix = postfix;

	std::string name(WEBKIT_PROCESS_NAME);

	name += postfix;

	std::string peer(WEBUI_PROCESS_NAME);

	peer += postfix;

	const char *channelName = name.c_str();

	m_channel = channelName != NULL ? new WebIpcChannel(channelName, false, this) : NULL;
	if (m_channel != NULL)
		m_channel->Connect(peer.c_str());
}

WebViewCallback::~WebViewCallback()
{
	if (m_channel != NULL) {
		delete m_channel;
		m_channel = NULL;
	}
}

void WebViewCallback::Destroy()
{
	delete s_instance;
	s_instance = NULL;
}

WebPage *WebViewCallback::CreatePage(int id)
{
	sceKernelLockLwMutex(&m_mutex.m_work, 1, NULL);

	WebPage *page = new WebPage(id);

	m_pages.push_back(page);
	sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
	return page;
}

void WebViewCallback::RemovePage(WebPage *page)
{
	sceKernelLockLwMutex(&m_mutex.m_work, 1, NULL);
	for (std::vector<WebPage *>::iterator it = m_pages.begin(); it != m_pages.end(); ++it) {
		if (*it == page) {
			delete *it;
			m_pages.erase(it);
			break;
		}
	}
	sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
}

void WebViewCallback::ClearPages()
{
	sceKernelLockLwMutex(&m_mutex.m_work, 1, NULL);
	for (std::vector<WebPage *>::iterator it = m_pages.begin(); it != m_pages.end(); ++it)
		delete *it;
	m_pages.clear();
	sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
}

WebPage *WebViewCallback::FindPageById(int id)
{
	sceKernelLockLwMutex(&m_mutex.m_work, 1, NULL);
	for (std::vector<WebPage *>::iterator it = m_pages.begin(); it != m_pages.end(); ++it) {
		if ((*it)->HasId(id)) {
			WebPage *page = *it;

			sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
			return page;
		}
	}
	sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
	return NULL;
}

int WebViewCallback::SendMessage(WebIpcMessage *message, int viewId)
{
	int error = WEB_IPC_ERROR_INVALID;

	if (m_channel != NULL) {
		WebIpcPacket packet;

		message->Write(&packet);
		packet.m_viewId = viewId;
		error = m_channel->Send(&packet);
		if (error != 0) {
			printf("[BG::WebViewCallback] [%s] ec=%08x id=%x\n", __FUNCTION__, error,
				message->m_type);
		}
	}
	return error;
}

void WebViewCallback::SendProcessExit()
{
	WebIpcMessage message(WEB_IPC_PROCESS_EXIT);

	SendMessage(&message, -1);
}

int WebViewCallback::RequestMessage(WebIpcMessage *message, int viewId)
{
	int error = WEB_IPC_ERROR_INVALID;

	if (m_channel != NULL) {
		WebIpcPacket packet;

		message->Write(&packet);
		packet.m_viewId = viewId;
		error = m_channel->Request(&packet);
		message->Read(&packet);
	}
	return error;
}

int WebViewCallback::PostMessage(WebIpcMessage *message, int viewId)
{
	if (m_channel == NULL)
		return WEB_IPC_ERROR_INVALID;

	WebIpcPacket packet;

	message->Write(&packet);
	packet.m_viewId = viewId;
	return m_channel->Post(&packet);
}

void WebViewCallback::OnConnect()
{
}

/* the process opened again; when it is gone, so are its pages */
void WebViewCallback::OnDisconnect()
{
	if (m_channel == NULL)
		return;
	m_channel->Close();
	if (m_channel->Connect((WEBUI_PROCESS_NAME + m_postfix).c_str()) != 0) {
		sceKernelLockLwMutex(&m_mutex.m_work, 1, NULL);
		for (std::vector<WebPage *>::iterator it = m_pages.begin(); it != m_pages.end(); ++it) {
			WebPage *page = *it;

			page->DestroyWebView();
		}
		ClearPages();
		sceKernelUnlockLwMutex(&m_mutex.m_work, 1);
	}
}

void WebViewCallback::OnPacket(WebIpcPacket *packet)
{
	int viewId = packet->m_viewId;
	WebPage *page;

	if (packet->m_type == WEB_IPC_CREATE_PAGE)
		page = CreatePage(viewId);
	else
		page = FindPageById(viewId);
	if (page != NULL)
		page->OnPacket(packet);
	if (packet->m_type == WEB_IPC_CLOSE_PAGE)
		RemovePage(page);
}

void WebViewCallback::OnRequest(WebIpcPacket *packet)
{
}

/* the size of a text copied out, with its end, no more than WebKit has room for */
static inline int GetOutSize(int length)
{
	int size = length + 1;

	if (size > VARDATA_CHAR_OUT_SIZE)
		size = VARDATA_CHAR_OUT_SIZE;
	return size;
}

bool WebViewCallback::OnWebKitCallback(WebView *webView, void *userData, CallbackType type,
	const CallbackData *in, CallbackData *out)
{
	WebPage *page = NULL;
	bool accepted;

	if (type == CALLBACK_WINDOW_CREATED) {
		/* no page has the view yet: it comes with the one that asked for it */
		if (s_instance->HasPage((WebPage *)in[0].type_void_ptr))
			page = (WebPage *)in[0].type_void_ptr;
	} else {
		page = s_instance->FindPageByWebView(webView);
	}
	if (page != NULL) {
		switch (type) {
		case CALLBACK_WINDOW_CREATED:
			page->OnWebViewCreated(webView);
			return true;
		case CALLBACK_SET_TEXTURE:
			page->OnSetTexture(in[0].type_void_ptr, in[1].type_int);
			return true;
		case CALLBACK_SET_BACKINGSTORE:
			page->OnUpdateDrawing();
			return true;
		case CALLBACK_SET_TITLE:
			page->OnTitle(in[0].type_const_char_ptr != NULL ? in[0].type_const_char_ptr : "");
			return true;
		case CALLBACK_SET_URL:
			page->OnUrl(in[0].type_const_char_ptr != NULL ? in[0].type_const_char_ptr : "");
			return true;
		case CALLBACK_HOVER_LINK_URL:
			return true;
		case CALLBACK_SHOW_POPUP_MENU:
			page->OnShowPopupMenu(in[0].type_int, in[1].type_int, in[2].type_bool);
			return true;
		case CALLBACK_HIDE_POPUP_MENU:
			return true;
		case CALLBACK_SHOW_POPUP_MENU_ITEM:
			page->OnShowPopupMenuItem(in[0].type_const_char_ptr, in[1].type_bool,
				in[2].type_bool);
			return true;
		case CALLBACK_LOAD_STARTED:
			page->OnLoadStarted();
			return true;
		case CALLBACK_LOAD_FINISHED:
			page->OnLoadFinished();
			return true;
		case CALLBACK_LOAD_SECURE:
			page->OnLoadSecure(in[0].type_int);
			return true;
		case CALLBACK_LOAD_PROGRESS_CHANGED:
			page->OnLoadProgress(in[0].type_float);
			return true;
		case CALLBACK_LOAD_FAILED:
			page->OnLoadFailed(in[0].type_int, in[1].type_const_char_ptr,
				in[2].type_const_char_ptr, in[3].type_const_char_ptr);
			return true;
		case CALLBACK_JAVASCRIPT_ALERT:
			page->OnAlert(in[0].type_const_char_ptr);
			return true;
		case CALLBACK_JAVASCRIPT_CONFIRM:
			out[0].type_bool = page->OnConfirm(in[0].type_const_char_ptr);
			return true;
		case CALLBACK_JAVASCRIPT_PROMPT: {
			std::string result(in[1].type_const_char_ptr);

			accepted = page->OnPrompt(in[0].type_const_char_ptr, result);

			out[0].type_bool = accepted;
			int resultSize = GetOutSize(result.size());

			strncpy(out[1].type_char_ptr, result.c_str(), resultSize);
			return true;
		}
		case CALLBACK_FOCUS_INPUT_TEXT:
			if (in[0].type_bool) {
				page->OnFocusText(in[1].type_const_char_ptr, in[2].type_const_char_ptr,
					in[3].type_const_char_ptr, in[4].type_int, in[5].type_int,
					in[6].type_int, in[7].type_int, in[8].type_bool);
			} else {
				page->OnBlurText();
			}
			return true;
		case CALLBACK_CONTENTS_SIZE_CHANGED:
			page->OnContentsSize(in[0].type_int, in[1].type_int);
			return true;
		case CALLBACK_VIEWPORT_CHANGED:
			page->OnViewport(in[0].type_float, in[1].type_float, in[2].type_float,
				in[3].type_bool);
			return true;
		case CALLBACK_HISTORY_CHANGED:
			page->OnHistory(in[0].type_bool, in[1].type_bool);
			return true;
		case CALLBACK_END_COMPOSITION:
			page->OnEndComposition();
			break;
		case CALLBACK_CHANGE_SELECTION_COMPOSITION:
			page->OnCompositionSelection(in[0].type_int, in[1].type_int);
			return true;
		case CALLBACK_DOWNLOAD_START:
			page->OnDownloadStart(in[0].type_const_char_ptr, in[1].type_const_char_ptr);
			break;
		case CALLBACK_UPLOAD_REQUEST:
			page->OnUploadRequest();
			break;
		case CALLBACK_HITTEST: {
			const WebViewHitTestResult *source =
				(const WebViewHitTestResult *)in[0].type_void_ptr;
			WebViewHitTestResult *hit = new WebViewHitTestResult(source);

			page->OnHitTestResult(*hit, in[1].type_int, in[2].type_bool);
			delete hit;
			return true;
		}
		case CALLBACK_IS_DEFAULT_PREVENTED:
			page->OnDefaultPrevented(in[0].type_bool);
			return true;
		case CALLBACK_CREATE_WINDOW: {
			const char *url = in[0].type_const_char_ptr;

			out[0].type_void_ptr = page->OnCreateWindow(url, in[1].type_int,
				in[2].type_int, in[3].type_bool);
			return true;
		}
		case CALLBACK_CLOSE_WINDOW:
			page->OnCloseWindow();
			return true;
		case CALLBACK_SCROLL_REQUESTED:
			page->OnScrollRequested(in[0].type_int, in[1].type_int);
			return true;
		case CALLBACK_NAVIGATION_CONFIRM:
			out[0].type_bool = page->OnNavigationConfirm(in[0].type_const_char_ptr,
				in[1].type_int);
			return true;
		case CALLBACK_UNSUPPORT_SCHEME:
			page->OnUnsupportedScheme(in[0].type_const_char_ptr);
			return true;
		case CALLBACK_JAVASCRIPT_DELEGATE: {
			WebViewJavaScriptObjectDelegate *delegate = new WebViewJavaScriptObjectDelegate(
				(WebViewJavaScriptObjectDelegate *)in[0].type_void_ptr);
			JavaScriptArg *result = new JavaScriptArg;

			page->OnJavaScriptCall(delegate, result);
			if (result->type == JSTYPE_NUMBER) {
				out[0].type_int = JSTYPE_NUMBER;
				out[1].type_int = (int)result->argDouble;
			} else if (result->type == JSTYPE_STRING) {
				out[0].type_int = JSTYPE_STRING;
				int size = GetOutSize(strlen(result->argString));

				strncpy(out[2].type_char_ptr, result->argString, size);
			}
			delete result;
			delete delegate;
			break;
		}
		case CALLBACK_HTTP_AUTH: {
			std::string user(in[2].type_const_char_ptr);
			std::string password(in[3].type_const_char_ptr);

			accepted = page->OnHttpAuth(in[0].type_const_char_ptr,
				in[1].type_const_char_ptr, user, password);
			out[0].type_bool = accepted;
			int userSize = GetOutSize(user.size());

			strncpy(out[1].type_char_ptr, user.c_str(), userSize);
			int passwordSize = GetOutSize(password.size());

			strncpy(out[2].type_char_ptr, password.c_str(), passwordSize);
			return true;
		}
		case CALLBACK_CERTIFICATE_VERIFY: {
			bool accepted = page->OnCertificateVerify(in[0].type_int,
				in[1].type_const_char_ptr, in[2].type_const_char_ptr, in[3].type_float,
				in[4].type_float, in[5].type_const_char_ptr);

			out[0].type_bool = accepted;
			return true;
		}
		case CALLBACK_NAVIGATION_WARNING:
			out[0].type_bool = page->OnNavigationWarning(in[0].type_int);
			return true;
		case CALLBACK_SET_CURSOR_POSITION:
			page->OnCursorPosition(in[0].type_int, in[1].type_int);
			return true;
		case CALLBACK_SET_CURSOR_TYPE:
			page->OnCursorType(in[0].type_int);
			return true;
		case CALLBACK_DL_IMAGE_START:
			page->OnImageStart(in[0].type_const_char_ptr, in[1].type_int);
			break;
		case CALLBACK_DL_IMAGE_PROGRESS:
			page->OnImageData(in[0].type_const_char_ptr, in[1].type_int);
			break;
		case CALLBACK_DL_IMAGE_FINISHED:
			page->OnImageEnd(true);
			break;
		case CALLBACK_DL_IMAGE_FAILED:
			page->OnImageEnd(false);
			break;
		case CALLBACK_DID_RECEIVE_KEY_EVENT2:
			page->OnKeyEvent(in[0].type_bool, in[1].type_int, in[2].type_int);
			break;
		case CALLBACK_REQUEST_GEOLOCATION_PERMISSION:
			page->OnGeolocationRequest(in[0].type_const_char_ptr);
			break;
		case CALLBACK_CANCEL_GEOLOCATION_PERMISSION_REQUEST:
			page->OnGeolocationCancel(in[0].type_const_char_ptr);
			break;
		case CALLBACK_START_GEOLOCATION_UPDATING:
			page->OnGeolocationStart();
			break;
		case CALLBACK_STOP_GEOLOCATION_UPDATING:
			page->OnGeolocationStop();
			break;
		default:
			break;
		}
	}
	return false;
}

}
