/*
 * aio_read64(): a read at a 64-bit offset as a request, and the check of a control block
 * that aio_write64() shares.
 */

#include "aio_request.h"

int
aio_check64(struct aiocb64 *aiocb)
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
aio_read64(struct aiocb64 *aiocb)
{
	int result = 0;

	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	if (aio_check64(aiocb) == -1)
		return -1;
	aiocb->__aio_return = 0;
	if (aiocb->aio_lio_opcode != (LIO_READ | AIO_OPCODE_OFFSET64))
		aiocb->aio_lio_opcode = (LIO_READ | AIO_OPCODE_OFFSET64);
	aiocb->__aio_error = EINPROGRESS;
	if (aio_request_enqueue((struct aiocb *)aiocb) == NULL)
		result = -1;
	return result;
}
