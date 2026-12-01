/*
 * aio_write(): a write as a request.
 */

#include "aio_request.h"

int
aio_write(struct aiocb *aiocb)
{
	int result = 0;

	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	if (aio_check(aiocb) == -1)
		return -1;
	aiocb->__aio_return = 0;
	if (aiocb->aio_lio_opcode != LIO_WRITE)
		aiocb->aio_lio_opcode = LIO_WRITE;
	aiocb->__aio_error = EINPROGRESS;
	if (aio_request_enqueue(aiocb) == NULL)
		result = -1;
	return result;
}
