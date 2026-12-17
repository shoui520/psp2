/*
 * SceGameDataPlugin: MTP HTTP downloader (PKG & compat_info.dat)
 * (0x810773ac..0x81077f48).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <stdlib.h>
#include <kernel/modulemgr.h>
#include <kernel/processmgr.h>
#include <kernel/iofilemgr.h>
#include <std/string>
#include <rtc/rtc.h>
#include <timer/timer.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

extern "C" {
int sceMtpHttpWrapperLoadStartModules(int flags);
int sceMtpHttpWrapperStopUnloadModules(void);
int sceMtpHttpWrapperInit(uint32_t poolSize);
int sceMtpHttpWrapperTerm(void);
int sceMtpHttpWrapperCreateTemplate(const char *userAgent, int httpVer, int autoProxyConf);
int sceMtpHttpWrapperDeleteTemplate(int tmplId);
int sceMtpHttpWrapperSetConnectTimeOut(int tmplId, uint32_t usec);
int sceMtpHttpWrapperSetSendTimeOut(int tmplId, uint32_t usec);
int sceMtpHttpWrapperSetRecvTimeOut(int tmplId, uint32_t usec);
int sceMtpHttpWrapperCreateConnectionWithURL(int tmplId, const char *url, int enableKeepalive);
int sceMtpHttpWrapperDeleteConnection(int connId);
int sceMtpHttpWrapperCreateRequestWithURL(int connId, int method, const char *url, uint64_t contentLength);
int sceMtpHttpWrapperDeleteRequest(int reqId);
int sceMtpHttpWrapperAddRequestHeader(int reqId, const char *name, const char *value, uint32_t mode);
int sceMtpHttpWrapperSendRequest(int reqId, const void *postData, uint32_t size);
int sceMtpHttpWrapperGetStatusCode(int reqId, int *statusCode);
int sceMtpHttpWrapperGetResponseContentLength(int reqId, uint64_t *contentLength);
int sceMtpHttpWrapperReadData(int reqId, void *data, uint32_t size);
int sceMtpHttpWrapperAbortRequest(int reqId);
}

extern "C" {
int32_t sceNpDrmInstallOpenDefault(const char *dirPath, uint32_t flags, int32_t mode);
int32_t sceNpDrmInstallClose(int32_t handle);
int32_t sceNpDrmInstallWrite(int32_t handle, const void *buf, uint32_t size);
int32_t sceNpDrmInstallSetDefaultSlot(int32_t slot);
int32_t sceNpDrmInstallSetThreadModeAlloc(int32_t handle, void *workMem, uint32_t workSize,
					  uint32_t chunkSize, uint32_t numJobs, uint32_t flags);
}

namespace {

struct HttpHeaderEntry {
	const char *name;
	const char *value;
};

static const HttpHeaderEntry s_httpHeaders[4] = {
	{ "Pragma", "no-cache" },
	{ "Cache-Control", "no-cache" },
	{ "Accept", "*/*" },
	{ NULL, NULL },
};

static const char s_userAgent[] = "";

} /* anonymous namespace */

/* 0x810773ac */
int32_t MtpHttpDownloader::Init()
{
	if (m_modId != -1)
		return (int32_t)0x80104819;

	int status = 0;
	SceUID modId = sceKernelLoadStartModule("vs0:vsh/common/libmtphttp_wrapper.suprx",
						0, NULL, 0, NULL, &status);
	if (modId < 0 || status < 0)
		return modId;

	int32_t ret = sceMtpHttpWrapperLoadStartModules(3);
	if (ret >= 0) {
		ret = sceMtpHttpWrapperInit(0x18000);
		if (ret >= 0) {
			m_modId = modId;
			return ret;
		}
		sceMtpHttpWrapperStopUnloadModules();
	}

	int unloadStatus = 0;
	sceKernelStopUnloadModule(modId, 0, NULL, 0, NULL, &unloadStatus);
	return ret;
}

/* 0x8107744c */
MtpHttpDownloader::MtpHttpDownloader()
	: m_modId(-1),
	  m_tmplId(-1),
	  m_reqId(-1),
	  m_connId(-1),
	  m_aborted(false),
	  m_progress(0.0f),
	  m_downloadedBytes(0),
	  m_totalBytes(0)
{
	Init();
}

/* 0x81077476 */
MtpHttpDownloader::~MtpHttpDownloader()
{
	if (m_tmplId != -1 || m_reqId != -1 || m_connId != -1) {
		if (m_reqId != -1) {
			sceMtpHttpWrapperDeleteRequest(m_reqId);
			m_reqId = -1;
		}
		if (m_connId != -1) {
			sceMtpHttpWrapperDeleteConnection(m_connId);
			m_connId = -1;
		}
		if (m_tmplId != -1) {
			sceMtpHttpWrapperDeleteTemplate(m_tmplId);
			m_tmplId = -1;
		}
	}

	if (m_modId != -1) {
		if (sceMtpHttpWrapperTerm() >= 0 &&
		    sceMtpHttpWrapperStopUnloadModules() >= 0) {
			int status = 0;
			if (sceKernelStopUnloadModule(m_modId, 0, NULL, 0, NULL, &status) >= 0)
				m_modId = -1;
		}
	}
}

/* 0x81077528 */
void MtpHttpDownloader::Abort()
{
	sceMtpHttpWrapperAbortRequest(m_reqId);
	m_aborted = true;
}

/* 0x81077538 */
int32_t MtpHttpDownloader::DownloadPkg(const char *dstDir, uint64_t expectedSize)
{
	int32_t ret = sceMtpHttpWrapperSendRequest(m_reqId, NULL, 0);
	if (ret < 0)
		return ret;

	int statusCode = 0;
	ret = sceMtpHttpWrapperGetStatusCode(m_reqId, &statusCode);
	if (ret < 0)
		return ret;
	if (statusCode != 200)
		return (int32_t)0x8010481A;

	uint64_t contentLen = 0;
	ret = sceMtpHttpWrapperGetResponseContentLength(m_reqId, &contentLen);
	if (ret < 0)
		return ret;
	if (contentLen == 0 || contentLen != expectedSize)
		return (int32_t)0x8010481B;

	paf::string dirSlash = paf::string(dstDir) + "/";
	sceNpDrmInstallSetDefaultSlot(5);
	int32_t fd = sceNpDrmInstallOpenDefault(dirSlash.c_str(), 0x10702, 6);
	if (fd < 0)
		return fd;

	uint8_t *buf = (uint8_t *)sce_paf_malloc(0x10A00);
	if (buf == NULL) {
		sceNpDrmInstallClose(fd);
		return (int32_t)0x80104802;
	}

	ret = sceNpDrmInstallSetThreadModeAlloc(fd, buf + 0x10000, 0xA00, 0x40000, 5, 0);
	uint64_t startTick = 0;
	uint64_t endTick = 0;
	uint64_t totalWritten = 0;
	m_totalBytes = contentLen;
	paf::rtc::GetCurrentTick(&startTick);

	while (totalWritten < contentLen) {
		if (m_aborted) {
			ret = (int32_t)0x80104806;
			break;
		}
		int32_t readLen = sceMtpHttpWrapperReadData(m_reqId, buf, 0x10000);
		ret = readLen;
		if (readLen < 0)
			break;

		uint64_t chunkTotal = (uint64_t)(int64_t)readLen;
		uint64_t written = 0;
		int64_t remain = (int64_t)readLen;
		while (written < chunkTotal) {
			if (m_aborted) {
				ret = (int32_t)0x80104806;
				break;
			}
			int32_t w = sceNpDrmInstallWrite(fd, buf + (uint32_t)written, (uint32_t)remain);
			ret = w;
			if (w < 0)
				break;
			if (w > 0) {
				written += (int64_t)w;
				remain -= (int64_t)w;
				ret = 0;
			}
		}
		if (ret < 0)
			break;

		totalWritten += written;
		m_downloadedBytes = totalWritten;
		m_progress = (float)(100 * totalWritten) / (float)contentLen;
		ret = 0;
	}

	paf::rtc::GetCurrentTick(&endTick);
	if (ret < 0 && !m_aborted)
		sceMtpHttpWrapperAbortRequest(m_reqId);

	sce_paf_free(buf);
	sceNpDrmInstallClose(fd);
	return ret;
}

/* 0x810778fa */
int32_t MtpHttpDownloader::CreateRequest(const char *url)
{
	if (url == NULL)
		return (int32_t)0x80104800;

	int32_t ret = sceMtpHttpWrapperCreateConnectionWithURL(m_tmplId, url, 0);
	if (ret < 0)
		return ret;
	m_connId = ret;

	ret = sceMtpHttpWrapperCreateRequestWithURL(m_connId, 0, url, 0);
	if (ret >= 0) {
		m_reqId = ret;
		for (uint32_t i = 0; i < 4; i++) {
			if (s_httpHeaders[i].name == NULL)
				return 0;
			ret = sceMtpHttpWrapperAddRequestHeader(
				m_reqId, s_httpHeaders[i].name, s_httpHeaders[i].value, 0);
			if (ret < 0)
				break;
		}
		if (ret >= 0)
			return 0;
		if (m_reqId != -1) {
			sceMtpHttpWrapperDeleteRequest(m_reqId);
			m_reqId = -1;
		}
	}

	if (m_connId != -1) {
		sceMtpHttpWrapperDeleteConnection(m_connId);
		m_connId = -1;
	}
	return ret;
}

/* 0x810779a6 */
int32_t MtpHttpDownloader::StartPkgDownload(const char *dstDir, const char *url,
					    uint64_t expectedSize)
{
	if (m_modId == -1)
		return (int32_t)0x80104818;
	if (dstDir == NULL || url == NULL)
		return (int32_t)0x80104800;

	int32_t tmpl = sceMtpHttpWrapperCreateTemplate(s_userAgent, 2, 1);
	int32_t ret;
	if (tmpl >= 0) {
		m_tmplId = tmpl;
		ret = sceMtpHttpWrapperSetConnectTimeOut(m_tmplId, 20000000);
		if (ret < 0 ||
		    (ret = sceMtpHttpWrapperSetSendTimeOut(m_tmplId, 20000000)) < 0 ||
		    (ret = sceMtpHttpWrapperSetRecvTimeOut(m_tmplId, 20000000)) < 0) {
			if (m_tmplId != -1) {
				sceMtpHttpWrapperDeleteTemplate(m_tmplId);
				m_tmplId = -1;
			}
		} else {
			ret = 0;
		}
	} else {
		ret = tmpl;
	}

	if (ret == 0) {
		ret = CreateRequest(url);
		if (ret == 0)
			ret = DownloadPkg(dstDir, expectedSize);
		if (m_reqId != -1) {
			sceMtpHttpWrapperDeleteRequest(m_reqId);
			m_reqId = -1;
		}
		if (m_connId != -1) {
			sceMtpHttpWrapperDeleteConnection(m_connId);
			m_connId = -1;
		}
		if (m_tmplId != -1) {
			sceMtpHttpWrapperDeleteTemplate(m_tmplId);
			m_tmplId = -1;
		}
	}
	return ret;
}

/* 0x81077a9a */
int32_t MtpHttpDownloader::DownloadCompatInfoBody()
{
	int statusCode = 0;
	uint64_t contentLen = 0;
	paf::string outPath("ur0:emu_list");
	outPath += "/compat_info.dat";

	uint64_t lastTick = paf::get_time_internal();
	SceUID fd = -1;
	uint64_t totalWritten = 0;

	int32_t ret = sceMtpHttpWrapperSendRequest(m_reqId, NULL, 0);
	if (ret < 0)
		return ret;

	ret = sceMtpHttpWrapperGetStatusCode(m_reqId, &statusCode);
	if (ret < 0)
		return ret;
	if (statusCode != 200)
		return (int32_t)0x8010481A;

	ret = sceMtpHttpWrapperGetResponseContentLength(m_reqId, &contentLen);
	if (ret < 0)
		return ret;
	if (contentLen == 0)
		return (int32_t)0x8010481B;

	if ((float)paf::get_time_internal() >= (float)lastTick + (float)1 * 1000000.0f) {
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
		lastTick = paf::get_time_internal();
	}

	void *buf = sce_paf_malloc(0x10000);
	if (buf == NULL) {
		ret = (int32_t)0x80104802;
	} else {
		ret = sceIoOpen(outPath.c_str(), 0x602, 6);
		if (ret >= 0) {
			fd = ret;
			bool needAbort = false;
			while (totalWritten < contentLen) {
				if (m_aborted) {
					ret = (int32_t)0x80104806;
					needAbort = true;
					break;
				}
				if ((float)paf::get_time_internal() >= (float)lastTick + (float)1 * 1000000.0f) {
					sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
					lastTick = paf::get_time_internal();
				}
				ret = sceMtpHttpWrapperReadData(m_reqId, buf, 0x10000);
				if (ret < 0) {
					needAbort = true;
					break;
				}
				SceSSize w = sceIoWrite(fd, buf, (SceSize)ret);
				ret = (int32_t)w;
				if (w < 0)
					break;
				totalWritten += (int64_t)w;
				if (totalWritten >= contentLen) {
					ret = 0;
					break;
				}
			}
			if (needAbort && !m_aborted)
				sceMtpHttpWrapperAbortRequest(m_reqId);
		}
	}

	if (buf != NULL)
		sce_paf_free(buf);
	if (fd != -1)
		sceIoClose(fd);
	return ret;
}

/* 0x81077da4 */
int32_t MtpHttpDownloader::DownloadCompatInfo()
{
	if (m_modId == -1)
		return (int32_t)0x80104818;

	int32_t tmpl = sceMtpHttpWrapperCreateTemplate(s_userAgent, 2, 1);
	int32_t ret;
	if (tmpl >= 0) {
		m_tmplId = tmpl;
		ret = sceMtpHttpWrapperSetConnectTimeOut(m_tmplId, 20000000);
		if (ret < 0 ||
		    (ret = sceMtpHttpWrapperSetSendTimeOut(m_tmplId, 20000000)) < 0 ||
		    (ret = sceMtpHttpWrapperSetRecvTimeOut(m_tmplId, 20000000)) < 0) {
			if (m_tmplId != -1) {
				sceMtpHttpWrapperDeleteTemplate(m_tmplId);
				m_tmplId = -1;
			}
		} else {
			ret = 0;
		}
	} else {
		ret = tmpl;
	}

	if (ret == 0) {
		ret = CreateRequest("http://vitacl.ww.dl.playstation.net/vitacl/ww/j/compat_info.dat");
		if (ret == 0)
			ret = DownloadCompatInfoBody();
		if (m_reqId != -1) {
			sceMtpHttpWrapperDeleteRequest(m_reqId);
			m_reqId = -1;
		}
		if (m_connId != -1) {
			sceMtpHttpWrapperDeleteConnection(m_connId);
			m_connId = -1;
		}
		if (m_tmplId != -1) {
			sceMtpHttpWrapperDeleteTemplate(m_tmplId);
			m_tmplId = -1;
		}
	}
	return ret;
}

/* 0x81077e7c */
int32_t MtpHttpDownloader::GetProgress(float *outPercent, uint64_t *outDownloaded,
				       uint64_t *outTotal)
{
	if (m_modId == -1)
		return (int32_t)0x80104818;
	if (outPercent == NULL && outDownloaded == NULL && outTotal == NULL)
		return (int32_t)0x80104800;

	if (outPercent != NULL)
		*outPercent = m_progress;
	if (outDownloaded != NULL)
		*outDownloaded = m_downloadedBytes;
	if (outTotal != NULL)
		*outTotal = m_totalBytes;
	return 0;
}

/* 0x81077ec4 */
int32_t MtpHttpDownloader::ResetProgress()
{
	m_totalBytes = 0;
	m_progress = 0.0f;
	m_downloadedBytes = 0;
	return 0;
}
