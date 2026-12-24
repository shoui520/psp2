/* The start of an HTTP answer, which each connection checks for itself. */
#ifndef REMOTEPLAY_PRECLI_HTTP_H
#define REMOTEPLAY_PRECLI_HTTP_H

#include <std/string.h>
#include "precli.h"

static inline int CheckStatusLine(const char *line)
{
	if (sce_paf_strncmp("HTTP/1.1 ", line, sce_paf_strlen("HTTP/1.1 ")) != 0)
		return PREMO_ERROR_HTTP_RESPONSE;
	line += sce_paf_strlen("HTTP/1.1 ");
	if (sce_paf_strncmp("200", line, sce_paf_strlen("200")) != 0)
		return PREMO_ERROR_HTTP_STATUS;
	return 0;
}

/* reads an answer up to the end of its header */
static inline int ReceiveHeader(PrecliReader *reader, char *buf)
{
	int length;

	int ret = precliReaderGetLine(reader, buf, PRECLI_BUFFER_SIZE, &length);
	if (ret == 0) {
		ret = CheckStatusLine(buf);
		if (ret == 0) {
			do {
				ret = precliReaderGetLine(reader, buf, PRECLI_BUFFER_SIZE, &length);
			} while (ret == 0 && length != 0);
		}
	}
	return ret;
}

#endif /* REMOTEPLAY_PRECLI_HTTP_H */
