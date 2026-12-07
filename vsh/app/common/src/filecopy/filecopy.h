/*
 * filecopy: copies a directory tree with a reader and a writer thread for each file,
 * two files at a time, through a pool of buffers the caller lends.
 */
#ifndef VSH_APP_COMMON_FILECOPY_H
#define VSH_APP_COMMON_FILECOPY_H

#include <stdint.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <dir/dir.h>

#define FILECOPY_ERROR			(-2146401792)	/* 0x80108200 */
#define FILECOPY_ERROR_NOT_INITIALIZED	(-2146401791)	/* 0x80108201 */

/* whether to copy this entry of srcDir (a directory entry is asked before its tree) */
typedef int (*FileCopyFilter)(paf::DirEnt *entry, const char *srcDir);

/* Copies the tree at srcDir into the existing directory dstDir. Each of the bufferCount
   buffers holds one read at a time. */
int fileCopy(const char *srcDir, const char *dstDir,
	     paf::common::SharedPtr<paf::Buffer> *buffers, uint32_t bufferCount,
	     FileCopyFilter filter);

/* the bytes written so far, in clusters once a file is complete */
int64_t fileCopyGetWroteSize(void);

#endif
