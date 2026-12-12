/*
 * retail_corefile_uploader.cpp: RetailCorefileUploader, which uploads the encrypted crash report through the CDN and RCR hosts.
 */
#include "corefile_uploader.h"

#include <std/string.h>
#include <file/localfile.h>

using namespace paf;

#define CREPO_ERR_INVALID_ARG	((int)0x80010016)
#define CREPO_ERR_NO_MEMORY	((int)0x8001000C)
#define CREPO_ERR_HTTP_STATUS	((int)0xFF000001)

static const char *const kCrashReportCafPath = "ux0:data/crash_report.caf";
static const char *const kRetailAuthHeader = "Basic NFdXTFpKdDkwOldvdElJb2M2";

RetailCorefileUploader::RetailCorefileUploader()
{
}

RetailCorefileUploader::~RetailCorefileUploader()
{
}

int RetailCorefileUploader::Start(const UploadRequest *request)
{
	if ((request->corefilePath == NULL) != (request->titleId == NULL))
		return CREPO_ERR_INVALID_ARG;

	if (!LocalFile::Exists(kCrashReportCafPath) &&
	    (request->corefilePath == NULL || request->titleId == NULL))
		return CREPO_ERR_INVALID_ARG;

	return UploaderBase::Start(request);
}

int RetailCorefileUploader::UploadCorefile(const string &rcrHost, const string &logParam,
					   const MultipartFormData &form, bool isProduct,
					   int *statusCode)
{
	string url("https://");
	url.append(rcrHost);
	url += "/crashrecorder/rest/recv/uploadcore/";
	url.append(m_titleId);
	url += "/";
	url.append(logParam);
	url += "?bucket=VITA-";
	url += isProduct ? "PRODUCT" : "SYSTEM";

	common::SharedPtr<Buffer> responseBody;
	return m_http.PostMultipart(url, form, this, statusCode, &responseBody, kRetailAuthHeader);
}

int RetailCorefileUploader::RequestPermission(const string &rcrHost, CafCryptoHelper *crypto,
					      int *statusCode)
{
	(void)crypto;
	string url("https://");
	url.append(rcrHost);
	url += "/crashrecorder/rest/recv/requestpermission/";
	url.append(m_titleId);
	url += (m_comment.length() != 0) ? "?comment=1" : "?comment=0";

	common::SharedPtr<Buffer> responseBody;
	return m_http.Get(url, statusCode, &responseBody, kRetailAuthHeader);
}

int RetailCorefileUploader::FetchConfig(const string &cdnHost, const string &logParam,
					int *statusCode, common::SharedPtr<Buffer> *configBody)
{
	string url("http://");
	url.append(cdnHost);
	url += "/download/crepo/VITA/";
	url.append(m_titleId);
	url += "/config.xml?log=";
	url.append(logParam);

	return m_http.Get(url, statusCode, configBody, NULL);
}

int RetailCorefileUploader::BuildUploadForm(CafCryptoHelper *crypto, MultipartFormData *form,
					    uint32_t keySelect, int cipherMode, const void *iv)
{
	string fileName;
	int ret = PathUtil::ExtractFileName(m_corefilePath, fileName);
	if (ret != 0)
		return ret;

	ret = form->AddFilePart(string("corefile"), fileName, m_corefilePath);
	if (ret != 0)
		return ret;

	if (m_comment.length() != 0) {
		string commentFileName;
		ret = PathUtil::ReplaceExtension(fileName, string("-comment.caf"), commentFileName);
		if (ret != 0)
			return ret;

		size_t alignedLen = (m_comment.length() + 15) & ~15u;
		common::SharedPtr<MallocBuffer> plainBuf = MallocBuffer::Allocate(alignedLen);
		sce_paf_memset(plainBuf->GetAddr(), 0, plainBuf->GetSize());
		sce_paf_memcpy(plainBuf->GetAddr(), m_comment.c_str(), m_comment.length());

		common::SharedPtr<Buffer> cafBuf;
		ret = crypto->BuildSingleSegmentCaf(plainBuf, &cafBuf, keySelect, cipherMode, iv);
		if (ret != 0)
			return ret;

		form->AddBufferPart(string("comment"), commentFileName, cafBuf);
	}

	return 0;
}

int RetailCorefileUploader::ReadCafHeader1(common::SharedPtr<File> file, CafCryptoHelper *crypto,
					   CafHeader *header, CafSegmentInfo *seg0,
					   CafSegmentHash *hash0)
{
	if (file->GetFileSize() < 192)
		return CREPO_ERR_INVALID_ARG;

	common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate(192);
	if (buf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	int nread = file->Read(buf->GetAddr(), buf->GetSize());
	if (nread != (int)buf->GetSize())
		return (nread < 0) ? nread : CREPO_ERR_INVALID_ARG;

	return crypto->ParseHeader1(buf, header, seg0, hash0);
}

int RetailCorefileUploader::LoadCrashReportCaf(CafCryptoHelper *crypto)
{
	int32_t openErr = 0;
	common::SharedPtr<File> file = LocalFile::Open(kCrashReportCafPath, 1, 0, &openErr);
	if (openErr != 0)
		return openErr;

	CafHeader header;
	CafSegmentInfo seg0;
	CafSegmentHash hash0;
	int ret = ReadCafHeader1(file, crypto, &header, &seg0, &hash0);
	if (ret != 0)
		return ret;

	if (file->Seek(0, 1) != (int64_t)seg0.offset)
		return CREPO_ERR_INVALID_ARG;

	common::SharedPtr<MallocBuffer> segBuf = MallocBuffer::Allocate((size_t)seg0.size);
	if (segBuf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	int nread = file->Read(segBuf->GetAddr(), segBuf->GetSize());
	if (nread != (int)segBuf->GetSize())
		return (nread < 0) ? nread : CREPO_ERR_INVALID_ARG;

	ret = crypto->DecryptAndVerifySegment(segBuf, segBuf, (int)header.keySelect,
					      (int)seg0.cipherMode, seg0.iv, hash0.digest);
	if (ret != 0)
		return ret;

	string payload(static_cast<const char *>(segBuf->GetAddr()), segBuf->GetSize());
	size_t nul1 = payload.find('\0');
	if (nul1 == string::npos)
		return CREPO_ERR_INVALID_ARG;

	m_corefilePath = payload.substr(0, nul1);

	size_t nul2 = payload.find('\0', nul1 + 1);
	if (nul2 == string::npos)
		return CREPO_ERR_INVALID_ARG;

	m_titleId = payload.substr(nul1 + 1, nul2 - (nul1 + 1));
	return 0;
}

int RetailCorefileUploader::ReadCafHeader2(common::SharedPtr<File> file, CafCryptoHelper *crypto,
					   CafHeader *header, CafSegmentInfo *seg0,
					   CafSegmentHash *hash0, CafSegmentInfo *seg1,
					   CafSegmentHash *hash1)
{
	if (file->GetFileSize() < 304)
		return CREPO_ERR_INVALID_ARG;

	common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate(304);
	if (buf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	int nread = file->Read(buf->GetAddr(), buf->GetSize());
	if (nread != (int)buf->GetSize())
		return (nread < 0) ? nread : CREPO_ERR_INVALID_ARG;

	return crypto->ParseHeader2(buf, header, seg0, hash0, seg1, hash1);
}

int RetailCorefileUploader::ReadCrashSummary(common::SharedPtr<File> file, uint64_t offset,
					     uint32_t size, CafCryptoHelper *crypto,
					     int keySelect, int cipherMode, const void *iv,
					     const void *expectedDigest, CrashSummary *outSummary)
{
	if ((uint64_t)file->Seek(0, 1) != offset)
		return CREPO_ERR_INVALID_ARG;

	common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate(size);
	if (buf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	int nread = file->Read(buf->GetAddr(), buf->GetSize());
	if (nread != (int)buf->GetSize())
		return (nread < 0) ? nread : CREPO_ERR_INVALID_ARG;

	return outSummary->DecryptFromBuffer(buf, crypto, keySelect, cipherMode, iv, expectedDigest);
}

int RetailCorefileUploader::DoUpload()
{
	CafCryptoHelper crypto;

	if (m_corefilePath.length() == 0) {
		int ret = LoadCrashReportCaf(&crypto);
		if (ret != 0)
			return ret;
	}

	int32_t openErr = 0;
	common::SharedPtr<File> file = LocalFile::Open(m_corefilePath.c_str(), 1, 0, &openErr);
	if (openErr != 0)
		return openErr;

	CafHeader header;
	CafSegmentInfo seg0;
	CafSegmentInfo seg1;
	CafSegmentHash hash0;
	CafSegmentHash hash1;

	int ret = ReadCafHeader2(file, &crypto, &header, &seg0, &hash0, &seg1, &hash1);
	if (ret != 0)
		return ret;

	CrashSummary summary;
	ret = ReadCrashSummary(file, seg1.offset, (uint32_t)seg1.size, &crypto,
			       (int)header.keySelect, (int)seg1.cipherMode, seg1.iv,
			       hash1.digest, &summary);
	if (ret != 0)
		return ret;

	ret = file->Close();
	if (ret != 0)
		return ret;

	MultipartFormData form;
	ret = BuildUploadForm(&crypto, &form, (uint32_t)header.keySelect,
			      (int)seg0.cipherMode, seg0.iv);
	if (ret != 0)
		return ret;

	int totalSize = m_http.ComputeMultipartSize(form);
	BeginProgress((uint32_t)totalSize + 20480u);

	HostnameResolver resolver;
	string cdnHost;
	string logParam;
	common::SharedPtr<Buffer> configBody;

	ret = resolver.ResolveCdnHostname(&crypto, &cdnHost);
	if (ret != 0)
		return ret;

	ret = summary.EncodeQueryParam(&crypto, (int)seg1.cipherMode, seg1.iv, &logParam);
	if (ret != 0)
		return ret;

	int statusCode = 0;
	ret = FetchConfig(cdnHost, logParam, &statusCode, &configBody);
	if (ret != 0)
		return ret;

	if (statusCode != 200 && statusCode != 404) {
		SetError(CREPO_ERR_HTTP_STATUS);
		return 0;
	}

	AdvanceProgress(10240);

	if (statusCode != 404) {
		int skip = ConfigFilter::ShouldSkipUpload(configBody, &crypto, summary, m_titleId);
		if (skip == 1) {
			SetDone();
			return 0;
		}
		if (skip < 0)
			return skip;
	}

	string rcrHost;
	ret = resolver.ResolveRcrHostname(&crypto, &rcrHost);
	if (ret != 0)
		return ret;

	ret = RequestPermission(rcrHost, &crypto, &statusCode);
	if (ret != 0)
		return ret;

	if (statusCode == 403) {
		SetDone();
		return 0;
	}

	AdvanceProgress(10240);

	bool isProduct;
	if (seg0.cipherMode == 1)
		isProduct = true;
	else if (seg0.cipherMode == 2)
		isProduct = false;
	else
		return CREPO_ERR_INVALID_ARG;

	ret = UploadCorefile(rcrHost, logParam, form, isProduct, &statusCode);
	if (ret != 0)
		return ret;

	if (statusCode == 200)
		SetDone();
	else
		SetError(CREPO_ERR_HTTP_STATUS);
	return 0;
}

void RetailCorefileUploader::Execute()
{
	int ret = DoUpload();
	if (ret != 0)
		SetError(ret);
}

void RetailCorefileUploader::OnProgress(uint32_t bytesSent)
{
	AdvanceProgress(bytesSent);
}
