/*
 * SceLibHttp requests: creating and deleting them, aborting them, sending on their
 * connection and ending a response.
 */

#include <zlib.h>

#include "http_internal.h"

/* the connection a request talks on: its child connection (a proxy's tunnel) if it has one */
HttpConnection *_sceHttpRequestGetConnection(HttpRequest *req)
{
	if (req->childConnections != NULL)
		return req->childConnections;
	return req->connection;
}

/* the request's URL, from its connection's scheme, host and port and its own path */
char *_sceHttpRequestGetUrl(HttpRequest *req)
{
	SceHttpUriElement uri;
	HttpConnection *conn;
	SceSize require;
	char *url;

	sceClibMemset(&uri, 0, sizeof(uri));
	conn = _sceHttpRequestGetConnection(req);
	uri.scheme = conn->https == 0 ? "http" : "https";
	uri.hostname = conn->hostname;
	uri.port = conn->port;
	uri.path = req->path;
	uri.query = req->query;
	uri.fragment = req->fragment;
	if (sceHttpUriBuild(NULL, &require, 0, &uri, SCE_HTTP_URI_BUILD_WITH_ALL) >= 0) {
		url = _sceHttpMalloc(req->tmpl.allocator.malloc, require);
		if (url != NULL) {
			if (sceHttpUriBuild(url, NULL, require, &uri, SCE_HTTP_URI_BUILD_WITH_ALL) >= 0)
				return url;
			_sceHttpFree(req->tmpl.allocator.free, url);
		}
	}
	return NULL;
}

void _sceHttpRequestResetResponseHeader(HttpRequest *req)
{
	req->responseHeaderLen = 0;
	req->responseHeaderState = 0;
	req->responseHeaderPos = 0;
}

/*
 * A request on conn, with conn's settings: its path swept, its own copies of query and
 * fragment, and username and password as its credentials when both are given.
 */
int _sceHttpRequestCreate(HttpConnection *conn, int method, const char *path, const char *query,
			  const char *fragment, const char *username, const char *password,
			  SceULong64 contentLength)
{
	char *user = NULL;
	char *pass = NULL;
	void (*freeFunc)(void *ptr) = conn->tmpl.allocator.free;
	char *queryCopy = NULL;
	char *fragmentCopy = NULL;
	char *pathCopy;
	HttpRequest *req;
	SceSize len;
	int ret;

	if (path == NULL)
		return SCE_HTTP_ERROR_INVALID_VALUE;
	if (method != SCE_HTTP_METHOD_GET && method != SCE_HTTP_METHOD_HEAD &&
	    method != SCE_HTTP_METHOD_POST)
		return SCE_HTTP_ERROR_UNKNOWN_METHOD;
	if (_sceHttpStrHasLineBreak(path) == 1 ||
	    (query != NULL && _sceHttpStrHasLineBreak(query) == 1) ||
	    (fragment != NULL && _sceHttpStrHasLineBreak(fragment) == 1) ||
	    (username != NULL && _sceHttpStrHasLineBreak(username) == 1) ||
	    (password != NULL && _sceHttpStrHasLineBreak(password) == 1))
		return SCE_HTTP_ERROR_INVALID_VALUE;

	len = sceClibStrnlen(path, 0x3fff) + 1;
	pathCopy = _sceHttpMalloc(conn->tmpl.allocator.malloc, len);
	if (pathCopy == NULL) {
		ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
		goto out;
	}
	ret = sceHttpUriSweepPath(pathCopy, path, len);
	if (ret < 0)
		goto out;
	if (query != NULL) {
		len = sceClibStrnlen(query, 0x3fff);
		queryCopy = _sceHttpMalloc(conn->tmpl.allocator.malloc, len + 1);
		if (queryCopy == NULL) {
			ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibStrncpy(queryCopy, query, len);
		queryCopy[len] = '\0';
	}
	if (fragment != NULL) {
		len = sceClibStrnlen(fragment, 0x3fff);
		fragmentCopy = _sceHttpMalloc(conn->tmpl.allocator.malloc, len + 1);
		if (fragmentCopy == NULL) {
			ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibStrncpy(fragmentCopy, fragment, len);
		fragmentCopy[len] = '\0';
	}
	if (username != NULL && password != NULL) {
		len = sceClibStrnlen(username, SCE_HTTP_USERNAME_MAX_SIZE) + 1;
		user = _sceHttpMalloc(conn->tmpl.allocator.malloc, len);
		if (user == NULL) {
			ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibStrlcpy(user, username, len);
		len = sceClibStrnlen(password, SCE_HTTP_PASSWORD_MAX_SIZE) + 1;
		pass = _sceHttpMalloc(conn->tmpl.allocator.malloc, len);
		if (pass == NULL) {
			ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
			goto out;
		}
		sceClibStrlcpy(pass, password, len);
	}

	req = _sceHttpMalloc(conn->tmpl.allocator.malloc, sizeof(*req));
	if (req == NULL) {
		ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
		goto fail;
	}
	sceClibMemset(req, 0, sizeof(*req));
	ret = sceKernelCreateLwMutex(&req->lock, "SceMtpHttp", SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE,
				     0, NULL);
	if (ret < 0)
		goto fail;
	ret = _sceHttpTemplateCopy(&conn->tmpl, &req->tmpl);
	if (ret < 0)
		goto fail;
	req->state = 0;
	req->method = method;
	req->path = pathCopy;
	req->query = queryCopy;
	req->fragment = fragmentCopy;
	if ((username != NULL && sceClibStrnlen(username, SCE_HTTP_USERNAME_MAX_SIZE) != 0) ||
	    (password != NULL && sceClibStrnlen(password, SCE_HTTP_PASSWORD_MAX_SIZE) != 0)) {
		if (req->tmpl.username != NULL)
			_sceHttpFree(req->tmpl.freeObject, req->tmpl.username);
		if (req->tmpl.password != NULL)
			_sceHttpFree(req->tmpl.freeObject, req->tmpl.password);
		req->tmpl.username = user;
		req->tmpl.password = pass;
		user = NULL;
		pass = NULL;
	} else {
		if (user != NULL) {
			_sceHttpFree(freeFunc, user);
			user = NULL;
		}
		if (pass != NULL) {
			_sceHttpFree(freeFunc, pass);
			pass = NULL;
		}
	}
	req->connection = conn;
	req->contentLength = contentLength;
	req->responseHeader = _sceHttpMalloc(req->tmpl.allocator.malloc, 1500);
	if (req->responseHeader == NULL) {
		ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
		goto fail;
	}
	req->responseHeaderSize = 1500;
	sceClibMemset(req->responseHeader, 0, 1500);
	req->extra = (HttpRequestExtra *)-1;
	req->icmSock = -1;
	req->authCache = NULL;
	req->proxyAuthCache = NULL;
	req->responseHeaderState = 0;
	req->responseHeaderPos = 0;
	req->url = _sceHttpRequestGetUrl(req);
	if (req->url == NULL) {
		ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
		goto fail;
	}
	ret = _sceHttpObjectRegister(&req->object, HTTP_OBJECT_REQUEST);
	if (ret >= 0)
		return ret;

fail:
	if (req != NULL) {
		if (req->responseHeader != NULL)
			_sceHttpFree(freeFunc, req->responseHeader);
		_sceHttpHeaderFree(req->tmpl.headers);
		_sceHttpFree(freeFunc, req);
	}
out:
	if (pathCopy != NULL)
		_sceHttpFree(freeFunc, pathCopy);
	if (queryCopy != NULL)
		_sceHttpFree(freeFunc, queryCopy);
	if (fragmentCopy != NULL)
		_sceHttpFree(freeFunc, fragmentCopy);
	if (user != NULL)
		_sceHttpFree(freeFunc, user);
	if (pass != NULL)
		_sceHttpFree(freeFunc, pass);
	return ret;
}

int _sceHttpCreateRequestWithURL(int connId, int method, const char *url,
				 SceULong64 contentLength)
{
	SceHttpUriElement uri;
	HttpConnection *conn = NULL;
	void (*freeFunc)(void *ptr);
	SceSize require;
	void *pool;
	int ret;

	sceClibMemset(&uri, 0, sizeof(uri));
	ret = _sceHttpGetConnection(&conn, connId);
	if (ret >= 0) {
		freeFunc = conn->tmpl.allocator.free;
		ret = sceHttpUriParse(NULL, url, NULL, &require, 0);
		if (ret >= 0) {
			pool = _sceHttpMalloc(conn->tmpl.allocator.malloc, require);
			ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
			if (pool != NULL) {
				sceHttpUriParse(&uri, url, pool, NULL, require);
				ret = _sceHttpRequestCreate(conn, method, uri.path, uri.query,
							    uri.fragment, uri.username, uri.password,
							    contentLength);
				_sceHttpFree(freeFunc, pool);
			}
		}
	}
	if (ret < 0 && conn != NULL)
		_sceHttpConnectionRelease(conn);
	return ret;
}

/* takes a non-blocking request's socket, resolver and ICM socket off its epoll handle */
__attribute__((noinline))
int _sceHttpRequestAbortNonblock(HttpRequest *req)
{
	HttpConnection *conn;
	int ret = 0;

	if (req->tmpl.nonblock == 1) {
		conn = req->connection;
		if (conn->sock != -1 && _sceHttpConnectionIsOwner(conn, &req->object.id) &&
		    _sceHttpConnectionIsActive(req->connection))
			ret = _sceHttpRequestEpollRemove(req, HTTP_EPOLL_SOCKET);
		if (req->connection->resolverId != -1)
			ret = _sceHttpRequestEpollRemove(req, HTTP_EPOLL_RESOLVER);
		if (req->icmSock != -1)
			return _sceHttpRequestEpollRemove(req, HTTP_EPOLL_ICM);
	}
	return ret;
}

int _sceHttpDeleteRequest(int reqId)
{
	HttpConnection *conn;
	HttpRequest *req;
	int ret, err;

	ret = _sceHttpTakeObject((HttpObject **)&req, reqId, HTTP_OBJECT_REQUEST);
	if (ret < 0)
		return ret;
	ret = _sceHttpRequestAbortNonblock(req);
	conn = req->connection;
	if (ret < 0)
		ret = 0;
	if ((req->state > 0 && req->state < 18) || req->state == 19) {
		_sceHttpRequestIcmClose(req);
		ret = _sceHttpConnectionLock(conn, &req->object.id, 0, &req->tmpl.connectTimeout);
		if (ret < 0)
			goto release;
		_sceHttpRequestResolverAbort(req);
		_sceHttpRequestResolverDestroy(req);
		if (conn != NULL)
			_sceHttpConnectionShutdown(conn);
		_sceHttpConnectionUnlock(conn);
		ret = 0;
	}
	err = _sceHttpRequestRelease(req);
	if (err < 0)
		return err;
	if (ret == 0 && conn != NULL)
		_sceHttpConnectionRelease(conn);
	return ret;

release:
	err = _sceHttpRequestRelease(req);
	if (err < 0)
		ret = err;
	return ret;
}

/*
 * Aborts a request once: its ICM socket while it has not connected yet, else its resolver
 * or, when force is set or the request is still under way, its connection.
 */
int _sceHttpAbortRequest(int reqId, SceBool force)
{
	HttpRequest *req = NULL;
	HttpConnection *conn;
	SceBool aborted;
	SceUInt32 state;
	int owner;
	int ret;

	ret = _sceHttpGetRequest(&req, reqId);
	if (ret < 0)
		goto out;
	ret = _sceHttpLock(0);
	if (ret < 0)
		goto out;
	aborted = 1;
	if (req->aborted == 1) {
		ret = 0;
	} else {
		req->aborted = 1;
		aborted = 0;
	}
	_sceHttpUnlock(0);
	if (aborted)
		goto out;
	if (req->state <= 2 && req->icmSock != -1) {
		ret = _sceHttpRequestIcmAbort(req);
		if (ret < 0)
			goto out;
		goto done;
	}
	conn = _sceHttpRequestGetConnection(req);
	ret = _sceHttpLock(0);
	if (ret < 0)
		goto out;
	state = conn->state;
	owner = conn->owner;
	_sceHttpUnlock(0);
	if (owner != reqId)
		goto done;
	if (state == 1) {
		ret = _sceHttpRequestResolverAbort(req);
		if (ret < 0) {
			_sceHttpConnectionAbort(conn);
			goto out;
		}
		goto done;
	}
	if (force != 1 && (state == 0 || req->state == 18 || req->state == 19))
		goto done;
	ret = _sceHttpConnectionAbort(conn);
	if (ret < 0)
		goto out;
done:
	ret = 0;
out:
	if (req != NULL)
		_sceHttpRequestRelease(req);
	return ret;
}

/*
 * Ends the response when its body is all read, or when close or end says so (state 18, or
 * 19 when failed), and lets go of the connection: closed unless it is kept alive.
 */
int _sceHttpRequestCompleteEx(HttpRequest *req, SceBool close, SceBool end, SceBool main,
			      SceBool failed)
{
	HttpConnection *conn, *first;
	int state = req->state;
	int ret = 0;

	if ((req->response.contentLengthKnown == 1 && req->gzipEncoded == 0 &&
	     req->receivedLength == req->response.contentLength) ||
	    (req->gzipEncoded == 1 && req->inflateFinished == 1) || close == 1 || end == 1) {
		req->response.chunked = 0;
		state = failed != 0 ? 19 : 18;
		req->state = state;
	}
	if (state != 18 && state != 19)
		return ret;
	if (main == 1)
		conn = req->connection;
	else
		conn = _sceHttpRequestGetConnection(req);
	if (conn->state == 7) {
		conn->state = 8;
		if (req->tmpl.nonblock == 1) {
			first = req->connection;
			if (conn == first) {
				first->tmpl.epoll = req->tmpl.epoll;
				ret = _sceHttpEpollModify(first, HTTP_EPOLL_CONNECTION,
							  SCE_NET_EPOLLIN);
				if (ret < 0)
					return ret;
			}
		}
	}
	if (conn->tmpl.keepAlive == 0 || req->response.close == 1 || close == 1) {
		if (req->tmpl.nonblock == 1) {
			ret = _sceHttpRequestEpollRemove(req, HTTP_EPOLL_SOCKET);
			if (ret < 0)
				return ret;
		}
		_sceHttpConnectionShutdown(conn);
	}
	return _sceHttpConnectionUnlock(conn);
}

int _sceHttpRequestComplete(HttpRequest *req, SceBool close, SceBool end)
{
	return _sceHttpRequestCompleteEx(req, close, end, 0, 0);
}

/*
 * Runs a request from its state until it waits or its response header is in: connects
 * (resolving, over SSL), sends the header and postData, reads the response header, and
 * starts again for an authentication or a redirect. A non-blocking request returns
 * SCE_HTTP_ERROR_EAGAIN where it would wait and is called again.
 */
int _sceHttpSendRequest(int reqId, const void *postData, SceSize size)
{
	HttpConnection *conn = NULL;
	HttpRequest *req = NULL;
	SceBool proxyError = 0;
	SceSize len, sent;
	int method;
	int ret;

	ret = _sceHttpGetRequest(&req, reqId);
	if (ret < 0)
		goto fail;
	ret = sceKernelLockLwMutex(&req->lock, 1, NULL);
	if (ret < 0)
		goto fail;
	for (;;) {
		conn = _sceHttpRequestGetConnection(req);
		switch (req->state) {
		case 0:
			ret = _sceHttpConnectionLock(conn, &req->object.id, req->tmpl.nonblock,
						     &req->tmpl.connectTimeout);
			if (ret < 0)
				goto fail;
			req->state = 2;
			/* fall through */
		case 2:
			if (conn->tmpl.autoProxyConf == 1) {
				ret = _sceHttpTemplateGetProxyConfig(req, &conn->tmpl);
				if (ret < 0)
					goto fail;
			}
			if (conn->tmpl.proxyEnabled == 1 && conn->tmpl.proxyAuthEnabled == 1) {
				ret = _sceHttpAuthAddProxyAuthorization(req);
				if (ret < 0)
					goto fail;
			}
			ret = _sceHttpAuthAddAuthorization(req);
			if (ret < 0)
				goto fail;
			ret = _sceHttpRequestRedirectFromCache(req);
			if (ret < 0)
				goto fail;
			conn = _sceHttpRequestGetConnection(req);
			if (!_sceHttpConnectionIsOwner(conn, &req->object.id)) {
				ret = _sceHttpConnectionLock(conn, &req->object.id, req->tmpl.nonblock,
							     &req->tmpl.connectTimeout);
				if (ret < 0)
					goto fail;
			}
			if (req->tmpl.cookieEnabled == 1)
				_sceHttpRequestAddCookieHeader(req);
			ret = _sceHttpRequestCreateHeader(&req->requestHeader, req);
			if (ret < 0)
				goto fail;
			req->requestHeaderSize = ret;
			conn->reused = 0;
			if (conn->state == 8) {
				if (_sceHttpConnectionIsConnected(conn)) {
					ret = _sceHttpSocketSetOptions(conn->sock, &req->tmpl);
					if (ret < 0) {
						_sceHttpConnectionShutdown(conn);
						req->lastError = ret;
						req->state = 19;
						goto fail;
					}
					if (req->tmpl.nonblock == 1) {
						ret = _sceHttpEpollModify(req, HTTP_EPOLL_SOCKET,
									  SCE_NET_EPOLLOUT);
						if (ret < 0)
							goto fail;
					}
					conn->reused = 1;
					req->state = 10;
				} else {
					_sceHttpConnectionShutdown(conn);
					req->state = 3;
				}
			} else {
				req->state = 3;
			}
			continue;
		case 3:
			ret = _sceHttpRequestResolve(req);
			if (ret < 0) {
				if (ret == SCE_HTTP_ERROR_EAGAIN)
					goto fail;
				goto connectFailed;
			}
			if (conn->tmpl.proxyEnabled == 1)
				conn->addr.sin_port = sceNetHtons(conn->tmpl.proxyPort);
			else
				conn->addr.sin_port = sceNetHtons(conn->port);
			ret = _sceHttpConnectionOpenSocket(conn);
			if (ret < 0)
				goto fail;
			ret = _sceHttpSocketSetOptions(conn->sock, &req->tmpl);
			if (ret < 0) {
				_sceHttpConnectionShutdown(conn);
				goto fail;
			}
			ret = _sceHttpLock(0);
			if (ret < 0)
				goto fail;
			if (req->aborted == 1)
				ret = SCE_HTTP_ERROR_ABORTED;
			_sceHttpUnlock(0);
			if (ret < 0)
				goto fail;
			req->state = 4;
			continue;
		case 4:
			ret = _sceHttpConnectionConnect(req);
			if (ret < 0) {
				if (ret != SCE_HTTP_ERROR_EAGAIN) {
connectFailed:
					_sceHttpConnectionShutdown(conn);
					proxyError = req->connection->tmpl.proxyEnabled == 1;
				}
				goto fail;
			}
			if (conn->https == 1) {
				if (conn->tmpl.proxyEnabled == 1)
					req->state = 5;
				else
					req->state = 8;
			} else {
				req->state = 10;
			}
			continue;
		case 5:
		case 6:
			req->state = 8;
			/* fall through */
		case 8:
			ret = _sceHttpsConnect(req, conn->sock);
			if (ret < 0)
				goto fail;
			req->state = 9;
			/* fall through */
		case 9:
			ret = _sceHttpsHandshake(req);
			if (ret < 0)
				goto fail;
			req->state = 10;
			continue;
		case 7:
			continue;
		case 10:
			conn->state = 7;
			len = req->requestHeaderSize - req->requestHeaderSent - 1;
			ret = _sceHttpConnectionSend(conn, req->requestHeader + req->requestHeaderSent,
						     len, 0, req->tmpl.nonblock);
			if (ret >= 0) {
				req->requestHeaderSent += ret;
				if (req->requestHeaderSent == req->requestHeaderSize - 1) {
					method = req->method;
					if ((method == SCE_HTTP_METHOD_POST || method == SCE_HTTP_METHOD_PUT ||
					     method == SCE_HTTP_METHOD_DELETE) && req->contentLength != 0)
						req->state = 11;
					else
						req->state = 13;
				}
				continue;
			}
			if (conn->reused != 1) {
				if (ret != SCE_HTTP_ERROR_EAGAIN) {
					_sceHttpConnectionShutdown(conn);
					req->state = 19;
				}
				goto fail;
			}
			goto resend;
		case 11:
			method = req->method;
			if (method != SCE_HTTP_METHOD_POST && method != SCE_HTTP_METHOD_PUT &&
			    method != SCE_HTTP_METHOD_DELETE) {
				ret = SCE_HTTP_ERROR_UNKNOWN_METHOD;
				goto fail;
			}
			req->postData = postData;
			req->postSize = size;
			req->postSent = 0;
			req->state = 12;
			/* fall through */
		case 12:
			if (req->postData == NULL || req->postSize == 0) {
				ret = SCE_HTTP_ERROR_INVALID_VALUE;
				goto out;
			}
			len = req->postSize;
			if (len > req->contentLength - req->sentLength) {
				len = req->contentLength - req->sentLength;
				req->postSize = len;
			}
			sent = req->postSent;
			do {
				ret = _sceHttpConnectionSend(conn, (const char *)req->postData + sent,
							     len - sent, 0, req->tmpl.nonblock);
				len = req->postSize;
				sent = req->postSent;
				if (ret > 0) {
					sent += ret;
					req->postSent = sent;
				}
			} while (sent < len && ret >= 0);
			if (ret >= 0) {
				req->sentLength += len;
				if (req->sentLength != req->contentLength) {
					req->state = 11;
					goto out;
				}
				req->state = 13;
				continue;
			}
			if (conn->reused != 1) {
				if (ret != SCE_HTTP_ERROR_EAGAIN)
					req->state = 19;
				goto fail;
			}
			goto resend;
		case 13:
			if (req->tmpl.nonblock == 1) {
				ret = _sceHttpEpollModify(req, HTTP_EPOLL_SOCKET, SCE_NET_EPOLLIN);
				if (ret < 0)
					goto fail;
			}
			req->state = 14;
			/* fall through */
		case 14:
			ret = _sceHttpRequestGetResponseHeader(req);
			if (ret < 0)
				goto fail;
			if (ret == 0) {
				if (conn->reused != 1) {
					ret = SCE_HTTP_ERROR_BAD_RESPONSE;
					goto fail;
				}
				goto resend;
			}
			req->state = 15;
			/* fall through */
		case 15:
			ret = _sceHttpAuthCheckResponse(req);
			if (ret == 1)
				goto restart;
			if (ret == SCE_HTTP_ERROR_UNKNOWN_AUTH_TYPE) {
				req->state = 17;
				continue;
			}
			if (ret < 0)
				goto fail;
			ret = _sceHttpRequestCheckRedirect(req);
			if (ret == 1) {
				req->state = 16;
				continue;
			}
			if (ret < 0)
				goto fail;
			if (req->method == SCE_HTTP_METHOD_HEAD ||
			    (req->response.contentLengthKnown != 0 &&
			     req->response.contentLength == 0)) {
				ret = _sceHttpRequestCompleteEx(req, 0, 1, 0, 0);
				if (ret >= 0)
					goto out;
				goto fail;
			}
			req->state = 17;
			goto out;
		case 17:
			goto out;
		case 16:
			ret = _sceHttpRequestFollowRedirect(req);
			if (ret < 0)
				goto fail;
			goto restart;
		case 18:
			ret = SCE_HTTP_ERROR_AFTER_SEND;
			goto fail;
		case 19:
		case 20:
			ret = req->lastError;
			if (ret < 0)
				goto fail;
			goto out;
		default:
			ret = SCE_HTTP_ERROR_BUSY;
			goto fail;
		}
		/* a kept-alive connection the server closed: the request again on a new one */
resend:
		_sceHttpRequestFreeHeader(req, &req->requestHeader);
		ret = _sceHttpRequestCompleteEx(req, 1, 1, 0, 0);
		if (ret < 0)
			goto fail;
		_sceHttpRequestRemoveAuthHeaders(req, 0, 1, 1);
		continue;
		/* authentication or a redirect: the request again from the start */
restart:
		_sceHttpRequestFreeHeader(req, &req->requestHeader);
		req->state = 0;
	}

fail:
	if (ret != SCE_HTTP_ERROR_EAGAIN && req != NULL) {
		req->state = 19;
		req->lastError = ret;
		if (req->connection->tmpl.proxyEnabled == 1 && proxyError)
			ret = SCE_HTTP_ERROR_PROXY;
		if (_sceHttpConnectionIsOwner(conn, &req->object.id)) {
			_sceHttpConnectionShutdown(conn);
			_sceHttpConnectionUnlock(conn);
		}
		if (req->requestHeader != NULL)
			_sceHttpRequestFreeHeader(req, &req->requestHeader);
	}
out:
	if (req != NULL) {
		if (conn != NULL)
			sceKernelUnlockLwMutex(&req->lock, 1);
		_sceHttpRequestRelease(req);
	}
	return ret;
}

/*
 * Reads up to len bytes of the body into buf, by chunks or as it comes, never past
 * Content-Length; closed is set when the server closed, end at the last chunk.
 */
int _sceHttpRequestReadBody(HttpRequest *req, char *buf, SceSize len, SceBool *closed,
			    SceBool *end)
{
	SceSize total = 0;
	SceSize n;
	int ret;

	*closed = 0;
	*end = 0;
	while (*closed == 0 && total < len && *end != 1) {
		if (req->response.contentLengthKnown != 0 &&
		    req->receivedLength >= req->response.contentLength)
			return total;
		n = len - total;
		if (req->response.contentLengthKnown == 1 &&
		    n > req->response.contentLength - req->receivedLength)
			n = req->response.contentLength - req->receivedLength;
		if (req->response.chunked == 1) {
			ret = _sceHttpRequestReadChunked(req, buf + total, n, 0, end, NULL);
			if (ret == 0 && *end == 0)
				*closed = 1;
		} else {
			ret = _sceHttpRecv(req, buf + total, n, 0);
			if (ret == 0)
				*closed = 1;
		}
		if (ret < 0) {
			if (ret == SCE_HTTP_ERROR_EAGAIN && total != 0)
				return total;
			return ret;
		}
		req->receivedLength += ret;
		total += ret;
	}
	return total;
}

/* frees a gzip body's input buffer and inflate stream */
#define HTTP_INFLATE_FREE(req)							\
	do {									\
		if ((req)->inflateBuffer != NULL) {				\
			_sceHttpFree((req)->tmpl.allocator.free, (req)->inflateBuffer); \
			(req)->inflateBuffer = NULL;				\
			(req)->inflateBufferSize = 0;				\
			(req)->inflateBufferLen = 0;				\
		}								\
		if ((req)->inflateStream != NULL) {				\
			inflateEnd((req)->inflateStream);			\
			_sceHttpFree((req)->tmpl.allocator.free, (req)->inflateStream); \
			(req)->inflateStream = NULL;				\
		}								\
	} while (0)

/*
 * Reads the response body into data: as it comes, or inflated when it is gzip encoded and
 * the template inflates it. Returns the bytes read; the request ends with its body.
 */
int _sceHttpReadData(int reqId, void *data, SceSize size)
{
	HttpRequest *req = NULL;
	SceBool closed = 0;
	SceBool end = 0;
	z_stream *strm;
	SceSize total;
	void *buf;
	int ret, r, z;

	ret = _sceHttpGetRequest(&req, reqId);
	if (ret < 0)
		goto out;
	ret = sceKernelLockLwMutex(&req->lock, 1, NULL);
	if (ret < 0) {
		_sceHttpRequestCompleteEx(req, 1, 1, 0, 1);
		_sceHttpRequestRelease(req);
		return ret;
	}
	if (req->state < 17) {
		ret = SCE_HTTP_ERROR_BEFORE_SEND;
		goto out;
	}
	if (req->state == 19) {
		ret = req->lastError;
		goto out;
	}
	if (req->method == SCE_HTTP_METHOD_HEAD) {
		ret = SCE_HTTP_ERROR_READ_BY_HEAD_METHOD;
		goto out;
	}
	if (req->state == 18) {
		ret = 0;
		goto out;
	}
	ret = _sceHttpLock(0);
	if (ret < 0)
		goto out;
	if (req->aborted == 1)
		ret = SCE_HTTP_ERROR_ABORTED;
	_sceHttpUnlock(0);
	if (ret < 0)
		goto out;

	if (req->gzipEncoded == 1 && req->tmpl.inflateGzipEnabled != 0) {
		if (req->inflateFinished == 1) {
			HTTP_INFLATE_FREE(req);
			total = 0;
			closed = req->bodyClosed;
			end = req->bodyEnd;
			goto complete;
		}
		if (req->inflateStream == NULL) {
			req->inflateStream = _sceHttpMalloc(req->tmpl.allocator.malloc, sizeof(z_stream));
			strm = req->inflateStream;
			if (strm == NULL) {
				ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
				goto out;
			}
			strm->zalloc = _sceHttpZalloc;
			req->inflateStream->zfree = _sceHttpZfree;
			req->inflateStream->opaque = req;
			req->inflateStream->next_in = NULL;
			req->inflateStream->avail_in = 0;
			req->inflateTotalOut = 0;
			if (inflateInit2(req->inflateStream, 15 + 32) != Z_OK) {
				_sceHttpFree(req->tmpl.allocator.free, req->inflateStream);
				ret = SCE_HTTP_ERROR_UNKNOWN;
				req->inflateStream = NULL;
				goto out;
			}
			req->inflateFinished = 0;
		}
		total = 0;
		if (size != 0) {
			while (req->inflateFinished == 0) {
				strm = req->inflateStream;
				if (strm->avail_in == 0) {
					buf = req->inflateBuffer;
					req->bodyClosed = 0;
					req->bodyEnd = 0;
					if (buf == NULL) {
						buf = _sceHttpMalloc(req->tmpl.allocator.malloc,
								     req->tmpl.recvBufferSize);
						req->inflateBuffer = buf;
						if (buf == NULL) {
							r = SCE_HTTP_ERROR_OUT_OF_MEMORY;
							goto read;
						}
						req->inflateBufferSize = req->tmpl.recvBufferSize;
					}
					req->inflateBufferLen = 0;
					r = _sceHttpRequestReadBody(req, buf, req->inflateBufferSize,
								    &req->bodyClosed, &req->bodyEnd);
					if (r >= 0)
						req->inflateBufferLen += r;
read:
					ret = r;
					if (r < 0) {
						if (r == SCE_HTTP_ERROR_EAGAIN && total != 0)
							goto partial;
						goto out;
					}
					req->inflateStream->next_in = req->inflateBuffer;
					strm = req->inflateStream;
					strm->avail_in = req->inflateBufferLen;
				}
				strm->next_out = (Bytef *)data + total;
				req->inflateStream->avail_out = size - total;
				z = inflate(req->inflateStream, Z_SYNC_FLUSH);
				strm = req->inflateStream;
				if (z == Z_STREAM_END ||
				    (strm->avail_in == 0 && (req->bodyClosed == 1 || req->bodyEnd == 1))) {
					req->inflateFinished = 1;
				} else if (z != Z_OK) {
					HTTP_INFLATE_FREE(req);
					switch (z) {
					case Z_STREAM_ERROR:
						ret = SCE_HTTP_ERROR_UNKNOWN;
						break;
					case Z_MEM_ERROR:
						ret = SCE_HTTP_ERROR_OUT_OF_MEMORY;
						break;
					default:
						ret = SCE_HTTP_ERROR_BAD_RESPONSE;
						break;
					}
					goto out;
				}
				total += strm->total_out - req->inflateTotalOut;
				req->inflateTotalOut = strm->total_out;
				if (total >= size)
					break;
			}
		}
		if (req->inflateFinished == 1)
			HTTP_INFLATE_FREE(req);
	} else {
		ret = _sceHttpRequestReadBody(req, data, size, &closed, &end);
		if (ret < 0)
			goto out;
		total = ret;
	}
complete:
	ret = _sceHttpRequestCompleteEx(req, closed, end, 0, 0);
	if (ret < 0)
		goto out;
partial:
	ret = total;
out:
	if (req != NULL) {
		if (ret < 0 && ret != SCE_HTTP_ERROR_EAGAIN)
			_sceHttpRequestCompleteEx(req, 1, 1, 0, 1);
		sceKernelUnlockLwMutex(&req->lock, 1);
		_sceHttpRequestRelease(req);
	}
	return ret;
}
