/*
 * SceNpMatching2: the codec of the request for the hosts a lobby or room connection may use, and
 * of its reply (file name ours).
 */

#include <libkernel/libkernel.h>
#include "np_matching2_internal.h"

static int decodeGetHostListReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg);

int npMatching2EncodeGetHostListRequest(void *buf, SceSize size, SceNpMatching2RequestId requestId,
	SceUInt32 userId, const NpMatching2ServerData *sessionKey,
	const NpMatching2ServerData *sessionData, const NpMatching2ServerData *keepAliveData,
	SceUChar8 kind)
{
	union NpMatching2MessageUser user;
	SceUChar8 value;
	SceUChar8 *p;
	int ret;

	if (size < NP_MATCHING2_REQUEST_HEADER_SIZE)
		return NP_MATCHING2_ERROR_MESSAGE_NO_SPACE;
	value = kind;
	p = (SceUChar8 *)buf + NP_MATCHING2_REQUEST_HEADER_SIZE;
	ret = npMatching2EncodeElement(p, size - NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_ELEMENT_SESSION_DATA, sessionData->size, sessionData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_KEEP_ALIVE_DATA, keepAliveData->size, keepAliveData->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf),
		NP_MATCHING2_ELEMENT_HOST_KIND, sizeof(value), &value);
	if (ret < 0)
		return ret;
	p += ret;
	sceClibMemset(&user, 0, sizeof(user));
	user.userId = userId;
	ret = npMatching2EncodeMessageHeader(buf, NP_MATCHING2_REQUEST_HEADER_SIZE,
		NP_MATCHING2_COMMAND_GET_HOST_LIST, 0, 0, requestId, &user, p - (SceUChar8 *)buf,
		sessionKey->data, sessionKey->size);
	if (ret >= 0)
		ret = p - (SceUChar8 *)buf;
	return ret;
}

static const struct NpMatching2ElementSpec s_getHostListReplySpec[] = {
	{ NP_MATCHING2_ELEMENT_LIST, 1 },
};

/* where a GetHostList reply goes */
struct GetHostListTarget {
	struct NpMatching2NamedIdList *host;
};

int npMatching2DecodeGetHostListReply(const void *data, SceSize size,
	struct NpMatching2NamedIdList *host)
{
	struct GetHostListTarget target;
	int ret;

	sceClibMemset(&target, 0, sizeof(target));
	target.host = host;
	sceClibMemset(host, 0, sizeof(*host));
	ret = npMatching2DecodeElements(data, size, s_getHostListReplySpec, 1,
		decodeGetHostListReplyElement, &target);
	if (ret >= 0)
		return 0;
	if (target.host->array != NULL)
		npMatching2Free(target.host->array);
	target.host->array = NULL;
	return ret;
}

static int decodeGetHostListReplyElement(const struct NpMatching2ElementSpec *spec,
	const void *data, SceUShort16 size, void *arg)
{
	struct GetHostListTarget *target = (struct GetHostListTarget *)arg;
	int ret = 0;

	if (spec->type == NP_MATCHING2_ELEMENT_LIST)
		return npMatching2DecodeNamedIds(data, size, &target->host->num, &target->host->array);
	return ret;
}
