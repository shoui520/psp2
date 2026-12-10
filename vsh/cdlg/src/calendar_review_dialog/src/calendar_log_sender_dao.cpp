/*
 * Sony CalendarCore HTTP event log sender DAO (0x810c78d8..0x810c7e22).
 */
#include <file/httpfile.h>

#include "calendar_nsx_types.h"

static const paf::string kLogSenderHttpGet("GET");

LogSenderDao::LogSenderDao()
{
}

LogSenderDao::~LogSenderDao()
{
}

int LogSenderDao::BuildLogUrl(paf::common::SharedPtr<CalendarLogPayload> payload,
			      paf::common::SharedPtr<CalendarLogDest> dest, paf::string &outUrl)
{
	int ret = (int)0x80108650;
	outUrl = dest->GetDest();
	outUrl += "?";
	outUrl.append(payload->GetPayload());
	if (!outUrl.empty())
		ret = 0;
	return ret;
}

int LogSenderDao::SaveLog(paf::common::SharedPtr<CalendarLogPayload> payload,
			  paf::common::SharedPtr<CalendarLogDest> dest)
{
	paf::string url("");
	int ret = BuildLogUrl(payload, dest, url);
	if (ret == 0) {
		paf::HttpFile::OpenArg arg;
		arg.method = kLogSenderHttpGet;
		arg.ParseUrl(url.c_str());
		arg.open_flag = paf::HttpFile::OpenArg::SUPPRESS_3G_ACCESS;

		paf::HttpFile file;
		ret = file.Open(&arg);
		file.Close();
	}
	return ret;
}
