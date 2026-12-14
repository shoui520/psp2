/*
 * SceNpMatching2: the messages of the matching protocol, their headers and fields to and from
 * the wire (file name ours: the binary does not name it).
 */

#include <libkernel/libkernel.h>
#include <libsha1.h>
#include <net/inet.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include "np_matching2_internal.h"

#define HMAC_BLOCK_SIZE		64
#define HMAC_INNER_PAD		0x36
#define HMAC_OUTER_PAD		0x5C

void npMatching2HmacSha1(const void *key, SceSize keySize, const void *data, SceSize dataSize,
	SceUChar8 *digest)
{
	SceSha1Context ctx;
	SceUChar8 inner[NP_MATCHING2_DIGEST_SIZE];
	SceUChar8 pad[HMAC_BLOCK_SIZE];
	int i;

	sceClibMemset(pad, 0, sizeof(pad));
	if (keySize > sizeof(pad))
		sceSha1Digest(key, keySize, pad);
	else
		sceClibMemcpy_safe(pad, key, keySize);
	for (i = 0; i < HMAC_BLOCK_SIZE; i++)
		pad[i] ^= HMAC_INNER_PAD;
	sceSha1BlockInit(&ctx);
	sceSha1BlockUpdate(&ctx, pad, sizeof(pad));
	sceSha1BlockUpdate(&ctx, data, dataSize);
	sceSha1BlockResult(&ctx, inner);
	for (i = 0; i < HMAC_BLOCK_SIZE; i++)
		pad[i] ^= HMAC_INNER_PAD ^ HMAC_OUTER_PAD;
	sceSha1BlockInit(&ctx);
	sceSha1BlockUpdate(&ctx, pad, sizeof(pad));
	sceSha1BlockUpdate(&ctx, inner, sizeof(inner));
	sceSha1BlockResult(&ctx, digest);
}

int npMatching2EncodePacketHeader(void *buf, SceUChar8 kind, SceUShort16 length)
{
	struct NpMatching2PacketHeader header;

	sceClibMemset(&header, 0, sizeof(header));
	header.kind = kind;
	header.version = (header.version & ~NP_MATCHING2_PACKET_VERSION_MASK) | NP_MATCHING2_PACKET_VERSION;
	header.version = (header.version & ~NP_MATCHING2_PACKET_REVISION_MASK) | NP_MATCHING2_PACKET_REVISION;
	header.length = sceNetHtons(length);
	sceClibMemcpy_safe(buf, &header, sizeof(header));
	return sizeof(header);
}

/* the lobby and room requests, which carry the lobby or room they are for */
#define COMMAND_CATEGORY(command)	(((command) >> 8) & 0xFF)
#define COMMAND_CATEGORY_LOBBY		0x31
#define COMMAND_CATEGORY_ROOM		0x32
#define COMMAND_CATEGORY_LAST		0x33
#define COMMAND_JOIN_LOBBY		0x3100
#define COMMAND_CREATE_JOIN_ROOM	0x3200

int npMatching2EncodeMessageHeader(void *buf, SceSize size, SceUShort16 command,
	SceUChar8 errorCode, SceUChar8 flags, SceUInt32 requestId, union NpMatching2MessageUser *user,
	SceUShort16 length, const void *key, SceSize keySize)
{
	struct NpMatching2MessageHeader header;
	SceUChar8 digest[NP_MATCHING2_DIGEST_SIZE];
	SceUChar8 *message = (SceUChar8 *)buf + sizeof(struct NpMatching2PacketHeader);
	int ret;

	if (size < sizeof(struct NpMatching2PacketHeader) + sizeof(header))
		return NP_MATCHING2_ERROR_HEADER_NO_SPACE;
	sceClibMemset(&header, 0, sizeof(header));
	header.command = sceNetHtons(command);
	header.errorCode = errorCode;
	header.flags = flags;
	header.requestId = sceNetHtonl(requestId);
	switch (COMMAND_CATEGORY(command)) {
	case COMMAND_CATEGORY_LOBBY:
	case COMMAND_CATEGORY_ROOM:
	case COMMAND_CATEGORY_LAST:
		switch (command) {
		case COMMAND_JOIN_LOBBY:
		case COMMAND_CREATE_JOIN_ROOM:
			break;
		default:
			if (user != NULL)
				user->half[1] = sceNetHtons(user->half[1]);
			break;
		}
		break;
	}
	if (user != NULL)
		sceClibMemcpy_safe(header.session, user, sizeof(header.session));
	sceClibMemcpy_safe(message, &header, sizeof(header));
	ret = npMatching2EncodePacketHeader(buf, NP_MATCHING2_PACKET_REQUEST, length);
	if (ret < 0)
		return ret;
	ret += sizeof(header);
	if (key != NULL && keySize != 0) {
		npMatching2HmacSha1(key, keySize, buf, length, digest);
		sceClibMemcpy_safe(header.digest, digest, sizeof(header.digest));
		sceClibMemcpy_safe(message, &header, sizeof(header));
	}
	return ret;
}

int npMatching2DecodePacketHeader(const void *data, SceSize size,
	struct NpMatching2PacketHeader *header)
{
	if (size < sizeof(*header))
		return NP_MATCHING2_ERROR_PACKET_SHORT;
	sceClibMemcpy_safe(header, data, sizeof(*header));
	header->length = sceNetHtons(header->length);
	if ((header->version & NP_MATCHING2_PACKET_VERSION_MASK) != NP_MATCHING2_PACKET_VERSION)
		return NP_MATCHING2_ERROR_PACKET_VERSION;
	return sizeof(*header);
}

int npMatching2DecodeReplyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header)
{
	if (size < sizeof(*header))
		return NP_MATCHING2_ERROR_REPLY_SHORT;
	sceClibMemcpy_safe(header, data, sizeof(*header));
	header->command = sceNetNtohs(header->command);
	header->requestId = sceNetNtohl(header->requestId);
	return sizeof(*header);
}

int npMatching2DecodeNotifyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header)
{
	if (size < sizeof(*header))
		return NP_MATCHING2_ERROR_NOTIFY_SHORT;
	sceClibMemcpy_safe(header, data, sizeof(*header));
	header->command = sceNetNtohs(header->command);
	header->requestId = sceNetNtohl(header->requestId);
	return sizeof(*header);
}

static const struct NpMatching2ElementInfo s_elementInfo[NP_MATCHING2_ELEMENT_TYPE_NUM] = {
	{ 0, 0, 0 },	/* 0 */
	{ 0, 65535, 2 },	/* 1 */
	{ 4, 65535, 0 },	/* 2 */
	{ 8, 65535, 0 },	/* 3 */
	{ 4, 0, 0 },	/* 4 */
	{ 2, 0, 4 },	/* 5 */
	{ 12, 0, 0 },	/* 6 */
	{ 6, 9, 0 },	/* 7 */
	{ 5, 261, 0 },	/* 8 */
	{ 0, 128, 1 },	/* 9 */
	{ 6, 134, 0 },	/* 10 */
	{ 24, 0, 0 },	/* 11 */
	{ 0, 48, 1 },	/* 12 */
	{ 0, 127, 1 },	/* 13 */
	{ 0, 16, 1 },	/* 14 */
	{ 1, 16, 1 },	/* 15 */
	{ 12, 0, 1 },	/* 16 */
	{ 0, 65535, 2 },	/* 17 */
	{ 32, 0, 1 },	/* 18 */
	{ 1, 0, 3 },	/* 19 */
	{ 4, 0, 5 },	/* 20 */
	{ 128, 0, 2 },	/* 21 */
	{ 2, 0, 4 },	/* 22 */
	{ 1, 0, 3 },	/* 23 */
	{ 0, 0, 0 },	/* 24 */
	{ 1, 0, 3 },	/* 25 */
	{ 1, 1024, 1 },	/* 26 */
	{ 1, 1024, 2 },	/* 27 */
	{ 1, 0, 3 },	/* 28 */
	{ 3, 0, 0 },	/* 29 */
	{ 15, 0, 0 },	/* 30 */
	{ 14, 142, 0 },	/* 31 */
	{ 1, 512, 2 },	/* 32 */
	{ 1, 512, 2 },	/* 33 */
	{ 1, 512, 2 },	/* 34 */
	{ 1, 512, 2 },	/* 35 */
	{ 1, 512, 2 },	/* 36 */
	{ 0, 0, 0 },	/* 37 */
	{ 0, 0, 0 },	/* 38 */
	{ 0, 0, 0 },	/* 39 */
	{ 0, 16, 2 },	/* 40 */
	{ 2, 0, 4 },	/* 41 */
	{ 18, 54, 0 },	/* 42 */
	{ 1, 512, 2 },	/* 43 */
	{ 0, 0, 0 },	/* 44 */
	{ 0, 0, 0 },	/* 45 */
	{ 2, 0, 4 },	/* 46 */
	{ 2, 0, 4 },	/* 47 */
	{ 2, 0, 4 },	/* 48 */
	{ 4, 0, 7 },	/* 49 */
	{ 0, 64, 1 },	/* 50 */
	{ 74, 142, 0 },	/* 51 */
	{ 8, 0, 2 },	/* 52 */
	{ 4, 0, 7 },	/* 53 */
	{ 42, 324, 0 },	/* 54 */
	{ 14, 270, 0 },	/* 55 */
	{ 14, 270, 0 },	/* 56 */
	{ 12, 76, 0 },	/* 57 */
	{ 1, 512, 2 },	/* 58 */
	{ 0, 0, 0 },	/* 59 */
	{ 0, 0, 0 },	/* 60 */
	{ 2, 0, 4 },	/* 61 */
	{ 2, 0, 4 },	/* 62 */
	{ 2, 0, 4 },	/* 63 */
	{ 4, 0, 7 },	/* 64 */
	{ 32, 0, 7 },	/* 65 */
	{ 3, 16, 1 },	/* 66 */
	{ 3, 16, 1 },	/* 67 */
	{ 16, 0, 7 },	/* 68 */
	{ 72, 1003, 0 },	/* 69 */
	{ 8, 0, 2 },	/* 70 */
	{ 10, 0, 0 },	/* 71 */
	{ 8, 0, 2 },	/* 72 */
	{ 4, 0, 7 },	/* 73 */
	{ 37, 220, 0 },	/* 74 */
	{ 44, 307, 0 },	/* 75 */
	{ 4, 0, 5 },	/* 76 */
	{ 4, 0, 5 },	/* 77 */
	{ 4, 0, 5 },	/* 78 */
	{ 4, 0, 5 },	/* 79 */
	{ 4, 0, 5 },	/* 80 */
	{ 4, 0, 5 },	/* 81 */
	{ 4, 0, 5 },	/* 82 */
	{ 4, 0, 5 },	/* 83 */
	{ 0, 64, 2 },	/* 84 */
	{ 0, 256, 2 },	/* 85 */
	{ 0, 256, 2 },	/* 86 */
	{ 14, 270, 0 },	/* 87 */
	{ 14, 270, 0 },	/* 88 */
	{ 12, 76, 0 },	/* 89 */
	{ 1, 512, 2 },	/* 90 */
	{ 0, 0, 0 },	/* 91 */
	{ 2, 0, 4 },	/* 92 */
	{ 1, 512, 2 },	/* 93 */
	{ 28, 65535, 0 },	/* 94 */
	{ 0, 128, 2 },	/* 95 */
	{ 64, 0, 7 },	/* 96 */
	{ 8, 0, 6 },	/* 97 */
	{ 1, 0, 3 },	/* 98 */
	{ 0, 0, 0 },	/* 99 */
	{ 0, 1024, 0 },	/* 100 */
	{ 0, 0, 0 },	/* 101 */
	{ 0, 0, 0 },	/* 102 */
	{ 0, 0, 0 },	/* 103 */
	{ 0, 0, 0 },	/* 104 */
	{ 1, 0, 3 },	/* 105 */
	{ 8, 0, 7 },	/* 106 */
	{ 0, 0, 0 },	/* 107 */
	{ 0, 64, 2 },	/* 108 */
	{ 0, 64, 2 },	/* 109 */
	{ 0, 8, 2 },	/* 110 */
	{ 16, 0, 2 },	/* 111 */
	{ 8, 0, 6 },	/* 112 */
	{ 68, 902, 0 },	/* 113 */
	{ 72, 620, 0 },	/* 114 */
	{ 2, 0, 4 },	/* 115 */
	{ 2, 0, 4 },	/* 116 */
	{ 1, 0, 3 },	/* 117 */
	{ 17, 0, 0 },	/* 118 */
};

int npMatching2EncodeElementHeader(void *buf, SceSize size, SceUShort16 type, SceUShort16 dataSize)
{
	SceUShort16 wireType;
	SceUShort16 wireSize;
	SceUChar8 *p = (SceUChar8 *)buf;

	if (size < dataSize + NP_MATCHING2_ELEMENT_HEADER_SIZE)
		return NP_MATCHING2_ERROR_ELEMENT_NO_SPACE;
	wireSize = dataSize;
	wireType = type;
	wireType = sceNetHtons((type & NP_MATCHING2_ELEMENT_TYPE_MASK) |
		((s_elementInfo[type & NP_MATCHING2_ELEMENT_TYPE_MASK].kind & 0xF) <<
		NP_MATCHING2_ELEMENT_KIND_SHIFT));
	sceClibMemcpy_safe(p, &wireType, sizeof(wireType));
	wireSize = sceNetHtons(wireSize);
	sceClibMemcpy_safe(p + sizeof(wireType), &wireSize, sizeof(wireSize));
	return NP_MATCHING2_ELEMENT_HEADER_SIZE;
}

int npMatching2EncodeElement(void *buf, SceSize size, SceUShort16 type, SceUShort16 dataSize,
	const void *data)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	int ret;

	ret = npMatching2EncodeElementHeader(p, size, type, dataSize);
	if (ret >= 0) {
		p += ret;
		sceClibMemcpy_safe(p, data, dataSize);
		ret = p + dataSize - (SceUChar8 *)buf;
	}
	return ret;
}

int npMatching2DecodeElements(const void *data, SceSize size,
	const struct NpMatching2ElementSpec *spec, SceUInt32 specNum,
	NpMatching2ElementCallback callback, void *arg)
{
	const SceUChar8 *start = (const SceUChar8 *)data;
	const SceUChar8 *p = start;
	const SceUChar8 *body;
	SceUShort16 header[2];
	SceUInt32 found[specNum];
	SceSize offset;
	SceUInt32 i;
	int elementSize;
	int ret;

	for (i = 0; i < specNum; i++)
		found[i] = 0;
	offset = p - start;
	while (size >= offset && size - offset >= NP_MATCHING2_ELEMENT_HEADER_SIZE) {
		sceClibMemcpy_safe(&header[0], p, sizeof(header[0]));
		header[0] = sceNetNtohs(header[0]) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&header[1], p + sizeof(header[0]), sizeof(header[1]));
		elementSize = sceNetNtohs(header[1]);
		header[1] = elementSize;
		body = p + NP_MATCHING2_ELEMENT_HEADER_SIZE;
		for (i = 0; i < specNum; i++) {
			if (header[0] == spec[i].type && size >= (SceSize)(body - start) &&
				size - (body - start) >= s_elementInfo[header[0]].minSize) {
				int clamped;

				if (elementSize < s_elementInfo[header[0]].minSize)
					return NP_MATCHING2_ERROR_ELEMENT_SHORT;
				if (s_elementInfo[header[0]].maxSize != 0) {
					clamped = s_elementInfo[header[0]].maxSize;
					if (elementSize < clamped)
						clamped = elementSize;
				} else {
					clamped = s_elementInfo[header[0]].minSize;
				}
				ret = callback(&spec[i], body, clamped, arg);
				if (ret < 0)
					return ret;
				elementSize = header[1];
				found[i] = 1;
				break;
			}
		}
		p = body + elementSize;
		offset = p - start;
	}
	for (i = 0; i < specNum; i++) {
		if (spec[i].required == 1 && found[i] == 0)
			return NP_MATCHING2_ERROR_ELEMENT_MISSING;
	}
	return offset;
}

int npMatching2DecodeElementArray(SceUShort16 type, const void *data, SceUShort16 size,
	SceUShort16 num, void **array, SceSize arraySize, NpMatching2ArrayCallback callback,
	void *arg)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	const struct NpMatching2ElementInfo *info;
	SceUShort16 elementType;
	SceUShort16 elementSize;
	SceUChar8 *item;
	int read;
	int clamped;
	int ret;

	if (arraySize == 0)
		return 0;
	*array = npMatching2Malloc(arraySize);
	if (*array == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemset(*array, 0, arraySize);
	item = (SceUChar8 *)*array;
	for (read = 0; read < num; read++) {
		info = &s_elementInfo[type];
		if (size < p - (const SceUChar8 *)data ||
			size - (p - (const SceUChar8 *)data) < NP_MATCHING2_ELEMENT_HEADER_SIZE)
			break;
		sceClibMemcpy_safe(&elementType, p, sizeof(elementType));
		elementType = sceNetNtohs(elementType) & NP_MATCHING2_ELEMENT_TYPE_MASK;
		sceClibMemcpy_safe(&elementSize, p + sizeof(elementType), sizeof(elementSize));
		elementSize = sceNetNtohs(elementSize);
		p += NP_MATCHING2_ELEMENT_HEADER_SIZE;
		if (elementType == type && size >= p - (const SceUChar8 *)data &&
			size - (p - (const SceUChar8 *)data) >= info->minSize) {
			if (elementSize < info->minSize)
				return NP_MATCHING2_ERROR_ELEMENT_SHORT;
			if (info->maxSize != 0) {
				clamped = info->maxSize;
				if (elementSize < clamped)
					clamped = elementSize;
			} else {
				clamped = s_elementInfo[elementType].minSize;
			}
			ret = callback(type, p, clamped, item, arg);
			if (ret < 0)
				return ret;
			item += ret;
		}
		p += elementSize;
	}
	return read;
}

/* the communication id as text, NPWR00000_00, without its terminator */
#define COMMUNICATION_ID_TEXT_SIZE	12

int npMatching2EncodeCommunicationId(void *buf, SceSize size, const SceNpCommunicationId *commId)
{
	char text[COMMUNICATION_ID_TEXT_SIZE + 4];
	SceUChar8 *p;
	int ret;

	ret = npMatching2EncodeElementHeader(buf, size, NP_MATCHING2_ELEMENT_COMMUNICATION_ID,
		COMMUNICATION_ID_TEXT_SIZE);
	if (ret < 0)
		return ret;
	p = (SceUChar8 *)buf + ret;
	ret = SceNpCommon_E426FEE8(commId, text, COMMUNICATION_ID_TEXT_SIZE + 1);
	if (ret < 0)
		return ret;
	sceClibMemcpy_safe(p, text, COMMUNICATION_ID_TEXT_SIZE);
	return p - (SceUChar8 *)buf + COMMUNICATION_ID_TEXT_SIZE;
}

/* the online id and the option words of an NP id */
#define NP_ID_ELEMENT_SIZE	24

int npMatching2EncodeNpId(void *buf, SceSize size, const SceNpId *npId)
{
	SceUChar8 *p;
	int ret;

	ret = npMatching2EncodeElementHeader(buf, size, NP_MATCHING2_ELEMENT_NP_ID,
		NP_ID_ELEMENT_SIZE);
	if (ret >= 0) {
		p = (SceUChar8 *)buf + ret;
		sceClibMemcpy_safe(p, npId->handle.data, sizeof(npId->handle.data));
		sceClibMemcpy_safe(p + 16, &npId->opt[0], 2);
		sceClibMemcpy_safe(p + 18, &npId->opt[2], 2);
		sceClibMemcpy_safe(p + 20, &npId->opt[4], 4);
		ret += NP_ID_ELEMENT_SIZE;
	}
	return ret;
}

int npMatching2EncodeIntAttrs(void *buf, SceSize size, const SceNpMatching2IntAttr *attr,
	SceUInt32 attrNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUInt32 value;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < attrNum; i++) {
		value = sceNetHtonl(attr[i].num);
		ret = npMatching2EncodeElement(p, size - written, attr[i].id, sizeof(value), &value);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeBinAttrs(void *buf, SceSize size, const SceNpMatching2BinAttr *attr,
	SceUInt32 attrNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < attrNum; i++) {
		ret = npMatching2EncodeElement(p, size - written, attr[i].id, attr[i].size, attr[i].ptr);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeOnlineIds(void *buf, SceSize size, SceUShort16 type,
	const SceNpOnlineId *onlineId, SceUInt32 num)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < num; i++) {
		ret = npMatching2EncodeElement(p, size - written, type,
			sceClibStrnlen(onlineId[i].data, 0x7FFFFFFF), onlineId[i].data);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeRangeFilter(void *buf, SceSize size, const struct NpMatching2ListRange *range)
{
	SceUChar8 *p;
	SceUShort16 value;
	int ret;

	ret = npMatching2EncodeElementHeader(buf, size, NP_MATCHING2_ELEMENT_RANGE_FILTER,
		sizeof(*range));
	if (ret >= 0) {
		p = (SceUChar8 *)buf + ret;
		value = sceNetHtons(range->startIndex);
		sceClibMemcpy_safe(p, &value, sizeof(value));
		value = sceNetHtons(range->max);
		sceClibMemcpy_safe(p + sizeof(value), &value, sizeof(value));
		ret += sizeof(*range);
	}
	return ret;
}

/* the filter word, then the flag attribute as an element of its own */
#define FLAG_FILTER_SIZE	(sizeof(SceUInt32) + NP_MATCHING2_ELEMENT_HEADER_SIZE + sizeof(SceUInt32))

int npMatching2EncodeFlagFilter(void *buf, SceSize size, SceNpMatching2FlagAttr flagFilter,
	SceUShort16 attrType, SceNpMatching2FlagAttr flagAttr)
{
	SceUChar8 *p;
	SceUInt32 value;
	int written;
	int ret;

	written = npMatching2EncodeElementHeader(buf, size, NP_MATCHING2_ELEMENT_FLAG_FILTER,
		FLAG_FILTER_SIZE);
	if (written >= 0) {
		p = (SceUChar8 *)buf + written;
		value = sceNetHtonl(flagFilter);
		sceClibMemcpy_safe(p, &value, sizeof(value));
		p += sizeof(value);
		value = sceNetHtonl(flagAttr);
		ret = npMatching2EncodeElement(p, size - written - sizeof(value), attrType,
			sizeof(value), &value);
		written = ret;
		if (ret >= 0)
			written = p + ret - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeIntSearchFilters(void *buf, SceSize size,
	const SceNpMatching2IntSearchFilter *filter, SceUInt32 filterNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUInt32 attrSize;
	SceUInt32 value32;
	SceUShort16 value16;
	SceUChar8 value8;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < filterNum; i++) {
		attrSize = s_elementInfo[filter->attr.id & NP_MATCHING2_ELEMENT_TYPE_MASK].minSize;
		ret = npMatching2EncodeElementHeader(p, size - written, NP_MATCHING2_ELEMENT_INT_FILTER,
			attrSize + 1 + NP_MATCHING2_ELEMENT_HEADER_SIZE);
		if (ret < 0)
			return ret;
		p += ret;
		sceClibMemcpy_safe(p, &filter->searchOperator, sizeof(filter->searchOperator));
		p += sizeof(filter->searchOperator);
		switch (attrSize) {
		case sizeof(value8):
			value8 = filter->attr.num;
			ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf), filter->attr.id,
				sizeof(value8), &value8);
			if (ret < 0)
				return ret;
			break;
		case sizeof(value16):
			value16 = sceNetHtons(filter->attr.num);
			ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf), filter->attr.id,
				sizeof(value16), &value16);
			if (ret < 0)
				return ret;
			break;
		case sizeof(value32):
			value32 = sceNetHtonl(filter->attr.num);
			ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf), filter->attr.id,
				sizeof(value32), &value32);
			if (ret < 0)
				return ret;
			break;
		default:
			return NP_MATCHING2_ERROR_ATTR_SIZE;
		}
		p += ret;
		filter++;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeBinSearchFilters(void *buf, SceSize size,
	const SceNpMatching2BinSearchFilter *filter, SceUInt32 filterNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < filterNum; i++) {
		ret = npMatching2EncodeElementHeader(p, size - written, NP_MATCHING2_ELEMENT_BIN_FILTER,
			filter[i].attr.size + 1 + NP_MATCHING2_ELEMENT_HEADER_SIZE);
		if (ret < 0)
			return ret;
		p += ret;
		sceClibMemcpy_safe(p, &filter[i].searchOperator, sizeof(filter[i].searchOperator));
		p += sizeof(filter[i].searchOperator);
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf), filter[i].attr.id,
			filter[i].attr.size, filter[i].attr.ptr);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeAttributeIds(void *buf, SceSize size, const SceNpMatching2AttributeId *attrId,
	SceUInt32 attrIdNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUShort16 value;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < attrIdNum; i++) {
		value = (attrId[i] & NP_MATCHING2_ELEMENT_TYPE_MASK) |
			((s_elementInfo[attrId[i] & NP_MATCHING2_ELEMENT_TYPE_MASK].kind & 0xF) <<
			NP_MATCHING2_ELEMENT_KIND_SHIFT);
		value = sceNetHtons(value);
		ret = npMatching2EncodeElement(p, size - written, NP_MATCHING2_ELEMENT_ATTRIBUTE_ID,
			sizeof(value), &value);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeUInt32(void *buf, SceSize size, SceUShort16 type, SceUInt32 value)
{
	SceUInt32 wire;

	wire = sceNetHtonl(value);
	return npMatching2EncodeElement(buf, size, type, sizeof(wire), &wire);
}

#define GROUP_CONFIG_ELEMENT_SIZE	10

int npMatching2EncodeGroupConfigs(void *buf, SceSize size,
	const struct NpMatching2GroupConfigElement *config, SceUInt32 configNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < configNum; i++) {
		ret = npMatching2EncodeElementHeader(p, size - written, NP_MATCHING2_ELEMENT_GROUP_CONFIG,
			GROUP_CONFIG_ELEMENT_SIZE);
		if (ret < 0)
			return ret;
		p += ret;
		sceClibMemcpy_safe(p, &config[i].slotNum, sizeof(config[i].slotNum));
		sceClibMemcpy_safe(p + 1, &config[i].withPassword, sizeof(config[i].withPassword));
		sceClibMemcpy_safe(p + 2, &config[i].label, sizeof(config[i].label));
		p += GROUP_CONFIG_ELEMENT_SIZE;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

/* an internal binary attribute: its update date and member, both zero, then its data */
#define BIN_ATTR_INTERNAL_HEADER_SIZE		8
#define MEMBER_BIN_ATTR_INTERNAL_HEADER_SIZE	10

int npMatching2EncodeBinAttrInternal(void *buf, SceSize size, const SceNpMatching2BinAttr *attr)
{
	SceUChar8 *p;
	int written;
	int ret;

	written = npMatching2EncodeElementHeader(buf, size, attr->id,
		attr->size + BIN_ATTR_INTERNAL_HEADER_SIZE + NP_MATCHING2_ELEMENT_HEADER_SIZE);
	if (written >= 0) {
		p = (SceUChar8 *)buf + written;
		sceClibMemset(p, 0, BIN_ATTR_INTERNAL_HEADER_SIZE);
		p += BIN_ATTR_INTERNAL_HEADER_SIZE;
		ret = npMatching2EncodeElement(p, size - written - BIN_ATTR_INTERNAL_HEADER_SIZE,
			NP_MATCHING2_ELEMENT_DATA, attr->size, attr->ptr);
		written = ret;
		if (ret >= 0)
			return p + ret - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeMemberBinAttrsInternal(void *buf, SceSize size,
	const SceNpMatching2BinAttr *attr, SceUInt32 attrNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < attrNum; i++) {
		ret = npMatching2EncodeElementHeader(p, size - written, attr[i].id,
			attr[i].size + MEMBER_BIN_ATTR_INTERNAL_HEADER_SIZE +
			NP_MATCHING2_ELEMENT_HEADER_SIZE);
		if (ret < 0)
			return ret;
		p += ret;
		sceClibMemset(p, 0, sizeof(SceNpMatching2RoomMemberId));
		sceClibMemset(p + sizeof(SceNpMatching2RoomMemberId), 0, sizeof(SceRtcTick));
		p += MEMBER_BIN_ATTR_INTERNAL_HEADER_SIZE;
		ret = npMatching2EncodeElement(p, size - (p - (SceUChar8 *)buf), NP_MATCHING2_ELEMENT_DATA,
			attr[i].size, attr[i].ptr);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

#define JOINED_SESSION_ELEMENT_SIZE	17

int npMatching2EncodeJoinedSession(void *buf, SceSize size,
	const struct NpMatching2JoinedSessionElement *session)
{
	SceUChar8 *p;
	SceUShort16 serverId = 0;
	SceUShort16 worldNumber = 0;
	SceUShort16 lobbyNumber = 0;
	SceUShort16 roomNumber = 0;
	SceUInt64 joinDate;
	int ret;

	ret = npMatching2EncodeElementHeader(buf, size, NP_MATCHING2_ELEMENT_JOINED_SESSION,
		JOINED_SESSION_ELEMENT_SIZE);
	if (ret >= 0) {
		p = (SceUChar8 *)buf + ret;
		sceClibMemcpy_safe(p, &session->sessionType, sizeof(session->sessionType));
		serverId = sceNetHtons(session->serverId);
		sceClibMemcpy_safe(p + 1, &serverId, sizeof(serverId));
		worldNumber = session->worldNumber;
		worldNumber = sceNetHtons(worldNumber);
		sceClibMemcpy_safe(p + 3, &worldNumber, sizeof(worldNumber));
		lobbyNumber = session->lobbyNumber;
		lobbyNumber = sceNetHtons(lobbyNumber);
		sceClibMemcpy_safe(p + 5, &lobbyNumber, sizeof(lobbyNumber));
		roomNumber = session->roomNumber;
		roomNumber = sceNetHtons(roomNumber);
		sceClibMemcpy_safe(p + 7, &roomNumber, sizeof(roomNumber));
		joinDate = sceNetHtonll(session->joinDate.tick);
		sceClibMemcpy_safe(p + 9, &joinDate, sizeof(joinDate));
		ret += JOINED_SESSION_ELEMENT_SIZE;
	}
	return ret;
}

/* the option byte, then with the NP id: the option of an event a member caused */
#define OPTION_ELEMENT_SIZE		(NP_MATCHING2_ELEMENT_HEADER_SIZE + 1)
#define OPTION_ELEMENT_NP_ID_SIZE	(OPTION_ELEMENT_SIZE + NP_MATCHING2_ELEMENT_HEADER_SIZE + NP_ID_ELEMENT_SIZE)

int npMatching2EncodeOption(void *buf, SceSize size, const struct NpMatching2OptionElement *option)
{
	SceUChar8 *p;
	int dataSize;
	int ret;

	dataSize = OPTION_ELEMENT_SIZE;
	if (option->withNpId == 1)
		dataSize = OPTION_ELEMENT_NP_ID_SIZE;
	ret = npMatching2EncodeElementHeader(buf, size, NP_MATCHING2_ELEMENT_OPTION, dataSize);
	if (ret < 0)
		return ret;
	p = (SceUChar8 *)buf + ret;
	ret = npMatching2EncodeElement(p, size - ret, NP_MATCHING2_ELEMENT_DATA, sizeof(option->data),
		&option->data);
	if (ret < 0)
		return ret;
	p += ret;
	ret = p - (SceUChar8 *)buf;
	if (option->withNpId == 1)
		return p + npMatching2EncodeNpId(p, size - ret, &option->npId) - (SceUChar8 *)buf;
	return ret;
}

int npMatching2EncodeMemberIds(void *buf, SceSize size, const SceNpMatching2RoomMemberId *memberId,
	SceUInt32 memberIdNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUShort16 value;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < memberIdNum; i++) {
		value = sceNetHtons(memberId[i]);
		ret = npMatching2EncodeElement(p, size - written, NP_MATCHING2_ELEMENT_MEMBER_ID,
			sizeof(value), &value);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2EncodeWorldNumbers(void *buf, SceSize size,
	const SceNpMatching2WorldNumber *worldNumber, SceUInt32 worldNum)
{
	SceUChar8 *p = (SceUChar8 *)buf;
	SceUShort16 value;
	SceUInt32 i;
	int written = 0;
	int ret;

	for (i = 0; i < worldNum; i++) {
		value = sceNetHtons(worldNumber[i]);
		ret = npMatching2EncodeElement(p, size - written, NP_MATCHING2_ELEMENT_WORLD_NUMBER,
			sizeof(value), &value);
		if (ret < 0)
			return ret;
		p += ret;
		written = p - (SceUChar8 *)buf;
	}
	return written;
}

int npMatching2DecodeNpId(const void *data, SceUShort16 size, SceNpId *npId)
{
	const SceUChar8 *p = (const SceUChar8 *)data;

	sceClibMemcpy_safe(npId->handle.data, p, sizeof(npId->handle.data));
	sceClibMemcpy_safe(&npId->opt[0], p + 16, 2);
	sceClibMemcpy_safe(&npId->opt[2], p + 18, 2);
	sceClibMemcpy_safe(&npId->opt[4], p + 20, 4);
	npId->reserved[0] = 1;
	return NP_ID_ELEMENT_SIZE;
}

static const struct NpMatching2ElementSpec s_namedIdSpec[] = {
	{ NP_MATCHING2_ELEMENT_STRING, 1 },
};

static int decodeString(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	char *string = (char *)arg;

	if (spec->type == NP_MATCHING2_ELEMENT_STRING) {
		sceClibMemcpy_safe(string, data, size);
		string[size] = '\0';
	}
	return 0;
}

int npMatching2DecodeNamedId(const void *data, SceSize size, SceUShort16 *id, char *name)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	int ret;

	sceClibMemcpy_safe(id, p, sizeof(*id));
	*id = sceNetNtohs(*id);
	ret = npMatching2DecodeElements(p + sizeof(*id), size - sizeof(*id), s_namedIdSpec, 1,
		decodeString, name);
	if (ret >= 0)
		ret += sizeof(*id);
	return ret;
}

static int decodeNamedIdItem(SceUShort16 type, const void *data, SceUShort16 size, void *item,
	void *arg)
{
	struct NpMatching2NamedIdElement *element = (struct NpMatching2NamedIdElement *)item;
	int ret;

	ret = npMatching2DecodeNamedId(data, size, &element->id, element->name);
	if (ret >= 0)
		return sizeof(*element);
	return ret;
}

int npMatching2DecodeNamedIds(const void *data, SceUShort16 size, SceUInt32 *num,
	struct NpMatching2NamedIdElement **array)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 type;
	SceUShort16 count;
	int ret;

	sceClibMemcpy_safe(&type, p, sizeof(type));
	type = sceNetNtohs(type) & NP_MATCHING2_ELEMENT_TYPE_MASK;
	sceClibMemcpy_safe(&count, p + sizeof(type), sizeof(count));
	count = sceNetNtohs(count);
	if (type == NP_MATCHING2_ELEMENT_NAMED_ID) {
		ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_NAMED_ID,
			p + NP_MATCHING2_ELEMENT_HEADER_SIZE, size - NP_MATCHING2_ELEMENT_HEADER_SIZE, count,
			(void **)array, count * sizeof(**array), decodeNamedIdItem, NULL);
		if (ret < 0)
			return ret;
		*num = ret;
	}
	return 0;
}

static const struct NpMatching2ElementSpec s_addressSpec[] = {
	{ NP_MATCHING2_ELEMENT_NAMED_ID, 1 },
};

static int decodeAddressName(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct NpMatching2AddressElement *address = (struct NpMatching2AddressElement *)arg;

	if (spec->type == NP_MATCHING2_ELEMENT_NAMED_ID)
		return npMatching2DecodeNamedId(data, size, &address->id, address->name);
	return 0;
}

int npMatching2DecodeAddress(const void *data, SceSize size,
	struct NpMatching2AddressElement *address)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	int ret;

	sceClibMemcpy_safe(&address->family, p, sizeof(address->family));
	sceClibMemcpy_safe(&address->port, p + 1, sizeof(address->port));
	sceClibMemcpy_safe(&address->flags, p + 3, sizeof(address->flags));
	ret = npMatching2DecodeElements(p + 4, size - 4, s_addressSpec, 1, decodeAddressName,
		address);
	if (ret >= 0)
		ret += 4;
	return ret;
}

static const struct NpMatching2ElementSpec s_roomFlagSpec[] = {
	{ NP_MATCHING2_ELEMENT_ROOM_FLAG_ATTR, 1 },
};

static const struct NpMatching2ElementSpec s_memberFlagSpec[] = {
	{ NP_MATCHING2_ELEMENT_MEMBER_FLAG_ATTR, 1 },
};

/* where the flag attribute of a flag filter goes */
struct FlagAttrTarget {
	SceUShort16 type;
	SceNpMatching2FlagAttr *flagAttr;
};

static int decodeFlagAttr(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct FlagAttrTarget *target = (struct FlagAttrTarget *)arg;

	if (spec->type == target->type) {
		sceClibMemcpy_safe(target->flagAttr, data, sizeof(*target->flagAttr));
		*target->flagAttr = sceNetNtohl(*target->flagAttr);
	}
	return 0;
}

int npMatching2DecodeFlagFilter(const void *data, SceSize size, SceUShort16 attrType,
	SceNpMatching2FlagAttr *flagFilter, SceNpMatching2FlagAttr *flagAttr)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	const struct NpMatching2ElementSpec *spec;
	struct FlagAttrTarget target;
	int ret;

	sceClibMemcpy_safe(flagFilter, p, sizeof(*flagFilter));
	*flagFilter = sceNetNtohl(*flagFilter);
	p += sizeof(*flagFilter);
	switch (attrType) {
	case NP_MATCHING2_ELEMENT_ROOM_FLAG_ATTR:
		spec = s_roomFlagSpec;
		break;
	case NP_MATCHING2_ELEMENT_MEMBER_FLAG_ATTR:
		spec = s_memberFlagSpec;
		break;
	default:
		return NP_MATCHING2_ERROR_ELEMENT_TYPE;
	}
	sceClibMemset(&target, 0, sizeof(target));
	target.flagAttr = flagAttr;
	target.type = attrType;
	ret = npMatching2DecodeElements(p, size - sizeof(*flagFilter), spec, 1, decodeFlagAttr,
		&target);
	if (ret >= 0)
		ret = p + ret - (const SceUChar8 *)data;
	return ret;
}

/* the server's dates: milliseconds since 1970; ticks: microseconds since year 1 */
#define RTC_TICK_UNIX_EPOCH	62135596800000000ULL

int npMatching2DecodeDate(const void *data, SceUShort16 size, SceRtcTick *date)
{
	SceUInt64 ms;

	sceClibMemcpy_safe(&ms, data, sizeof(ms));
	ms = sceNetNtohll(ms);
	if (ms != 0) {
		date->tick = ms * 1000 + RTC_TICK_UNIX_EPOCH;
	} else {
		ms = 0;
		sceClibMemset(date, 0, sizeof(*date));
	}
	return sizeof(ms);
}

int npMatching2DecodeBinAttr(const void *data, SceSize size, SceNpMatching2AttributeId id,
	struct NpMatching2BinAttrElement *attr)
{
	if (size != 0) {
		attr->ptr = npMatching2Malloc(size);
		if (attr->ptr == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		sceClibMemcpy_safe(attr->ptr, data, size);
	}
	attr->id = id;
	attr->size = size;
	return 0;
}

int npMatching2DecodeGroupConfig(const void *data, SceUShort16 size,
	struct NpMatching2GroupConfigElement *config)
{
	const SceUChar8 *p = (const SceUChar8 *)data;

	sceClibMemcpy_safe(&config->slotNum, p, sizeof(config->slotNum));
	sceClibMemcpy_safe(&config->withPassword, p + 1, sizeof(config->withPassword));
	sceClibMemcpy_safe(&config->label, p + 2, sizeof(config->label));
	return GROUP_CONFIG_ELEMENT_SIZE;
}

static const struct NpMatching2ElementSpec s_blobSpec[] = {
	{ NP_MATCHING2_ELEMENT_DATA, 1 },
};

static int decodeBlobData(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct NpMatching2BlobTarget *target = (struct NpMatching2BlobTarget *)arg;
	void **ptr;
	void *buf;
	SceSize dataSize = size;

	if (spec->type != NP_MATCHING2_ELEMENT_DATA)
		return 0;
	ptr = target->ptr;
	buf = *target->ptr;
	if (dataSize == 0) {
		if (buf != NULL) {
			npMatching2Free(buf);
			ptr = target->ptr;
		}
		*ptr = NULL;
		*target->size = 0;
		return 0;
	}
	if (buf == NULL) {
		*target->ptr = npMatching2Malloc(dataSize);
		buf = *target->ptr;
	} else if (*target->size < dataSize) {
		buf = npMatching2Realloc(buf, dataSize);
		if (buf == NULL)
			return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
		*target->ptr = buf;
		buf = *target->ptr;
	}
	if (buf == NULL)
		return SCE_NP_MATCHING2_ERROR_OUT_OF_MEMORY;
	sceClibMemcpy_safe(buf, data, dataSize);
	*target->size = dataSize;
	return 0;
}

int npMatching2DecodeBlob(const void *data, SceUShort16 size, void **ptr, SceSize *blobSize)
{
	struct NpMatching2BlobTarget target;

	sceClibMemset(&target, 0, sizeof(target));
	target.ptr = ptr;
	target.size = blobSize;
	return npMatching2DecodeElements(data, size, s_blobSpec, 1, decodeBlobData, &target);
}

int npMatching2DecodeLobbySession(const void *data, SceUShort16 size,
	struct NpMatching2JoinedSessionElement *session)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 worldNumber = 0;
	SceUShort16 lobbyNumber = 0;
	SceUShort16 roomNumber = 0;
	int ret;

	sceClibMemset(session, 0, sizeof(*session));
	sceClibMemcpy_safe(&session->sessionType, p, sizeof(session->sessionType));
	sceClibMemcpy_safe(&worldNumber, p + 1, sizeof(worldNumber));
	worldNumber = sceNetNtohs(worldNumber);
	sceClibMemcpy_safe(&lobbyNumber, p + 3, sizeof(lobbyNumber));
	lobbyNumber = sceNetNtohs(lobbyNumber);
	sceClibMemcpy_safe(&roomNumber, p + 5, sizeof(roomNumber));
	roomNumber = sceNetNtohs(roomNumber);
	session->worldNumber = worldNumber;
	session->roomNumber = roomNumber;
	session->lobbyNumber = lobbyNumber;
	ret = npMatching2DecodeDate(p + 7, size - 7, &session->joinDate);
	if (ret >= 0)
		ret += 7;
	return ret;
}

int npMatching2DecodeJoinedSession(const void *data, SceUShort16 size,
	struct NpMatching2JoinedSessionElement *session)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 serverId = 0;
	SceUShort16 worldNumber = 0;
	SceUShort16 lobbyNumber = 0;
	SceUShort16 roomNumber = 0;
	int ret;

	sceClibMemset(session, 0, sizeof(*session));
	sceClibMemcpy_safe(&session->sessionType, p, sizeof(session->sessionType));
	sceClibMemcpy_safe(&serverId, p + 1, sizeof(serverId));
	serverId = sceNetNtohs(serverId);
	sceClibMemcpy_safe(&worldNumber, p + 3, sizeof(worldNumber));
	worldNumber = sceNetNtohs(worldNumber);
	sceClibMemcpy_safe(&lobbyNumber, p + 5, sizeof(lobbyNumber));
	lobbyNumber = sceNetNtohs(lobbyNumber);
	sceClibMemcpy_safe(&roomNumber, p + 7, sizeof(roomNumber));
	roomNumber = sceNetNtohs(roomNumber);
	session->serverId = serverId;
	session->roomNumber = roomNumber;
	session->worldNumber = worldNumber;
	session->lobbyNumber = lobbyNumber;
	ret = npMatching2DecodeDate(p + 9, size - 9, &session->joinDate);
	if (ret >= 0)
		ret += 9;
	return ret;
}

static int decodeLobbySessionItem(SceUShort16 type, const void *data, SceUShort16 size,
	void *item, void *arg)
{
	int ret;

	ret = npMatching2DecodeLobbySession(data, size, (struct NpMatching2JoinedSessionElement *)item);
	if (ret >= 0)
		return sizeof(struct NpMatching2JoinedSessionElement);
	return ret;
}

int npMatching2DecodeJoinedSessions(const void *data, SceUShort16 size, SceUInt32 *num,
	struct NpMatching2JoinedSessionElement **array)
{
	const SceUChar8 *p = (const SceUChar8 *)data;
	SceUShort16 header[2];
	int ret;

	sceClibMemcpy_safe(&header[0], p, sizeof(header[0]));
	header[0] = sceNetNtohs(header[0]) & NP_MATCHING2_ELEMENT_TYPE_MASK;
	sceClibMemcpy_safe(&header[1], p + sizeof(header[0]), sizeof(header[1]));
	header[1] = sceNetNtohs(header[1]);
	if (header[0] == NP_MATCHING2_ELEMENT_SESSION) {
		/* the callback takes no argument: this one is the end of the header */
		ret = npMatching2DecodeElementArray(NP_MATCHING2_ELEMENT_SESSION,
			p + NP_MATCHING2_ELEMENT_HEADER_SIZE, size - NP_MATCHING2_ELEMENT_HEADER_SIZE,
			header[1], (void **)array, header[1] * sizeof(**array), decodeLobbySessionItem,
			&header[2]);
		if (ret < 0)
			return ret;
		*num = ret;
	}
	return 0;
}

static const struct NpMatching2ElementSpec s_optionSpec[] = {
	{ NP_MATCHING2_ELEMENT_DATA, 1 },
	{ NP_MATCHING2_ELEMENT_NP_ID, 0 },
	{ 12, 0 },
	{ 13, 0 },
};

static int decodeOptionElement(const struct NpMatching2ElementSpec *spec, const void *data,
	SceUShort16 size, void *arg)
{
	struct NpMatching2OptionElement **option = (struct NpMatching2OptionElement **)arg;
	int ret = 0;

	if (spec->type > NP_MATCHING2_ELEMENT_DATA) {
		if (spec->type == NP_MATCHING2_ELEMENT_NP_ID) {
			ret = npMatching2DecodeNpId(data, size, &(*option)->npId);
			if (ret >= 0)
				(*option)->withNpId = 1;
		}
	} else if (spec->type != 0 && size != 0) {
		sceClibMemcpy_safe(&(*option)->data, data, sizeof((*option)->data));
	}
	return ret;
}

int npMatching2DecodeOption(const void *data, SceUShort16 size,
	struct NpMatching2OptionElement *option)
{
	struct NpMatching2OptionElement *target;

	sceClibMemset(&target, 0, sizeof(target));
	target = option;
	return npMatching2DecodeElements(data, size, s_optionSpec, 4, decodeOptionElement, &target);
}
