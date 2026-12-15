#ifndef GAIKAI_HTTP_CLIENT_VITA_H
#define GAIKAI_HTTP_CLIENT_VITA_H

#include <scetypes.h>

class HttpClientVita {
public:
	HttpClientVita();
	~HttpClientVita();

	int init();
	int term();
	int downloadToFile(const char *url, const char *file);
	int downloadToBuffer(const char *url, void **outBuf, SceSize *outSize);
};

#endif
