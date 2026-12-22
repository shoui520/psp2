/*
 * The IPC messages' constructors and their fields' places in a packet (web_ipc_message.h).
 */

#include "web_ipc_message.h"

namespace BG {

/* the text into the packet's, cut to its size */
static inline void CopyText(char *text, const std::string &value)
{
	if (text != NULL)
		strncpy(text, value.c_str(),
			value.length() < WEB_IPC_TEXT_SIZE ? value.length() : WEB_IPC_TEXT_SIZE);
}

void WebIpcIntMessage::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_value;
}

WebIpcIntMessage::WebIpcIntMessage(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_value(packet->m_int[0])
{
}

void WebIpcIntPairMessage::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_first;
	packet->m_int[1] = m_second;
}

WebIpcIntPairMessage::WebIpcIntPairMessage(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_first(packet->m_int[0]), m_second(packet->m_int[1])
{
}

void WebIpcLoadProgress::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_float[0] = m_value;
}

void WebIpcBoolMessage::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_bool[0] = m_value;
}

WebIpcBoolMessage::WebIpcBoolMessage(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_value(packet->m_bool[0])
{
}

void WebIpcStringMessage::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_value);
}

WebIpcStringMessage::WebIpcStringMessage(int type, const std::string &value)
	: WebIpcMessage(type), m_value(value)
{
}

WebIpcStringMessage::WebIpcStringMessage(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_value(packet->m_text[0])
{
}

WebIpcPointMessage::WebIpcPointMessage(const WebIpcPacket *packet)
	: WebIpcIntPairMessage(packet)
{
}

WebIpcCreatePage::WebIpcCreatePage(int width, int height, const void *param, int paramSize,
	bool secure)
	: WebIpcMessage(WEB_IPC_CREATE_PAGE), m_width(width), m_height(height), m_param(NULL),
	  m_paramSize(0), m_secure(secure)
{
	if (param != NULL && paramSize != 0 && paramSize <= WEB_IPC_DATA_SIZE) {
		m_param = new char[paramSize];
		m_paramSize = paramSize;
		memcpy(m_param, param, paramSize);
	}
}

WebIpcCreatePage::WebIpcCreatePage(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_width(packet->m_int[0]), m_height(packet->m_int[1]),
	  m_param(NULL), m_paramSize(0), m_secure(packet->m_bool[0])
{
	int size = packet->m_dataSize;

	if (packet->m_data != NULL && size != 0 && size <= WEB_IPC_DATA_SIZE) {
		m_param = new char[size];
		m_paramSize = size;
		memcpy(m_param, packet->m_data, size);
	}
}

WebIpcCreatePage::~WebIpcCreatePage()
{
	if (m_param != NULL) {
		delete[] (char *)m_param;
		m_param = NULL;
	}
}

void WebIpcCreatePage::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_width;
	packet->m_int[1] = m_height;
	packet->m_bool[0] = m_secure;
	if (m_param != NULL) {
		memcpy(packet->m_data, m_param, m_paramSize);
		packet->m_dataSize = m_paramSize;
	}
}

WebIpcSelectItem::WebIpcSelectItem(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_index(packet->m_int[0]), m_close(packet->m_bool[0])
{
}

void WebIpcSelectItem::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_index;
	packet->m_bool[0] = m_close;
}

WebIpcSetCookies::WebIpcSetCookies(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_url(packet->m_text[0]), m_cookie(packet->m_text[1])
{
}

void WebIpcSetCookies::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_url);
	CopyText(packet->m_text[1], m_cookie);
}

WebIpcSetComposition::WebIpcSetComposition(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_text(packet->m_text[0]), m_caret(packet->m_int[0])
{
}

void WebIpcSetComposition::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_caret;
	CopyText(packet->m_text[0], m_text);
}

WebIpcConfirmComposition::WebIpcConfirmComposition(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_text(packet->m_text[0]), m_caret(packet->m_int[0])
{
}

void WebIpcConfirmComposition::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_caret;
	CopyText(packet->m_text[0], m_text);
}

WebIpcTouch::WebIpcTouch(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_x(packet->m_int[0]), m_y(packet->m_int[1]),
	  m_action(packet->m_int[2]), m_port(packet->m_int[3])
{
}

void WebIpcTouch::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_x;
	packet->m_int[1] = m_y;
	packet->m_int[2] = m_action;
	packet->m_int[3] = m_port;
}

WebIpcHitTest::WebIpcHitTest(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_x(packet->m_int[0]), m_y(packet->m_int[1]),
	  m_button(packet->m_int[2])
{
}

void WebIpcHitTest::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_x;
	packet->m_int[1] = m_y;
	packet->m_int[2] = m_button;
}

WebIpcKey::WebIpcKey(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_keycode(packet->m_int[0]), m_ime(packet->m_bool[0])
{
}

void WebIpcKey::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_keycode;
	packet->m_bool[0] = m_ime;
}

WebIpcUploadFile::WebIpcUploadFile(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_path(packet->m_text[0]), m_name(packet->m_text[1])
{
}

void WebIpcUploadFile::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_path);
	CopyText(packet->m_text[1], m_name);
}

WebIpcSetClipRect::WebIpcSetClipRect(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_x(packet->m_int[0]), m_y(packet->m_int[1]),
	  m_width(packet->m_int[2]), m_height(packet->m_int[3]),
	  m_pending(packet->m_bool[0])
{
}

void WebIpcSetClipRect::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_x;
	packet->m_int[1] = m_y;
	packet->m_int[2] = m_width;
	packet->m_int[3] = m_height;
	packet->m_bool[0] = m_pending;
}

WebIpcDrawRect::WebIpcDrawRect(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_x(packet->m_int[0]), m_y(packet->m_int[1]),
	  m_width(packet->m_int[2]), m_height(packet->m_int[3]), m_data(NULL)
{
	SceUInt32 size = packet->m_dataSize;
	const void *data = packet->m_data;

	size = size < WEB_IPC_DATA_SIZE ? size : WEB_IPC_DATA_SIZE;
	m_size = size;
	if (data != NULL && size != 0) {
		m_data = new char[size];
		memcpy(m_data, data, size);
	}
}

WebIpcDrawRect::~WebIpcDrawRect()
{
	if (m_data != NULL)
		delete[] (char *)m_data;
}

void WebIpcDrawRect::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_x;
	packet->m_int[1] = m_y;
	packet->m_int[2] = m_width;
	packet->m_int[3] = m_height;
	if (m_size != 0 && m_data != NULL) {
		memcpy(packet->m_data, m_data, m_size);
		packet->m_dataSize = m_size;
	}
}

WebIpcLoadData::WebIpcLoadData(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_data(packet->m_text[0]), m_url(packet->m_text[1]),
	  m_type(packet->m_text[2]), m_flag(packet->m_bool[0])
{
}

void WebIpcLoadData::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_data);
	CopyText(packet->m_text[1], m_url);
	CopyText(packet->m_text[2], m_type);
	packet->m_bool[0] = m_flag;
}

WebIpcSetUserAgent::WebIpcSetUserAgent(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_mode(packet->m_int[0]), m_text(packet->m_text[0])
{
}

void WebIpcSetUserAgent::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_text);
	packet->m_int[0] = m_mode;
}

WebIpcSetTitle::WebIpcSetTitle(const std::string &title)
	: WebIpcStringMessage(WEB_IPC_SET_TITLE, title)
{
}

WebIpcSetUrl::WebIpcSetUrl(const std::string &url)
	: WebIpcStringMessage(WEB_IPC_SET_URL, url)
{
}

WebIpcPopupMenu::WebIpcPopupMenu(int itemCount, int selectedItem, bool multiple)
	: WebIpcMessage(WEB_IPC_POPUP_MENU), m_itemCount(itemCount),
	  m_selectedItem(selectedItem), m_multiple(multiple)
{
}

void WebIpcPopupMenu::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_itemCount;
	packet->m_int[1] = m_selectedItem;
	packet->m_bool[0] = m_multiple;
}

WebIpcPopupMenuItem::WebIpcPopupMenuItem(const std::string &text, bool selected, bool enabled)
	: WebIpcMessage(WEB_IPC_POPUP_MENU_ITEM), m_text(text), m_selected(selected),
	  m_enabled(enabled)
{
}

void WebIpcPopupMenuItem::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_text);
	packet->m_bool[0] = m_selected;
	packet->m_bool[1] = m_enabled;
}

WebIpcLoadSecure::WebIpcLoadSecure(int status)
	: WebIpcIntMessage(WEB_IPC_LOAD_SECURE, status)
{
}

WebIpcLoadProgress::WebIpcLoadProgress(float progress)
	: WebIpcMessage(WEB_IPC_LOAD_PROGRESS), m_value(progress)
{
}

WebIpcLoadFailed::WebIpcLoadFailed(int error, bool internal, const std::string &url,
	const std::string &description)
	: WebIpcMessage(WEB_IPC_LOAD_FAILED), m_error(error), m_internal(internal), m_url(url),
	  m_description(description)
{
}

void WebIpcLoadFailed::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_error;
	packet->m_bool[0] = m_internal;
	CopyText(packet->m_text[0], m_url);
	CopyText(packet->m_text[1], m_description);
}

WebIpcAlert::WebIpcAlert(const std::string &text)
	: WebIpcStringMessage(WEB_IPC_ALERT, text)
{
}

WebIpcConfirm::WebIpcConfirm(const std::string &text)
	: WebIpcStringMessage(WEB_IPC_CONFIRM, text), m_accepted(false)
{
}

void WebIpcConfirm::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_value);
	packet->m_bool[0] = m_accepted;
}

void WebIpcConfirm::Read(const WebIpcPacket *packet)
{
	m_accepted = packet->m_bool[0];
}

WebIpcPrompt::WebIpcPrompt(const std::string &text, const std::string &defaultText,
	const std::string &result)
	: WebIpcMessage(WEB_IPC_PROMPT), m_text(text), m_defaultText(defaultText),
	  m_result(result), m_accepted(false)
{
}

void WebIpcPrompt::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_text);
	CopyText(packet->m_text[1], m_defaultText);
	CopyText(packet->m_text[2], m_result);
	packet->m_bool[0] = m_accepted;
}

void WebIpcPrompt::Read(const WebIpcPacket *packet)
{
	m_result = packet->m_text[2];
	m_accepted = packet->m_bool[0];
}

WebIpcFocusText::WebIpcFocusText(const std::string &title, const std::string &text, int x, int y,
	int width, int height, bool multiple)
	: WebIpcMessage(WEB_IPC_FOCUS_TEXT), m_x(x), m_y(y), m_width(width), m_height(height),
	  m_title(title), m_text(text), m_multiple(multiple)
{
}

void WebIpcFocusText::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_x;
	packet->m_int[1] = m_y;
	packet->m_int[2] = m_width;
	packet->m_int[3] = m_height;
	CopyText(packet->m_text[0], m_title);
	CopyText(packet->m_text[1], m_text);
	packet->m_bool[0] = m_multiple;
}

WebIpcContentsSize::WebIpcContentsSize(int width, int height)
	: WebIpcIntPairMessage(WEB_IPC_CONTENTS_SIZE, width, height)
{
}

WebIpcViewport::WebIpcViewport(float initialScale, float maximumScale, float minimumScale,
	bool userScalable)
	: WebIpcMessage(WEB_IPC_VIEWPORT), m_initialScale(initialScale),
	  m_maximumScale(maximumScale), m_minimumScale(minimumScale),
	  m_userScalable(userScalable)
{
}

void WebIpcViewport::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_float[0] = m_initialScale;
	packet->m_float[1] = m_maximumScale;
	packet->m_float[2] = m_minimumScale;
	packet->m_bool[0] = m_userScalable;
}

WebIpcHistory::WebIpcHistory(int canGoBack, int canGoForward)
	: WebIpcIntPairMessage(WEB_IPC_HISTORY, canGoBack, canGoForward)
{
}

WebIpcCompositionSelection::WebIpcCompositionSelection(int start, int end)
	: WebIpcIntPairMessage(WEB_IPC_COMPOSITION_SELECTION, start, end)
{
}

WebIpcDownloadStart::WebIpcDownloadStart(const std::string &url, const std::string &mimeType)
	: WebIpcMessage(WEB_IPC_DOWNLOAD_START), m_url(url), m_mimeType(mimeType)
{
}

void WebIpcDownloadStart::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_url);
	CopyText(packet->m_text[1], m_mimeType);
}

WebIpcHitTestResult::WebIpcHitTestResult(const std::string &linkUrl, const std::string &imageUrl,
	int type, bool show, bool elementForm, const WebIpcHitResult &result)
	: WebIpcMessage(WEB_IPC_HIT_TEST_RESULT), m_linkUrl(linkUrl), m_imageUrl(imageUrl),
	  m_type(type), m_show(show), m_elementForm(elementForm), m_result(result)
{
}

void WebIpcHitTestResult::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_linkUrl);
	CopyText(packet->m_text[1], m_imageUrl);
	packet->m_int[0] = m_type;
	packet->m_bool[0] = m_show;
	packet->m_bool[1] = m_elementForm;
	memcpy(packet->m_data, &m_result, sizeof(m_result));
	packet->m_dataSize = sizeof(m_result);
}

WebIpcDefaultPrevented::WebIpcDefaultPrevented(bool prevented)
	: WebIpcBoolMessage(WEB_IPC_DEFAULT_PREVENTED, prevented)
{
}

WebIpcScrollRequested::WebIpcScrollRequested(int x, int y)
	: WebIpcIntPairMessage(WEB_IPC_SCROLL_REQUESTED, x, y)
{
}

WebIpcImageStart::WebIpcImageStart(const std::string &url, int size)
	: WebIpcMessage(WEB_IPC_IMAGE_START), m_url(url), m_size(size)
{
}

void WebIpcImageStart::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_url);
	packet->m_int[0] = m_size;
}

WebIpcImageData::WebIpcImageData(const void *data, SceUInt32 size)
	: WebIpcMessage(WEB_IPC_IMAGE_DATA), m_dataSize(size)
{
	if (size <= sizeof(m_data))
		memcpy(m_data, data, size);
}

void WebIpcImageData::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	if (m_dataSize != 0) {
		memcpy(packet->m_data, m_data, m_dataSize);
		packet->m_dataSize = m_dataSize;
	}
}

WebIpcImageEnd::WebIpcImageEnd(bool finished)
	: WebIpcBoolMessage(WEB_IPC_IMAGE_END, finished)
{
}

WebIpcCreateWindow::WebIpcCreateWindow(const std::string &url, int width, int height, bool script)
	: WebIpcCreatePage(width, height, NULL, 0, false), m_url(url), m_script(script), m_viewId(-1)
{
	m_type = WEB_IPC_CREATE_WINDOW;
}

void WebIpcCreateWindow::Write(WebIpcPacket *packet) const
{
	WebIpcCreatePage::Write(packet);
	CopyText(packet->m_text[0], m_url);
	packet->m_bool[1] = m_script;
	packet->m_int[2] = m_viewId;
}

void WebIpcCreateWindow::Read(const WebIpcPacket *packet)
{
	int size = packet->m_dataSize;

	if (packet->m_data != NULL && size != 0 && size <= WEB_IPC_DATA_SIZE) {
		if (m_param != NULL) {
			delete[] (char *)m_param;
			m_param = NULL;
		}
		m_param = new char[size];
		m_paramSize = size;
		memcpy(m_param, packet->m_data, size);
	}
	m_viewId = packet->m_int[2];
	m_width = packet->m_int[0];
	m_height = packet->m_int[1];
}

WebIpcNavigationConfirm::WebIpcNavigationConfirm(const std::string &url, int navigationType)
	: WebIpcMessage(WEB_IPC_NAVIGATION_CONFIRM), m_url(url),
	  m_navigationType(navigationType), m_accepted(false)
{
}

void WebIpcNavigationConfirm::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_url);
	packet->m_int[0] = m_navigationType;
	packet->m_bool[0] = m_accepted;
}

void WebIpcNavigationConfirm::Read(const WebIpcPacket *packet)
{
	m_accepted = packet->m_bool[0];
}

WebIpcUnsupportedScheme::WebIpcUnsupportedScheme(const std::string &url)
	: WebIpcStringMessage(WEB_IPC_UNSUPPORTED_SCHEME, url)
{
}

WebIpcHttpAuth::WebIpcHttpAuth(const std::string &siteUrl, const std::string &message,
	const std::string &user, const std::string &password)
	: WebIpcMessage(WEB_IPC_HTTP_AUTH), m_siteUrl(siteUrl), m_message(message),
	  m_user(user), m_password(password), m_userLength(user.length())
{
}

void WebIpcHttpAuth::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	CopyText(packet->m_text[0], m_siteUrl);
	CopyText(packet->m_text[1], m_message);

	std::string credentials = m_user + m_password;

	CopyText(packet->m_text[2], credentials);
	packet->m_int[0] = m_userLength;
	packet->m_bool[0] = m_accepted;
}

void WebIpcHttpAuth::Read(const WebIpcPacket *packet)
{
	std::string credentials(packet->m_text[2]);

	m_userLength = packet->m_int[0];
	m_user = credentials.substr(0, m_userLength);
	m_password = credentials.substr(m_userLength, credentials.length());
	m_accepted = packet->m_bool[0];
}

WebIpcNavigationWarning::WebIpcNavigationWarning(int warningType)
	: WebIpcIntMessage(WEB_IPC_NAVIGATION_WARNING, warningType), m_accepted(false)
{
}

void WebIpcNavigationWarning::Read(const WebIpcPacket *packet)
{
	m_accepted = packet->m_bool[0];
}

void WebIpcNavigationWarning::Write(WebIpcPacket *packet) const
{
	WebIpcIntMessage::Write(packet);
	packet->m_bool[0] = m_accepted;
}

WebIpcCertificateVerify::WebIpcCertificateVerify(int error, const std::string &subject,
	const std::string &issuer, float notBefore, float notAfter, const std::string &url)
	: WebIpcMessage(WEB_IPC_CERTIFICATE_VERIFY), m_error(error), m_subject(subject),
	  m_issuer(issuer), m_notBefore(notBefore), m_notAfter(notAfter), m_url(url),
	  m_accepted(false)
{
}

void WebIpcCertificateVerify::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_int[0] = m_error;
	CopyText(packet->m_text[0], m_subject);
	CopyText(packet->m_text[1], m_issuer);
	packet->m_float[0] = m_notBefore;
	packet->m_float[1] = m_notAfter;
	CopyText(packet->m_text[2], m_url);
	packet->m_bool[0] = m_accepted;
}

void WebIpcCertificateVerify::Read(const WebIpcPacket *packet)
{
	m_accepted = packet->m_bool[0];
}

WebIpcPageCreated::WebIpcPageCreated(const std::string &workDir)
	: WebIpcStringMessage(WEB_IPC_PAGE_CREATED, workDir)
{
}

WebIpcCursorPosition::WebIpcCursorPosition(int x, int y)
	: WebIpcIntPairMessage(WEB_IPC_CURSOR_POSITION, x, y)
{
}

WebIpcCursorType::WebIpcCursorType(int type)
	: WebIpcIntMessage(WEB_IPC_CURSOR_TYPE, type)
{
}

WebIpcKeyEvent::WebIpcKeyEvent(bool handled, int keyType, int eventType)
	: WebIpcMessage(WEB_IPC_KEY_EVENT), m_handled(handled), m_keyType(keyType),
	  m_eventType(eventType)
{
}

void WebIpcKeyEvent::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_bool[0] = m_handled;
	packet->m_int[0] = m_keyType;
	packet->m_int[1] = m_eventType;
}

WebIpcGeolocationRequest::WebIpcGeolocationRequest(const std::string &origin)
	: WebIpcStringMessage(WEB_IPC_GEOLOCATION_REQUEST, origin)
{
}

WebIpcGeolocationCancel::WebIpcGeolocationCancel(const std::string &origin)
	: WebIpcStringMessage(WEB_IPC_GEOLOCATION_CANCEL, origin)
{
}

WebIpcGeolocationPermission::WebIpcGeolocationPermission(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type), m_origin(packet->m_text[0]),
	  m_allowed(packet->m_bool[0])
{
}

void WebIpcGeolocationPermission::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	packet->m_bool[0] = m_allowed != 0;
	CopyText(packet->m_text[0], m_origin);
}

WebIpcGeolocationPosition::WebIpcGeolocationPosition(const WebIpcPacket *packet)
	: WebIpcMessage(packet->m_type)
{
	if (packet->m_dataSize == sizeof(m_position) && packet->m_data != NULL)
		memcpy(&m_position, packet->m_data, sizeof(m_position));
}

void WebIpcGeolocationPosition::Write(WebIpcPacket *packet) const
{
	WebIpcMessage::Write(packet);
	memcpy(packet->m_data, &m_position, sizeof(m_position));
	packet->m_dataSize = sizeof(m_position);
}

}
