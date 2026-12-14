/*
 * SceNpMatching2: the matching servers of a title. Its matching XML is read over HTTP from the
 * static resource server, its signature checked, and the servers it lists kept in a list.
 */

#include <libkernel/libkernel.h>
#include <libhttp.h>
#include <np/np_error.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include "np_matching2_internal.h"

/* the signature line that starts the XML: "<!--Sce-Np-Signature: " and 40 hex digits */
#define SIGNATURE_SIZE		20
#define SIGNATURE_LINE		65

/* the largest XML read */
#define SERVER_LIST_SIZE_MAX	0x18000

#define SERVER_LIST_CONNECT_TIMEOUT	30000000
#define SERVER_LIST_SEND_TIMEOUT	120000000
#define SERVER_LIST_RECV_TIMEOUT	120000000

/* the communication ID's text, "NPWR00000_00" */
#define COMM_ID_STRING_SIZE	13

/* the servers' lists the parser reads (names ours) */
#define SERVERS_SEARCHJID	1
#define SERVERS_MATCHING2	2

/* a servers' list was asked for a type it does not know */
#define NP_MATCHING2_ERROR_UNKNOWN_SERVERS	-2141911166	/* 0x80550782 */

/* the parser's flags (names ours) */
#define SERVERS_FLAG_STATUS		0x01	/* the root's status is alive */
#define SERVERS_FLAG_TITLE_ID		0x02	/* the root's title ID is the title's */
#define SERVERS_FLAG_SERVER		0x04	/* a server was read */
#define SERVERS_FLAG_ID			0x08
#define SERVERS_FLAG_SERVER_STATUS	0x10
#define SERVERS_FLAG_PORT		0x20
#define SERVERS_FLAG_END		0x40	/* the root element ended */

/* the state of the servers' list parser (names ours) */
struct ServersParse {
	int type;					/* SERVERS_* */
	const SceNpCommunicationId *commId;
	struct NpMatching2ServerEntry **head;
	struct NpMatching2ServerEntry *tail;
	int status;					/* of the server being read */
	SceUShort16 id;
	SceUShort16 port;
	SceUInt32 flags;				/* SERVERS_FLAG_* */
};

/* a server of the list with its host name after it, in one block (name ours) */
struct ServerEntryBlock {
	struct NpMatching2ServerEntry entry;
	char hostName[1];
};

/* the key of the XML's signature, each byte XORed with 0x7F */
static const SceUChar8 s_signatureKey[SIGNATURE_SIZE] = {
	0x71, 0xaf, 0xa6, 0x68, 0x71, 0xda, 0xd6, 0x45, 0x8c, 0x41,
	0x99, 0xf7, 0x8d, 0x89, 0x01, 0x44, 0x66, 0x0c, 0x30, 0x9d,
};

static int createRequest(const char *url, int method, struct NpMatching2ServerList *list,
	SceSize contentLength)
{
	int ret;

	ret = sceHttpCreateTemplate("PSP2", SCE_HTTP_VERSION_1_1, SCE_TRUE);
	if (ret >= 0) {
		list->templateId = ret;
		ret = sceHttpCreateConnectionWithURL(ret, url, SCE_TRUE);
		if (ret >= 0) {
			list->connectionId = ret;
			ret = sceHttpCreateRequestWithURL(ret, method, url, 0);
			if (ret >= 0) {
				list->requestId = ret;
				sceHttpSetConnectTimeOut(ret, SERVER_LIST_CONNECT_TIMEOUT);
				sceHttpSetSendTimeOut(list->requestId, SERVER_LIST_SEND_TIMEOUT);
				sceHttpSetRecvTimeOut(list->requestId, SERVER_LIST_RECV_TIMEOUT);
				sceHttpRemoveRequestHeader(list->requestId, "Accept");
				sceHttpRemoveRequestHeader(list->requestId, "Accept-Encoding");
				sceHttpRemoveRequestHeader(list->requestId, "Accept-Charset");
				if (contentLength != 0)
					sceHttpSetRequestContentLength(list->requestId, contentLength);
				return 0;
			}
		}
	}
	if (list->requestId > 0) {
		sceHttpDeleteRequest(list->requestId);
		list->requestId = 0;
	}
	if (list->connectionId > 0) {
		sceHttpDeleteConnection(list->connectionId);
		list->connectionId = 0;
	}
	if (list->templateId > 0) {
		sceHttpDeleteTemplate(list->templateId);
		list->templateId = 0;
	}
	return ret;
}

static void deleteRequest(struct NpMatching2ServerList *list)
{
	if (list->requestId > 0) {
		sceHttpDeleteRequest(list->requestId);
		list->requestId = 0;
	}
	if (list->connectionId > 0) {
		sceHttpDeleteConnection(list->connectionId);
		list->connectionId = 0;
	}
	if (list->templateId > 0) {
		sceHttpDeleteTemplate(list->templateId);
		list->templateId = 0;
	}
}

/* reads up to size bytes of the response body, *read of them; stops when the body ends */
static int readData(struct NpMatching2ServerList *list, void *buf, SceSize size, SceSize *read)
{
	SceSize left = size;
	int ret = 0;

	while (left != 0) {
		if (list->aborted == 1)
			return SCE_NP_COMMUNITY_ERROR_ABORTED;
		ret = sceHttpReadData(list->requestId, (char *)buf + size - left, left);
		if (ret < 0)
			return ret;
		if (ret == 0)
			break;
		left -= ret;
	}
	*read = size - left;
	return ret;
}

/* the signature's 40 hex digits at str as its 20 bytes */
static int parseSignature(SceUChar8 *signature, const char *str, SceSize length)
{
	char hex[4];
	int value;
	int i;

	if (length < SIGNATURE_SIZE * 2)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	for (i = 0; i < SIGNATURE_SIZE; i++) {
		sceClibMemcpy_safe(hex, str, 2);
		hex[2] = '\0';
		value = sceClibStrtoll(hex, NULL, 16);
		if (value < 0 || value > 0xFF)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		*signature++ = value;
		str += 2;
	}
	return 0;
}

/* the signature line that starts the body, then its line end; the rest is the content */
static int readSignature(struct NpMatching2ServerList *list, SceUChar8 *signature,
	SceUInt64 *contentLength)
{
	char line[SIGNATURE_LINE + 3];
	SceSize read = 0;
	SceSize length;
	SceSize prefix;
	int ret;

	if (list->aborted == 1)
		return SCE_NP_COMMUNITY_ERROR_ABORTED;
	ret = readData(list, line, SIGNATURE_LINE, &read);
	if (ret < 0)
		return ret;
	if (read != SIGNATURE_LINE)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	length = read;
	prefix = sceClibStrnlen("<!--", 0x7FFFFFFF) +
		sceClibStrnlen("Sce-Np-Signature", 0x7FFFFFFF) + sceClibStrnlen(": ", 0x7FFFFFFF);
	if (sceClibStrncasecmp(line, "<!--Sce-Np-Signature: ", prefix) != 0)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	ret = parseSignature(signature, &line[prefix], SIGNATURE_LINE - prefix);
	if (ret < 0)
		return ret;

	ret = readData(list, line, 1, &read);
	if (ret < 0)
		return ret;
	if (read != 1)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	length += read;
	if (line[0] == '\r') {
		ret = readData(list, line, 1, &read);
		if (ret < 0)
			return ret;
		if (read != 1)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		length += read;
	}
	if (line[0] != '\n')
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	*contentLength -= length;
	return 0;
}

/* the response's status, content length, info length and the signature line of its body */
static int getResponse(struct NpMatching2ServerList *list, int *statusCode,
	SceUInt64 *contentLength, SceUInt32 *infoLength, SceUChar8 *signature)
{
	SceSize headerSize;
	const char *value;
	char *header;
	SceSize valueLength;
	int ret;

	if (signature == NULL)
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	header = NULL;
	valueLength = 0;
	headerSize = 0;
	value = NULL;
	ret = sceHttpGetStatusCode(list->requestId, statusCode);
	if (ret < 0)
		return ret;
	if (*statusCode != 200)
		return SCE_NP_COMMUNITY_SERVER_ERROR_NO_SUCH_TITLE;
	ret = sceHttpGetResponseContentLength(list->requestId, contentLength);
	if (ret < 0)
		return ret;
	ret = sceHttpGetAllResponseHeaders(list->requestId, &header, &headerSize);
	if (ret < 0)
		return ret;
	if (sceHttpParseResponseHeader(header, headerSize, "Sce-Np-Info-Length", &value,
		&valueLength) >= 0 && infoLength != NULL)
		*infoLength = sceClibStrtoll(value, NULL, 10);
	ret = readSignature(list, signature, contentLength);
	if (ret < 0)
		return ret;
	return 0;
}

static int freeEntries(struct NpMatching2ServerEntry *entry)
{
	struct NpMatching2ServerEntry *next;

	while (entry != NULL) {
		next = entry->next;
		npMatching2Free(entry);
		entry = next;
	}
	return 0;
}

/* appends src to the string at dst of size bytes; the length of the result */
static SceSize appendString(char *dst, const char *src, SceSize size)
{
	SceSize srcLength = sceClibStrnlen(src, 0x7FFFFFFF);
	SceSize dstLength = sceClibStrnlen(dst, 0x7FFFFFFF);
	SceSize length;

	if (size == 0)
		return 0;
	if (size <= dstLength + 1) {
		dst[size] = '\0';
		return size - 1;
	}
	length = size - dstLength - 1;
	if (length > srcLength)
		length = srcLength;
	sceClibMemcpy_safe(&dst[dstLength], src, length);
	dst[length + dstLength] = '\0';
	return length + dstLength;
}

/*
 * The URL of the title's matching XML on the environment's static resource server, in a
 * block of its own:
 * http://static-resource.<environment>.community.playstation.net/np/resource/psp2-title/
 * <commId>/matching/<commId>-matching.xml
 */
static int makeUrl(const SceNpCommunicationId *commId, const char *environment, char **url)
{
	char commIdString[16];
	const char *dir = "/matching/";
	const char *suffix = "-matching.xml";
	SceSize size;
	char *buf;
	int ret;

	if (url == NULL)
		return NP_MATCHING2_ERROR_NULL_OUTPUT;
	sceClibMemset(commIdString, 0, COMM_ID_STRING_SIZE);
	ret = SceNpCommon_E426FEE8(commId, commIdString, COMM_ID_STRING_SIZE);
	if (ret < 0)
		return ret;
	size = sceClibStrnlen("http://", 0x7FFFFFFF) +
		sceClibStrnlen("static-resource.", 0x7FFFFFFF) +
		sceClibStrnlen(environment, 0x7FFFFFFF) +
		sceClibStrnlen(".community.playstation.net", 0x7FFFFFFF) +
		sceClibStrnlen("/np/resource/psp2-title/", 0x7FFFFFFF) +
		sceClibStrnlen(commIdString, 0x7FFFFFFF) + sceClibStrnlen(dir, 0x7FFFFFFF) +
		sceClibStrnlen(commIdString, 0x7FFFFFFF) + sceClibStrnlen(suffix, 0x7FFFFFFF) + 1;
	buf = (char *)npMatching2Malloc(size);
	if (buf == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	sceClibMemset(buf, 0, size);
	sceClibStrncpy(buf, "http://", 7);
	appendString(buf, "static-resource.", size);
	appendString(buf, environment, size);
	appendString(buf, ".community.playstation.net", size);
	appendString(buf, "/np/resource/psp2-title/", size);
	appendString(buf, commIdString, size);
	appendString(buf, dir, size);
	appendString(buf, commIdString, size);
	appendString(buf, suffix, size);
	*url = buf;
	return 0;
}

int npMatching2ServerListCreate(const SceNpCommunicationId *commId, const char *environment,
	struct NpMatching2ServerList *list)
{
	char *url;
	int ret;

	if (list == NULL)
		return SCE_NP_COMMUNITY_ERROR_INVALID_ARGUMENT;
	url = NULL;
	sceClibMemset(list, 0, sizeof(*list));
	ret = makeUrl(commId, environment, &url);
	if (ret >= 0) {
		ret = createRequest(url, SCE_HTTP_METHOD_GET, list, 0);
		if (ret >= 0)
			list->commId = commId;
	}
	if (url != NULL)
		npMatching2Free(url);
	return ret;
}

int npMatching2ServerListAbort(struct NpMatching2ServerList *list)
{
	sceHttpAbortRequest(list->requestId);
	list->requestId = 0;
	return 0;
}

int npMatching2ServerListDestroy(struct NpMatching2ServerList *list)
{
	deleteRequest(list);
	return freeEntries(list->entry);
}

/*
 * The size of the XML to read and its signature; *rest, the bytes after it when the server
 * gives the XML's length in its info length.
 */
static int getContentLength(struct NpMatching2ServerList *list, SceUInt64 *rest, SceSize *size,
	SceUChar8 *signature)
{
	int statusCode;
	SceUInt64 contentLength = 0;
	SceUInt32 infoLength = 0;
	SceSize length;
	int ret;

	ret = getResponse(list, &statusCode, &contentLength, &infoLength, signature);
	if (ret < 0)
		return ret;
	if (contentLength == 0)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	length = infoLength;
	if (infoLength == 0) {
		if (contentLength > SERVER_LIST_SIZE_MAX)
			return SCE_NP_COMMUNITY_ERROR_BODY_TOO_LARGE;
		length = contentLength;
		if (rest != NULL)
			*rest = 0;
	} else {
		if (infoLength > contentLength)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		if (rest != NULL)
			*rest = contentLength - infoLength;
	}
	if (length > SERVER_LIST_SIZE_MAX)
		return SCE_NP_COMMUNITY_ERROR_BODY_TOO_LARGE;
	*size = length;
	return 0;
}

/* the HMAC-SHA1 of the XML, zero padded to 64 bytes, against its signature */
static int verifySignature(const void *data, SceSize size, const SceUChar8 *signature)
{
	SceUChar8 key[SIGNATURE_SIZE];
	SceUChar8 digest[SIGNATURE_SIZE];
	SceSize paddedSize;
	void *buf;
	int i;

	sceClibMemset(digest, 0, sizeof(digest));
	paddedSize = size + ((64 - (size & 63)) & 63);
	buf = npMatching2Malloc(paddedSize);
	if (buf == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
	sceClibMemset(buf, 0, paddedSize);
	sceClibMemcpy_safe(buf, data, size);
	for (i = 0; i < SIGNATURE_SIZE; i++)
		key[i] = s_signatureKey[i] ^ 0x7F;
	npMatching2HmacSha1(key, sizeof(key), buf, paddedSize, digest);
	npMatching2Free(buf);
	if (sceClibMemcmp(signature, digest, sizeof(digest)) != 0)
		return SCE_NP_COMMUNITY_ERROR_INVALID_SIGNATURE;
	return 0;
}

static int initServersParser(NpXmlParser *parser, int type, const SceNpCommunicationId *commId,
	struct ServersParse *state);
static int checkServersParsed(const struct ServersParse *state);

/* the servers the XML lists, in a list at *head */
static int parseServers(struct NpMatching2ServerList *list,
	struct NpMatching2ServerEntry **head, const char *data, SceSize size)
{
	struct ServersParse state;
	NpXmlParser parser;
	int ret;

	sceClibMemset(&state, 0, sizeof(state));
	state.head = head;
	ret = initServersParser(&parser, SERVERS_MATCHING2, list->commId, &state);
	if (ret < 0)
		return ret;
	ret = SceNpCommon_88B18A5B(&parser, data, size);
	if (ret < 0)
		return ret;
	return checkServersParsed(&state);
}

int npMatching2ServerListLoad(struct NpMatching2ServerList *list)
{
	SceSize size;
	SceSize read;
	SceUChar8 signature[SIGNATURE_SIZE];
	void *data = NULL;
	int ret;

	size = 0;
	read = 0;
	list->entry = NULL;
	ret = sceHttpSendRequest(list->requestId, NULL, 0);
	if (ret < 0)
		goto error;
	ret = getContentLength(list, NULL, &size, signature);
	if (ret < 0)
		goto error;
	data = npMatching2Malloc(size);
	if (data == NULL) {
		ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
		goto error;
	}
	ret = readData(list, data, size, &read);
	if (ret < 0)
		goto error;
	if (read != size) {
		ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		goto error;
	}
	ret = verifySignature(data, size, signature);
	if (ret < 0)
		goto error;
	ret = parseServers(list, &list->entry, (const char *)data, size);
	if (ret < 0)
		goto error;
	npMatching2Free(data);
	return 0;

error:
	freeEntries(list->entry);
	list->entry = NULL;
	if (data != NULL)
		npMatching2Free(data);
	return ret;
}

/* the servers' lists: searchjid, then matching2 and agent */
static const NpXmlElement s_searchjid[] = { { "searchjid", 0 }, { "", 1 } };
static const NpXmlElement s_searchjidFqdn[] = { { "searchjid-fqdn", 1 }, { "", 1 } };
static const NpXmlElement *const s_searchjidLevels[] = { s_searchjid, s_searchjidFqdn };
static const NpXmlSchema s_searchjidSchema = { s_searchjidLevels, 2 };

static const NpXmlElement s_matching2[] = { { "matching2", 0 }, { "", 1 } };
static const NpXmlElement s_agentFqdn[] = { { "agent-fqdn", 1 }, { "", 1 } };
static const NpXmlElement *const s_matching2Levels[] = { s_matching2, s_agentFqdn };
static const NpXmlSchema s_matching2Schema = { s_matching2Levels, 2 };

static int initServersParse(int type, const SceNpCommunicationId *commId,
	struct ServersParse *state)
{
	state->type = type;
	state->commId = commId;
	state->flags = 0;
	*state->head = NULL;
	state->tail = NULL;
	return 0;
}

static int serversHandler(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
	const char *name, const char *value, void *arg);

/* the servers' list parser: type 1 searchjid, type 2 matching2 and agent */
static int initServersParser(NpXmlParser *parser, int type, const SceNpCommunicationId *commId,
	struct ServersParse *state)
{
	int ret;

	ret = initServersParse(type, commId, state);
	if (ret < 0)
		return ret;
	if (type > SERVERS_SEARCHJID) {
		if (type <= SERVERS_MATCHING2)
			return SceNpCommon_650D111B(parser, &s_matching2Schema, serversHandler, state);
		return NP_MATCHING2_ERROR_UNKNOWN_SERVERS;
	}
	if (type <= 0)
		return NP_MATCHING2_ERROR_UNKNOWN_SERVERS;
	return SceNpCommon_650D111B(parser, &s_searchjidSchema, serversHandler, state);
}

/* the parser's state at the end of the XML */
static int checkServersParsed(const struct ServersParse *state)
{
	if ((state->flags & SERVERS_FLAG_END) == 0)
		return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
	return 0;
}

/* the root's status attribute: the error of a list whose service is not alive */
static int parseStatus(int type, int event, SceUInt32 depth, SceUInt32 index, const char *name,
	const char *value)
{
	int ret = 0;

	if (event == NP_XML_EVENT_ATTRIBUTE && depth == 0 && index == 0 &&
		sceClibStrncmp("status", name, sceClibStrnlen("status", 0x7FFFFFFF)) == 0) {
		if (value == NULL)
			return SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
		if (sceClibStrncasecmp(value, "alive", 6) == 0)
			return 0;
		if (sceClibStrncasecmp(value, "maintenance", 12) == 0) {
			ret = SCE_NP_COMMUNITY_SERVER_ERROR_RANKING_MAINTENANCE;
			if (type == SERVERS_MATCHING2)
				return SCE_NP_COMMUNITY_SERVER_ERROR_MATCHING_MAINTENANCE;
		} else if (sceClibStrncasecmp(value, "end", 4) == 0) {
			ret = SCE_NP_COMMUNITY_SERVER_ERROR_RANKING_END_OF_SERVICE;
			if (type == SERVERS_MATCHING2)
				return SCE_NP_COMMUNITY_SERVER_ERROR_MATCHING_END_OF_SERVICE;
		} else {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			if (sceClibStrncasecmp(value, "before", 7) == 0) {
				ret = SCE_NP_COMMUNITY_SERVER_ERROR_RANKING_BEFORE_SERVICE;
				if (type == SERVERS_MATCHING2)
					return SCE_NP_COMMUNITY_SERVER_ERROR_MATCHING_BEFORE_SERVICE;
			}
		}
	}
	return ret;
}

/* the root's titleid attribute against the title's communication ID */
static int checkTitleId(const SceNpCommunicationId *commId, int event, SceUInt32 depth,
	SceUInt32 index, const char *name, const char *value)
{
	char commIdString[16];
	int ret = 0;

	if (event == NP_XML_EVENT_ATTRIBUTE && depth == 0 && index == 0 &&
		sceClibStrncmp("titleid", name, sceClibStrnlen("titleid", 0x7FFFFFFF)) == 0) {
		if (value != NULL) {
			sceClibMemset(commIdString, 0, COMM_ID_STRING_SIZE);
			ret = SceNpCommon_E426FEE8(commId, commIdString, COMM_ID_STRING_SIZE);
			if (ret >= 0) {
				ret = SCE_NP_COMMUNITY_ERROR_INVALID_SIGNATURE;
				if (sceClibStrncasecmp(value, commIdString,
					sceClibStrnlen(commIdString, 0x7FFFFFFF) + 1) == 0)
					ret = 0;
			}
		} else {
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_SIGNATURE;
		}
	}
	return ret;
}

/* the servers' list: a server's id, status and port, then its name */
static int serversHandler(NpXmlParser *parser, int event, SceUInt32 depth, SceUInt32 index,
	const char *name, const char *value, void *arg)
{
	struct ServersParse *state = (struct ServersParse *)arg;
	struct ServerEntryBlock *block;
	struct NpMatching2ServerEntry *entry;
	struct NpMatching2ServerEntry *next;
	SceSize length;
	SceUInt32 flags;
	int ret;

	ret = parseStatus(state->type, event, depth, index, name, value);
	if (ret < 0)
		goto error;
	state->flags |= SERVERS_FLAG_STATUS;
	if (state->type == SERVERS_MATCHING2) {
		ret = checkTitleId(state->commId, event, depth, index, name, value);
		if (ret < 0)
			goto error;
		state->flags |= SERVERS_FLAG_TITLE_ID;
	}
	if (event == NP_XML_EVENT_ATTRIBUTE && depth == 1 && index == 0) {
		if (sceClibStrncmp("id", name, sceClibStrnlen("id", 0x7FFFFFFF)) != 0) {
			if (sceClibStrncmp("status", name, sceClibStrnlen("status", 0x7FFFFFFF)) != 0) {
				if (sceClibStrncmp("port", name, sceClibStrnlen("port", 0x7FFFFFFF)) == 0) {
					if (value == NULL) {
						ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
						goto error;
					}
					state->port = sceClibStrtoll(value, NULL, 10);
					state->flags |= SERVERS_FLAG_PORT;
				}
			} else {
				if (value == NULL) {
					ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
					goto error;
				}
				if (sceClibStrncasecmp(value, "alive", 6) != 0) {
					ret = sceClibStrncasecmp(value, "maintenance", 12);
					flags = state->flags;
					if (ret == 0)
						state->status = NP_MATCHING2_SERVER_ENTRY_MAINTENANCE;
				} else {
					flags = state->flags;
					state->status = NP_MATCHING2_SERVER_ENTRY_ALIVE;
				}
				state->flags = flags | SERVERS_FLAG_SERVER_STATUS;
			}
		} else {
			if (value == NULL) {
				ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
				goto error;
			}
			state->id = sceClibStrtoll(value, NULL, 10);
			state->flags |= SERVERS_FLAG_ID;
		}
	}
	if (event == NP_XML_EVENT_TEXT && depth == 1 && index == 0) {
		if (*name == '\0' ||
			(state->type == SERVERS_MATCHING2 && ((state->flags & SERVERS_FLAG_ID) == 0 ||
			(state->flags & SERVERS_FLAG_SERVER_STATUS) == 0 ||
			(state->flags & SERVERS_FLAG_PORT) == 0))) {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			goto error;
		}
		length = sceClibStrnlen(name, 0x7FFFFFFF);
		block = (struct ServerEntryBlock *)npMatching2Malloc(sizeof(block->entry) + length + 1);
		if (block == NULL) {
			ret = SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;
			goto error;
		}
		sceClibMemset(&block->entry, 0, sizeof(block->entry));
		sceClibStrncpy(block->hostName, name, sceClibStrnlen(name, 0x7FFFFFFF) + 1);
		entry = &block->entry;
		entry->hostName = block->hostName;
		entry->serverId = state->id;
		state->flags &= ~SERVERS_FLAG_ID;
		state->id = 0;
		entry->status = state->status;
		state->flags &= ~SERVERS_FLAG_SERVER_STATUS;
		state->status = 0;
		entry->port = state->port;
		state->flags &= ~SERVERS_FLAG_PORT;
		state->port = 0;
		if (*state->head == NULL)
			*state->head = entry;
		if (state->tail != NULL)
			state->tail->next = entry;
		state->tail = entry;
		state->flags |= SERVERS_FLAG_SERVER;
	}
	if (event == NP_XML_EVENT_END && depth == 0 && index == 0) {
		if ((state->flags & SERVERS_FLAG_STATUS) == 0 ||
			(state->flags & SERVERS_FLAG_SERVER) == 0) {
			ret = SCE_NP_COMMUNITY_ERROR_BAD_RESPONSE;
			goto error;
		}
		if (state->type == SERVERS_MATCHING2 && (state->flags & SERVERS_FLAG_TITLE_ID) == 0) {
			ret = SCE_NP_COMMUNITY_ERROR_INVALID_SIGNATURE;
			goto error;
		}
		state->flags |= SERVERS_FLAG_END;
	}
	return 0;

error:
	for (entry = *state->head; entry != NULL; entry = next) {
		next = entry->next;
		npMatching2Free(entry);
	}
	*state->head = NULL;
	return ret;
}
