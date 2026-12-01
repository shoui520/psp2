/*
 * aio_return(): what a finished request's read or write returned.
 */

#include "aio_request.h"

ssize_t
aio_return(struct aiocb *aiocb)
{
	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	return aiocb->__aio_return;
}
