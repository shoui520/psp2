/*
 * aio_return64(): aio_return() for a control block with a 64-bit offset.
 */

#include "aio_request.h"

ssize_t
aio_return64(struct aiocb64 *aiocb)
{
	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	return aiocb->__aio_return;
}
