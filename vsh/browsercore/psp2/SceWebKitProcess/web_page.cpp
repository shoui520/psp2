#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <kernel.h>
#include <libsysmodule.h>
/* the C headers' checks, which C++03 has not */
#define _Static_assert(condition, message)
#include <kernel/appmgr.h>
#include <kernel/module_info.h>
#include <kernel/pfsmgr.h>
#include <libkernel/libkernel.h>
#undef _Static_assert
#include <manx/WebSecurity.h>
#include "web_page.h"
#include "web_view_callback.h"
#include "web_filtering.h"
#include "web_tilebackend.h"

extern "C" int sceAppMgrIsDevelopmentMode(void);

/* the size of m_workDir */
#define WORK_DIR_SIZE		22
/* the drive the UI process's saved pages are on */
#define WORK_DIR_MOUNT_ID	206

namespace BG {

static ScePfsRndDriveId s_workDrive;

WebPage::WebPage(int id)
	: m_webView(NULL), m_reserved(0), m_workDir(NULL), m_unused(0), m_id(id)
{
	sceKernelCreateLwMutex(&m_mutex, "SceWebCoreBg",
		SCE_KERNEL_LW_MUTEX_ATTR_TH_PRIO | SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE, 0, NULL);
	m_workDir = new char[WORK_DIR_SIZE];
	m_touches.clear();
	sceAppMgrWorkDirMount(WORK_DIR_MOUNT_ID, &s_workDrive);
}

WebPage::~WebPage()
{
	delete[] m_workDir;
	sceKernelDeleteLwMutex(&m_mutex);
}

bool WebPage::HasWebView(WebView *webView)
{
	return GetWebView() == webView;
}

bool WebPage::HasId(int id)
{
	return m_id == id;
}

/* the view draws the page itself */
void WebPage::OnSetTexture(void *texture, int size)
{
}

int WebPage::SendMessage(WebIpcMessage *message, int kind)
{
	switch (kind) {
	case WEB_IPC_KIND_SEND:
		return WebViewCallback::GetInstance()->SendMessage(message, m_id);
	case WEB_IPC_KIND_REQUEST:
		return WebViewCallback::GetInstance()->RequestMessage(message, m_id);
	case WEB_IPC_KIND_POST:
		return WebViewCallback::GetInstance()->PostMessage(message, m_id);
	}
	return WEB_IPC_ERROR_INVALID;
}

void WebPage::OnUpdateDrawing()
{
	WebIpcMessage message(WEB_IPC_UPDATE_DRAWING);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnTitle(const std::string &title)
{
	WebIpcSetTitle message(title);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnUrl(const std::string &url)
{
	WebIpcSetUrl message(url);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnShowPopupMenu(int itemCount, int selectedItem, bool multiple)
{
	WebIpcPopupMenu message(itemCount, selectedItem, multiple);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnShowPopupMenuItem(const std::string &text, bool selected, bool enabled)
{
	WebIpcPopupMenuItem message(text, selected, enabled);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnLoadStarted()
{
	m_touches.clear();

	WebIpcMessage message(WEB_IPC_LOAD_STARTED);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnLoadFinished()
{
	WebIpcMessage message(WEB_IPC_LOAD_FINISHED);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnLoadSecure(int status)
{
	WebIpcLoadSecure message(status);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnLoadProgress(float progress)
{
	WebIpcLoadProgress message(progress);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

/* the domain of WebKit's own errors; defined apart from its use, whose length Sony's build finds
 * at run time */
extern const char g_webKitErrorDomain[];

void WebPage::OnLoadFailed(int error, const std::string &domain, const std::string &url,
	const std::string &description)
{
	bool internal = false;

	if (domain == g_webKitErrorDomain)
		internal = true;

	WebIpcLoadFailed message(error, internal, url, description);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnAlert(const std::string &text)
{
	WebIpcAlert message(text);

	SendMessage(&message, WEB_IPC_KIND_REQUEST);
}

bool WebPage::OnConfirm(const std::string &text)
{
	WebIpcConfirm message(text);

	SendMessage(&message, WEB_IPC_KIND_REQUEST);
	return message.m_accepted;
}

bool WebPage::OnPrompt(const std::string &text, std::string &result)
{
	WebIpcPrompt message(text, result, std::string());

	SendMessage(&message, WEB_IPC_KIND_REQUEST);
	result = message.m_result.c_str();
	return message.m_accepted;
}

void WebPage::OnFocusText(const std::string &name, const std::string &title,
	const std::string &text, int x, int y, int width, int height, bool multiple)
{
	WebIpcFocusText message(title, text, x, y, width, height, multiple);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnBlurText()
{
	WebIpcMessage message(WEB_IPC_BLUR_TEXT);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnContentsSize(int width, int height)
{
	WebIpcContentsSize message(width, height);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnViewport(float initialScale, float maximumScale, float minimumScale,
	bool userScalable)
{
	WebIpcViewport message(initialScale, maximumScale, minimumScale, userScalable);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnHistory(bool canGoBack, bool canGoForward)
{
	WebIpcHistory message(canGoBack, canGoForward);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnEndComposition()
{
	WebIpcMessage message(WEB_IPC_END_COMPOSITION);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnCompositionSelection(int start, int end)
{
	WebIpcCompositionSelection message(start, end);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnDownloadStart(const std::string &url, const std::string &mimeType)
{
	WebIpcDownloadStart message(url, mimeType);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnUploadRequest()
{
	WebIpcMessage message(WEB_IPC_UPLOAD_REQUEST);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnHitTestResult(const WebViewHitTestResult &hit, int type, bool show)
{
	std::string linkUrl(hit.linkUrl(), hit.linkUrlLength());
	std::string imageUrl(hit.imageUrl(), hit.imageUrlLength());
	WebIpcHitResult result;
	std::string format(hit.format());
	RectInfo rect;
	PointInfo point;

	memset(result.m_format, 0, sizeof(result.m_format));
	strncpy(result.m_format, format.c_str(), hit.formatLength());
	hit.getRect(rect);
	result.m_rect = rect;
	hit.getPoint(point);
	result.m_point = point;
	result.m_imageSize = hit.imageSize();

	WebIpcHitTestResult message(linkUrl, imageUrl, type, show, hit.canScroll(), result);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnDefaultPrevented(bool prevented)
{
	WebIpcDefaultPrevented message(prevented);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnScrollRequested(int x, int y)
{
	WebIpcScrollRequested message(x, y);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

std::string WebPage::GetSystemVersion()
{
	std::string version("1.00");
	SceKernelSystemSwVersion systemVersion;

	systemVersion.size = sizeof(systemVersion);
	if (sceKernelGetSystemSwVersion(&systemVersion) == SCE_OK)
		version = systemVersion.versionString;
	return version;
}

std::string WebPage::GetUserAgent(const std::string &text, bool append)
{
	if (m_userAgent.empty()) {
		size_t size = strlen(GetWebView()->userAgent()) + 1;
		char *userAgent = new char[size];

		strncpy(userAgent, GetWebView()->userAgent(), size);
		m_userAgent = std::string(userAgent, strlen(userAgent));
		delete[] userAgent;
	}

	std::string userAgent(m_userAgent);
	std::string name = std::string("PlayStation Vita") + std::string(" ") + GetSystemVersion();

	if (!text.empty()) {
		if (append)
			name += " " + text;
		else
			name = text;
	}
	size_t position = userAgent.find("Manx");
	size_t length = std::string("Manx").size();

	userAgent.replace(position, length, std::string(name.c_str()), 0, name.size());
	return userAgent;
}

void WebPage::CreateWebView(int width, int height, void *param, bool secure, bool async)
{
	tilebackend::PainterInterface *painter = CreateTilebackendPainter((TilebackendParam *)param);
	tilebackend::PoolInterface *pool = CreateTilebackendPool((TilebackendParam *)param);

	if (async) {
		if (!WebViewManager::createWebViewAsync(width, height, this, pool, painter, secure)) {
			delete painter;
			delete pool;
		}
		return;
	}

	WebView *webView = WebViewManager::create(width, height, pool, painter, secure);

	if (webView == NULL) {
		delete painter;
		delete pool;
		return;
	}
	SetWebView(webView);
	webView->setJavaScriptObj(CreateWebFilteringObject());

	std::string userAgent = GetUserAgent(std::string(), false);

	webView->setUserAgent(userAgent.c_str());
	if (sceAppMgrIsDevelopmentMode())
		webView->setDeveloperExtrasEnabled(true);

	WebIpcPageCreated message(m_workDir);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

WebView *WebPage::OnCreateWindow(const std::string &url, int width, int height, bool script)
{
	WebView *webView = NULL;
	WebIpcCreateWindow message(url, width, height, script);

	SendMessage(&message, WEB_IPC_KIND_REQUEST);

	int viewId = message.m_viewId;

	if (viewId != -1) {
		WebViewCallback *callback = WebViewCallback::GetInstance();

		if (callback != NULL) {
			WebPage *page = callback->CreatePage(viewId);

			if (page != NULL) {
				page->CreateWebView(message.m_width, message.m_height, message.m_param,
					message.m_secure, false);
				webView = page->GetWebView();
			}
		}
	}
	return webView;
}

void WebPage::OnCloseWindow()
{
	WebIpcMessage message(WEB_IPC_CLOSE_WINDOW);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

bool WebPage::OnNavigationConfirm(const std::string &url, int navigationType)
{
	WebIpcNavigationConfirm message(url, navigationType);

	SendMessage(&message, WEB_IPC_KIND_REQUEST);
	return message.m_accepted;
}

void WebPage::OnUnsupportedScheme(const std::string &url)
{
	WebIpcUnsupportedScheme message(url);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

bool WebPage::OnHttpAuth(const std::string &siteUrl, const std::string &text, std::string &user,
	std::string &password)
{
	WebIpcHttpAuth message(siteUrl, text, user, password);

	SendMessage(&message, WEB_IPC_KIND_REQUEST);
	user = message.m_user.c_str();
	password = message.m_password.c_str();
	return message.m_accepted;
}

bool WebPage::OnNavigationWarning(int warningType)
{
	WebIpcNavigationWarning message(warningType);

	SendMessage(&message, WEB_IPC_KIND_REQUEST);
	return message.m_accepted;
}

bool WebPage::OnCertificateVerify(int error, const std::string &subject,
	const std::string &issuer, float notBefore, float notAfter, const std::string &url)
{
	WebIpcCertificateVerify message(error, subject, issuer, notBefore, notAfter,
		std::string(url));

	SendMessage(&message, WEB_IPC_KIND_REQUEST);
	return message.m_accepted;
}

void WebPage::OnJavaScriptCall(WebViewJavaScriptObjectDelegate *delegate, JavaScriptArg *result)
{
	CallWebFiltering(delegate, result);
}

void WebPage::OnWebViewCreated(WebView *webView)
{
	if (webView == NULL)
		return;
	SetWebView(webView);
	webView->setJavaScriptObj(CreateWebFilteringObject());

	std::string userAgent = GetUserAgent(std::string(), false);

	webView->setUserAgent(userAgent.c_str());
	if (sceAppMgrIsDevelopmentMode())
		webView->setDeveloperExtrasEnabled(true);

	WebIpcPageCreated message(m_workDir);

	if (SendMessage(&message, WEB_IPC_KIND_SEND) != 0)
		WebViewManager::destroy(webView);
}

void WebPage::OnCursorPosition(int x, int y)
{
	GetWebView()->sendMouseEvent(MOUSE_EVENT_MOVED, MOUSE_BUTTON_NONE, x, y);

	WebIpcCursorPosition message(x, y);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnCursorType(int type)
{
	WebIpcCursorType message(type);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnImageStart(const char *url, int size)
{
	WebIpcImageStart message(std::string(url), size);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnImageData(const char *data, int size)
{
	int sent = 0;

	while (sent < size) {
		int part = size - sent < WEB_IPC_DATA_SIZE ? size - sent : WEB_IPC_DATA_SIZE;
		WebIpcImageData message(data + sent, part);

		SendMessage(&message, WEB_IPC_KIND_SEND);
		sent += part;
	}
}

void WebPage::OnImageEnd(bool finished)
{
	WebIpcImageEnd message(finished);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnKeyEvent(bool handled, int eventType, int keyType)
{
	WebIpcKeyEvent message(handled, keyType, eventType);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnGeolocationRequest(const std::string &origin)
{
	WebIpcGeolocationRequest message(origin);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnGeolocationCancel(const std::string &origin)
{
	WebIpcGeolocationCancel message(origin);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnGeolocationStart()
{
	WebIpcMessage message(WEB_IPC_GEOLOCATION_START);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

void WebPage::OnGeolocationStop()
{
	WebIpcMessage message(WEB_IPC_GEOLOCATION_STOP);

	SendMessage(&message, WEB_IPC_KIND_SEND);
}

/* a file of the work drive shown: a web archive, or a page in the message's encoding */
void WebPage::OnLoadData(const WebIpcLoadData &message)
{
	std::string path = std::string(s_workDrive.drive_id) + message.m_data.c_str();

	if (path.empty())
		return;

	FILE *file = fopen(path.c_str(), "rb");

	if (file == NULL)
		return;

	struct stat status;

	if (stat(path.c_str(), &status) != 0) {
		fclose(file);
		return;
	}

	size_t size = status.st_size;
	char *data = new char[size + 1];

	fread(data, 1, size, file);
	fclose(file);
	strncpy(data + size, "", 1);
	if (message.m_flag) {
		m_webView->loadArchive(data, size, message.m_url.c_str());
	} else {
		m_webView->loadData(data, size, "text/html", message.m_type.c_str(),
			message.m_url.c_str());
	}
	delete[] data;
}

std::string WebPage::GetVteVersion()
{
	return "VTE/" + GetSystemVersion();
}

std::string WebPage::GetVteUserAgent()
{
	return GetUserAgent(std::string(), false) + " " + "Silk/3.2" + " " + GetVteVersion();
}

std::string WebPage::GetSilkUserAgent()
{
	return GetUserAgent(std::string(), false) + " " + "Silk/3.2";
}

void WebPage::OnSetUserAgent(const WebIpcSetUserAgent &message)
{
	std::string userAgent;

	switch (message.m_mode) {
	case 1:
		userAgent = GetSilkUserAgent();
		break;
	case 2:
		userAgent = GetVteUserAgent();
		break;
	default:
		userAgent = GetUserAgent(std::string(), false);
		break;
	}
	if ((int)message.m_text.size() > 0) {
		userAgent += " ";
		userAgent += message.m_text.c_str();
	}
	GetWebView()->setUserAgent(userAgent.c_str());
}

/* one finger's message given to WebKit as an event of every finger on the page; those lifted are
   then forgotten */
void WebPage::OnTouch(const WebIpcTouch &message)
{
	std::vector<WebTouch> touches;
	Manx::TouchEvent event;

	if (message.m_action == WEB_TOUCH_PRESS) {
		WebTouch touch;

		touch.m_action = message.m_action;
		touch.m_x = message.m_x;
		touch.m_y = message.m_y;
		touch.m_port = message.m_port;
		m_touches.push_back(touch);
	}

	int count = m_touches.size();

	if (count > Manx::TouchEvent::MaxTouchPoints)
		count = Manx::TouchEvent::MaxTouchPoints;
	for (int i = 0; i < count; i++) {
		WebTouch touch = m_touches.at(i);
		int x = touch.m_x;
		int y = touch.m_y;

		if (touch.m_port == message.m_port && message.m_action != WEB_TOUCH_PRESS) {
			touch.m_action = message.m_action;
			touch.m_x = message.m_x;
			touch.m_y = message.m_y;
			touch.m_port = message.m_port;
		}

		Manx::Point &position = event.touchPoints[i].position;

		event.touchPoints[i].id = touch.m_port;
		position.x = touch.m_x;
		position.y = touch.m_y;
		switch (touch.m_action) {
		case WEB_TOUCH_PRESS:
			event.touchPoints[i].state = Manx::TouchPoint::StatePressed;
			touch.m_action = WEB_TOUCH_MOVE;
			touches.push_back(touch);
			break;
		case WEB_TOUCH_MOVE:
			event.touchPoints[i].state = Manx::TouchPoint::StateMoved;
			touches.push_back(touch);
			GetWebView()->overflowScroll(position, event.touchPoints[i].position.x - x,
				event.touchPoints[i].position.y - y);
			break;
		case WEB_TOUCH_STAY:
			event.touchPoints[i].state = Manx::TouchPoint::StateStationary;
			touches.push_back(touch);
			break;
		case WEB_TOUCH_RELEASE:
			event.touchPoints[i].state = Manx::TouchPoint::StateReleased;
			break;
		default:
			event.touchPoints[i].state = Manx::TouchPoint::StateUndefined;
			break;
		}
	}
	event.touchPointsLength = count;
	GetWebView()->sendTouchEvent(&event);
	m_touches.clear();
	m_touches = touches;
}

void WebPage::OnHitTest(int x, int y, int type)
{
	Manx::Point point(x, y);

	switch (type) {
	case 0:
		GetWebView()->imageBuffer();
		break;
	case 1:
		GetWebView()->hitTest(point, type);
		break;
	case 2:
		GetWebView()->hitTest(point, type);
		break;
	case 3:
		GetWebView()->hitTest(point, type);
		break;
	}
}

void WebPage::OnPacket(const WebIpcPacket *packet)
{
	if (GetWebView() == NULL) {
		if (packet->m_type == WEB_IPC_CREATE_PAGE) {
			WebIpcCreatePage message(packet);

			CreateWebView(message.m_width, message.m_height, message.m_param, message.m_secure,
				true);
		}
		return;
	}
	switch (packet->m_type) {
	case WEB_IPC_CLOSE_PAGE:
		DestroyWebView();
		break;
	case WEB_IPC_LOAD_URL: {
		WebIpcLoadUrl message(packet);

		GetWebView()->loadUrl(message.m_value.c_str());
		break;
	}
	case WEB_IPC_CURSOR_PRESS: {
		WebIpcCursorPress message(packet);

		GetWebView()->sendMouseEvent(MOUSE_EVENT_PRESSED, MOUSE_BUTTON_LEFT, message.m_first,
			message.m_second);
		break;
	}
	case WEB_IPC_CURSOR_RELEASE: {
		WebIpcCursorRelease message(packet);

		GetWebView()->sendMouseEvent(MOUSE_EVENT_RELEASED, MOUSE_BUTTON_LEFT, message.m_first,
			message.m_second);
		break;
	}
	case WEB_IPC_CURSOR_MOVE: {
		WebIpcCursorMove message(packet);

		GetWebView()->sendMouseEvent(MOUSE_EVENT_MOVED, MOUSE_BUTTON_NONE, message.m_first,
			message.m_second);
		break;
	}
	case WEB_IPC_KEY_DOWN: {
		WebIpcKeyDown message(packet);
		KeyDefaultBehavior behavior = message.m_ime ? KeyDefaultBehaviorNone
			: KeyDefaultBehaviorCursorNavigation;

		GetWebView()->sendKeyEvent2(KEY_EVENT_PRESSED, (KeyType)message.m_keycode, 0, false,
			false, false, false, behavior);
		break;
	}
	case WEB_IPC_KEY_UP: {
		WebIpcKeyUp message(packet);
		KeyDefaultBehavior behavior = message.m_ime ? KeyDefaultBehaviorNone
			: KeyDefaultBehaviorCursorNavigation;

		GetWebView()->sendKeyEvent2(KEY_EVENT_RELEASED, (KeyType)message.m_keycode, 0, false,
			false, false, false, behavior);
		break;
	}
	case WEB_IPC_GO_BACK:
		GetWebView()->goBack();
		break;
	case WEB_IPC_GO_FORWARD:
		GetWebView()->goForward();
		break;
	case WEB_IPC_RELOAD:
		GetWebView()->reload();
		break;
	case WEB_IPC_STOP:
		GetWebView()->stop();
		break;
	case WEB_IPC_SET_VALUE: {
		WebIpcSetValue message(packet);
		HtmlEventData data;

		data.type_const_char_ptr = message.m_value.c_str();
		GetWebView()->sendHtmlEvent(HTML_INPUT_ELEMENT_SET_VALUE, &data);
		break;
	}
	case WEB_IPC_DRAW_RECT: {
		WebIpcDrawRect message(packet);

		if (message.m_width > 0 && message.m_height > 0) {
			GetWebView()->drawRect(message.m_x, message.m_y, message.m_width,
				message.m_height, message.m_data, message.m_size);
		}
		break;
	}
	case WEB_IPC_SET_CLIP_RECT: {
		WebIpcSetClipRect message(packet);

		GetWebView()->setClipRect(message.m_x, message.m_y, message.m_width, message.m_height,
			message.m_pending);
		break;
	}
	case WEB_IPC_SET_COMPOSITION: {
		WebIpcSetComposition message(packet);

		GetWebView()->setComposition(message.m_text.c_str(), 0, message.m_caret);
		break;
	}
	case WEB_IPC_CONFIRM_COMPOSITION: {
		WebIpcConfirmComposition message(packet);

		GetWebView()->confirmComposition(message.m_text.c_str(), message.m_caret);
		break;
	}
	case WEB_IPC_CANCEL_COMPOSITION:
		GetWebView()->cancelComposition();
		break;
	case WEB_IPC_CLEAR_TEXT:
		GetWebView()->clearText();
		break;
	case WEB_IPC_SELECT_ITEM: {
		WebIpcSelectItem message(packet);

		GetWebView()->setSelectedItemsPopupMenu(message.m_index, message.m_close);
		break;
	}
	case WEB_IPC_SCRIPT_ENABLED: {
		WebIpcSetting message(packet);

		GetWebView()->setWebViewSettingsScriptEnabled(message.m_value);
		break;
	}
	case WEB_IPC_COOKIE_ENABLED: {
		WebIpcSetting message(packet);

		GetWebView()->setWebViewSettingsCookieEnabled(message.m_value);
		break;
	}
	case WEB_IPC_WEB_SECURITY_ENABLED: {
		WebIpcSetting message(packet);

		Manx::WebSecurity::setWebSecurityEnabled(message.m_value);
		break;
	}
	case WEB_IPC_WEBGL_ENABLED: {
		WebIpcSetting message(packet);

		GetWebView()->setWebGLEnabled(message.m_value);
		break;
	}
	case WEB_IPC_UPLOAD_FILE: {
		WebIpcUploadFile message(packet);

		GetWebView()->setUploadFile(message.m_path.c_str(), message.m_name.c_str());
		break;
	}
	case WEB_IPC_HIT_TEST: {
		WebIpcHitTest message(packet);

		OnHitTest(message.m_x, message.m_y, message.m_button);
		break;
	}
	case WEB_IPC_TOUCH: {
		WebIpcTouch message(packet);

		OnTouch(message);
		break;
	}
	case WEB_IPC_GESTURE: {
		WebIpcGesture message(packet);

		GetWebView()->sendGestureEvent(0, message.m_first, message.m_second);
		break;
	}
	case WEB_IPC_SET_USER_AGENT: {
		WebIpcSetUserAgent message(packet);

		OnSetUserAgent(message);
		break;
	}
	case WEB_IPC_DELETE_ALL_COOKIES:
		GetWebView()->deleteAllCookies();
		break;
	case WEB_IPC_RELEASE_TILES:
		GetWebView()->releaseTiles();
		break;
	case WEB_IPC_SET_COOKIES: {
		WebIpcSetCookies message(packet);

		GetWebView()->setCookies(message.m_url.c_str(), message.m_cookie.c_str());
		break;
	}
	case WEB_IPC_LOAD_DATA: {
		WebIpcLoadData message(packet);

		OnLoadData(message);
		break;
	}
	case WEB_IPC_DEFAULT_LAYOUT_WIDTH: {
		WebIpcDefaultLayoutWidth message(packet);

		GetWebView()->setDefaultLayoutWidth(message.m_value);
		break;
	}
	case WEB_IPC_DOWNLOAD_IMAGE:
		GetWebView()->requestDownloadImage();
		break;
	case WEB_IPC_DOWNLOAD_IMAGE_DATA: {
		WebIpcDownloadImageData message(packet);

		GetWebView()->requestDownloadImageData(message.m_first, message.m_second);
		break;
	}
	case WEB_IPC_GEOLOCATION_PERMISSION: {
		WebIpcGeolocationPermission message(packet);

		GetWebView()->setGeolocationPermission(message.m_origin.c_str(),
			message.m_allowed != 0);
		break;
	}
	case WEB_IPC_GEOLOCATION_POSITION: {
		WebIpcGeolocationPosition message(packet);
		WebKit::WebViewGeolocationPosition position;

		memcpy(&position, &message.m_position, sizeof(position));

		GetWebView()->updateGeolocationPosition(&position);
		break;
	}
	}
}

void WebPage::DestroyWebView()
{
	if (GetWebView() != NULL)
		WebViewManager::destroy(m_webView);
	SetWebView(NULL);
}

}

namespace BG {
extern const char g_webKitErrorDomain[] = "WebKitError";
}
