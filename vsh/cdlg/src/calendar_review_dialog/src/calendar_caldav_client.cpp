/*
 * Sony CalendarCore CalDavClient (0x8104c274..0x8104ec5c).
 */
#include <std/stdlib.h>

#include "calendar_collection_google_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"

namespace {

static const int kCalErrInternal      = (int)0x80108613;
static const int kCalErrHttpResponse  = (int)0x8010861A;
static const int kCalErrParseFailed   = (int)0x80108665;
static const int kCalErrAuthExpired   = (int)0x80108671;
static const int kHttpErrUnauthorized = (int)0x80AF50B1;

} /* namespace */

/* 0x8104c274 */
CalDavClient::CalDavClient()
{
}

/* 0x8104c282 */
void CalDavClient::Reset()
{
}

/* 0x8104c284 */
int CalDavClient::FetchCtag(const CalDavRequestContext *ctx, paf::string *outCtag)
{
	int err = 0;
	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;

	builder.BuildPropFindCtag(ctx, &openArg);

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		if (openRet == kHttpErrUnauthorized)
			return kCalErrAuthExpired;
		return openRet;
	}

	uint16_t statusCode = 0;
	if (httpFile.GetResponseCode(statusCode) != 0) {
		err = kCalErrHttpResponse;
	} else {
		CalDavResponseParser parser;
		if (!parser.ParseCtag(&httpFile, outCtag))
			err = kCalErrParseFailed;
	}

	httpFile.Close();
	return err;
}

/* 0x8104c590 */
int CalDavClient::FetchCalendarQuery(const CalDavRequestContext *ctx,
				     const CalDavTimeRangeFilter *filter,
				     paf::vector<CalDavResourceRef> *outRefs)
{
	int err = 0;
	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;

	builder.BuildCalendarQuery(ctx, filter, &openArg);

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		if (openRet == kHttpErrUnauthorized)
			return kCalErrAuthExpired;
		return openRet;
	}

	uint16_t statusCode = 0;
	if (httpFile.GetResponseCode(statusCode) != 0) {
		err = kCalErrHttpResponse;
	} else {
		CalDavResponseParser parser;
		if (!parser.ParseResourceList(&httpFile, outRefs))
			err = kCalErrParseFailed;
	}

	httpFile.Close();
	return err;
}

/* 0x8104c8a0 */
int CalDavClient::FetchMultiGet(
	const CalDavRequestContext *ctx,
	paf::vector<CalDavResourceRef> *refs,
	const paf::string *minEtag,
	paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *outEvents)
{
	int err = 0;
	paf::vector<CalDavResourceRef> filtered;

	for (paf::vector<CalDavResourceRef>::iterator it = refs->begin();
	     it != refs->end(); ++it) {
		int64_t refEtag = sce_paf_atoll(it->etag.c_str());
		if (refEtag > sce_paf_atoll(minEtag->c_str()))
			filtered.push_back(*it);
	}

	if (!filtered.empty()) {
		paf::HttpFile::OpenArg openArg;
		CalDavRequestBuilder builder;
		paf::string body;

		builder.BuildMultiGet(ctx, &openArg, &body, &filtered);

		paf::HttpFile httpFile;
		int openRet = httpFile.Open(&openArg);

		if (openRet != 0) {
			httpFile.Close();
			if (openRet == kHttpErrUnauthorized)
				return kCalErrAuthExpired;
			return openRet;
		}

		uint16_t statusCode = 0;
		if (httpFile.GetResponseCode(statusCode) != 0) {
			err = kCalErrHttpResponse;
		} else {
			CalDavResponseParser parser;
			if (!parser.ParseEvents(&httpFile, outEvents))
				err = kCalErrParseFailed;
		}

		httpFile.Close();
	}

	return err;
}

/* 0x8104ccd8 */
int CalDavClient::FetchEvent(const CalDavRequestContext *ctx,
			     const CalDavResourceRef *ref, paf::string *outIcs)
{
	int err = 0;
	paf::vector<CalDavResourceRef> singleRef;

	singleRef.push_back(*ref);

	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;
	paf::string body;

	builder.BuildMultiGet(ctx, &openArg, &body, &singleRef);

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		if (openRet == kHttpErrUnauthorized)
			return kCalErrAuthExpired;
		return openRet;
	}

	uint16_t statusCode = 0;
	if (httpFile.GetResponseCode(statusCode) != 0) {
		err = kCalErrHttpResponse;
	} else {
		CalDavResponseParser parser;
		if (!parser.ParseSingleIcs(&httpFile, outIcs))
			err = kCalErrParseFailed;
	}

	httpFile.Close();
	return err;
}

/* 0x8104d064 */
int CalDavClient::PutSchedules(
	const CalDavRequestContext *ctx,
	paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > *schedules,
	bool isCreate, const paf::string *existingIcs)
{
	int err = 0;
	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;
	paf::string body("");

	if (builder.BuildPutSchedule(ctx, &openArg, &body, schedules, isCreate, existingIcs) != 0)
		return kCalErrInternal;

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		if (openRet == kHttpErrUnauthorized)
			return kCalErrAuthExpired;
		return openRet;
	}

	uint16_t statusCode = 0;
	int codeRet = httpFile.GetResponseCode(statusCode);

	if (isCreate) {
		if (statusCode != 201)
			err = kCalErrHttpResponse;
	} else {
		if (statusCode != 204 && statusCode != 201)
			err = kCalErrHttpResponse;
	}
	if (codeRet != 0)
		err = kCalErrHttpResponse;

	httpFile.Close();
	return err;
}

/* 0x8104d4a8 */
int CalDavClient::DeleteSchedule(const CalDavRequestContext *ctx,
				 const CalendarSchedule *schedule)
{
	int err = 0;
	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;

	if (builder.BuildDeleteSchedule(ctx, &openArg, schedule) != 0)
		return kCalErrInternal;

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		if (openRet == kHttpErrUnauthorized)
			return kCalErrAuthExpired;
		return openRet;
	}

	uint16_t statusCode = 0;
	int codeRet = httpFile.GetResponseCode(statusCode);

	if (statusCode != 204)
		err = kCalErrHttpResponse;
	if (codeRet != 0)
		err = kCalErrHttpResponse;

	httpFile.Close();
	return err;
}

/* 0x8104d864 */
int CalDavClient::CheckAuth(const CalDavRequestContext *ctx)
{
	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;

	builder.BuildHeadAuth(ctx, &openArg);

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		if (openRet == kHttpErrUnauthorized)
			return kCalErrAuthExpired;
		return openRet;
	}

	uint16_t statusCode = 0;
	httpFile.GetResponseCode(statusCode);

	int err = kCalErrHttpResponse;
	if (statusCode == 200)
		err = 0;

	httpFile.Close();
	return err;
}

/* 0x8104db4e */
int CalDavClient::FetchCollections(const CalDavRequestContext *ctx,
				   const paf::string *encodedUser,
				   paf::vector<CalDavCollectionInfo> *outCols)
{
	int err = 0;
	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;

	builder.BuildPropFindCollections(ctx, &openArg);

	paf::HttpFile httpFile;
	int openRet = httpFile.Open(&openArg);

	if (openRet != 0) {
		httpFile.Close();
		if (openRet == kHttpErrUnauthorized)
			return kCalErrAuthExpired;
		return openRet;
	}

	uint16_t statusCode = 0;
	if (httpFile.GetResponseCode(statusCode) != 0) {
		err = kCalErrHttpResponse;
	} else {
		CalDavResponseParser parser;
		if (!parser.ParseCollections(&httpFile, *encodedUser, outCols))
			err = kCalErrParseFailed;
	}

	httpFile.Close();
	return err;
}

/* 0x8104de5e */
int CalDavClient::FetchIcsFeed(const CalDavRequestContext *ctx,
			       paf::common::SharedPtr<paf::HttpFile> *outFile)
{
	paf::HttpFile::OpenArg openArg;
	CalDavRequestBuilder builder;

	builder.BuildGetIcsFeed(ctx, &openArg);

	if (outFile->get() == NULL)
		*outFile = paf::common::SharedPtr<paf::HttpFile>(new paf::HttpFile());

	int openRet = (*outFile)->Open(&openArg);
	if (openRet != 0)
		return openRet;
	return 0;
}
