#include "HttpClientVita.h"
#include "heap.h"

#include <iostream>
#include <kernel/iofilemgr.h>
#include <libhttp.h>

HttpClientVita::HttpClientVita()
{
}

HttpClientVita::~HttpClientVita()
{
	term();
}

int HttpClientVita::init()
{
	int ret = sceHttpInit(0x14000U);
	if (ret >= 0)
		return 0;
	return ret;
}

int HttpClientVita::term()
{
	return sceHttpTerm();
}

int HttpClientVita::downloadToFile(const char *url, const char *file)
{
	int ret;
	int tmplId = 0;
	int connId = 0;
	int reqId = 0;
	int done = 0;
	SceUID fd = sceIoOpen(file, SCE_O_WRONLY | SCE_O_CREAT, 0600);
	if (fd < 0)
		return fd;

	int statusCode;
	SceULong64 contentLength;
	unsigned char data[16384];

	ret = sceHttpCreateTemplate("gaikai/1.00 libhttp/0.99", SCE_HTTP_VERSION_1_1, SCE_TRUE);
	if (ret >= 0) {
		tmplId = ret;
		ret = sceHttpCreateConnectionWithURL(tmplId, url, SCE_TRUE);
		if (ret >= 0) {
			connId = ret;
			ret = sceHttpCreateRequestWithURL(connId, SCE_HTTP_METHOD_GET, url, 0);
			if (ret >= 0) {
				reqId = ret;
				ret = sceHttpSendRequest(reqId, NULL, 0);
				if (ret >= 0) {
					ret = sceHttpGetStatusCode(reqId, &statusCode);
					if (ret >= 0 && statusCode == 200) {
						sceHttpGetResponseContentLength(reqId, &contentLength);
						do {
							ret = sceHttpReadData(reqId, data, sizeof(data));
							if (ret < 0)
								break;
							if (ret == 0)
								done = 1;
							sceIoWrite(fd, data, (SceSize)ret);
						} while (done != 1);
					}
				}
			}
		}
	}

	if (reqId > 0)
		ret = sceHttpDeleteRequest(reqId);
	if (connId > 0)
		ret = sceHttpDeleteConnection(connId);
	if (tmplId > 0)
		ret = sceHttpDeleteTemplate(tmplId);
	sceIoClose(fd);
	return ret;
}

int HttpClientVita::downloadToBuffer(const char *url, void **outBuf, SceSize *outSize)
{
	int ret;
	int tmplId = 0;
	int connId = 0;
	int reqId = 0;
	int done = 0;
	int statusCode;
	SceULong64 contentLength;

	ret = sceHttpCreateTemplate("gaikai/1.00 libhttp/0.99", SCE_HTTP_VERSION_1_1, SCE_TRUE);
	if (ret >= 0) {
		tmplId = ret;
		ret = sceHttpCreateConnectionWithURL(tmplId, url, SCE_TRUE);
		if (ret >= 0) {
			connId = ret;
			ret = sceHttpCreateRequestWithURL(connId, SCE_HTTP_METHOD_GET, url, 0);
			if (ret >= 0) {
				reqId = ret;
				ret = sceHttpSendRequest(reqId, NULL, 0);
				if (ret >= 0) {
					ret = sceHttpGetStatusCode(reqId, &statusCode);
					if (ret >= 0 && statusCode == 200) {
						ret = sceHttpGetResponseContentLength(reqId, &contentLength);
						if (ret >= 0) {
							unsigned char *buf;
							if (*outBuf) {
								buf = (unsigned char *)*outBuf;
							} else {
								buf = (unsigned char *)gk_memalign(256, (size_t)contentLength);
								*outBuf = buf;
							}
							int totalRead = 0;
							do {
								ret = sceHttpReadData(reqId, buf + totalRead, (SceSize)(contentLength - totalRead));
								if (ret < 0) {
									gk_free(buf);
									*outBuf = 0;
									goto cleanup;
								}
								if (ret != 0) {
									totalRead += ret;
									if ((SceULong64)totalRead > contentLength) {
										gk_free(buf);
										*outBuf = 0;
										goto cleanup;
									}
								} else {
									done = 1;
								}
							} while (done != 1);

							*outSize = (SceSize)totalRead;
						}
					}
				}
			}
		}
	}

cleanup:
	if (reqId > 0)
		ret = sceHttpDeleteRequest(reqId);
	if (connId > 0)
		ret = sceHttpDeleteConnection(connId);
	if (tmplId > 0)
		ret = sceHttpDeleteTemplate(tmplId);
	return ret;
}
