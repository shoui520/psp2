/*
 * system_update_download_pup.cpp: SystemUpdateDownloadBaseJob,
 * SystemUpdatePupDownloadJob, SystemUpdateLocalPupDownloadJob, and
 * SystemUpdateHttpPupDownloadJob for idu_update_plugin.
 */
#include "idu_update_jobs.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <common/shared_ptr.h>
#include <file/file.h>
#include <file/localfile.h>
#include <file/httpfile.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <thread/thread.h>
#include <libkernel/libkernel.h>
#include <libnet/netinternal.h>
#include <system_update/system_update_registry.h>
#include <system_update/system_update_version.h>

using namespace paf;

static unsigned char s_downloadBuf[0x40000];

/* 0x81000D5C */
SystemUpdateDownloadBaseJob::SystemUpdateDownloadBaseJob(SystemUpdateDownloadObserver *observer,
							 const char *destPath,
							 SystemUpdateDownloadOption option)
	: SystemUpdateJob(NULL),
	  m_destPath(destPath),
	  m_totalSize(0),
	  m_resumeOffset(0),
	  m_file(),
	  m_minSegmentSize(systemUpdateGetSegmentAnalysisSize()),
	  m_option(option),
	  m_segmentAvailable(false),
	  m_analyzer((observer != NULL) ? observer->m_analyzer : NULL),
	  m_observer(observer)
{
}

/* 0x81000DC4 / 0x81000E4A */
SystemUpdateDownloadBaseJob::~SystemUpdateDownloadBaseJob()
{
	if (m_file.get() != NULL) {
		if (m_file->IsOpened())
			m_file->Close();
	}
}

/* 0x81001A20 */
void SystemUpdateDownloadBaseJob::Cancel()
{
	m_cancelled = true;
	if (m_file.get() != NULL)
		m_file->Abort();
}

/* 0x810019A0 */
void SystemUpdateDownloadBaseJob::SetFile(common::SharedPtr<File> file)
{
	m_file = file;
}

/* 0x81001A36 */
SystemUpdateResult SystemUpdateDownloadBaseJob::OnReadError(int readResult)
{
	(void)readResult;
	SystemUpdateResult res = { 0, 0 };
	return res;
}

/* 0x81000E5A */
SystemUpdateResult SystemUpdateDownloadBaseJob::Download(bool analyzeSegment,
							 bool resume,
							 bool *outCancelled)
{
	SystemUpdateResult res = { 0, 0 };

	if (m_minSegmentSize <= 0 || m_destPath == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		return res;
	}

	common::SharedPtr<File> srcFile = m_file;
	if (srcFile.get() == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		return res;
	}

	sce_paf_memset(s_downloadBuf, 0, sizeof(s_downloadBuf));
	m_segmentAvailable = false;

	int openErr = 0;
	common::SharedPtr<File> dstFile;
	if (analyzeSegment && resume)
		dstFile = LocalFile::Open(m_destPath, 3, 6, &openErr);
	else
		dstFile = LocalFile::Open(m_destPath, 0xA03, 6, &openErr);

	if (dstFile.get() == NULL || openErr != 0) {
		srcFile->Close();
		res.error = SYSTEM_UPDATE_ERROR_DEST_OPEN;
		res.detail = openErr;
		return res;
	}

	SceInt64 fileSize = srcFile->GetFileSize();
	m_totalSize = fileSize;
	if (fileSize == (SceInt64)(int)0x80AF5051) {
		SceInt64 knownSize = systemUpdateGetUpdateSize();
		if (knownSize > 0) {
			m_totalSize = knownSize;
			fileSize = knownSize;
		}
	}

	if (fileSize < 0) {
		dstFile->Close();
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = (int)fileSize;
		return res;
	}

	m_observer->OnDownloadStarted(fileSize);
	if (fileSize <= m_minSegmentSize) {
		dstFile->Close();
		srcFile->Close();
		res.error = SYSTEM_UPDATE_ERROR_SIZE_MISMATCH;
		res.detail = (fileSize < 0) ? (int)fileSize : 0;
		return res;
	}

	SceInt64 downloaded = 0;
	if (resume) {
		if (srcFile->Seek(m_resumeOffset, 0) != m_resumeOffset) {
			dstFile->Close();
			srcFile->Close();
			res.error = SYSTEM_UPDATE_ERROR;
			return res;
		}

		if (m_analyzer != NULL && m_resumeOffset > 0) {
			SceInt64 scanned = 0;
			while (scanned < m_resumeOffset) {
				int r = dstFile->Read(s_downloadBuf, sizeof(s_downloadBuf));
				if (r < 0) {
					dstFile->Close();
					srcFile->Close();
					res.error = SYSTEM_UPDATE_ERROR_READ;
					res.detail = r;
					return res;
				}
				int segStatus = 0;
				SystemUpdateResult feedRes =
					m_analyzer->Feed(s_downloadBuf, (SceUInt64)r, &segStatus);
				if (feedRes.error != 0)
					break;
				scanned += r;
				if (segStatus == 2 && !m_segmentAvailable) {
					m_segmentAvailable = true;
					m_observer->OnSegmentReady(2);
					break;
				}
			}
		}

		SceInt64 dstPos = dstFile->Seek(m_resumeOffset, 0);
		if (dstPos != m_resumeOffset) {
			dstFile->Close();
			srcFile->Close();
			res.error = SYSTEM_UPDATE_ERROR;
			return res;
		}

		downloaded = dstPos;
		m_observer->OnChunkWritten(downloaded);
		sce_paf_memset(s_downloadBuf, 0, sizeof(s_downloadBuf));
		int pct = (int)((100LL * m_resumeOffset) / fileSize);
		m_observer->OnProgress(pct, 0);
	}

	if (fileSize <= downloaded) {
		if (fileSize == downloaded) {
			m_observer->OnProgress(100, 0);
		} else {
			res.error = SYSTEM_UPDATE_ERROR;
		}
	} else {
		SceUInt64 startTick = 0;
		rtc::GetCurrentTick(&startTick);

		while (downloaded < fileSize && !m_cancelled) {
			SceUInt64 chunkTick = 0;
			rtc::GetCurrentTick(&chunkTick);

			int readBytes = srcFile->Read(s_downloadBuf, sizeof(s_downloadBuf));
			res = OnReadError(readBytes);
			if (res.error != 0)
				break;

			int written = dstFile->Write(s_downloadBuf, (SceSize)readBytes);
			if (written < 0) {
				res.error = SYSTEM_UPDATE_ERROR_WRITE;
				res.detail = written;
				break;
			}

			downloaded += written;
			m_observer->OnChunkWritten(downloaded);

			int pct = (int)((100LL * downloaded) / fileSize);
			SceUInt64 nowTick = 0;
			rtc::GetCurrentTick(&nowTick);

			float elapsed = (float)(nowTick - startTick);
			float speed = ((float)(downloaded - m_resumeOffset) / elapsed) * 1000.0f * 1000.0f;
			m_observer->OnTransferSpeed(speed);

			SceInt64 remSec = (SceInt64)((float)(fileSize - downloaded) / speed);
			m_observer->OnProgress(pct, remSec);

			if (analyzeSegment && !m_segmentAvailable && m_analyzer != NULL) {
				int segStatus = 0;
				res = m_analyzer->Feed(s_downloadBuf, (SceUInt64)written, &segStatus);
				if (res.error != 0)
					break;
				if (segStatus == 2) {
					m_segmentAvailable = true;
					res = m_observer->OnSegmentReady(2);
				}
			}
		}

		if (m_cancelled) {
			res.error = 0;
			*outCancelled = true;
		} else if (res.error == 0 && downloaded != fileSize) {
			res.error = SYSTEM_UPDATE_ERROR;
		}
	}

	dstFile->Close();
	srcFile->Close();
	return res;
}

/* 0x81001A3E / 0x81001A5A */
SystemUpdatePupDownloadJob::~SystemUpdatePupDownloadJob()
{
}

/* 0x81001A7A */
void SystemUpdatePupDownloadJob::SetSource(const char *version, const char *url)
{
	m_version = version;
	m_url = url;
}

/* 0x81001A80 */
SystemUpdateResult SystemUpdatePupDownloadJob::RemovePupInfoFile(void)
{
	return Bgdl_81130ECC(systemUpdateGetPupInfoPath());
}

/* 0x81001ABA */
SystemUpdateResult SystemUpdatePupDownloadJob::RemoveAllPupFiles(void)
{
	Bgdl_81130ECC(systemUpdateGetPupInfoPath());
	return Bgdl_81130ECC(systemUpdateGetPupPath());
}

/* 0x81001B02 */
int SystemUpdatePupDownloadJob::Run()
{
	m_running = true;

	SystemUpdateResult res = OpenSource(m_url);
	if (res.error == 0) {
		bool resume = false;
		bool cancelled = false;

		res = PreDownload();
		if (res.error == 0) {
			res = CheckResume(&resume);
			if (res.error == 0) {
				if (m_analyzer != NULL)
					res = m_analyzer->Initialize();
				if (res.error == 0) {
					res = Download(true, resume, &cancelled);
					if (res.error == 0) {
						res = PostDownload(cancelled);
						if (res.error == 0 && (cancelled || m_cancelled))
							res = OnCancelled();
					}
					if (m_analyzer != NULL) {
						SystemUpdateResult finRes = m_analyzer->Finalize();
						if (res.error == 0 && finRes.error != 0)
							res = finRes;
					}
				}
			}
		}
	}

	if (res.error != 0 && res.error != SYSTEM_UPDATE_ERROR_HTTP_READ) {
		Bgdl_81130ECC(systemUpdateGetPupInfoPath());
		Bgdl_81130ECC(systemUpdateGetPupPath());
	}

	SetResult(res);
	m_running = false;
	return 0;
}

/* 0x81001C40 */
void SystemUpdatePupDownloadJob::Finish(int result)
{
	common::SlotJobItem::Finish(result);
}

/* 0x81001C48 */
SystemUpdateResult SystemUpdatePupDownloadJob::CheckResume(bool *outResume)
{
	*outResume = false;
	SystemUpdateResult res = { 0, 0 };
	return res;
}

/* 0x81001C52 */
SystemUpdateResult SystemUpdatePupDownloadJob::PostDownload(bool cancelled)
{
	(void)cancelled;
	SystemUpdateResult res = { 0, 0 };
	return res;
}

/* 0x81001C5A */
SystemUpdateResult SystemUpdatePupDownloadJob::PreDownload(void)
{
	SystemUpdateResult res = { 0, 0 };
	return res;
}

/* 0x81001C62 */
SystemUpdateResult SystemUpdatePupDownloadJob::OnCancelled(void)
{
	SystemUpdateResult res = { 0, 0 };
	return res;
}

/* 0x81001C6A */
SystemUpdateLocalPupDownloadJob::SystemUpdateLocalPupDownloadJob(
	SystemUpdateDownloadObserver *observer,
	const char *destPath, SystemUpdateDownloadOption option)
	: SystemUpdatePupDownloadJob(observer, destPath, option),
	  m_reserved(0)
{
}

/* 0x81001CA6 / 0x81001CC2 */
SystemUpdateLocalPupDownloadJob::~SystemUpdateLocalPupDownloadJob()
{
}

/* 0x81001CE2 */
SystemUpdateResult SystemUpdateLocalPupDownloadJob::PreDownload(void)
{
	Bgdl_81130ECC(systemUpdateGetPupInfoPath());
	return Bgdl_81130ECC(systemUpdateGetPupPath());
}

/* 0x81001D2A */
SystemUpdateResult SystemUpdateLocalPupDownloadJob::OnCancelled(void)
{
	Bgdl_81130ECC(systemUpdateGetPupInfoPath());
	return Bgdl_81130ECC(systemUpdateGetPupPath());
}

/* 0x81001D72 */
SystemUpdateResult SystemUpdateLocalPupDownloadJob::OpenSource(const char *path)
{
	SystemUpdateResult res = { 0, 0 };
	int openErr = 0;

	common::SharedPtr<File> file = LocalFile::Open(path, 1, 0, &openErr);
	if (file.get() == NULL || openErr != 0) {
		res.error = SYSTEM_UPDATE_ERROR_SRC_OPEN;
		if (openErr == (int)0x80AF5024)
			res.error = SYSTEM_UPDATE_ERROR_MEDIA_REMOVED;
		if (openErr == (int)0x80AF5022)
			res.error = SYSTEM_UPDATE_ERROR_NOT_FOUND;
		res.detail = openErr;
		return res;
	}

	SetFile(file);
	return res;
}

/* 0x81001EC0 */
SystemUpdateResult SystemUpdateLocalPupDownloadJob::OnReadError(int readResult)
{
	SystemUpdateResult res = { 0, 0 };

	if (readResult <= 0) {
		res.error = SYSTEM_UPDATE_ERROR_SRC_OPEN;
		if (readResult == (int)0x80AF5024)
			res.error = SYSTEM_UPDATE_ERROR_MEDIA_REMOVED;
		if (readResult == (int)0x80AF5022)
			res.error = SYSTEM_UPDATE_ERROR_NOT_FOUND;
		res.detail = readResult;

		if (res.error == SYSTEM_UPDATE_ERROR_SRC_OPEN && m_file.get() != NULL) {
			thread::Sleep(100);
			FileStat stat;
			if (m_file->Getstat(&stat) == (int)0x80AF5024) {
				res.error = SYSTEM_UPDATE_ERROR_MEDIA_REMOVED;
				res.detail = (int)0x80AF5024;
			}
		}
	}
	return res;
}

/* 0x81001FBC */
SystemUpdateHttpPupDownloadJob::SystemUpdateHttpPupDownloadJob(
	SystemUpdateDownloadObserver *observer,
	const char *destPath, SystemUpdateDownloadOption option)
	: SystemUpdatePupDownloadJob(observer, destPath, option),
	  m_ctrl(NULL),
	  m_ctrlType(0),
	  m_contentSize(0),
	  m_httpFile(NULL),
	  m_reserved(0)
{
}

/* 0x8100200C / 0x81002046 */
SystemUpdateHttpPupDownloadJob::~SystemUpdateHttpPupDownloadJob()
{
	if (m_ctrl != NULL) {
		delete m_ctrl;
		m_ctrl = NULL;
	}
}

/* 0x81002086 */
SystemUpdateResult SystemUpdateHttpPupDownloadJob::PreDownload(void)
{
	SystemUpdateResult res = { 0, 0 };

	if (m_observer->ShouldRemoveOnCancel() || m_ctrlType == 1) {
		Bgdl_81130ECC(systemUpdateGetPupInfoPath());
		res = Bgdl_81130ECC(systemUpdateGetPupPath());
	}
	return res;
}

/* 0x81002118 */
SystemUpdateResult SystemUpdateHttpPupDownloadJob::OnCancelled(void)
{
	SystemUpdateResult res = { 0, 0 };

	if (m_observer->ShouldRemoveOnCancel()) {
		Bgdl_81130ECC(systemUpdateGetPupInfoPath());
		res = Bgdl_81130ECC(systemUpdateGetPupPath());
	}
	return res;
}

/* 0x810025D6 */
HttpFile *SystemUpdateHttpPupDownloadJob::CreateHttpFile(void)
{
	return new HttpFile();
}

/* 0x810025EE */
SystemUpdateResult SystemUpdateHttpPupDownloadJob::GetLastModified(
	common::SharedPtr<File> file, string *outLastModified)
{
	SystemUpdateResult res = { 0, 0 };
	HttpFile *httpFile = static_cast<HttpFile *>(file.get());
	int ret = httpFile->GetResponseHeader("Last-Modified", *outLastModified);
	if (ret != 0) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = ret;
	}
	return res;
}

/* 0x810025B0 */
SystemUpdateResult SystemUpdateHttpPupDownloadJob::OnReadError(int readResult)
{
	SystemUpdateResult res = { 0, 0 };
	if (readResult == 0) {
		res.error = SYSTEM_UPDATE_ERROR;
	} else if (readResult < 0) {
		res.error = SYSTEM_UPDATE_ERROR_HTTP_READ;
		res.detail = readResult;
	}
	return res;
}

/* 0x81002170 */
SystemUpdateResult SystemUpdateHttpPupDownloadJob::OpenSource(const char *url)
{
	SystemUpdateResult res = { 0, 0 };

	if (url == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		return res;
	}

	int detail = 0;
	int tid = sceKernelGetThreadId();
	if (tid < 0)
		detail = tid;

	int netRet = SceNetInternal_9DBD2F60(tid, 1, 0);
	if (netRet < 0)
		detail = netRet;

	m_ctrl = new SystemUpdateCtrl(m_ctrlType, systemUpdateGetPupInfoPath(),
				      systemUpdateGetPupPath());
	if (m_ctrl == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = detail;
		return res;
	}

	m_httpFile = CreateHttpFile();
	common::SharedPtr<File> filePtr(static_cast<File *>(m_httpFile));
	if (filePtr.get() == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = detail;
		return res;
	}

	SetFile(filePtr);
	if (m_file.get() == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = detail;
		return res;
	}

	HttpFile::OpenArg arg;
	arg.open_flag = HttpFile::OpenArg::ENABLE_HALF_RANGE_GET;
	if (Bgdl_811330A6() == 0)
		arg.open_flag |= HttpFile::OpenArg::SUPPRESS_3G_ACCESS;
	arg.ParseUrl(url);

	int openRet = m_file->Open(&arg);
	return Bgdl_81130D9E(m_file, openRet, systemUpdateGetUpdateSize());
}

/* 0x8100261A */
SystemUpdateResult SystemUpdateHttpPupDownloadJob::CheckResume(bool *outResume)
{
	SystemUpdateResult res = { 0, 0 };
	*outResume = false;

	string lastModified("");
	SystemUpdateResult hdrRes = GetLastModified(m_file, &lastModified);

	SceInt64 fileSize = m_file->GetFileSize();
	m_contentSize = fileSize;
	bool hasContentLength = true;
	if (fileSize == (SceInt64)(int)0x80AF5051) {
		SceInt64 knownSize = systemUpdateGetUpdateSize();
		hasContentLength = false;
		if (knownSize > 0) {
			m_contentSize = knownSize;
			fileSize = knownSize;
		}
	}

	if (fileSize < 0) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = (int)fileSize;
		return res;
	}

	if (m_ctrl == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = hdrRes.detail;
		return res;
	}

	SystemUpdateStatus status;
	res = m_ctrl->Bgdl_81132734(&status);
	if (res.error != 0)
		return res;

	if (status.state == 0 || status.state == 2) {
		bool canResume = false;
		string urlStr(m_url);
		res = m_ctrl->Bgdl_8113276C(urlStr, lastModified, m_contentSize, &canResume);
		if (res.error == 0 && canResume) {
			if (hasContentLength) {
				m_resumeOffset = status.value;
				*outResume = true;
				return res;
			}
			m_resumeOffset = 0;
		}
	}

	Bgdl_81130ECC(systemUpdateGetPupInfoPath());
	res = Bgdl_81130ECC(systemUpdateGetPupPath());
	if (res.error == 0) {
		string urlStr(m_url);
		SystemUpdateInfo info;
		string verStr(m_version);
		res = m_ctrl->CreateInfo(verStr, urlStr, lastModified, 0, m_contentSize, 1, &info);
	}
	return res;
}

/* 0x81002B52 */
SystemUpdateResult SystemUpdateHttpPupDownloadJob::PostDownload(bool cancelled)
{
	SystemUpdateResult res = { 0, 0 };
	if (cancelled)
		return res;

	res = systemUpdateCheckDiffPupBaseVersion();
	if (res.error != 0)
		return res;

	if (m_ctrl != NULL) {
		SystemUpdateInfo info;
		SceInt64 savedOffset = m_observer->GetSavedOffset();
		res = m_ctrl->Bgdl_81131CE6(2, &info, savedOffset);
	}
	return res;
}
