/*
 * SceNpMatching2: the transactions, a request in flight with what it was sent for, and the
 * message headers a connection reads (file name ours: the binary does not name it).
 */

#include "np_matching2_internal.h"

int npMatching2ReadPacketHeader(const void *data, SceSize size,
	struct NpMatching2PacketHeader *header, SceUShort16 *bodySize)
{
	int ret;

	ret = npMatching2DecodePacketHeader(data, size, header);
	if (ret >= 0 && bodySize != NULL)
		*bodySize = header->length - sizeof(*header);
	return ret;
}

int npMatching2ReadReplyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header, SceUShort16 *bodySize)
{
	int ret;

	ret = npMatching2DecodeReplyHeader(data, size, header);
	if (ret >= 0 && bodySize != NULL)
		*bodySize = size - sizeof(*header);
	return ret;
}

int npMatching2ReadNotifyHeader(const void *data, SceSize size,
	struct NpMatching2MessageHeader *header, SceUShort16 *bodySize)
{
	int ret;

	ret = npMatching2DecodeNotifyHeader(data, size, header);
	if (ret >= 0 && bodySize != NULL)
		*bodySize = size - sizeof(*header);
	return ret;
}

/* the two commands that check the title's passphrase (names ours) */
#define NP_MATCHING2_COMMAND_LOGIN		0x1001
#define NP_MATCHING2_COMMAND_LOGIN_SSL		0x1007

bool npMatching2IsUnexpectedError(SceUShort16 command, SceUChar8 errorCode)
{
	if (errorCode == NP_MATCHING2_SERVER_ERROR_CODE(SCE_NP_MATCHING2_SERVER_ERROR_NO_SUCH_CONTEXT))
		return false;
	if ((command == NP_MATCHING2_COMMAND_LOGIN || command == NP_MATCHING2_COMMAND_LOGIN_SSL) &&
		errorCode == NP_MATCHING2_SERVER_ERROR_CODE(
		SCE_NP_MATCHING2_SERVER_ERROR_TITLE_PASSPHRASE_MISMATCH))
		return false;
	return true;
}
