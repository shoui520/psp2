/* Reads a connection by lines. */
#include "precli.h"

void precliReaderInit(PrecliReader *reader, SaSocket *sock)
{
	reader->sock = sock;
	reader->pos = 0;
	reader->size = 0;
}

int precliReaderGetLine(PrecliReader *reader, char *line, int size, int *length)
{
	char *pos = line;
	char *end = line + size;
	int ret = PREMO_ERROR_HTTP_CLOSED;

	while (pos < end) {
		if (reader->pos >= reader->size) {
			reader->pos = 0;
			ret = SaSocketRecv(reader->sock, reader->buf, sizeof(reader->buf),
					   (int *)&reader->size);
			if (ret != 0)
				break;
			if (reader->size == 0) {
				ret = PREMO_ERROR_HTTP_CLOSED;
				break;
			}
		}

		char c = reader->buf[reader->pos++];
		if (c == '\r')
			continue;
		if (c == '\n') {
			*pos = '\0';
			ret = 0;
			break;
		}
		*pos++ = c;
		ret = PREMO_ERROR_HTTP_CLOSED;
	}
	*length = pos - line;
	return ret;
}
