/*
 * backup_restore_pipe.cpp: the pipe between two stage threads (0x8100405C-0x81004904): a ring
 * buffer in a memory block, a mutex and a condition variable.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/new>

#include "backup_restore_internal.h"

#define PIPE_NAME_MAX		0x20
#define PIPE_OBJECT_NAME_MAX	0x80

Pipe::Pipe(SceSize size, const char *name, int *error)
{
	char objectName[PIPE_OBJECT_NAME_MAX];

	status = PIPE_STATUS_INIT;
	BACKUP_RESTORE_ASSERT(sce_paf_strlen(name) < PIPE_NAME_MAX);
	BACKUP_RESTORE_ASSERT(sce_paf_strlen("BackupRestore_PipeMx_") + sce_paf_strlen(name) < PIPE_OBJECT_NAME_MAX);
	BACKUP_RESTORE_ASSERT(sce_paf_strlen("BackupRestore_PipeCv_") + sce_paf_strlen(name) < PIPE_OBJECT_NAME_MAX);
	BACKUP_RESTORE_ASSERT(size != 0 && error != NULL);
	*error = 0;
	sce_paf_strncpy(this->name, name, PIPE_NAME_MAX);
	ring = new RingBuffer(size, error);
	if (ring == NULL)
		return;

	sce_paf_strncpy(objectName, "BackupRestore_PipeMx_", PIPE_OBJECT_NAME_MAX);
	sce_paf_strncat(objectName, this->name, PIPE_OBJECT_NAME_MAX - sce_paf_strlen("BackupRestore_PipeMx_"));
	mutex = sceKernelCreateMutex(objectName, SCE_KERNEL_MUTEX_ATTR_TH_PRIO, 0, NULL);
	if (mutex >= 0) {
		sce_paf_strncpy(objectName, "BackupRestore_PipeCv_", PIPE_OBJECT_NAME_MAX);
		sce_paf_strncat(objectName, this->name, PIPE_OBJECT_NAME_MAX - sce_paf_strlen("BackupRestore_PipeCv_"));
		cond = sceKernelCreateCond(objectName, SCE_KERNEL_COND_ATTR_TH_PRIO, mutex, NULL);
		if (cond >= 0) {
			dataSize = ring->getDataSize();
			freeSize = ring->getFreeSize();
			postedError = 0;
			status = PIPE_STATUS_OPEN;
			writerWaiting = false;
			totalReadSize = 0;
			totalWrittenSize = 0;
			return;
		}
		BACKUP_RESTORE_PRINT_ERROR();
		*error = cond;
	} else {
		BACKUP_RESTORE_PRINT_ERROR();
		*error = mutex;
	}
	status = PIPE_STATUS_CLOSED;
	if (mutex >= 0) {
		sceKernelDeleteMutex(mutex);
		mutex = -1;
	}
	if (ring != NULL) {
		delete ring;
		ring = NULL;
	}
}

Pipe::~Pipe()
{
	status = PIPE_STATUS_CLOSED;
	if (cond >= 0) {
		sceKernelDeleteCond(cond);
		cond = -1;
	}
	if (mutex >= 0) {
		sceKernelDeleteMutex(mutex);
		mutex = -1;
	}
	if (ring != NULL) {
		delete ring;
		ring = NULL;
	}
}

int Pipe::read(void *dst, SceSize size, SceSize *readSize)
{
	int ret;
	int ret2;

	BACKUP_RESTORE_ASSERT(dst != NULL && readSize != NULL);
	*readSize = 0;
	ret = sceKernelLockMutex(mutex, 1, NULL);
	BACKUP_RESTORE_ASSERT(ret == 0);
	while (dataSize == 0 && status == PIPE_STATUS_OPEN) {
		ret = sceKernelWaitCond(cond, NULL);
		BACKUP_RESTORE_ASSERT(ret == 0);
	}
	ret = sceKernelUnlockMutex(mutex, 1);
	BACKUP_RESTORE_ASSERT(ret == 0);
	if (status != PIPE_STATUS_OPEN && status != PIPE_STATUS_EOF) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret2 = SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
		if (postedError != 0)
			ret2 = postedError;
		return ret2;
	}

	ring->read(dst, size, readSize);
	ret = sceKernelLockMutex(mutex, 1, NULL);
	BACKUP_RESTORE_ASSERT(ret == 0);
	if (freeSize == 0) {
		ret = sceKernelSignalCondAll(cond);
		BACKUP_RESTORE_ASSERT(ret == 0);
	}
	dataSize = ring->getDataSize();
	freeSize = ring->getFreeSize();
	totalReadSize += *readSize;
	ret = sceKernelUnlockMutex(mutex, 1);
	BACKUP_RESTORE_ASSERT(ret == 0);
	return 0;
}

int Pipe::read2(void *dst, SceSize size, SceSize *readSize)
{
	char *p = (char *)dst;
	SceSize total;
	SceSize chunk;
	int ret;

	BACKUP_RESTORE_ASSERT(dst != NULL && readSize != NULL);
	ret = 0;
	total = 0;
	while (size != 0 && ret == 0) {
		ret = read(p, size, &chunk);
		if (ret == 0 && chunk == 0)
			break;
		size -= chunk;
		total += chunk;
		p += chunk;
	}
	*readSize = total;
	return ret;
}

int Pipe::write(const void *src, SceSize size, SceSize *writtenSize)
{
	int ret;
	int ret2;

	BACKUP_RESTORE_ASSERT(src != NULL && writtenSize != NULL);
	*writtenSize = 0;
	ret = sceKernelLockMutex(mutex, 1, NULL);
	BACKUP_RESTORE_ASSERT(ret == 0);
	while (freeSize == 0 && status == PIPE_STATUS_OPEN) {
		ret = sceKernelWaitCond(cond, NULL);
		BACKUP_RESTORE_ASSERT(ret == 0);
	}
	ret = sceKernelUnlockMutex(mutex, 1);
	BACKUP_RESTORE_ASSERT(ret == 0);
	if (status != PIPE_STATUS_OPEN && status != PIPE_STATUS_EOF) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret2 = SCE_BACKUP_RESTORE_ERROR_NOT_STARTED;
		if (postedError != 0)
			ret2 = postedError;
		return ret2;
	}

	ring->write(src, size, writtenSize);
	ret = sceKernelLockMutex(mutex, 1, NULL);
	BACKUP_RESTORE_ASSERT(ret == 0);
	if (dataSize == 0 || writerWaiting) {
		ret = sceKernelSignalCondAll(cond);
		BACKUP_RESTORE_ASSERT(ret == 0);
	}
	dataSize = ring->getDataSize();
	freeSize = ring->getFreeSize();
	totalWrittenSize += *writtenSize;
	ret = sceKernelUnlockMutex(mutex, 1);
	BACKUP_RESTORE_ASSERT(ret == 0);
	return 0;
}

int Pipe::write2(const void *src, SceSize size, SceSize *writtenSize)
{
	const char *p = (const char *)src;
	SceSize total;
	SceSize chunk;
	int ret;

	BACKUP_RESTORE_ASSERT(src != NULL);
	ret = 0;
	total = 0;
	while (size != 0 && ret == 0) {
		ret = write(p, size, &chunk);
		size -= chunk;
		total += chunk;
		p += chunk;
	}
	if (writtenSize != NULL)
		*writtenSize = total;
	return ret;
}

int Pipe::setStatus(int status, int error)
{
	int ret;

	ret = sceKernelLockMutex(mutex, 1, NULL);
	BACKUP_RESTORE_ASSERT(ret == 0);
	this->status = status;
	postedError = error;
	ret = sceKernelSignalCondAll(cond);
	BACKUP_RESTORE_ASSERT(ret == 0);
	ret = sceKernelUnlockMutex(mutex, 1);
	BACKUP_RESTORE_ASSERT(ret == 0);
	return 0;
}

void Pipe::getStatus(int *status, int *error)
{
	BACKUP_RESTORE_ASSERT(status != NULL);
	*status = this->status;
	if (error != NULL)
		*error = postedError;
}

bool Pipe::waitData(SceSize size)
{
	int ret;

	BACKUP_RESTORE_ASSERT(size != 0);
	ret = sceKernelLockMutex(mutex, 1, NULL);
	BACKUP_RESTORE_ASSERT(ret == 0);
	writerWaiting = true;
	while (dataSize < size && status == PIPE_STATUS_OPEN) {
		ret = sceKernelWaitCond(cond, NULL);
		BACKUP_RESTORE_ASSERT(ret == 0);
	}
	writerWaiting = false;
	ret = sceKernelUnlockMutex(mutex, 1);
	BACKUP_RESTORE_ASSERT(ret == 0);
	return size <= dataSize;
}

RestoreErrorList::RestoreErrorList()
{
	errors = new paf::vector<RestoreError>;
}

RestoreErrorList::~RestoreErrorList()
{
	if (errors != NULL) {
		delete errors;
		errors = NULL;
	}
}

void RestoreErrorList::clear(void)
{
	if (errors != NULL)
		errors->clear();
}

void RestoreErrorList::add(const char *path, int error)
{
	if (errors != NULL && errors->size() < RESTORE_ERROR_LIST_MAX) {
		RestoreError entry(path, error);

		errors->push_back(entry);
	}
}
