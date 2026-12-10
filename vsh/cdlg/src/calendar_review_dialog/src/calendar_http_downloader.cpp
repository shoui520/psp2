/*
 * Sony CalendarCore HTTP icon downloader singleton (0x81054d3a..0x81056120).
 */
#include <file/httpfile.h>

#include "calendar_nsx_types.h"
#include "cal_core_const.h"
#include "cal_tz_const.h"

static const paf::string kHttpGetMethod("GET");

CalendarHttpDownloader *CalendarHttpDownloader::s_instance = NULL;

CalendarHttpDownloader *CalendarHttpDownloader::Instance()
{
	if (s_instance == NULL)
		s_instance = new CalendarHttpDownloader();
	return s_instance;
}

CalendarHttpDownloader::~CalendarHttpDownloader()
{
}

paf::common::SharedPtr<CalendarHttpDownloadResult> CalendarHttpDownloader::DownloadIcon(
	uint16_t calendarId, const paf::string &url)
{
	if (calendarId == 0 || url.empty())
		return paf::common::SharedPtr<CalendarHttpDownloadResult>();

	paf::HttpFile::OpenArg arg;
	paf::HttpFile file;

	arg.ParseUrl(url.c_str());
	arg.method = kHttpGetMethod;
	if (file.Open(&arg) != 0)
		return paf::common::SharedPtr<CalendarHttpDownloadResult>();

	uint8_t *buf = NULL;
	SceSize dataSize = 0;
	uint16_t statusCode = 0;
	file.GetResponseCode(statusCode);
	if (statusCode == 200) {
		paf::File *filePtr = &file;
		int64_t fileSize = filePtr->GetFileSize();
		if (fileSize > 0 && fileSize <= 0x2000) {
			buf = new uint8_t[(SceSize)fileSize];
			int readRet = filePtr->Read(buf, (SceSize)fileSize);
			dataSize = (SceSize)fileSize;
			if (readRet < 0) {
				delete[] buf;
				buf = NULL;
			}
		} else {
			buf = NULL;
			dataSize = 0;
		}
	}
	file.Close();

	if (buf != NULL && dataSize != 0) {
		paf::common::SharedPtr<CalendarHttpDownloadResult> result(
			new CalendarHttpDownloadResult(calendarId, url));
		result->SetBuffer(buf, dataSize);
		return result;
	}
	return paf::common::SharedPtr<CalendarHttpDownloadResult>();
}
