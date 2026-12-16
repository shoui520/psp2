#ifndef MANX_LOAD_TYPES_H
#define MANX_LOAD_TYPES_H

#define WebKitError "WebKitError"

enum LoadErrorCode {
	LOAD_ERROR_CANCELLED = 0,
	LOAD_ERROR_BLOCKED = 1,
	LOAD_ERROR_CANNOT_SHOW_URL = 2,
	LOAD_ERROR_INTERRUPTED_FOR_POLICY_CHANGE = 3,
	LOAD_ERROR_CANNOT_SHOW_MIME_TYPE = 4,
	LOAD_ERROR_FILE_DOES_NOT_EXIST = 5,
	LOAD_ERROR_PLUGIN_WILL_HANDLE_LOAD = 6,
};

enum NavigationWarningEventType {
	NAVIGATION_WARNING_EVENT_TYPE_POSTING_FROM_CACHE = 0,
	NAVIGATION_WARNING_EVENT_TYPE_LEAVING_SECURE_SITE_AT_REDIRECTION = 1,
};

namespace Manx {

enum LoadSecurityStatus {
	LoadSecurityNone = 0,
	LoadSecurityNonSecured = 1,
	LoadSecuritySecured = 2,
	LoadSecurityMixed = 3,
};

} // namespace Manx

#endif /* MANX_LOAD_TYPES_H */
