/*
 * aio_cancel(): the requests of a file, or one of them, taken back while they wait.
 */

#include "aio_request.h"

int
aio_cancel(int fildes, struct aiocb *aiocb)
{
	struct aio_request *request, *next;
	int result;

	if (fcntl(fildes, F_GETFL) < 0) {
		errno = EBADF;
		return -1;
	}
	mutex_lock(&aio_mutex);
	if (aiocb != NULL) {
		if (aiocb->__aio_error != EINPROGRESS) {
			mutex_unlock(&aio_mutex);
			return AIO_ALLDONE;
		}
		request = aio_request_find(aiocb);
		if (request == NULL) {
			mutex_unlock(&aio_mutex);
			errno = EINVAL;
			return -1;
		}
		if (request->state & AIO_REQUEST_RUNNING) {
			result = AIO_NOTCANCELED;
		} else if (request->state & AIO_REQUEST_QUEUED) {
			aio_request_unlink(request);
			request->aiocb->__aio_error = ECANCELED;
			request->aiocb->__aio_return = -1;
			aio_request_complete(request);
			aio_request_free(request);
			result = AIO_CANCELED;
		} else {
			mutex_unlock(&aio_mutex);
			return AIO_ALLDONE;
		}
		mutex_unlock(&aio_mutex);
		return result;
	}

	/* no answer yet */
	result = 9999;
	for (request = aio_request_list; request != NULL; request = next) {
		if (request->aiocb->aio_fildes != fildes) {
			next = request->next;
			continue;
		}
		if (!(request->state & AIO_REQUEST_QUEUED)) {
			next = request->next;
			result = AIO_NOTCANCELED;
			continue;
		}
		next = request->next;
		aio_request_unlink(request);
		request->aiocb->__aio_error = ECANCELED;
		request->aiocb->__aio_return = -1;
		aio_request_complete(request);
		aio_request_free(request);
		if (result != AIO_NOTCANCELED)
			result = AIO_CANCELED;
	}
	mutex_unlock(&aio_mutex);
	if (result == 9999)
		result = AIO_ALLDONE;
	return result;
}
