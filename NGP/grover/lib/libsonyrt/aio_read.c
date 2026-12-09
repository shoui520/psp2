/*
 * aio_read(): a read as a request, and the check of a control block that aio_write()
 * shares.
 */

#include "aio_request.h"

int
aio_check(struct aiocb *aiocb)
{
	if (aiocb->aio_reqprio < 0) {
		errno = EINVAL;
		return -1;
	}
	if (fcntl(aiocb->aio_fildes, F_GETFL) < 0) {
		errno = EBADF;
		return -1;
	}
	if (aiocb->aio_offset < 0) {
		errno = EINVAL;
		return -1;
	}
	return 0;
}

int
aio_read(struct aiocb *aiocb)
{
	int result = 0;

	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	if (aio_check(aiocb) == -1)
		return -1;
	aiocb->__aio_return = 0;
	if (aiocb->aio_lio_opcode != LIO_READ)
		aiocb->aio_lio_opcode = LIO_READ;
	aiocb->__aio_error = EINPROGRESS;
	if (aio_request_enqueue(aiocb) == NULL)
		result = -1;
	return result;
}
