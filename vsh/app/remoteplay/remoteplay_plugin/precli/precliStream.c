/* Reads a stream's packets out of an HTTP answer's chunks into its ring. */
#include <std/stdlib.h>
#include <std/string.h>
#include "precli.h"

/* PrecliStream.state */
enum {
	STREAM_CHUNK_SIZE,
	STREAM_RESERVE,
	STREAM_PACKET,
	STREAM_CHUNK_END
};

#define STREAM_REPEAT_TIMESTAMP	1920

/* takes what is left of the lines' buffer before the connection's next bytes */
static inline int Receive(PrecliReader *reader, void *buf, unsigned int size, int *received)
{
	char *pos = buf;
	unsigned int buffered = reader->size - reader->pos;
	int ret = 0;

	if (buffered != 0) {
		if (buffered > size)
			buffered = size;
		sce_paf_memcpy(pos, &reader->buf[reader->pos], buffered);
		reader->pos += buffered;
		size -= buffered;
		pos += buffered;
	}
	if (size != 0) {
		ret = SaSocketRecv(reader->sock, pos, size, received);
		*received += buffered;
	} else {
		*received = buffered;
	}
	return ret;
}

int precliStreamReceive(PrecliStream *stream, void *cipher, uint8_t keyFrame)
{
	int received = 0;
	int ret = 0;
	char state;

	do {
		state = stream->state;
		switch (state) {
		case STREAM_CHUNK_SIZE:
			ret = precliReaderGetLine(&stream->reader, &stream->buf[stream->lineSize],
						  sizeof(stream->buf) - stream->lineSize,
						  &received);
			stream->lineSize += received;
			if (ret == 0) {
				stream->chunkSize = sce_paf_strtol(stream->buf, NULL, 16);
				if (stream->chunkSize <= 0 ||
				    stream->chunkSize > stream->packetMax) {
					ret = PREMO_ERROR_HTTP_CLOSED;
				} else {
					stream->lineSize = 0;
					stream->state = STREAM_RESERVE;
				}
			} else if (ret == PREMO_ERROR_NET_TIMEOUT) {
				ret = 0;
			}
			break;
		case STREAM_RESERVE:
			stream->packet = SaRingReserve(&stream->ring, stream->chunkSize);
			if (stream->packet != NULL)
				stream->state = STREAM_PACKET;
			break;
		case STREAM_PACKET: {
			PrecliPacket *packet;

			do {
				ret = Receive(&stream->reader,
					      (char *)stream->packet + stream->received,
					      stream->chunkSize - stream->received, &received);
				stream->received += received;
				if (ret == PREMO_ERROR_NET_TIMEOUT)
					return 0;
				if (ret != 0 || received <= 0)
					return ret;
			} while (stream->received < stream->chunkSize);

			packet = stream->packet;
			stream->packetType = PRECLI_PACKET_TYPE(packet);
			if (stream->chunkSize != PRECLI_PACKET_HEADER_SIZE &&
			    (packet->flags[stream->encryptedFlag] & 1))
				precliCipherDecrypt(cipher, packet->data,
						    (stream->chunkSize - PRECLI_PACKET_HEADER_SIZE) &
							    ~15,
						    stream->config->auth.key,
						    stream->config->auth.iv);
			packet = stream->packet;
			uint32_t timestamp = __builtin_rev(packet->timestamp);
			if (timestamp == stream->timestamp)
				timestamp += STREAM_REPEAT_TIMESTAMP;
			packet->timestamp = timestamp;
			stream->timestamp = timestamp;
			if (packet->flags[PRECLI_FLAG_FRAME] == keyFrame)
				stream->keyTimestamp = timestamp;
			SaRingCommit(&stream->ring, stream->chunkSize);
			stream->received = 0;
			stream->state = STREAM_CHUNK_END;
			break;
		}
		case STREAM_CHUNK_END:
			ret = precliReaderGetLine(&stream->reader, &stream->buf[stream->lineSize],
						  sizeof(stream->buf) - stream->lineSize,
						  &received);
			stream->lineSize += received;
			if (ret == 0) {
				stream->lineSize = 0;
				stream->state = STREAM_CHUNK_SIZE;
			} else if (ret == PREMO_ERROR_NET_TIMEOUT) {
				ret = 0;
			}
			break;
		}
	} while (state != stream->state);
	return ret;
}
