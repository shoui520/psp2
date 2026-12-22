/* The functions of SceNpWebApi that the message middleware uses. */
#ifndef MAIL_MIDDLEWARE_NP_WEB_API_H
#define MAIL_MIDDLEWARE_NP_WEB_API_H

#include <scetypes.h>

struct NpWebApiContentParameter {
	SceSize contentLength;		/* +0x00 */
	const char *contentType;	/* +0x04 */
	SceUInt32 reserved[4];
};

extern "C" {

/* creates a request of the signed-in user */
int SceNpWebApi_0D910413(int context, const char *apiGroup, const char *path, int method,
			 const NpWebApiContentParameter *content, const void *reserved,
			 SceInt64 *requestId);
int sceNpWebApiDeleteRequest(SceInt64 requestId);
int sceNpWebApiAbortRequest(SceInt64 requestId);
int sceNpWebApiSendRequest(SceInt64 requestId, const void *data, SceSize size);
int sceNpWebApiReadData(SceInt64 requestId, void *data, SceSize size);
int sceNpWebApiGetHttpStatusCode(SceInt64 requestId, int *status);
int sceNpWebApiGetHttpResponseHeaderValueLength(SceInt64 requestId, const char *name,
						SceSize *length);
int sceNpWebApiGetHttpResponseHeaderValue(SceInt64 requestId, const char *name, char *value,
					  SceSize size);

}

#endif
