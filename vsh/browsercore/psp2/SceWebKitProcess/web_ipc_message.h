/*
 * The messages of the WebKit process's IPC, each written into and read from one packet: 0x10xx
 * from the web UI process to a page, read by the constructor from a packet, and 0x2xxx from a
 * page to its view, made from their values. The names are ours, after the WebKit callback or
 * WebView function each one carries.
 */
#ifndef SCEWEBKITPROCESS_WEB_IPC_MESSAGE_H
#define SCEWEBKITPROCESS_WEB_IPC_MESSAGE_H

#include <webkit/WebView.h>
#include "web_ipc.h"

namespace BG {

/* the message types */
enum {
	WEB_IPC_CREATE_PAGE = 0x1002,
	WEB_IPC_CLOSE_PAGE = 0x1003,
	WEB_IPC_LOAD_URL = 0x1013,
	WEB_IPC_GO_BACK = 0x1017,
	WEB_IPC_GO_FORWARD = 0x1018,
	WEB_IPC_RELOAD = 0x1019,
	WEB_IPC_STOP = 0x1020,
	WEB_IPC_SET_VALUE = 0x1023,
	WEB_IPC_DRAW_RECT = 0x1024,
	WEB_IPC_SET_CLIP_RECT = 0x1025,
	WEB_IPC_SELECT_ITEM = 0x1030,
	WEB_IPC_SCRIPT_ENABLED = 0x1031,
	WEB_IPC_CURSOR_PRESS = 0x1032,
	WEB_IPC_CURSOR_RELEASE = 0x1033,
	WEB_IPC_CURSOR_MOVE = 0x1034,
	WEB_IPC_UPLOAD_FILE = 0x1035,
	WEB_IPC_HIT_TEST = 0x1036,
	WEB_IPC_TOUCH = 0x1038,
	WEB_IPC_GESTURE = 0x1039,
	WEB_IPC_KEY_DOWN = 0x1040,
	WEB_IPC_KEY_UP = 0x1041,
	WEB_IPC_SET_COMPOSITION = 0x1044,
	WEB_IPC_CONFIRM_COMPOSITION = 0x1045,
	WEB_IPC_CANCEL_COMPOSITION = 0x1046,
	WEB_IPC_COOKIE_ENABLED = 0x1048,
	WEB_IPC_WEBGL_ENABLED = 0x1049,
	WEB_IPC_DELETE_ALL_COOKIES = 0x1050,
	WEB_IPC_RELEASE_TILES = 0x1051,
	WEB_IPC_SET_USER_AGENT = 0x1052,
	WEB_IPC_WEB_SECURITY_ENABLED = 0x1053,
	WEB_IPC_SET_COOKIES = 0x1054,
	WEB_IPC_DEFAULT_LAYOUT_WIDTH = 0x1060,
	WEB_IPC_DOWNLOAD_IMAGE = 0x1070,
	WEB_IPC_DOWNLOAD_IMAGE_DATA = 0x1071,
	WEB_IPC_CLEAR_TEXT = 0x1073,
	WEB_IPC_LOAD_DATA = 0x1080,
	WEB_IPC_GEOLOCATION_PERMISSION = 0x1090,
	WEB_IPC_GEOLOCATION_POSITION = 0x1091,

	WEB_IPC_PAGE_CREATED = 0x2001,
	WEB_IPC_UPDATE_DRAWING = 0x2003,
	WEB_IPC_SET_TITLE = 0x2004,
	WEB_IPC_SET_URL = 0x2005,
	WEB_IPC_LOAD_STARTED = 0x2006,
	WEB_IPC_LOAD_FINISHED = 0x2007,
	WEB_IPC_LOAD_PROGRESS = 0x2008,
	WEB_IPC_FOCUS_TEXT = 0x2009,
	WEB_IPC_BLUR_TEXT = 0x2010,
	WEB_IPC_CONTENTS_SIZE = 0x2011,
	WEB_IPC_VIEWPORT = 0x2012,
	WEB_IPC_ALERT = 0x2013,
	WEB_IPC_CONFIRM = 0x2014,
	WEB_IPC_PROMPT = 0x2015,
	WEB_IPC_HISTORY = 0x2016,
	WEB_IPC_POPUP_MENU = 0x2019,
	WEB_IPC_POPUP_MENU_ITEM = 0x2020,
	WEB_IPC_DOWNLOAD_START = 0x2021,
	WEB_IPC_UPLOAD_REQUEST = 0x2022,
	WEB_IPC_HIT_TEST_RESULT = 0x2023,
	WEB_IPC_DEFAULT_PREVENTED = 0x2024,
	WEB_IPC_HTTP_AUTH = 0x2025,
	WEB_IPC_SCROLL_REQUESTED = 0x2026,
	WEB_IPC_NAVIGATION_CONFIRM = 0x2027,
	WEB_IPC_UNSUPPORTED_SCHEME = 0x2028,
	WEB_IPC_IMAGE_START = 0x2029,
	WEB_IPC_IMAGE_DATA = 0x2030,
	WEB_IPC_IMAGE_END = 0x2031,
	WEB_IPC_LOAD_SECURE = 0x2032,
	WEB_IPC_CERTIFICATE_VERIFY = 0x2033,
	WEB_IPC_NAVIGATION_WARNING = 0x2034,
	WEB_IPC_LOAD_FAILED = 0x2035,
	WEB_IPC_CREATE_WINDOW = 0x2100,
	WEB_IPC_CLOSE_WINDOW = 0x2101,
	WEB_IPC_END_COMPOSITION = 0x2202,
	WEB_IPC_COMPOSITION_SELECTION = 0x2203,
	WEB_IPC_CURSOR_POSITION = 0x2204,
	WEB_IPC_CURSOR_TYPE = 0x2205,
	WEB_IPC_KEY_EVENT = 0x2206,
	WEB_IPC_GEOLOCATION_REQUEST = 0x2210,
	WEB_IPC_GEOLOCATION_CANCEL = 0x2211,
	WEB_IPC_GEOLOCATION_START = 0x2212,
	WEB_IPC_GEOLOCATION_STOP = 0x2213,
	/* for every view: this process is out of memory */
	WEB_IPC_PROCESS_EXIT = 0x2300
};

/* a message: its type, and its fields written into a packet and an answer's read back */
class WebIpcMessage {
public:
	WebIpcMessage(int type) : m_type(type)
	{
	}

	virtual ~WebIpcMessage()
	{
	}

	virtual void Write(WebIpcPacket *packet) const
	{
		packet->m_type = m_type;
	}

	virtual void Read(const WebIpcPacket *packet)
	{
		m_type = packet->m_type;
	}

	int m_type;
};

/* the messages of one value, or two; most messages are one of these under their own type */
class WebIpcIntMessage : public WebIpcMessage {
public:
	WebIpcIntMessage(int type, int value) : WebIpcMessage(type), m_value(value)
	{
	}

	WebIpcIntMessage(const WebIpcPacket *packet);

	virtual ~WebIpcIntMessage()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_value;
};

class WebIpcIntPairMessage : public WebIpcMessage {
public:
	WebIpcIntPairMessage(int type, int first, int second)
		: WebIpcMessage(type), m_first(first), m_second(second)
	{
	}

	WebIpcIntPairMessage(const WebIpcPacket *packet);

	virtual ~WebIpcIntPairMessage()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_first;
	int m_second;
};

class WebIpcBoolMessage : public WebIpcMessage {
public:
	WebIpcBoolMessage(int type, bool value) : WebIpcMessage(type), m_value(value)
	{
	}

	WebIpcBoolMessage(const WebIpcPacket *packet);

	virtual ~WebIpcBoolMessage()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	bool m_value;
};

class WebIpcStringMessage : public WebIpcMessage {
public:
	WebIpcStringMessage(int type, const std::string &value);
	WebIpcStringMessage(const WebIpcPacket *packet);

	virtual ~WebIpcStringMessage()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_value;
};

/* a point on the page */
class WebIpcPointMessage : public WebIpcIntPairMessage {
public:
	WebIpcPointMessage(int type, int x, int y) : WebIpcIntPairMessage(type, x, y)
	{
	}

	WebIpcPointMessage(const WebIpcPacket *packet);

	virtual ~WebIpcPointMessage()
	{
	}
};

/* a page made for a view: its size, the tile backend's parameter and whether it may ask for
   the device's location */
class WebIpcCreatePage : public WebIpcMessage {
public:
	WebIpcCreatePage(int width, int height, const void *param, int paramSize, bool secure);
	WebIpcCreatePage(const WebIpcPacket *packet);
	virtual ~WebIpcCreatePage();

	virtual void Write(WebIpcPacket *packet) const;

	int m_width;
	int m_height;
	void *m_param;
	int m_paramSize;
	bool m_secure;
};

class WebIpcLoadUrl : public WebIpcStringMessage {
public:
	WebIpcLoadUrl(const WebIpcPacket *packet) : WebIpcStringMessage(packet)
	{
	}

	virtual ~WebIpcLoadUrl()
	{
	}
};

/* one of the view's settings */
class WebIpcSetting : public WebIpcBoolMessage {
public:
	WebIpcSetting(const WebIpcPacket *packet) : WebIpcBoolMessage(packet)
	{
	}

	virtual ~WebIpcSetting()
	{
	}
};

class WebIpcDownloadImageData : public WebIpcIntPairMessage {
public:
	WebIpcDownloadImageData(const WebIpcPacket *packet) : WebIpcIntPairMessage(packet)
	{
	}

	virtual ~WebIpcDownloadImageData()
	{
	}
};

/* the item the select popup chose, and whether it closes */
class WebIpcSelectItem : public WebIpcMessage {
public:
	WebIpcSelectItem(const WebIpcPacket *packet);

	virtual ~WebIpcSelectItem()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_index;
	bool m_close;
};

class WebIpcSetCookies : public WebIpcMessage {
public:
	WebIpcSetCookies(const WebIpcPacket *packet);

	virtual ~WebIpcSetCookies()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_url;
	std::string m_cookie;
};

class WebIpcDefaultLayoutWidth : public WebIpcIntMessage {
public:
	WebIpcDefaultLayoutWidth(const WebIpcPacket *packet) : WebIpcIntMessage(packet)
	{
	}

	virtual ~WebIpcDefaultLayoutWidth()
	{
	}
};

/* the IME's text with its caret: being composed */
class WebIpcSetComposition : public WebIpcMessage {
public:
	WebIpcSetComposition(const WebIpcPacket *packet);

	virtual ~WebIpcSetComposition()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_text;
	int m_caret;
};

/* and confirmed */
class WebIpcConfirmComposition : public WebIpcMessage {
public:
	WebIpcConfirmComposition(const WebIpcPacket *packet);

	virtual ~WebIpcConfirmComposition()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_text;
	int m_caret;
};

class WebIpcSetValue : public WebIpcStringMessage {
public:
	WebIpcSetValue(const WebIpcPacket *packet) : WebIpcStringMessage(packet)
	{
	}

	virtual ~WebIpcSetValue()
	{
	}
};

class WebIpcGesture : public WebIpcPointMessage {
public:
	WebIpcGesture(const WebIpcPacket *packet) : WebIpcPointMessage(packet)
	{
	}

	virtual ~WebIpcGesture()
	{
	}
};

class WebIpcCursorPress : public WebIpcPointMessage {
public:
	WebIpcCursorPress(const WebIpcPacket *packet) : WebIpcPointMessage(packet)
	{
	}

	virtual ~WebIpcCursorPress()
	{
	}
};

class WebIpcCursorRelease : public WebIpcPointMessage {
public:
	WebIpcCursorRelease(const WebIpcPacket *packet) : WebIpcPointMessage(packet)
	{
	}

	virtual ~WebIpcCursorRelease()
	{
	}
};

class WebIpcCursorMove : public WebIpcPointMessage {
public:
	WebIpcCursorMove(const WebIpcPacket *packet) : WebIpcPointMessage(packet)
	{
	}

	virtual ~WebIpcCursorMove()
	{
	}
};

/* a touch at a point, with its action (WEB_TOUCH_*) and its port */
class WebIpcTouch : public WebIpcMessage {
public:
	WebIpcTouch(const WebIpcPacket *packet);

	virtual ~WebIpcTouch()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_x;
	int m_y;
	int m_action;
	int m_port;
};

class WebIpcHitTest : public WebIpcMessage {
public:
	WebIpcHitTest(const WebIpcPacket *packet);

	virtual ~WebIpcHitTest()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_x;
	int m_y;
	int m_button;
};

/* a key, and whether the view's IME padding is on */
class WebIpcKey : public WebIpcMessage {
public:
	WebIpcKey(const WebIpcPacket *packet);

	virtual ~WebIpcKey()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_keycode;
	bool m_ime;
};

class WebIpcKeyDown : public WebIpcKey {
public:
	WebIpcKeyDown(const WebIpcPacket *packet) : WebIpcKey(packet)
	{
	}

	virtual ~WebIpcKeyDown()
	{
	}
};

class WebIpcKeyUp : public WebIpcKey {
public:
	WebIpcKeyUp(const WebIpcPacket *packet) : WebIpcKey(packet)
	{
	}

	virtual ~WebIpcKeyUp()
	{
	}
};

class WebIpcUploadFile : public WebIpcMessage {
public:
	WebIpcUploadFile(const WebIpcPacket *packet);

	virtual ~WebIpcUploadFile()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_path;
	std::string m_name;
};

class WebIpcSetClipRect : public WebIpcMessage {
public:
	WebIpcSetClipRect(const WebIpcPacket *packet);

	virtual ~WebIpcSetClipRect()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_x;
	int m_y;
	int m_width;
	int m_height;
	bool m_pending;
};

/* the part of the page to draw, with the render target's state */
class WebIpcDrawRect : public WebIpcMessage {
public:
	WebIpcDrawRect(const WebIpcPacket *packet);
	virtual ~WebIpcDrawRect();

	virtual void Write(WebIpcPacket *packet) const;

	int m_x;
	int m_y;
	int m_width;
	int m_height;
	void *m_data;
	int m_size;
};

class WebIpcLoadData : public WebIpcMessage {
public:
	WebIpcLoadData(const WebIpcPacket *packet);

	virtual ~WebIpcLoadData()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_data;
	std::string m_url;
	std::string m_type;
	bool m_flag;
};

class WebIpcSetUserAgent : public WebIpcMessage {
public:
	WebIpcSetUserAgent(const WebIpcPacket *packet);

	virtual ~WebIpcSetUserAgent()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_mode;
	std::string m_text;
};

class WebIpcSetTitle : public WebIpcStringMessage {
public:
	WebIpcSetTitle(const std::string &title);

	virtual ~WebIpcSetTitle()
	{
	}
};

class WebIpcSetUrl : public WebIpcStringMessage {
public:
	WebIpcSetUrl(const std::string &url);

	virtual ~WebIpcSetUrl()
	{
	}
};

class WebIpcPopupMenu : public WebIpcMessage {
public:
	WebIpcPopupMenu(int itemCount, int selectedItem, bool multiple);

	virtual ~WebIpcPopupMenu()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_itemCount;
	int m_selectedItem;
	bool m_multiple;
};

class WebIpcPopupMenuItem : public WebIpcMessage {
public:
	WebIpcPopupMenuItem(const std::string &text, bool selected, bool enabled);

	virtual ~WebIpcPopupMenuItem()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_text;
	bool m_selected;
	bool m_enabled;
};

class WebIpcLoadSecure : public WebIpcIntMessage {
public:
	WebIpcLoadSecure(int status);

	virtual ~WebIpcLoadSecure()
	{
	}
};

class WebIpcLoadProgress : public WebIpcMessage {
public:
	WebIpcLoadProgress(float progress);

	virtual ~WebIpcLoadProgress()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	float m_value;
};

/* a load's error, and whether it is WebKit's own */
class WebIpcLoadFailed : public WebIpcMessage {
public:
	WebIpcLoadFailed(int error, bool internal, const std::string &url,
	const std::string &description);

	virtual ~WebIpcLoadFailed()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_error;
	bool m_internal;
	std::string m_url;
	std::string m_description;
};

class WebIpcAlert : public WebIpcStringMessage {
public:
	WebIpcAlert(const std::string &text);

	virtual ~WebIpcAlert()
	{
	}
};

/* the page's confirm and its answer */
class WebIpcConfirm : public WebIpcStringMessage {
public:
	WebIpcConfirm(const std::string &text);

	virtual ~WebIpcConfirm()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;
	virtual void Read(const WebIpcPacket *packet);

	bool m_accepted;
};

/* the page's prompt and its answer */
class WebIpcPrompt : public WebIpcMessage {
public:
	WebIpcPrompt(const std::string &text, const std::string &defaultText,
	const std::string &result);

	virtual ~WebIpcPrompt()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;
	virtual void Read(const WebIpcPacket *packet);

	std::string m_text;
	std::string m_defaultText;
	std::string m_result;
	bool m_accepted;
};

/* the text field focused, with its rectangle */
class WebIpcFocusText : public WebIpcMessage {
public:
	WebIpcFocusText(const std::string &title, const std::string &text, int x, int y,
	int width, int height, bool multiple);

	virtual ~WebIpcFocusText()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	int m_x;
	int m_y;
	int m_width;
	int m_height;
	std::string m_title;
	std::string m_text;
	bool m_multiple;
};

class WebIpcContentsSize : public WebIpcIntPairMessage {
public:
	WebIpcContentsSize(int width, int height);

	virtual ~WebIpcContentsSize()
	{
	}
};

class WebIpcViewport : public WebIpcMessage {
public:
	WebIpcViewport(float initialScale, float maximumScale, float minimumScale,
	bool userScalable);

	virtual ~WebIpcViewport()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	float m_initialScale;
	float m_maximumScale;
	float m_minimumScale;
	bool m_userScalable;
};

class WebIpcHistory : public WebIpcIntPairMessage {
public:
	WebIpcHistory(int canGoBack, int canGoForward);

	virtual ~WebIpcHistory()
	{
	}
};

class WebIpcCompositionSelection : public WebIpcIntPairMessage {
public:
	WebIpcCompositionSelection(int start, int end);

	virtual ~WebIpcCompositionSelection()
	{
	}
};

class WebIpcDownloadStart : public WebIpcMessage {
public:
	WebIpcDownloadStart(const std::string &url, const std::string &mimeType);

	virtual ~WebIpcDownloadStart()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_url;
	std::string m_mimeType;
};

/* what a press on the page hit: the element's rectangle and the point, and its image's MIME type
   and size */
struct WebIpcHitResult {
	RectInfo m_rect;
	PointInfo m_point;
	char m_format[16];
	int m_imageSize;
};

class WebIpcHitTestResult : public WebIpcMessage {
public:
	WebIpcHitTestResult(const std::string &linkUrl, const std::string &imageUrl,
	int type, bool show, bool elementForm, const WebIpcHitResult &result);

	virtual ~WebIpcHitTestResult()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_linkUrl;
	std::string m_imageUrl;
	int m_type;
	bool m_show;
	bool m_elementForm;
	WebIpcHitResult m_result;
};

class WebIpcDefaultPrevented : public WebIpcBoolMessage {
public:
	WebIpcDefaultPrevented(bool prevented);

	virtual ~WebIpcDefaultPrevented()
	{
	}
};

class WebIpcScrollRequested : public WebIpcIntPairMessage {
public:
	WebIpcScrollRequested(int x, int y);

	virtual ~WebIpcScrollRequested()
	{
	}
};

/* the page's image downloaded: its URL and size, its data in parts, and its end */
class WebIpcImageStart : public WebIpcMessage {
public:
	WebIpcImageStart(const std::string &url, int size);

	virtual ~WebIpcImageStart()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_url;
	int m_size;
};

class WebIpcImageData : public WebIpcMessage {
public:
	WebIpcImageData(const void *data, SceUInt32 size);

	virtual ~WebIpcImageData()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	char m_data[WEB_IPC_DATA_SIZE];
	SceUInt32 m_dataSize;
};

class WebIpcImageEnd : public WebIpcBoolMessage {
public:
	WebIpcImageEnd(bool finished);

	virtual ~WebIpcImageEnd()
	{
	}
};

/* the page's request for a new window at the URL; the answer has the new view's ID, its size
   and the tile backend's parameter */
class WebIpcCreateWindow : public WebIpcCreatePage {
public:
	WebIpcCreateWindow(const std::string &url, int width, int height, bool script);

	virtual ~WebIpcCreateWindow()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;
	virtual void Read(const WebIpcPacket *packet);

	std::string m_url;
	bool m_script;
	int m_viewId;
};

class WebIpcNavigationConfirm : public WebIpcMessage {
public:
	WebIpcNavigationConfirm(const std::string &url, int navigationType);

	virtual ~WebIpcNavigationConfirm()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;
	virtual void Read(const WebIpcPacket *packet);

	std::string m_url;
	int m_navigationType;
	bool m_accepted;
};

class WebIpcUnsupportedScheme : public WebIpcStringMessage {
public:
	WebIpcUnsupportedScheme(const std::string &url);

	virtual ~WebIpcUnsupportedScheme()
	{
	}
};

/* the user name and password a site asks for, sent as one text split at m_userLength */
class WebIpcHttpAuth : public WebIpcMessage {
public:
	WebIpcHttpAuth(const std::string &siteUrl, const std::string &message,
	const std::string &user, const std::string &password);

	virtual ~WebIpcHttpAuth()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;
	virtual void Read(const WebIpcPacket *packet);

	std::string m_siteUrl;
	std::string m_message;
	std::string m_user;
	std::string m_password;
	int m_userLength;
	bool m_accepted;
};

class WebIpcNavigationWarning : public WebIpcIntMessage {
public:
	WebIpcNavigationWarning(int warningType);

	virtual ~WebIpcNavigationWarning()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;
	virtual void Read(const WebIpcPacket *packet);

	bool m_accepted;
};

/* a certificate that failed, and whether the user goes on */
class WebIpcCertificateVerify : public WebIpcMessage {
public:
	WebIpcCertificateVerify(int error, const std::string &subject,
	const std::string &issuer, float notBefore, float notAfter, const std::string &url);

	virtual ~WebIpcCertificateVerify()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;
	virtual void Read(const WebIpcPacket *packet);

	int m_error;
	std::string m_subject;
	std::string m_issuer;
	float m_notBefore;
	float m_notAfter;
	std::string m_url;
	bool m_accepted;
};

class WebIpcPageCreated : public WebIpcStringMessage {
public:
	WebIpcPageCreated(const std::string &workDir);

	virtual ~WebIpcPageCreated()
	{
	}
};

class WebIpcCursorPosition : public WebIpcIntPairMessage {
public:
	WebIpcCursorPosition(int x, int y);

	virtual ~WebIpcCursorPosition()
	{
	}
};

class WebIpcCursorType : public WebIpcIntMessage {
public:
	WebIpcCursorType(int type);

	virtual ~WebIpcCursorType()
	{
	}
};

class WebIpcKeyEvent : public WebIpcMessage {
public:
	WebIpcKeyEvent(bool handled, int keyType, int eventType);

	virtual ~WebIpcKeyEvent()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	bool m_handled;
	int m_keyType;
	int m_eventType;
};

class WebIpcGeolocationRequest : public WebIpcStringMessage {
public:
	WebIpcGeolocationRequest(const std::string &origin);

	virtual ~WebIpcGeolocationRequest()
	{
	}
};

class WebIpcGeolocationCancel : public WebIpcStringMessage {
public:
	WebIpcGeolocationCancel(const std::string &origin);

	virtual ~WebIpcGeolocationCancel()
	{
	}
};

class WebIpcGeolocationPermission : public WebIpcMessage {
public:
	WebIpcGeolocationPermission(const WebIpcPacket *packet);

	virtual ~WebIpcGeolocationPermission()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	std::string m_origin;
	int m_allowed;
};

class WebIpcGeolocationPosition : public WebIpcMessage {
public:
	WebIpcGeolocationPosition(const WebIpcPacket *packet);

	virtual ~WebIpcGeolocationPosition()
	{
	}

	virtual void Write(WebIpcPacket *packet) const;

	WebKit::WebViewGeolocationPosition m_position;
};

}

#endif
