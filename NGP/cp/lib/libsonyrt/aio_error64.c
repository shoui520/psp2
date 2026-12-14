/*
 * aio_error64(): aio_error() for a control block with a 64-bit offset.
 */

#include "aio_request.h"

int
aio_error64(const struct aiocb64 *aiocb)
{
	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	return aiocb->__aio_error;
}
