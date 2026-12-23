/*
 * A page of an encrypted document as a file of paf: opened at the page's place in the document,
 * read and decrypted whole.
 */
#ifndef GAME_MANUAL_PSP_DOCUMENT_PAGE_FILE_H
#define GAME_MANUAL_PSP_DOCUMENT_PAGE_FILE_H

#include <stdint.h>
#include <allocator/heap_allocator.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <file/localfile.h>
#include <thread/thread.h>

class PspDocument;

class PspDocumentPageFile : public paf::File {
public:
	class OpenArg : public paf::File::OpenArg {
	public:
		const char *filename;
		uint32_t offset;
		uint32_t size;
		PspDocument *document;
	};

	explicit PspDocumentPageFile(uint8_t *buffer);
	virtual ~PspDocumentPageFile();

	static paf::common::SharedPtr<paf::File> Open(const char *filename, uint32_t offset,
						      uint32_t size, int32_t *error,
						      uint8_t *buffer, PspDocument *document);

	virtual int32_t GetFileType() const;
	virtual int32_t GetCapability() const;
	virtual int64_t GetFileSize() const;
	virtual int32_t Open(const paf::File::OpenArg *param);
	virtual int32_t OpenAsync(const paf::File::OpenArg *param);
	virtual int32_t Close();
	virtual int32_t CloseAsync();
	virtual bool IsOpened() const;
	virtual bool IsEof();
	virtual int32_t Abort();
	virtual int32_t Read(void *buf, size_t nbyte);
	virtual int32_t ReadAsync(void *buf, size_t nbyte);
	virtual int32_t Write(const void *buf, size_t nbyte);
	virtual int32_t WriteAsync(const void *buf, size_t nbyte);
	virtual int64_t Seek(int64_t offset, int32_t whence);
	virtual int32_t SeekAsync(int64_t offset, int32_t whence);
	virtual int32_t Flush();
	virtual int32_t FlushAsync();
	virtual int32_t WaitAsync(int64_t *result);
	virtual int32_t PollAsync(int64_t *result);
	/* File's own in older versions of paf */
	virtual int32_t EnableOption(uint32_t option)
	{
		return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
	}
	virtual int32_t DisableOption(uint32_t option)
	{
		return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
	}

	int32_t ReadPage() const;

	mutable paf::thread::RMutex m_mutex;
	paf::LocalFileImpl *m_impl;
	paf::memory::HeapAllocator *m_allocator;
	uint32_t m_offset;
	uint32_t m_size;
	uint8_t *m_buffer;
	mutable uint32_t m_imageSize;
	PspDocument *m_document;
};

#endif
