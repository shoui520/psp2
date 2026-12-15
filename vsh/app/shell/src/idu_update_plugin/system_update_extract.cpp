/*
 * system_update_extract.cpp: SystemUpdateExtractJob and PUP/SWU path helpers
 * for SceIduUpdate (vs0:vsh/shell/idu_update_plugin.suprx).
 */
#include "idu_update_jobs.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <file/localfile.h>
#include <bXCe/bxce_internal.h>
#include <updater_core/updater_core.h>
#include <system_update_wordprocessor.h>

using namespace paf;

static char s_pupInfoPath[64];
static char s_swuSelfPath[64];

/* 0x81006798 */
const char *systemUpdateGetPupPath(void)
{
	return sceUpdaterGetPupPath();
}

/* 0x810067A0 */
const char *systemUpdateGetPupInfoPath(void)
{
	string path(sceUpdaterGetWorkingDirectory());
	path += "/";
	path += "PupInfo";
	sce_paf_strncpy(s_pupInfoPath, path.c_str(), sizeof(s_pupInfoPath) - 1);
	return s_pupInfoPath;
}

/* 0x810068D4 */
const char *systemUpdateGetSwuPath(void)
{
	string path(sceUpdaterGetWorkingDirectory());
	path += "/";
	path += "psp2swu.self";
	sce_paf_strncpy(s_swuSelfPath, path.c_str(), sizeof(s_swuSelfPath) - 1);
	return s_swuSelfPath;
}

/* 0x81006A08 */
SceUInt64 systemUpdateGetSegmentAnalysisSize(void)
{
	return sceUpdaterGetSegmentAnalysisSize();
}

/* 0x8100606C */
SystemUpdateExtractJob::SystemUpdateExtractJob(SystemUpdateExtractObserver *observer,
					       const char *pupPath)
	: SystemUpdateJob(NULL),
	  m_pupPath(pupPath),
	  m_observer(observer)
{
	sce_paf_memset(m_buffer, 0, sizeof(m_buffer));
	m_cancelled = false;
}

/* 0x810060A8 / 0x810060C4 */
SystemUpdateExtractJob::~SystemUpdateExtractJob()
{
}

/* 0x810066DA */
void SystemUpdateExtractJob::Cancel()
{
	m_cancelled = true;
}

/* 0x810066D4 */
void SystemUpdateExtractJob::SetSegmentId(SceUInt64 segmentId)
{
	m_segmentId = segmentId;
}

/* 0x810060E4 */
SystemUpdateResult SystemUpdateExtractJob::ParseXmlSegment(SceUInt64 segmentId,
							   SceUInt64 segmentSize)
{
	SystemUpdateResult res = { 0, 0 };

	if (segmentSize == 0) {
		res.error = SYSTEM_UPDATE_ERROR_EMPTY_XML;
		res.detail = 0;
		return res;
	}

	char *buf = new char[0x10000];
	if (buf == NULL) {
		res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY;
		res.detail = 0;
		return res;
	}

	bXCe::Sax::Parser parser;
	int initRet = parser.initialize(NULL);
	if (initRet != 0) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = initRet;
		delete[] buf;
		return res;
	}

	parser.setResolveEntity(true);
	parser.setSkipIgnorableWhiteSpace(true);

	safemode::PupWordProcessor processor(m_observer);
	int procRet = processor.initialize();
	if (procRet != 0) {
		res.error = SYSTEM_UPDATE_ERROR_PARSE;
		res.detail = procRet;
	} else {
		SceUInt64 offset = 0;
		parser.setDocumentHandler(&processor);
		if (segmentSize > 0) {
			bool isFinal = false;
			while (offset < segmentSize) {
				SceUInt64 chunk = 0x10000;
				if (segmentSize - offset <= 0x10000) {
					isFinal = true;
					chunk = segmentSize - offset;
				}
				int parseRet = sceUpdaterParse(m_pupPath, segmentId, buf, chunk, offset);
				if (parseRet != 0) {
					res.error = Bgdl_81130840(parseRet, m_pupPath);
					res.detail = parseRet;
					break;
				}
				offset += chunk;
				int saxRet = parser.parse(buf, (int)chunk, isFinal);
				if (isFinal) {
					if (saxRet != 0) {
						res.error = SYSTEM_UPDATE_ERROR_PARSE;
						res.detail = saxRet;
						break;
					}
				} else if (saxRet != 0x00851001) {
					res.error = SYSTEM_UPDATE_ERROR_PARSE;
					res.detail = saxRet;
					break;
				}
			}
		}
	}

	delete[] buf;
	return res;
}

/* 0x81006350 */
SystemUpdateResult SystemUpdateExtractJob::ExtractSegment(SceUInt64 segmentId,
							  SceUInt64 segmentSize)
{
	SystemUpdateResult res = { 0, 0 };

	if (segmentId != SCE_UPDATER_SEGMENT_ID_UPDATER)
		return ParseXmlSegment(segmentId, segmentSize);

	res = Bgdl_81130ECC(systemUpdateGetSwuPath());
	if (res.error != 0)
		return res;

	int openErr = 0;
	common::SharedPtr<File> file =
		LocalFile::Open(systemUpdateGetSwuPath(), 0xA03, 6, &openErr);
	if (file.get() == NULL || openErr != 0) {
		res.error = SYSTEM_UPDATE_ERROR_WRITE;
		res.detail = openErr;
		return res;
	}

	if (segmentSize == 0) {
		res.error = SYSTEM_UPDATE_ERROR_EMPTY_SWU;
	} else {
		SceUInt64 offset = 0;
		while (offset < segmentSize && !m_cancelled) {
			SceUInt64 chunk = 0x10000;
			if (segmentSize - offset < 0x10000)
				chunk = segmentSize - offset;

			int parseRet = sceUpdaterParse(m_pupPath, segmentId, m_buffer, chunk, offset);
			if (parseRet != 0) {
				res.error = Bgdl_81130840(parseRet, m_pupPath);
				res.detail = parseRet;
				break;
			}

			int written = file->Write(m_buffer, (SceSize)chunk);
			if (written < 0) {
				res.error = SYSTEM_UPDATE_ERROR_WRITE;
				res.detail = written;
				break;
			}

			offset += (SceUInt64)written;
			int pct = (int)((100ULL * offset) / segmentSize);
			int remSec = (int)((segmentSize - offset) / 0x00700000ULL);
			if (m_observer != NULL)
				m_observer->OnExtractProgress(pct, remSec);
		}

		if (m_cancelled) {
			res.error = 0;
		} else if (res.error == 0 && offset != segmentSize) {
			res.error = SYSTEM_UPDATE_ERROR;
		}
	}

	file->Close();
	return res;
}

/* 0x810065E0 */
int SystemUpdateExtractJob::Run()
{
	SystemUpdateResult res = { 0, 0 };

	if (Bgdl_81130EC4(m_pupPath) != 1) {
		res.error = SYSTEM_UPDATE_ERROR;
	} else {
		int ret = sceUpdaterVerifyPupSegment(m_pupPath, m_segmentId);
		if (ret != 0) {
			res.error = Bgdl_81130840(ret, m_pupPath);
			res.detail = ret;
		} else {
			SceUInt64 segSize = 0;
			ret = sceUpdaterGetSegmentSize(m_pupPath, m_segmentId, &segSize);
			if (ret != 0) {
				res.error = Bgdl_81130840(ret, m_pupPath);
				res.detail = ret;
			} else {
				res = ExtractSegment(m_segmentId, segSize);
			}
		}
	}

	SetResult(res);
	return 0;
}

/* 0x81006676 */
void SystemUpdateExtractJob::Finish(int result)
{
	if (!iduUpdateIsShuttingDown()) {
		if (m_cancelled && m_segmentId == SCE_UPDATER_SEGMENT_ID_UPDATER)
			Bgdl_81130ECC(systemUpdateGetSwuPath());
		common::SlotJobItem::Finish(result);
	}
}
