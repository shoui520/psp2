/* The manual of a PSP title. A title with a license has a key of its own for it. */
#include <stddef.h>
#include <scetypes.h>
#include <file/localfile.h>
#include <std/string.h>
#include "manual.h"
#include "manual_source.h"
#include "psp_document.h"

extern "C" int vshNpDrmGetLegacyDocKey(const void *license, const void *docInfo, int size,
				       void *key);

using namespace paf;

/* paf: the file does not exist */
#define PAF_ERROR_NO_FILE	((int32_t)0x80AF5022)
#define PSP_LICENSE_SIZE_MAX	512
#define PSP_CONTENT_ID_SIZE	48
#define PSP_DOCUMENT_KEY_SIZE	16

PspDocumentFile::PspDocumentFile(const string &path)
	: PspDocument(path + string("/DOCUMENT.DAT")), m_titlePath(path), m_pages(NULL)
{
}

PspDocumentFile::~PspDocumentFile()
{
	delete[] m_pages;
}

int32_t PspDocumentFile::ReadIndex(const common::SharedPtr<File> &file,
				   const PspDocumentHeader *header)
{
	if (header->indexType == PSP_DOCUMENT_INDEX_SMALL) {
		typedef PspDocumentIndex<PSP_DOCUMENT_PAGE_NUM_SMALL> Index;
		Index *index = new Index;

		if (index == NULL)
			return MANUAL_ERROR_NO_MEMORY;
		if (file->Read(index, sizeof(*index)) < 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		if (PspDocumentCheckHash(index, index->hash, offsetof(Index, trailer)) != 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		PspDocumentDecrypt(index, offsetof(Index, trailer));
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
		typedef PspDocumentIndex<PSP_DOCUMENT_PAGE_NUM_LARGE> Index;
		Index *index = new Index;

		if (index == NULL)
			return MANUAL_ERROR_NO_MEMORY;
		if (file->Read(index, sizeof(*index)) < 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		if (PspDocumentCheckHash(index, index->hash, offsetof(Index, trailer)) != 0) {
			delete index;
			return MANUAL_ERROR_BROKEN;
		}
		PspDocumentDecrypt(index, offsetof(Index, trailer));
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

int32_t PspDocumentFile::LoadLicense(const string &path, void **license)
{
	int32_t error = 0;

	*license = NULL;
	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), 1, 0, &error);
	if (error < 0)
		return error;

	int32_t size = file->GetFileSize();
	if (size < 0) {
		error = size;
		goto failed;
	}
	*license = operator new(PSP_LICENSE_SIZE_MAX);
	if (*license == NULL) {
		error = MANUAL_ERROR_NO_MEMORY;
		goto failed;
	}
	if ((uint32_t)size > PSP_LICENSE_SIZE_MAX) {
		error = MANUAL_ERROR_BAD_LICENSE;
		goto failed;
	}
	sce_paf_memset(*license, 0, PSP_LICENSE_SIZE_MAX);
	error = file->Read(*license, size);
	if (error < 0) {
		file->Close();
		goto failed;
	}
	file->Close();
	return 0;

failed:
	file->Close();
	if (*license != NULL) {
		operator delete(*license);
		*license = NULL;
	}
	return error;
}

/* the path up to its colon */
int32_t PspDocumentFile::GetDevice(const string &path, string &device)
{
	uint32_t pos = path.find(':');

	if (pos == string::npos)
		return MANUAL_ERROR_BAD_PATH;
	device = path.substr(0, pos + 1);
	return 0;
}

int32_t PspDocumentFile::LoadFile(const string &path, uint8_t **data, int32_t *size)
{
	int32_t error = 0;

	*data = NULL;
	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), 1, 0, &error);
	if (error < 0)
		return error;

	*size = file->GetFileSize();
	if (*size < 0) {
		error = *size;
		goto failed;
	}
	*data = new uint8_t[*size];
	if (*data == NULL) {
		error = MANUAL_ERROR_NO_MEMORY;
		goto failed;
	}
	error = file->Read(*data, *size);
	if (error < 0)
		goto failed;
	file->Close();
	return 0;

failed:
	file->Close();
	if (*data != NULL) {
		delete[] *data;
		*data = NULL;
		*size = 0;
	}
	return error;
}

/* the key from the title's license, or the common one for a title without DOCINFO.EDAT */
int32_t PspDocumentFile::InitKey(const string &path)
{
	uint8_t *docInfo = NULL;
	int32_t docInfoSize = 0;
	char contentId[PSP_CONTENT_ID_SIZE + 1];

	int32_t ret = LoadFile(path, &docInfo, &docInfoSize);
	if (ret < 0) {
		if (ret == PAF_ERROR_NO_FILE) {
			PspDocumentInitKey();
			return 0;
		}
		return ret;
	}
	sce_paf_strncpy(contentId, (const char *)&docInfo[16], PSP_CONTENT_ID_SIZE);

	string device;
	ret = GetDevice(path, device);
	if (ret < 0)
		return ret;

	string licensePath = device + string("pspemu/PSP/LICENSE/") + string(contentId) +
			     string(".rif");
	void *license = NULL;
	ret = LoadLicense(licensePath, &license);
	if (ret >= 0) {
		uint8_t key[PSP_DOCUMENT_KEY_SIZE];

		sce_paf_memset(key, 0, sizeof(key));
		ret = vshNpDrmGetLegacyDocKey(license, docInfo, docInfoSize, key);
		if (ret >= 0) {
			if (PspDocumentSetKey(key, sizeof(key)) < 0)
				ret = MANUAL_ERROR_BROKEN;
			else
				ret = 0;
		}
	}
	operator delete(license);
	delete[] docInfo;
	return ret;
}

int32_t PspDocumentFile::ReadHeader(const common::SharedPtr<File> &file,
				    PspDocumentHeader *header)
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
	ret = PspDocumentCheckHash(header, header->hash, PSP_DOCUMENT_HEADER_SIZE);
	if (ret < 0)
		return ret;

	string docInfoPath = m_titlePath + string("/DOCINFO.EDAT");
	ret = InitKey(docInfoPath);
	if (ret < 0)
		return ret;
	ret = PspDocumentDecrypt(header, PSP_DOCUMENT_HEADER_SIZE);
	if (ret < 0)
		return ret;
	if (header->magic != PSP_DOCUMENT_MAGIC)
		return MANUAL_ERROR_BROKEN;
	return 0;
}

int32_t PspDocumentFile::Open()
{
	int32_t error = 0;
	PspDocumentHeader header;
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

int32_t PspDocumentFile::GetPage(uint32_t page, PspDocumentPage *info)
{
	if (m_pages == NULL)
		return MANUAL_ERROR_NOT_READY;
	if (page > m_pageNum)
		return MANUAL_ERROR_BROKEN;
	info->offset = m_pages[page].offset;
	info->size = m_pages[page].size;
	return 0;
}

int32_t PspDocumentFile::Decrypt(void *data, int32_t size, uint32_t *imageSize)
{
	uint8_t *bytes = static_cast<uint8_t *>(data);
	PspDocumentPageHeader *header = static_cast<PspDocumentPageHeader *>(data);
	uint32_t bodySize = size - 48;

	int32_t ret = PspDocumentCheckHash(data, &bytes[size - 32], bodySize);
	if (ret < 0)
		return ret;

	PspDocumentDecrypt(data, offsetof(PspDocumentPageHeader, parts));
	PspDocumentPart *parts = header->parts;
	PspDocumentDecrypt(parts, header->partNum * sizeof(parts[0]));

	for (uint32_t i = 0; i < header->partNum; i++) {
		uint32_t offset = header->partNum * sizeof(header->parts[0]) +
				  header->parts[i].offset + offsetof(PspDocumentPageHeader, parts);
		if ((offset & 3) != 0)
			return -1;

		uint32_t partSize = parts[i].size;
		if ((partSize & 3) != 0)
			return -1;
		if (offset > bodySize)
			return -1;
		if (bodySize < partSize)
			return -1;
		if (bodySize < offset + partSize)
			return -1;
		PspDocumentDecrypt(&bytes[offset], partSize);
	}

	uint32_t head = header->partNum * sizeof(header->parts[0]) +
			offsetof(PspDocumentPageHeader, parts);
	*imageSize = size - head;
	sce_paf_memmove(data, &bytes[head], size - head);
	return 0;
}
