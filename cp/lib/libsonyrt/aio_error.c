/*
 * aio_error(): the error of a request, EINPROGRESS until it is over.
 */

#include "aio_request.h"

int
aio_error(const struct aiocb *aiocb)
{
	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	return aiocb->__aio_error;
}
