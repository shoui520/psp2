/* The manual of a PlayStation title. */
#include <stddef.h>
#include <scetypes.h>
#include <file/localfile.h>
#include <std/string.h>
#include "manual.h"
#include "manual_source.h"
#include "psp_document.h"

using namespace paf;

PsoneDocumentFile::PsoneDocumentFile(const string &path)
	: PspDocument(path + string("/DOCUMENT.DAT")), m_titlePath(path), m_pages(NULL)
{
}

PsoneDocumentFile::~PsoneDocumentFile()
{
	delete[] m_pages;
}

int32_t PsoneDocumentFile::ReadIndex(const common::SharedPtr<File> &file,
				     const PsoneDocumentHeader *header)
{
	if (header->indexType == PSP_DOCUMENT_INDEX_SMALL) {
		typedef PsoneDocumentIndex<PSP_DOCUMENT_PAGE_NUM_SMALL> Index;
		Index *index = new Index;

		if (index == NULL)
			return MANUAL_ERROR_NO_MEMORY;
		if (file->Read(index, sizeof(*index)) < 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		if (PsoneDocumentCheckHash(index, index->hash, offsetof(Index, trailer)) != 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		PsoneDocumentDecrypt(index, offsetof(Index, trailer));
		if (index->pageNum > PSP_DOCUMENT_PAGE_NUM_SMALL) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		m_pageNum = index->pageNum;
		m_pages = new PspDocumentPage[index->pageNum];
		if (m_pages == NULL) {
			delete index;
			return MANUAL_ERROR_NO_MEMORY;
		}
		for (uint32_t i = 0; i < m_pageNum; i++) {
			m_pages[i].offset = index->entries[i].offset;
			m_pages[i].size = index->entries[i].size;
			if (m_pages[i].size > MANUAL_PAGE_SIZE_MAX) {
				delete index;
				return MANUAL_ERROR_BROKEN;
			}
		}
		delete index;
	} else if (header->indexType == PSP_DOCUMENT_INDEX_LARGE) {
		typedef PsoneDocumentIndex<PSP_DOCUMENT_PAGE_NUM_LARGE> Index;
		Index *index = new Index;

		if (index == NULL)
			return MANUAL_ERROR_NO_MEMORY;
		if (file->Read(index, sizeof(*index)) < 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		if (PsoneDocumentCheckHash(index, index->hash, offsetof(Index, trailer)) != 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		PsoneDocumentDecrypt(index, offsetof(Index, trailer));
		if (index->pageNum > PSP_DOCUMENT_PAGE_NUM_LARGE) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		m_pageNum = index->pageNum;
		m_pages = new PspDocumentPage[index->pageNum];
		if (m_pages == NULL) {
			delete index;
			return MANUAL_ERROR_NO_MEMORY;
		}
		for (uint32_t i = 0; i < m_pageNum; i++) {
			m_pages[i].offset = index->entries[i].offset;
			m_pages[i].size = index->entries[i].size;
			if (m_pages[i].size > MANUAL_PAGE_SIZE_MAX) {
				delete index;
				return MANUAL_ERROR_BROKEN;
			}
		}
		delete index;
	} else {
		return MANUAL_ERROR_BROKEN;
	}
	return 0;
}

int32_t PsoneDocumentFile::ReadHeader(const common::SharedPtr<File> &file,
				      PsoneDocumentHeader *header)
{
	PspDocumentFileHeader fileHeader;

	int32_t ret = file->Read(&fileHeader, sizeof(fileHeader));
	if (ret < 0)
		return ret;
	if (fileHeader.magic != PSP_DOCUMENT_FILE_MAGIC)
		return MANUAL_ERROR_BROKEN;

	ret = file->Read(header, sizeof(*header));
	if (ret < 0)
		return ret;
	if (PsoneDocumentCheckHash(header, header->hash, PSP_DOCUMENT_HEADER_SIZE) < 0)
		return MANUAL_ERROR_BROKEN;
	PsoneDocumentInitKey();
	ret = PsoneDocumentDecrypt(header, PSP_DOCUMENT_HEADER_SIZE);
	if (ret < 0)
		return ret;
	if (header->magic != PSP_DOCUMENT_MAGIC)
		return MANUAL_ERROR_BROKEN;
	return 0;
}

int32_t PsoneDocumentFile::Open()
{
	int32_t error = 0;
	PsoneDocumentHeader header;
	common::SharedPtr<File> file = LocalFile::Open(m_path.c_str(), 1, 0, &error);

	if (file.get() == NULL)
		return error;

	error = ReadHeader(file, &header);
	if (error >= 0) {
		error = ReadIndex(file, &header);
		if (error >= 0)
			error = 0;
	}
	file->Close();
	return error;
}

int32_t PsoneDocumentFile::GetPage(uint32_t page, PspDocumentPage *info)
{
	if (m_pages == NULL)
		return MANUAL_ERROR_NOT_READY;
	if (page > m_pageNum)
		return MANUAL_ERROR_BROKEN;
	info->offset = m_pages[page].offset;
	info->size = m_pages[page].size;
	return 0;
}

int32_t PsoneDocumentFile::Decrypt(void *data, int32_t size, uint32_t *imageSize)
{
	uint8_t *bytes = static_cast<uint8_t *>(data);
	PspDocumentPageHeader *header = static_cast<PspDocumentPageHeader *>(data);

	int32_t ret = PsoneDocumentCheckHash(data, &bytes[size - 16], size - 32);
	if (ret < 0)
		return ret;

	PsoneDocumentDecrypt(data, offsetof(PspDocumentPageHeader, parts));
	PspDocumentPart *parts = header->parts;
	PsoneDocumentDecrypt(parts, header->partNum * sizeof(parts[0]));

	uint8_t *body = reinterpret_cast<uint8_t *>(&parts[header->partNum]);
	for (uint32_t i = 0; i < header->partNum; i++)
		PsoneDocumentDecrypt(&body[header->parts[i].offset], parts[i].size);

	uint32_t head = header->partNum * sizeof(header->parts[0]);
	*imageSize = size - head - 64;
	sce_paf_memmove(data, &bytes[head + offsetof(PspDocumentPageHeader, parts)],
			size - head - 64);
	return 0;
}
