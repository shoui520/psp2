/*
 * dev_corefile_uploader.cpp: DevCorefileUploader, which posts the core file to the URL in the registry.
 */
#include "corefile_uploader.h"

#include <std/string.h>
#include <regmgr/regmgr.h>

using namespace paf;

#define CREPO_ERR_INVALID_ARG	((int)0x80010016)
#define CREPO_ERR_HTTP_STATUS	((int)0xFF000001)

DevCorefileUploader::DevCorefileUploader()
{
}

DevCorefileUploader::~DevCorefileUploader()
{
}

int DevCorefileUploader::Start(const UploadRequest *request)
{
	if (request->corefilePath == NULL || request->titleId == NULL)
		return CREPO_ERR_INVALID_ARG;
	return UploaderBase::Start(request);
}

int DevCorefileUploader::DoUpload()
{
	char urlBuf[1024];
	sce_paf_memset(urlBuf, 0, sizeof(urlBuf));

	int ret = sceRegMgrGetKeyStr("/CONFIG/COREDUMP/UPLOADER", "url", urlBuf, sizeof(urlBuf));
	if (ret != 0)
		return ret;

	MultipartFormData form;
	string fileName;
	ret = PathUtil::ExtractFileName(m_corefilePath, fileName);
	if (ret != 0)
		return ret;

	ret = form.AddFilePart(string("corefile"), fileName, m_corefilePath);
	if (ret != 0)
		return ret;

	if (m_comment.length() != 0) {
		string commentFileName;
		ret = PathUtil::ReplaceExtension(fileName, string("-comment.txt"), commentFileName);
		if (ret != 0)
			return ret;
		ret = form.AddTextPart(string("comment"), commentFileName, m_comment);
		if (ret != 0)
			return ret;
	}

	int totalSize = m_http.ComputeMultipartSize(form);
	BeginProgress((uint32_t)totalSize);

	int statusCode = 0;
	common::SharedPtr<Buffer> responseBody;
	ret = m_http.PostMultipart(string(urlBuf), form, this, &statusCode, &responseBody, NULL);
	if (ret != 0)
		return ret;

	if (statusCode == 200)
		SetDone();
	else
		SetError(CREPO_ERR_HTTP_STATUS);
	return 0;
}

void DevCorefileUploader::Execute()
{
	int ret = DoUpload();
	if (ret != 0)
		SetError(ret);
}

void DevCorefileUploader::OnProgress(uint32_t bytesSent)
{
	AdvanceProgress(bytesSent);
}
