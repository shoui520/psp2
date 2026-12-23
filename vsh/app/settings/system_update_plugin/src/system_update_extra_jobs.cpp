/*
 * system_update_extra_jobs.cpp: Settings-specific system_update job subclasses.
 * Covers 0x810d09d0..0x810d0c2c, 0x810d1d5c..0x810d1e30, 0x810d2a70..0x810d2e68,
 * and 0x810d40b0..0x810d4940 (CEX).
 */
#include "system_update_extra_jobs.h"
#include <std/stdio.h>
#include <std/string.h>
#include <system_update/system_update_file.h>
#include <system_update/system_update_mtphttpfile.h>
#include <system_update/system_update_registry.h>
#include <system_update/system_update_updatelistparser.h>
#include <system_update/system_update_updatelistprocessor.h>
#include <system_update/system_update_version.h>

#define SYSTEM_UPDATE_ERROR_COM_NO_UPDATE	((int)0x801825F7)
#define MTP_ERROR_FILE_NOT_FOUND		((int)0x80540017)
#define PAF_ERROR_FILE_SIZE_UNKNOWN		((int)0x80AF5051)

#include <telephony_internal.h>

extern "C" {
int sceRegMgrGetKeyInt(const char *category, const char *name, int *outVal);
}

static unsigned char s_comXmlBuf[0x800];

void systemUpdateHttpJobSetCtrlType(SystemUpdateHttpPupDownloadJob *job, int ctrlType)
{
	job->m_ctrlType = ctrlType;
}

void systemUpdateDownloadJobSet3gCallback(SystemUpdateDownloadJob *job,
					  int (*func)(int, void *), void *arg)
{
	job->m_func = func;
	job->m_arg = arg;
}

/* 0x810d76b4: read /CONFIG/SYSTEM/UPDATE debug boolean flags */
SystemUpdateResult systemUpdateGetDebugRegFlag(int flagType, bool *outEnabled)
{
	SystemUpdateResult res = { 0, 0 };
	*outEnabled = false;
	paf::string unused("");
	(void)unused;

	int val = 0;
	if (flagType == 0) {
		if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM/UPDATE", "pup_list_flag", &val) == 0 &&
		    val == 1)
			*outEnabled = true;
	} else if (flagType == 1) {
		if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM/UPDATE", "enable_host0", &val) == 0 &&
		    val == 1)
			*outEnabled = true;
	} else if (flagType == 3) {
		if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM/UPDATE", "enable_media", &val) == 0 &&
		    val == 1)
			*outEnabled = true;
	} else {
		res.error = (int)0x801825FF;
	}
	return res;
}

/* ---- SystemUpdateMtpLocalCheckJob ---- */

SystemUpdateMtpLocalCheckJob::SystemUpdateMtpLocalCheckJob(
	SystemUpdateListener *listener,
	const char *pupPath,
	paf::string *outVersion,
	paf::string *outPath)
	: SystemUpdateJob(listener),
	  m_pupPath(pupPath),
	  m_outVersion(outVersion),
	  m_outPath(outPath)
{
}

SystemUpdateMtpLocalCheckJob::~SystemUpdateMtpLocalCheckJob()
{
}

void SystemUpdateMtpLocalCheckJob::Finish(int result)
{
	(void)result;
}

int SystemUpdateMtpLocalCheckJob::Run()
{
	MtpHttpFile file;
	MtpHttpFileOpenArg arg;
	arg.file_type = MTP_HTTP_FILE_TYPE;
	arg.kind = 1;
	arg.url = m_pupPath;
	arg.reserved = 0;
	arg.offset = 0;
	arg.bufferSize = 0x10000;
	arg.bufferPad = 0;
	arg.options[0] = 0x10000100;
	arg.options[1] = 0;
	arg.options[2] = 0;

	int ret = file.Open(&arg);
	if (ret != 0) {
		int err = (int)SYSTEM_UPDATE_ERROR;
		if (ret != MTP_ERROR_FILE_NOT_FOUND) {
			SystemUpdateResult res = { err, ret };
			SetResult(res);
			return 0;
		}
		arg.url = "file:///package/UPDATE/PSP2UPDAT.pkg";
		file.Close();
		ret = file.Open(&arg);
		if (ret != 0) {
			if (ret == MTP_ERROR_FILE_NOT_FOUND)
				err = SYSTEM_UPDATE_ERROR_NOT_FOUND;
			SystemUpdateResult res = { err, ret };
			SetResult(res);
			return 0;
		}
		*m_outPath = "file:///package/UPDATE/PSP2UPDAT.pkg";
	} else {
		*m_outPath = m_pupPath;
	}

	unsigned char header[0x80];
	sce_paf_memset(header, 0, sizeof(header));
	ret = file.Read(header, sizeof(header));
	if (ret < 0) {
		file.Close();
		SystemUpdateResult res = { (int)SYSTEM_UPDATE_ERROR, ret };
		SetResult(res);
		return 0;
	}

	SceUInt32 rawVer = 0;
	sce_paf_memcpy(&rawVer, &header[0x34], sizeof(rawVer));
	char verBuf[8];
	sce_paf_snprintf(verBuf, 6, "%05x", rawVer >> 12);
	*m_outVersion += verBuf;
	m_outVersion->insert(2, 1, '.');

	if (file.Close() != 0) {
		SystemUpdateResult res = { (int)SYSTEM_UPDATE_ERROR, 0 };
		SetResult(res);
	} else {
		SystemUpdateResult res = { 0, 0 };
		SetResult(res);
	}
	return 0;
}

/* ---- SystemUpdateNoCopyPupDownloadJob ---- */

SystemUpdateNoCopyPupDownloadJob::SystemUpdateNoCopyPupDownloadJob(
	SystemUpdateDownloadObserver *observer,
	const char *destPath,
	SystemUpdateDownloadOption option)
	: SystemUpdatePupDownloadJob(observer, destPath, option),
	  m_reserved(0)
{
}

SystemUpdateNoCopyPupDownloadJob::~SystemUpdateNoCopyPupDownloadJob()
{
}

int SystemUpdateNoCopyPupDownloadJob::Run()
{
	m_observer->OnSegmentReady((SceUInt64)m_option.flags);
	m_observer->OnProgress(100, 0);
	SystemUpdateResult res = systemUpdateCheckDiffPupBaseVersion();
	SetResult(res);
	return 0;
}

SystemUpdateResult SystemUpdateNoCopyPupDownloadJob::OpenSource(const char *url)
{
	(void)url;
	SystemUpdateResult res = { 0, 0 };
	return res;
}

/* ---- SystemUpdateMtpPupDownloadJob ---- */

SystemUpdateMtpPupDownloadJob::SystemUpdateMtpPupDownloadJob(
	SystemUpdateDownloadObserver *observer,
	const char *destPath,
	SystemUpdateDownloadOption option,
	int mtpType)
	: SystemUpdateHttpPupDownloadJob(observer, destPath, option),
	  m_mtpType(mtpType)
{
}

SystemUpdateMtpPupDownloadJob::~SystemUpdateMtpPupDownloadJob()
{
}

SystemUpdateResult SystemUpdateMtpPupDownloadJob::PreDownload(void)
{
	return SystemUpdatePupDownloadJob::RemoveAllPupFiles();
}

SystemUpdateResult SystemUpdateMtpPupDownloadJob::OnCancelled(void)
{
	SystemUpdateResult res = { 0, 0 };
	if (m_ctrl == NULL)
		return res;

	SystemUpdateStatus status;
	res = m_ctrl->Bgdl_81132734(&status);
	if (res.error == 0 && status.state != 2) {
		Bgdl_81130ECC(systemUpdateGetPupInfoPath());
		res = Bgdl_81130ECC(systemUpdateGetPupPath());
	}
	return res;
}

SystemUpdateResult SystemUpdateMtpPupDownloadJob::OpenSource(const char *url)
{
	SystemUpdateResult res = { 0, 0 };

	m_ctrl = new SystemUpdateCtrl(m_ctrlType, systemUpdateGetPupInfoPath(),
				      systemUpdateGetPupPath());
	if (m_ctrl == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}

	m_httpFile = CreateHttpFile();
	paf::common::SharedPtr<paf::File> filePtr(static_cast<paf::File *>(m_httpFile));
	if (filePtr.get() != NULL) {
		SetFile(filePtr);
	} else {
		res.error = (int)SYSTEM_UPDATE_ERROR;
	}

	if (m_file.get() == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		res.detail = 0;
		return res;
	}

	MtpHttpFileOpenArg arg;
	arg.file_type = MTP_HTTP_FILE_TYPE;
	arg.kind = (m_mtpType == 1) ? 1 : 2;
	arg.url = url;
	arg.reserved = 0;
	arg.offset = 0;
	arg.bufferSize = 0x10000;
	arg.bufferPad = 0;
	arg.options[0] = 0x10000100;
	arg.options[1] = 0;
	arg.options[2] = 0;

	int ret = m_file->Open(&arg);
	if (ret != 0) {
		res.error = Bgdl_81130C9C(m_mtpType, ret);
		res.detail = ret;
	}
	return res;
}

SystemUpdateResult SystemUpdateMtpPupDownloadJob::OnReadError(int readResult)
{
	SystemUpdateResult res = { 0, 0 };
	if (readResult == 0) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
	} else if (readResult < 0) {
		res.error = Bgdl_81130C9C(m_mtpType, readResult);
		res.detail = readResult;
	}
	return res;
}

paf::HttpFile *SystemUpdateMtpPupDownloadJob::CreateHttpFile(void)
{
	return reinterpret_cast<paf::HttpFile *>(new MtpHttpFile());
}

SystemUpdateResult SystemUpdateMtpPupDownloadJob::GetLastModified(
	paf::common::SharedPtr<paf::File> file, paf::string *outLastModified)
{
	(void)file;
	(void)outLastModified;
	SystemUpdateResult res = { 0, 0 };
	return res;
}

/* ---- SystemUpdateComListDownloadJob ---- */

int systemUpdateRegisterRecoveryInfo(UpdateListProcessor *proc, SystemUpdateRecoveryInfo *info)
{
	Bgdl_811363E4(false,
		      "W:\\Build\\J01509657\\vsh\\app\\common\\src\\system_update\\system_update_updatelistprocessor.cpp",
		      0, "[APP][UPLIST] RegistRecoveryInfo\n");
	if (proc->m_rcvValue >= UPDATE_LIST_RECOVERY_MAX)
		return -1;
	proc->m_pRcvInfo_array[proc->m_rcvValue] = info;
	proc->m_rcvValue++;
	return 0;
}

SystemUpdateComListDownloadJob::SystemUpdateComListDownloadJob(
	SystemUpdateListener *listener,
	paf::string *version,
	paf::string *url,
	SystemUpdateList *list,
	int type)
	: SystemUpdateDownloadJob(listener, list, type),
	  m_url(url),
	  m_version(version),
	  m_recoveryInfo()
{
	m_recoveryInfo.version = 0;
	m_recoveryInfo.url.assign((const char *)NULL, 0);
	m_recoveryInfo.size = -1;
}

SystemUpdateComListDownloadJob::~SystemUpdateComListDownloadJob()
{
}

SystemUpdateResult SystemUpdateComListDownloadJob::PostCheck(void)
{
	SystemUpdateResult res = { 0, 0 };
	return res;
}

void SystemUpdateComListDownloadJob::Finish(int result)
{
	SystemUpdateResult res = GetResult();
	if (res.error == 0) {
		if (m_recoveryInfo.size != 0)
			*m_url = m_recoveryInfo.url;
		else
			res.error = SYSTEM_UPDATE_ERROR_COM_NO_UPDATE;
	}
	SystemUpdateResult postRes = PostCheck();
	if (res.error == 0 && postRes.error != 0)
		res.error = postRes.error;
	SetResult(res);
	OnFinished(result);
}

paf::string systemUpdateFormatVersion(unsigned int version)
{
	char verStrBuf[24];
	sce_paf_snprintf(verStrBuf, sizeof(verStrBuf), "%x.%03x",
			 (version >> 24) & 0xFF, (version >> 12) & 0xFFF);
	return paf::string(verStrBuf);
}

SystemUpdateResult SystemUpdateComListDownloadJob::Download(bool *reserved)
{
	(void)reserved;
	SystemUpdateResult res = { 0, 0 };

	if (m_list == NULL || m_file.get() == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}

	paf::string listUrl;
	res = Bgdl_81132EDA(0, &listUrl);
	if (res.error != 0)
		return res;

	paf::common::SharedPtr<paf::File> file = m_file;
	res = Fetch(file, listUrl);
	if (res.error != 0)
		return res;

	sce_paf_memset(s_comXmlBuf, 0, sizeof(s_comXmlBuf));
	bool unknownSize = false;
	UpdateListParser parser;
	SceOff fileSize = file->GetFileSize();
	if (fileSize < 0) {
		if ((int)fileSize == PAF_ERROR_FILE_SIZE_UNKNOWN) {
			fileSize = 0xFFFF;
			unknownSize = true;
		} else {
			res.error = (int)SYSTEM_UPDATE_ERROR;
			res.detail = (int)fileSize;
			file->Close();
			SetResult(res);
			return res;
		}
	}

	if (fileSize > 0 && fileSize <= 0xFFFF) {
		UpdateListReader processor(m_list, 0xFFFF);
		processor.Bgdl_81134D70();
		m_recoveryInfo.type = "com";
		int comVer = 0;
		int verErr = sceTelephonyInternalIsFirmwareUpdateAvailable(&comVer);
		if (verErr != 0) {
			res.error = (int)SYSTEM_UPDATE_ERROR;
			res.detail = verErr;
		} else {
			m_recoveryInfo.version = comVer;
			systemUpdateRegisterRecoveryInfo(&processor, &m_recoveryInfo);
			*m_version = systemUpdateFormatVersion((unsigned int)comVer);
			parser.Bgdl_81135D9C(&processor);
			SceOff totalRead = 0;
			bool eof = false;
			while (totalRead < fileSize) {
				if (m_cancelled)
					break;
				int n = file->Read(s_comXmlBuf, sizeof(s_comXmlBuf));
				if (n <= 0) {
					if (n == 0 && unknownSize) {
						eof = true;
					} else {
						if (m_type == 0)
							res.error = SYSTEM_UPDATE_ERROR_HTTP_READ;
						if (m_type == 1 || m_type == 2)
							res.error = Bgdl_81130C9C(m_type, n);
						if (n == 0)
							res.error = (int)SYSTEM_UPDATE_ERROR;
						res.detail = n;
					}
					break;
				}
				totalRead += n;
				res = parser.Bgdl_81135E32(reinterpret_cast<const char *>(s_comXmlBuf), n);
				if (res.error != 0)
					break;
			}
			parser.Bgdl_81135E1A();
			if (res.error == 0) {
				if (unknownSize) {
					if (!eof && totalRead != fileSize)
						res.error = (int)SYSTEM_UPDATE_ERROR;
				} else if (totalRead != fileSize) {
					res.error = (int)SYSTEM_UPDATE_ERROR;
				}
			}
		}
	} else {
		res.error = (int)SYSTEM_UPDATE_ERROR;
	}

	file->Close();
	SetResult(res);
	return res;
}

/* ---- SystemUpdateMtpListDownloadJob (0x810d4048) & static CheckType (0x810d3eea) ---- */

extern "C" int sceUpdaterNetworkPreCheckVersion(SceUInt32 type, int *kind);
extern int Bgdl_81135CA8(int type, bool *ok);

SystemUpdateMtpListDownloadJob::SystemUpdateMtpListDownloadJob(
	SystemUpdateListener *listener,
	paf::string *version,
	paf::string *url,
	SystemUpdateList *list,
	int type)
	: SystemUpdateListDownloadJob(listener, version, url, list, type)
{
}

SystemUpdateResult systemUpdateCheckTypeStatic(int type)
{
	SystemUpdateResult result;
	int error = 0;
	int kind = 0;
	int ret = sceUpdaterNetworkPreCheckVersion((SceUInt32)type, &kind);

	if (ret != 0) {
		error = Bgdl_81130840(ret, NULL);
	} else if (kind == 1) {
		bool ok;

		ret = Bgdl_81135CA8(type, &ok);
		if (ret < 0) {
			error = Bgdl_81130840(ret, NULL);
		} else {
			ret = 0;
			if (!ok)
				error = (int)0x80182420;
		}
	} else {
		error = (int)0x80182420;
		ret = 0;
	}
	result.error = error;
	result.detail = ret;
	return result;
}
