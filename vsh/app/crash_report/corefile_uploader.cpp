/*
 * corefile_uploader.cpp: the uploader factory, the upload status and the uploader interface.
 */
#include "corefile_uploader.h"

UploadStatus::UploadStatus() : state(UPLOAD_STATE_IDLE), errorCode(0), progress(0), remainingSec(0)
{
}

ICorefileUploader *CreateCorefileUploader(int uploaderType)
{
	if (uploaderType == 1)
		return new DevCorefileUploader();
	if (uploaderType == 2)
		return new RetailCorefileUploader();
	return NULL;
}

ICorefileUploader::~ICorefileUploader()
{
}

ICorefileUploader::ICorefileUploader()
{
}
