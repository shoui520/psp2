/*
 * SceBackupRestore links zlib without a C library: zutil.c's default allocator calls malloc and
 * free through weak references, which stay NULL in this module.
 */
#ifndef BACKUP_RESTORE_ZLIB_WEAK_ALLOC_H
#define BACKUP_RESTORE_ZLIB_WEAK_ALLOC_H

#include <stddef.h>

extern void *malloc(size_t size) __attribute__((weak));
extern void free(void *ptr) __attribute__((weak));

#endif /* BACKUP_RESTORE_ZLIB_WEAK_ALLOC_H */
