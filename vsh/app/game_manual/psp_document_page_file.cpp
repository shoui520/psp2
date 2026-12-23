/* A page of an encrypted document as a file of paf, after paf's own LocalFile. */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/string.h>
#include <src/misc/file/localfile_platform.h>
#include "psp_document_page_file.h"
#include "manual_source.h"

/* GetGlobalHeapAllocator, exported by its C name. */
extern "C" paf::memory::HeapAllocator *GetGlobalHeapAllocator(void);

using namespace paf;

PspDocumentPageFile::PspDocumentPageFile(uint8_t *buffer)
	: m_mutex("SceManual", 0), m_impl(NULL), m_offset(0), m_size(0), m_buffer(buffer),
	  m_imageSize(0), m_document(NULL)
{
	m_allocator = GetGlobalHeapAllocator();
	if (m_allocator != NULL) {
		void *work = m_allocator->sce_paf_memalign(8, sizeof(LocalFilePsp2Impl));

		if (work != NULL)
			m_impl = new (work) LocalFilePsp2Impl();
	}
}

common::SharedPtr<File> PspDocumentPageFile::Open(const char *filename, uint32_t offset,
						  uint32_t size, int32_t *error, uint8_t *buffer,
						  PspDocument *document)
{
	PspDocumentPageFile *file = new PspDocumentPageFile(buffer);

	if (file == NULL) {
		if (error != NULL)
			*error = SCE_PAF_ERROR_FILE_NO_MEMORY;
		return common::SharedPtr<File>();
	}

	OpenArg arg;

	arg.file_type = Type_Local;
	arg.filename = filename;
	arg.offset = offset;
	arg.size = size;
	arg.document = document;

	int32_t ret = file->Open(&arg);

	if (error != NULL)
		*error = ret;
	if (file->IsOpened())
		return common::SharedPtr<File>(file);
	delete file;
	return common::SharedPtr<File>();
}

int32_t PspDocumentPageFile::Close()
{
	m_mutex.Lock();
	if (!IsOpened()) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_NOT_OPENED;
	}
	if (m_impl == NULL) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_NO_MEMORY;
	}

	int32_t ret = m_impl->Close();

	m_mutex.Unlock();
	return ret;
}

PspDocumentPageFile::~PspDocumentPageFile()
{
	PspDocumentPageFile::Close();
	if (m_impl != NULL) {
		m_impl->~LocalFileImpl();
		if (m_allocator != NULL)
			m_allocator->sce_paf_free(m_impl);
		m_impl = NULL;
	}
}

int32_t PspDocumentPageFile::GetFileType() const
{
	return Type_Local;
}

int32_t PspDocumentPageFile::GetCapability() const
{
	return 0x47;
}

/* the page read into the buffer and decrypted */
int32_t PspDocumentPageFile::ReadPage() const
{
	if (m_impl->Seek(m_offset, 0) < 0)
		return 0;
	if (m_buffer == NULL)
		return SCE_PAF_ERROR_FILE_NO_MEMORY;

	int32_t ret = m_impl->Read(m_buffer, m_size);
	if (ret >= 0) {
		if (m_document == NULL)
			return ret;
		ret = m_document->Decrypt(m_buffer, m_size, &m_imageSize);
		if (ret >= 0)
			return ret;
	}
	m_imageSize = 0;
	return ret;
}

int64_t PspDocumentPageFile::GetFileSize() const
{
	if (m_imageSize != 0)
		return m_imageSize;

	int32_t ret = ReadPage();
	if (ret < 0)
		return ret;
	return m_imageSize;
}

int32_t PspDocumentPageFile::Open(const File::OpenArg *param)
{
	m_mutex.Lock();
	if (param == NULL) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_INVALID_ARGUMENT;
	}
	if (GetFileType() != param->file_type) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_INVALID_ARGUMENT;
	}

	const OpenArg *arg = static_cast<const OpenArg *>(param);
	const char *filename = arg->filename;

	m_offset = arg->offset;
	m_size = arg->size;
	m_document = arg->document;
	if (m_impl == NULL) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_NO_MEMORY;
	}

	int32_t ret = m_impl->Open(filename, 1, 0);

	m_mutex.Unlock();
	return ret;
}

int32_t PspDocumentPageFile::OpenAsync(const File::OpenArg *param)
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int32_t PspDocumentPageFile::CloseAsync()
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

bool PspDocumentPageFile::IsOpened() const
{
	m_mutex.Lock();
	if (m_impl == NULL) {
		m_mutex.Unlock();
		return false;
	}

	bool ret = m_impl->IsOpened();

	m_mutex.Unlock();
	return ret;
}

bool PspDocumentPageFile::IsEof()
{
	return true;
}

int32_t PspDocumentPageFile::Abort()
{
	m_mutex.Lock();
	if (m_impl == NULL) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_NO_MEMORY;
	}

	int32_t ret = m_impl->Abort();

	m_mutex.Unlock();
	return ret;
}

int32_t PspDocumentPageFile::Read(void *buf, size_t nbyte)
{
	m_mutex.Lock();
	if (m_impl == NULL) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_NO_MEMORY;
	}
	if (nbyte != m_imageSize) {
		m_mutex.Unlock();
		return SCE_PAF_ERROR_FILE_INVALID_ARGUMENT;
	}

	int32_t ret = ReadPage();
	if (ret < 0) {
		m_mutex.Unlock();
		return ret;
	}
	sce_paf_memcpy(buf, m_buffer, nbyte);
	m_mutex.Unlock();
	return 0;
}

int32_t PspDocumentPageFile::ReadAsync(void *buf, size_t nbyte)
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int32_t PspDocumentPageFile::Write(const void *buf, size_t nbyte)
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int32_t PspDocumentPageFile::WriteAsync(const void *buf, size_t nbyte)
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int64_t PspDocumentPageFile::Seek(int64_t offset, int32_t whence)
{
	return offset;
}

int32_t PspDocumentPageFile::SeekAsync(int64_t offset, int32_t whence)
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int32_t PspDocumentPageFile::Flush()
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int32_t PspDocumentPageFile::FlushAsync()
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int32_t PspDocumentPageFile::WaitAsync(int64_t *result)
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}

int32_t PspDocumentPageFile::PollAsync(int64_t *result)
{
	return SCE_PAF_ERROR_FILE_NOT_SUPPORTED;
}
