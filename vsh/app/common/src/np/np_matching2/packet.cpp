/*
 * SceNpMatching2: the messages of the matching protocol, their headers and fields to and from
 * the wire (file name ours: the binary does not name it).
 */

#include <libkernel/libkernel.h>
#include <net/inet.h>
#include "np_matching2_internal.h"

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
