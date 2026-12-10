/*
 * The library's objects: the templates, connections and requests, each kind in its own list
 * with its own range of ids, found by id under the library's lock and freed with their last
 * reference; and the lock itself.
 */

#include "http_internal.h"

HttpObject *g_httpTemplateList = NULL;
HttpObject *g_httpConnectionList = NULL;
HttpObject *g_httpRequestList = NULL;

HttpObjectIds g_httpConnectionIds;
HttpObjectIds g_httpRequestIds;
HttpObjectIds g_httpTemplateIds;
SceKernelLwMutexWork g_httpLock;

/* adds an object to its kind's list; returns its new id */
int _sceHttpObjectRegister(HttpObject *object, SceUInt32 type)
{
	HttpObjectIds *ids;
	int max, base;
	int ret;

	ret = _sceHttpLock(0);
	if (ret < 0)
		return ret;

	switch (type) {
	case HTTP_OBJECT_TEMPLATE:
		ids = &g_httpTemplateIds;
		object->next = g_httpTemplateList;
		max = 0x1fffffff;
		base = 0x10000000;
		if (g_httpTemplateList != NULL)
			g_httpTemplateList->prev = object;
		g_httpTemplateList = object;
		break;
	case HTTP_OBJECT_CONNECTION:
		ids = &g_httpConnectionIds;
		object->next = g_httpConnectionList;
		max = 0x2fffffff;
		base = 0x20000000;
		if (g_httpConnectionList != NULL)
			g_httpConnectionList->prev = object;
		g_httpConnectionList = object;
		break;
	case HTTP_OBJECT_REQUEST:
		ids = &g_httpRequestIds;
		object->next = g_httpRequestList;
		max = 0x3fffffff;
		base = 0x30000000;
		if (g_httpRequestList != NULL)
			g_httpRequestList->prev = object;
		g_httpRequestList = object;
		break;
	default:
		ids = NULL;
		break;
	}
	if (ids == NULL) {
		ret = SCE_HTTP_ERROR_BEFORE_INIT;
		goto out;
	}

	ret = ids->lastId + 1;
	ids->lastId = ret;
	ids->num++;
	if (ret > max) {
		ret = base + 1;
		ids->lastId = ret;
	}
	object->id = ret;

out:
	_sceHttpUnlock(0);
	return ret;
}

/* finds an object by id and takes a reference; with remove, unlinks it to be freed */
int _sceHttpFindObject(HttpObject **object, int id, SceUInt32 type, SceBool remove)
{
	HttpObject *obj = NULL;
	HttpObject *prev, *next;
	int ret;

	ret = _sceHttpLock(0);
	if (ret < 0)
		return ret;

	switch (type) {
	case HTTP_OBJECT_TEMPLATE:
		obj = g_httpTemplateList;
		break;
	case HTTP_OBJECT_CONNECTION:
		obj = g_httpConnectionList;
		break;
	case HTTP_OBJECT_REQUEST:
		obj = g_httpRequestList;
		break;
	}
	while (obj != NULL) {
		if (obj->id == id) {
			if (remove == 1) {
				prev = obj->prev;
				obj->deleted = 1;
				next = obj->next;
				if (prev != NULL) {
					prev->next = next;
					next = obj->next;
				} else {
					switch (type) {
					case HTTP_OBJECT_TEMPLATE:
						g_httpTemplateList = next;
						break;
					case HTTP_OBJECT_CONNECTION:
						g_httpConnectionList = next;
						break;
					case HTTP_OBJECT_REQUEST:
						g_httpRequestList = next;
						break;
					}
				}
				if (next != NULL)
					next->prev = obj->prev;
			}
			ret = 0;
			*object = obj;
			obj->refCount++;
			break;
		}
		obj = obj->next;
	}

	_sceHttpUnlock(0);
	if (obj == NULL)
		return SCE_HTTP_ERROR_INVALID_ID;
	return ret;
}

int _sceHttpTakeObject(HttpObject **object, int id, int type)
{
	return _sceHttpFindObject(object, id, type, 1);
}

int _sceHttpGetTemplate(HttpTemplate **tmpl, int id)
{
	return _sceHttpFindObject((HttpObject **)tmpl, id, HTTP_OBJECT_TEMPLATE, 0);
}

int _sceHttpGetConnection(HttpConnection **conn, int id)
{
	return _sceHttpFindObject((HttpObject **)conn, id, HTTP_OBJECT_CONNECTION, 0);
}

int _sceHttpGetRequest(HttpRequest **req, int id)
{
	return _sceHttpFindObject((HttpObject **)req, id, HTTP_OBJECT_REQUEST, 0);
}

int _sceHttpObjectInit(void)
{
	g_httpTemplateList = NULL;
	g_httpTemplateIds.num = 0;
	g_httpTemplateIds.lastId = 0x10000000;
	g_httpConnectionList = NULL;
	g_httpConnectionIds.num = 0;
	g_httpConnectionIds.lastId = 0x20000000;
	g_httpRequestList = NULL;
	g_httpRequestIds.num = 0;
	g_httpRequestIds.lastId = 0x30000000;
	return 0;
}

int _sceHttpTemplateRelease(HttpTemplate *tmpl)
{
	int ret;

	ret = _sceHttpLock(0);
	if (ret < 0)
		return ret;
	tmpl->object.refCount--;
	if (tmpl->object.deleted == 1 && tmpl->object.refCount == 0) {
		_sceHttpTemplateClear(tmpl);
		_sceHttpFree(tmpl->freeObject, tmpl);
		g_httpTemplateIds.num--;
	}
	_sceHttpUnlock(0);
	return ret;
}

int _sceHttpConnectionRelease(HttpConnection *conn)
{
	void (*freeObject)(void *ptr);
	int ret;

	ret = _sceHttpLock(0);
	if (ret < 0)
		return ret;
	conn->object.refCount--;
	if (conn->object.deleted == 1 && conn->object.refCount == 0) {
		freeObject = conn->tmpl.freeObject;
		_sceHttpConnectionDestroy(conn);
		_sceHttpFree(freeObject, conn);
		g_httpConnectionIds.num--;
	}
	_sceHttpUnlock(0);
	return ret;
}

/*
 * Drops a reference; the last one of a deleted request frees it with everything it holds.
 * The request itself is freed with the free function of the last child connection.
 */
int _sceHttpRequestRelease(HttpRequest *req)
{
	void (*freeObject)(void *ptr);
	HttpConnection *child, *next;
	int ret;

	ret = _sceHttpLock(0);
	if (ret < 0)
		return ret;
	req->object.refCount--;
	if (req->object.deleted == 1 && req->object.refCount == 0) {
		_sceHttpTemplateClear(&req->tmpl);
		freeObject = req->tmpl.freeObject;
		if (req->path != NULL)
			_sceHttpFree(freeObject, req->path);
		if (req->query != NULL)
			_sceHttpFree(freeObject, req->query);
		if (req->fragment != NULL)
			_sceHttpFree(freeObject, req->fragment);
		if (req->responseHeader != NULL)
			_sceHttpFree(freeObject, req->responseHeader);
		if (req->url != NULL)
			_sceHttpFree(freeObject, req->url);
		if (req->allResponseHeaders != NULL)
			_sceHttpFree(freeObject, req->allResponseHeaders);
		if (req->requestHeader != NULL)
			_sceHttpRequestFreeHeader(req, &req->requestHeader);
		if (req->inflateStream != NULL) {
			ret = inflateEnd(req->inflateStream);
			_sceHttpFree(freeObject, req->inflateStream);
		}
		if (req->inflateBuffer != NULL)
			_sceHttpFree(freeObject, req->inflateBuffer);
		if (req->state != 19 && req->state != 18)
			_sceHttpConnectionShutdown(_sceHttpRequestGetConnection(req));
		for (child = req->childConnections; child != NULL; child = next) {
			freeObject = child->tmpl.freeObject;
			next = (HttpConnection *)child->object.next;
			_sceHttpConnectionDestroy(child);
			_sceHttpFree(freeObject, child);
		}
		sceKernelDeleteLwMutex(&req->lock);
		_sceHttpFree(freeObject, req);
		g_httpRequestIds.num--;
	}
	_sceHttpUnlock(0);
	return ret;
}

/* unlinks the first object of a kind, to be freed with the reference it is given */
int _sceHttpTakeFirstObject(HttpObject **object, SceUInt32 type)
{
	HttpObject *obj = NULL;
	HttpObject *next;
	int ret;

	ret = _sceHttpLock(0);
	if (ret < 0)
		return ret;

	switch (type) {
	case HTTP_OBJECT_TEMPLATE:
		obj = g_httpTemplateList;
		break;
	case HTTP_OBJECT_CONNECTION:
		obj = g_httpConnectionList;
		break;
	case HTTP_OBJECT_REQUEST:
		obj = g_httpRequestList;
		break;
	}
	*object = NULL;
	if (obj != NULL) {
		obj->deleted = 1;
		next = obj->next;
		if (obj->prev != NULL) {
			obj->prev->next = next;
			next = obj->next;
		} else {
			switch (type) {
			case HTTP_OBJECT_TEMPLATE:
				g_httpTemplateList = next;
				break;
			case HTTP_OBJECT_CONNECTION:
				g_httpConnectionList = next;
				break;
			case HTTP_OBJECT_REQUEST:
				g_httpRequestList = next;
				break;
			}
		}
		if (next != NULL)
			next->prev = obj->prev;
		obj->refCount = 1;
		ret = 0;
		*object = obj;
	}

	_sceHttpUnlock(0);
	return ret;
}

/* frees every object: the requests, the connections, the templates */
int _sceHttpObjectTerm(void)
{
	HttpTemplate *tmpl = NULL;
	HttpRequest *req = NULL;
	HttpConnection *conn = NULL;

	_sceHttpTakeFirstObject((HttpObject **)&req, HTTP_OBJECT_REQUEST);
	while (req != NULL) {
		_sceHttpRequestRelease(req);
		_sceHttpTakeFirstObject((HttpObject **)&req, HTTP_OBJECT_REQUEST);
	}
	_sceHttpTakeFirstObject((HttpObject **)&conn, HTTP_OBJECT_CONNECTION);
	while (conn != NULL) {
		_sceHttpConnectionRelease(conn);
		_sceHttpTakeFirstObject((HttpObject **)&conn, HTTP_OBJECT_CONNECTION);
	}
	_sceHttpTakeFirstObject((HttpObject **)&tmpl, HTTP_OBJECT_TEMPLATE);
	while (tmpl != NULL) {
		_sceHttpTemplateRelease(tmpl);
		_sceHttpTakeFirstObject((HttpObject **)&tmpl, HTTP_OBJECT_TEMPLATE);
	}
	return 0;
}

int _sceHttpCreateLock(void)
{
	return sceKernelCreateLwMutex(&g_httpLock, "SceMtpHttp", SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE,
				      0, NULL);
}

int _sceHttpDeleteLock(void)
{
	return sceKernelDeleteLwMutex(&g_httpLock);
}

int _sceHttpLock(int which)
{
	return sceKernelLockLwMutex(which == 0 ? &g_httpLock : NULL, 1, NULL);
}

int _sceHttpUnlock(int which)
{
	return sceKernelUnlockLwMutex(which == 0 ? &g_httpLock : NULL, 1);
}
