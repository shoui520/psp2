/*
 * aio_fsync64(): aio_fsync() for a control block with a 64-bit offset.
 */

#include "aio_request.h"

int
aio_fsync64(int op, struct aiocb64 *aiocb)
{
	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	if (fcntl(aiocb->aio_fildes, F_GETFL) < 0) {
		errno = EBADF;
		return -1;
	}
	if (op != O_SYNC) {
		errno = EINVAL;
		return -1;
	}
	aiocb->aio_lio_opcode = AIO_OPCODE_SYNC;
	aiocb->aio_reqprio = 0;
	if (aio_request_enqueue((struct aiocb *)aiocb) == NULL)
		return -1;
	return 0;
}
