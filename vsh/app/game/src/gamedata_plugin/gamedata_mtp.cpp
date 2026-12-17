#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/map>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <thread/thread.h>
#include <file/localfile.h>
#include <livespace_db/lsdb_keys.h>
#include <mtp_client/mtp_client_lib.h>
#include "host_export_view.h"
#include "gamedata_jobs.h"

extern "C" {
int SceMtpClient_009B1959(void *self, uint32_t storageType, uint32_t objHandle,
			  uint32_t *outHandle);
int SceMtpClient_041DE727(void *self, uint32_t handle, uint32_t statusCode);
int SceMtpClient_0ADF80E0(void *self, uint32_t objHandle, const uint32_t *props, uint32_t count,
			  uint32_t *outHandle);
int SceMtpClient_0B691312(void *self, const void *objData, void *ohfi);
int SceMtpClient_13F702BF(void *self, uint32_t handle, uint32_t *outTx);
int SceMtpClient_2AC9277A(void *self, const char *path, void *ohfi);
int SceMtpClient_302DD6F9(void *self, uint32_t tx, void *outObj);
int SceMtpClient_38855715(void *self, uint32_t tx);
int SceMtpClient_48C9F280(void *self, const char *path, uint32_t pathLen, uint32_t type,
			  uint32_t *outTx);
int SceMtpClient_4CFAD42B(void *self, uint64_t ohfi, uint32_t dest, uint32_t opt,
			  uint32_t *outTx, uint32_t check);
int SceMtpClient_56159D40(void *self, uint32_t tx);
int SceMtpClient_5A91E79A(void *self, uint32_t tx, void *outResult, uint32_t flags);
int SceMtpClient_5D58CAC8(void *self, uint32_t handle, const char *path, uint32_t pathLen,
			  uint32_t *outTx, uint32_t option, uint32_t flags);
int SceMtpClient_5F67E346(void *self, const char *path, uint32_t pathLen, uint32_t type,
			  uint32_t *outTx);
int SceMtpClient_6AF22A07(void *self, uint32_t tx);
int SceMtpClient_6F043EE9(void *self, uint32_t tx, void *outInfo);
int SceMtpClient_7146806F(void *self, uint32_t tx, uint32_t flags);
int SceMtpClient_76323C27(void *self, uint32_t tx);
int SceMtpClient_8313A28C(void *self);
int SceMtpClient_84B9E2B5(void *self, uint32_t tx, void *outProgress);
int SceMtpClient_8BEA9700(void *self, uint32_t tx);
void *SceMtpClient_90A60690(void *self);
int SceMtpClient_91EE6358(void *self, uint32_t tx, uint32_t *outCount, uint32_t flags);
int SceMtpClient_99E4CEED(void *self);
int SceMtpClient_9BE13016(void *self, uint32_t tx);
int SceMtpClient_A0607634(void *self, uint32_t tx);
int SceMtpClient_A1567EB4(void *self, uint32_t objHandle, uint32_t type, uint32_t *outTx);
int SceMtpClient_B0C21E0C(void *self, void *outVersion);
int SceMtpClient_B12F38B8(void *self, uint32_t settingId, uint32_t settingVal, uint32_t flags);
int SceMtpClient_B59EF409(void *self, uint32_t objHandle, uint32_t flags, uint32_t *outTx);
int SceMtpClient_BD00B140(void *self, uint32_t storageType, const char *path, uint32_t pathLen,
			  uint32_t *outTx);
int SceMtpClient_BE451FA4(void *self, uint32_t storageType, uint32_t objHandle, uint32_t *outTx);
int SceMtpClient_BF23FD43(void *self, void *observer);
int SceMtpClient_C4CDB80A(void *self, uint32_t tx, void *buf, uint32_t size,
			  uint32_t *outRead, uint64_t *outRemaining);
int SceMtpClient_CE97EADE(void *self, uint64_t ohfi, const void *info);
int SceMtpClient_D560E789(void *self, uint32_t objHandle, uint32_t startIndex, uint32_t count,
			  uint32_t filterFlags, uint32_t *outTx);
int SceMtpClient_D637EAE2(void *self, uint32_t storageType, uint32_t *outTx);
int SceMtpClient_D9D5892C(void *self, uint32_t settingId, paf::string *outStr);
int SceMtpClient_E59BD57C(void *self, uint32_t objHandle, uint64_t offset, uint64_t size,
			  uint32_t *outTx);
int SceMtpClient_E7ACF409(void *self);
int SceMtpClient_E8592D2B(void *self, uint32_t tx);
int SceMtpClient_ED1009CB(void *self, const char *url, uint32_t urlLen, uint32_t offsetLo,
			  uint32_t offsetHi, uint32_t *outTx);
int SceMtpClient_F7AC9BB2(void *self, uint32_t tx);
int SceMtpClient_F7DA2EA7(void *self, uint32_t tx, void *outA, void *outB);
int SceMtpClient_FD780F8B(void *self, uint32_t tx);
}

/* External helpers from gamedata_host.cpp, Wave 11 (XML parser), Wave 14 (Pipe/Pkg) */
class GameDataPerfTimer {
public:
	GameDataPerfTimer();
	void Reset();
	void Mark();

	uint64_t m_startTick;
};

struct MtpXmlParser {
	void *impl;
	void *userData;
};

typedef void (*MtpXmlEntryCallback)(const void *parsed, void *userData);

int32_t gamedataXmlParserInit(MtpXmlParser *parser, MtpXmlEntryCallback cb, void *userData);
void gamedataXmlParserTerm(MtpXmlParser *parser);
int32_t gamedataXmlParserFinish(MtpXmlParser *parser);
int32_t gamedataXmlParserFeed(MtpXmlParser *parser, const void *buf, uint32_t len, bool isFinal);

int32_t gamedataStartPipeThread(const char *name, SceKernelThreadEntry entry, SceUID *outThid,
			     void *arg, int32_t prio, int32_t stackSize);

extern "C" {
int32_t sceNpDrmInstallOpenDefault(const char *dirPath, uint32_t flags, int32_t mode);
int32_t sceNpDrmInstallClose(int32_t handle);
int32_t sceNpDrmInstallWrite(int32_t handle, const void *buf, uint32_t size);
int32_t sceNpDrmInstallSetDefaultSlot(int32_t slot);
int32_t sceNpDrmInstallCancel(int32_t handle);
int32_t sceNpDrmInstallSetThreadModeAlloc(int32_t handle, void *workMem, uint32_t workSize,
					  uint32_t chunkSize, uint32_t numJobs, uint32_t flags);
}

int32_t gamedataMtpHttpInit(void *mtpClient);
int32_t gamedataMtpHttpCheckReady(int32_t *outReady);
int32_t gamedataMtpHttpRun(void);
int32_t gamedataMtpHttpTerm(void);
int32_t gamedataMtpHttpCancel(void);

struct MtpTransferProgressInfo {
	uint64_t doneBytes;
	uint64_t totalBytes;
	uint32_t itemIndex;
	uint32_t reserved;
};

struct MtpParsedObjectMeta {
	uint32_t handle;
	uint32_t reservedHandle;
	uint32_t format;
	uint32_t reservedFormat;
	uint64_t size;
	paf::string name;
	paf::string dateCreated;
	paf::string dateModified;
	paf::string keywords;
	paf::string parentName;
	paf::string fullPath;
	paf::string altFullPath;
	uint32_t storageId;
	uint32_t extraFlags[4];
};
typedef char MtpParsedObjectMetaSize[sizeof(MtpParsedObjectMeta) == 0x80 ? 1 : -1];

struct PkgRecvThreadArg {
	GameDataPipe *pipe;
	void *mtpClient;
	uint32_t objHandle;
	uint32_t reserved;
	uint64_t totalSize;
};

struct PkgWriteThreadArg {
	GameDataPipe *pipe;
	const char *dstPath;
	uint64_t totalSize;
};

static MtpClient *s_mtpClient = NULL;
static float s_mtpPkgProgress = 0.0f;
static uint64_t s_mtpAccumBytes = 0;
static uint64_t s_mtpLastItemBytes = 0;
static uint32_t s_mtpLastItemIndex = 0;
static int32_t s_mtpPkgFd = -1;
static uint32_t s_mtpActiveTx = 0;
static uint32_t s_mtpActiveTxType = 0;
static bool s_mtpHttpActive = false;
static bool s_mtpPkgCanceled = false;
static void *s_mtpPkgRingBuf = NULL;
static paf::thread::RMutex s_mtpBrowserMutex("SceGameDataMtpBrowser", 0);

static void onMtpSizeParsed(const void *parsed, void *userData);
static void onMtpObjectInfoParsed(const void *parsed, void *userData);
static int32_t pkgRecvThreadEntry(SceSize args, void *argp);
static int32_t pkgWriteThreadEntry(SceSize args, void *argp);

float gamedataMtpGetProgress(uint64_t totalSize)
{
	if (totalSize == 0)
		return 0.0f;

	uint32_t tx = s_mtpActiveTx;
	if (tx == 0) {
		uint64_t done = s_mtpAccumBytes + s_mtpLastItemBytes;
		return static_cast<float>(done * 100ull) / static_cast<float>(totalSize);
	}

	MtpTransferProgressInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	if (SceMtpClient_84B9E2B5(s_mtpClient, tx, &info) < 0) {
		uint64_t done = s_mtpAccumBytes + s_mtpLastItemBytes;
		return static_cast<float>(done * 100ull) / static_cast<float>(totalSize);
	}

	if (info.itemIndex != s_mtpLastItemIndex) {
		s_mtpLastItemIndex = info.itemIndex;
		s_mtpAccumBytes += s_mtpLastItemBytes;
	} else {
		s_mtpLastItemBytes = info.totalBytes;
	}

	if (info.itemIndex < 1)
		return 0.0f;

	uint64_t done = s_mtpAccumBytes + info.doneBytes;
	return (static_cast<float>(done * 100ull) / static_cast<float>(totalSize)) * 0.99f;
}

float gamedataMtpGetPkgProgress(void)
{
	return s_mtpPkgProgress;
}

int32_t gamedataMtpResetProgress(void)
{
	s_mtpPkgProgress = 0.0f;
	s_mtpLastItemIndex = 0;
	s_mtpAccumBytes = 0;
	s_mtpLastItemBytes = 0;
	return 0;
}

int32_t gamedataMtpInit(void)
{
	s_mtpClient = new MtpClient();
	if (s_mtpClient == NULL)
		return -1;
	return SceMtpClient_99E4CEED(s_mtpClient);
}

int32_t gamedataMtpTerm(void)
{
	int32_t ret = SceMtpClient_8313A28C(s_mtpClient);
	if (s_mtpClient != NULL) {
		void *ptr = SceMtpClient_90A60690(s_mtpClient);
		operator delete(ptr);
		s_mtpClient = NULL;
	}
	return ret;
}

int32_t gamedataMtpParseXmlStream(uint32_t tx, MtpXmlEntryCallback cb, void *userData,
				  int32_t sendResp)
{
	MtpXmlParser parser;
	parser.impl = NULL;
	parser.userData = NULL;
	int32_t ret = gamedataXmlParserInit(&parser, cb, userData);
	if (ret < 0) {
		SceMtpClient_041DE727(s_mtpClient, tx, 0x2002);
		gamedataXmlParserTerm(&parser);
		return ret;
	}

	void *buf = sce_paf_malloc(0x4000);
	if (buf == NULL) {
		SceMtpClient_041DE727(s_mtpClient, tx, 0x2002);
		gamedataXmlParserTerm(&parser);
		return -1;
	}

	uint32_t respCode = 0x2001;
	int32_t parseRet = 0;
	for (;;) {
		uint32_t readLen = 0;
		uint64_t remaining = 0;
		parseRet = SceMtpClient_C4CDB80A(s_mtpClient, tx, buf, 0x4000, &readLen, &remaining);
		if (parseRet < 0)
			break;
		parseRet = gamedataXmlParserFeed(&parser, buf, readLen, remaining == 0 ? 1 : 0);
		if (parseRet < 0) {
			respCode = 0xA004;
			sendResp = 1;
			break;
		}
		if (remaining == 0)
			break;
	}

	if (sendResp != 0)
		SceMtpClient_041DE727(s_mtpClient, tx, respCode);

	sce_paf_free(buf);
	gamedataXmlParserFinish(&parser);
	gamedataXmlParserTerm(&parser);
	return parseRet;
}

int32_t gamedataMtpListObjects(uint32_t category, uint32_t parentHandle, MtpXmlEntryCallback cb,
			       void *userData)
{
	uint32_t count = 0;
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_B59EF409(s_mtpClient, category, parentHandle, &tx);
	if (ret < 0)
		return ret;

	s_mtpActiveTx = tx;
	s_mtpActiveTxType = 4;
	ret = SceMtpClient_91EE6358(s_mtpClient, tx, &count, 4);
	s_mtpActiveTx = 0;
	s_mtpActiveTxType = 0;
	if (ret < 0)
		return ret;

	if (count > 0x800u)
		count = 0x800u;

	ret = SceMtpClient_D560E789(s_mtpClient, category, 0, count, parentHandle, &tx);
	if (ret < 0)
		return ret;

	s_mtpActiveTx = tx;
	s_mtpActiveTxType = 4;
	gamedataMtpParseXmlStream(tx, cb, userData, 1);
	ret = SceMtpClient_76323C27(s_mtpClient, tx);
	s_mtpActiveTx = 0;
	s_mtpActiveTxType = 0;
	return ret;
}

int32_t gamedataMtpImportObject(uint32_t objHandle, const char *dstPath)
{
	uint32_t tx = 0;
	uint64_t resultBuf = 0;
	size_t pathLen = sce_paf_strlen(dstPath);
	int32_t ret = SceMtpClient_5D58CAC8(s_mtpClient, objHandle, dstPath,
					    static_cast<uint32_t>(pathLen + 1), &tx, 0, 0);
	if (ret < 0)
		return ret;

	s_mtpActiveTx = tx;
	s_mtpActiveTxType = 1;
	ret = SceMtpClient_5A91E79A(s_mtpClient, tx, &resultBuf, 1);
	s_mtpActiveTx = 0;
	s_mtpActiveTxType = 0;
	if (ret >= 0)
		ret = 0;
	return ret;
}

int32_t gamedataMtpGetOhfi(const char *path, void *outOhfi)
{
	return SceMtpClient_2AC9277A(s_mtpClient, path, outOhfi);
}

int32_t gamedataMtpExportObject(uint32_t destType, const char *srcPath)
{
	uint64_t ohfi = 0;
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_2AC9277A(s_mtpClient, srcPath, &ohfi);
	if (ret < 0)
		return ret;

	ret = SceMtpClient_4CFAD42B(s_mtpClient, ohfi, destType, 1, &tx, 0);
	if (ret < 0)
		return ret;

	s_mtpActiveTx = tx;
	s_mtpActiveTxType = 4;
	ret = SceMtpClient_7146806F(s_mtpClient, tx, 4);
	s_mtpActiveTx = 0;
	s_mtpActiveTxType = 0;
	return ret;
}

int32_t gamedataMtpGetThumb(uint32_t handle, void *buf, uint32_t *inOutSize)
{
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_A1567EB4(s_mtpClient, handle, 1, &tx);
	if (ret < 0)
		return ret;

	void *tmpBuf = sce_paf_malloc(0xFE00);
	if (tmpBuf == NULL)
		return -1;

	uint32_t readLen = 0;
	uint64_t remaining = 0;
	if (gamedataMtpParseXmlStream(tx, NULL, NULL, 0) >= 0) {
		uint32_t iter = 1;
		uint32_t lastLen = 0;
		char *dst = static_cast<char *>(buf);
		for (;;) {
			readLen = 0;
			remaining = 0;
			if (SceMtpClient_C4CDB80A(s_mtpClient, tx, tmpBuf, 0xFE00, &readLen,
						  &remaining) >= 0) {
				if (readLen + lastLen > *inOutSize)
					break;
				sce_paf_memcpy(dst, tmpBuf, readLen);
				lastLen = readLen;
				dst += readLen;
			}
			if (remaining == 0 || iter > 10000u)
				break;
			++iter;
		}
		SceMtpClient_041DE727(s_mtpClient, tx, 0x2001);
	}

	ret = SceMtpClient_E8592D2B(s_mtpClient, tx);
	if (tmpBuf != NULL)
		sce_paf_free(tmpBuf);
	return ret;
}

int32_t gamedataMtpGetObjectInfo(int32_t storageType, const char *path, uint32_t pathLen,
				 MtpObjectInfo *outInfo)
{
	uint32_t tx = 0;
	sce_paf_memset(outInfo, 0, 4);
	int32_t ret = SceMtpClient_BD00B140(s_mtpClient, static_cast<uint32_t>(storageType), path,
					    pathLen, &tx);
	if (ret < 0)
		return ret;

	int32_t parseRet = gamedataMtpParseXmlStream(tx, onMtpObjectInfoParsed, outInfo, 1);
	SceMtpClient_38855715(s_mtpClient, tx);
	return parseRet;
}

int32_t gamedataMtpHttpGetToFile(const char *url, const char *dstPath)
{
	uint32_t tx = 0;
	size_t urlLen = sce_paf_strlen(url);
	int32_t ret = SceMtpClient_ED1009CB(s_mtpClient, url, static_cast<uint32_t>(urlLen + 1),
					    0, 0, &tx);
	if (ret < 0)
		return ret;

	s_mtpActiveTx = tx;
	s_mtpActiveTxType = 4;
	int32_t fileErr = 0;
	{
		paf::common::SharedPtr<paf::File> file =
			paf::LocalFile::Open(dstPath, 0x203, 0x1C7, &fileErr);
		if (fileErr >= 0) {
			void *buf = sce_paf_malloc(0x4000);
			if (buf != NULL) {
				uint64_t remaining = 0;
				uint32_t readLen = 0;
				do {
					fileErr = SceMtpClient_C4CDB80A(s_mtpClient, tx, buf,
									0x4000, &readLen,
									&remaining);
					if (fileErr < 0)
						break;
					file->Write(buf, readLen);
				} while (remaining != 0);
				file->Close();
				sce_paf_free(buf);
			} else {
				file->Close();
			}
		} else {
			file->Close();
		}
	}

	ret = SceMtpClient_9BE13016(s_mtpClient, tx);
	s_mtpActiveTx = 0;
	s_mtpActiveTxType = 0;
	return ret;
}

int32_t gamedataMtpCreateHostDir(const char *path, uint32_t type, void *outObj)
{
	size_t pathLen = sce_paf_strlen(path);
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_48C9F280(s_mtpClient, path, static_cast<uint32_t>(pathLen + 1),
					    type, &tx);
	if (ret >= 0)
		ret = SceMtpClient_302DD6F9(s_mtpClient, tx, outObj);
	return ret;
}

int32_t gamedataMtpCreateHostFile(const char *path, uint32_t type)
{
	size_t pathLen = sce_paf_strlen(path);
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_5F67E346(s_mtpClient, path, static_cast<uint32_t>(pathLen + 1),
					    type, &tx);
	if (ret >= 0)
		ret = SceMtpClient_8BEA9700(s_mtpClient, tx);
	return ret;
}

int32_t gamedataMtpMoveHostDir(uint32_t srcHandle, uint32_t dstHandle)
{
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_009B1959(s_mtpClient, srcHandle, dstHandle, &tx);
	if (ret >= 0)
		ret = SceMtpClient_56159D40(s_mtpClient, tx);
	return ret;
}

int32_t gamedataMtpRegisterObserver(void *observer)
{
	return SceMtpClient_BF23FD43(s_mtpClient, observer);
}

int32_t gamedataMtpGetHostVersion(void *outVersion)
{
	sce_paf_memset(outVersion, 0, 0x24);
	return SceMtpClient_B0C21E0C(s_mtpClient, outVersion);
}

int32_t gamedataMtpGetStorageSize(uint32_t storageType, void *outInfo)
{
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_D637EAE2(s_mtpClient, storageType, &tx);
	if (ret >= 0)
		ret = SceMtpClient_6F043EE9(s_mtpClient, tx, outInfo);
	return ret;
}

int32_t gamedataMtpGetObjectSize(int32_t storageType, uint32_t handle, uint64_t *outSize)
{
	MtpParsedObjectMeta meta;
	sce_paf_memset(&meta, 0, sizeof(meta));

	uint32_t propId = 0x425;
	if (storageType == 12)
		propId = 0x525;
	else if (storageType == 9)
		propId = 0x725;
	else if (storageType == 14)
		propId = 0x625;

	uint32_t tx = 0;
	int32_t ret = SceMtpClient_0ADF80E0(s_mtpClient, handle, &propId, 1, &tx);
	if (ret >= 0) {
		gamedataMtpParseXmlStream(tx, onMtpSizeParsed, &meta, 1);
		ret = SceMtpClient_A0607634(s_mtpClient, tx);
	}
	if (ret >= 0)
		*outSize = meta.size;
	return ret;
}

int32_t gamedataMtpReadObject(uint32_t handle, uint64_t offset, uint32_t size, void *buf)
{
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_E59BD57C(s_mtpClient, handle, offset,
					    static_cast<uint64_t>(size), &tx);
	if (ret >= 0) {
		uint32_t readLen = 0;
		uint64_t remaining = 0;
		SceMtpClient_C4CDB80A(s_mtpClient, tx, buf, size, &readLen, &remaining);
		ret = SceMtpClient_FD780F8B(s_mtpClient, tx);
	}
	return ret;
}

int32_t writePkgChunk(int32_t fd, const uint8_t *buf, uint32_t *sizePtr,
		      uint64_t *writtenPtr, uint64_t *totalPtr)
{
	uint32_t remain = *sizePtr;
	uint32_t offset = 0;
	GameDataPerfTimer timer;
	int32_t err = 0;

	do {
		if (s_mtpPkgCanceled) {
			timer.Mark();
			return (int32_t)0x80104806;
		}
		timer.Reset();
		int32_t written = sceNpDrmInstallWrite(fd, buf + offset, remain);
		if (written < 0) {
			timer.Mark();
			return written;
		}
		if (written > 0) {
			offset += static_cast<uint32_t>(written);
			float doneF = static_cast<float>(*writtenPtr + offset);
			float totalF = static_cast<float>(*totalPtr);
			remain -= static_cast<uint32_t>(written);
			s_mtpPkgProgress = ((doneF * 100.0f) / totalF) * 0.99f;
		}
	} while (remain != 0);

	timer.Mark();
	return err;
}

static __attribute__((noinline)) int32_t resolvePkgThreadStatus(int32_t *mainErr, int32_t *recvErr, int32_t *writeErr)
{
	int32_t r = *recvErr;
	if (r == (int32_t)0x80104806)
		return (int32_t)0x80104806;
	int32_t w = *writeErr;
	if (w == (int32_t)0x80104806)
		return (int32_t)0x80104806;

	if (r < 0) {
		if (r == (int32_t)0x80104829) {
			if (w != 0 && w != (int32_t)0x80104829)
				return w;
			return (int32_t)0x80104827;
		}
		return r;
	}
	if (w < 0) {
		if (w == (int32_t)0x80104829) {
			if (r != 0 && r != (int32_t)0x80104829)
				return r;
			return (int32_t)0x80104827;
		}
		return w;
	}
	return *mainErr;
}

int32_t gamedataMtpInstallPkgStream(uint32_t objHandle, const char *dstPath, uint64_t totalSize)
{
	int32_t err = 0;
	int32_t writeStat = 0;
	int32_t recvStat = 0;
	SceUID recvThid = -1;
	SceUID writeThid = -1;
	GameDataPerfTimer timer;

	if (s_mtpPkgRingBuf == NULL) {
		timer.Mark();
		return (int32_t)0x80104801;
	}

	GameDataPipe *pipe = new GameDataPipe(0x40000, "SceGameDataPipe", &err);
	if (pipe == NULL || err < 0) {
		int32_t ret = (err < 0) ? err : (int32_t)0x80104802;
		timer.Mark();
		return ret;
	}

	timer.Reset();
	PkgRecvThreadArg recvArg;
	recvArg.pipe = pipe;
	recvArg.mtpClient = s_mtpClient;
	recvArg.objHandle = objHandle;
	recvArg.totalSize = totalSize;

	PkgWriteThreadArg writeArg;
	writeArg.pipe = pipe;
	writeArg.dstPath = dstPath;
	writeArg.totalSize = totalSize;

	err = gamedataStartPipeThread("GameDataInstallPkgRecv", pkgRecvThreadEntry, &recvThid,
				   &recvArg, 0, 0);
	if (err >= 0) {
		err = gamedataStartPipeThread("GameDataInstallPkgWrite", pkgWriteThreadEntry,
					   &writeThid, &writeArg, 0, 0);
		if (err >= 0) {
			err = sceKernelWaitThreadEnd(recvThid, &recvStat, NULL);
			if (err < 0)
				recvStat = err;
			err = sceKernelWaitThreadEnd(writeThid, &writeStat, NULL);
			if (err < 0)
				writeStat = err;
		}
	}

	if (recvThid != -1) {
		sceKernelDeleteThread(recvThid);
		recvThid = -1;
	}
	if (writeThid != -1) {
		sceKernelDeleteThread(writeThid);
		writeThid = -1;
	}

	delete pipe;
	err = resolvePkgThreadStatus(&err, &recvStat, &writeStat);
	s_mtpPkgCanceled = false;
	timer.Mark();
	return err;
}

int32_t gamedataMtpCancelPkgStream(void)
{
	int32_t ret = 0;
	if (s_mtpPkgFd >= 0)
		ret = sceNpDrmInstallCancel(s_mtpPkgFd);
	if (!s_mtpPkgCanceled)
		s_mtpPkgCanceled = true;
	return ret;
}

void gamedataMtpResetPkgCancel(void)
{
	s_mtpPkgCanceled = false;
}

void gamedataMtpSetPkgRingBuf(void *buf)
{
	s_mtpPkgRingBuf = buf;
}

void gamedataMtpClearPkgRingBuf(void)
{
	s_mtpPkgRingBuf = NULL;
}

int32_t gamedataMtpCheckSameObject(uint32_t storageType, uint32_t objHandle, void *outA,
				     void *outB)
{
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_BE451FA4(s_mtpClient, storageType, objHandle, &tx);
	if (ret >= 0)
		ret = SceMtpClient_F7DA2EA7(s_mtpClient, tx, outA, outB);
	return ret;
}

int32_t gamedataMtpCancelActiveTx(void)
{
	if (s_mtpActiveTx != 0)
		return SceMtpClient_6AF22A07(s_mtpClient, s_mtpActiveTx);
	return 0;
}

int32_t gamedataMtpDeleteObject(uint32_t handle)
{
	uint32_t tx = 0;
	int32_t ret = SceMtpClient_13F702BF(s_mtpClient, handle, &tx);
	if (ret >= 0)
		ret = SceMtpClient_F7AC9BB2(s_mtpClient, tx);
	return ret;
}

int32_t gamedataMtpAddObjectData(const void *objData, void *ohfi)
{
	return SceMtpClient_0B691312(s_mtpClient, objData, ohfi);
}

int32_t gamedataMtpUpdateObjectData(uint64_t ohfi, const void *info)
{
	return SceMtpClient_CE97EADE(s_mtpClient, ohfi, info);
}

int32_t gamedataMtpRunHttpWrapper(void)
{
	int32_t status = 0;
	SceUID modId = sceKernelLoadStartModule("vs0:vsh/common/libmtphttp_wrapper.suprx",
						0, NULL, 0, NULL, &status);
	if ((modId | status) < 0)
		return modId;

	int32_t ready = 0;
	int32_t ret = 0;
	if (s_mtpClient != NULL) {
		ret = gamedataMtpHttpInit(s_mtpClient);
		if (ret >= 0) {
			ret = gamedataMtpHttpCheckReady(&ready);
			if (ret >= 0 && ready != 0) {
				s_mtpBrowserMutex.Lock();
				s_mtpHttpActive = true;
				s_mtpBrowserMutex.Unlock();
				ret = gamedataMtpHttpRun();
			}
		}
	} else {
		ret = (int32_t)0x80104801;
	}

	gamedataMtpHttpTerm();
	s_mtpBrowserMutex.Lock();
	s_mtpHttpActive = false;
	s_mtpBrowserMutex.Unlock();

	if (modId != -1) {
		int32_t unloadStatus = 0;
		sceKernelStopUnloadModule(modId, 0, NULL, 0, NULL, &unloadStatus);
	}
	return ret;
}

int32_t gamedataMtpCancelHttpWrapper(void)
{
	int32_t ret = 0;
	s_mtpBrowserMutex.Lock();
	if (s_mtpHttpActive)
		ret = gamedataMtpHttpCancel();
	s_mtpHttpActive = false;
	s_mtpBrowserMutex.Unlock();
	return ret;
}

void *gamedataMtpGetClient(void)
{
	return s_mtpClient;
}

int32_t gamedataMtpGetSystemSetting(uint32_t settingId, paf::string *outVal)
{
	if (s_mtpClient == NULL)
		return -1;

	paf::string val;
	int32_t ret = SceMtpClient_D9D5892C(s_mtpClient, settingId, &val);
	if (ret < 0)
		return ret;
	if (outVal != NULL)
		*outVal = val;
	return 0;
}

int32_t gamedataMtpFlushSettings(void)
{
	if (s_mtpClient == NULL)
		return -1;
	int32_t ret = SceMtpClient_E7ACF409(s_mtpClient);
	if (ret >= 0)
		return 0;
	return ret;
}

int32_t gamedataMtpSetSystemSetting(uint32_t settingId, uint32_t settingVal)
{
	if (s_mtpClient == NULL)
		return -1;
	int32_t ret = SceMtpClient_B12F38B8(s_mtpClient, settingId, settingVal, 0);
	if (ret >= 0)
		return 0;
	return ret;
}

static int32_t pkgRecvThreadEntry(SceSize args, void *argp)
{
	(void)args;
	if (argp == NULL) {
		SceThreadmgrCoredumpTime_sceKernelExitThread((int32_t)0x80104800);
		return 0;
	}

	PkgRecvThreadArg *param = *static_cast<PkgRecvThreadArg **>(argp);
	GameDataPipe *pipe = param->pipe;
	if (pipe == NULL) {
		SceThreadmgrCoredumpTime_sceKernelExitThread((int32_t)0x80104801);
		return 0;
	}

	void *recvBuf = sce_paf_malloc(0x10000);
	uint8_t *ringBuf = static_cast<uint8_t *>(s_mtpPkgRingBuf);
	if (recvBuf == NULL || ringBuf == NULL) {
		if (recvBuf != NULL)
			sce_paf_free(recvBuf);
		int32_t st = 0;
		pipe->GetState(&st, NULL);
		if (st == 0 || st == 3)
			pipe->SetState(2, (int32_t)0x80104802);
		SceThreadmgrCoredumpTime_sceKernelExitThread((int32_t)0x80104802);
		return 0;
	}

	void *client = param->mtpClient;
	if (client == NULL) {
		sce_paf_free(recvBuf);
		int32_t st = 0;
		pipe->GetState(&st, NULL);
		if (st == 0 || st == 3)
			pipe->SetState(2, (int32_t)0x80104801);
		SceThreadmgrCoredumpTime_sceKernelExitThread((int32_t)0x80104801);
		return 0;
	}

	uint32_t tx = 0;
	int32_t err = SceMtpClient_E59BD57C(client, param->objHandle, 0, ~0ull, &tx);
	if (err < 0) {
		sce_paf_free(recvBuf);
		int32_t st = 0;
		pipe->GetState(&st, NULL);
		if (st == 0 || st == 3)
			pipe->SetState(err < 0 ? 2 : 3, err);
		SceThreadmgrCoredumpTime_sceKernelExitThread(err);
		return 0;
	}

	uint32_t readLen = 0;
	uint64_t remaining = 0;
	uint64_t totalSize = param->totalSize;
	uint64_t totalRead = 0;
	uint32_t respCode = 0x2001;
	uint32_t buffered = 0;
	GameDataPerfTimer timer;

	for (;;) {
		timer.Reset();
		if (s_mtpPkgCanceled) {
			err = (int32_t)0x80104806;
			respCode = 0xA020;
			break;
		}

		uint32_t freeBytes = pipe->m_writableBytes;
		uint32_t reqSize;
		int32_t mode;
		if (freeBytes != 0) {
			if (buffered > freeBytes) {
				reqSize = 0x4000;
				mode = 1;
			} else {
				reqSize = 0x10000;
				if (freeBytes - buffered <= 0x10000u)
					reqSize = freeBytes - buffered;
				mode = 0;
			}
		} else {
			mode = 2;
			reqSize = 0x4000;
		}

		if (totalRead != totalSize) {
			err = SceMtpClient_C4CDB80A(client, tx, recvBuf, reqSize, &readLen,
						    &remaining);
			if (err < 0) {
				int32_t st = 1;
				pipe->GetState(&st, NULL);
				if (st == 2)
					err = (int32_t)0x80104829;
				respCode = 0x2002;
				break;
			}
		} else {
			readLen = 0;
		}

		if (mode <= 0) {
			if (buffered != 0) {
				err = pipe->Write(ringBuf, buffered, 0);
				if (err < 0) {
					respCode = 0x2002;
					break;
				}
				sce_paf_memset(ringBuf, 0, 0x100000);
				buffered = 0;
			}
			err = pipe->Write(recvBuf, readLen, 0);
			if (err >= 0)
				sce_paf_memset(recvBuf, 0, 0x10000);
			else
				respCode = 0x2002;
		} else if (mode == 1) {
			err = pipe->Write(ringBuf, freeBytes, 0);
			if (err >= 0) {
				GameDataPerfTimer shiftTimer;
				if (ringBuf != NULL && freeBytes != 0) {
					uint32_t moveLen = 0x100000u - freeBytes;
					uint8_t *dst = ringBuf;
					uint8_t *src = ringBuf + freeBytes;
					for (uint32_t i = 0; i < moveLen; ++i) {
						sce_paf_memcpy(dst, src, 1);
						++dst;
						++src;
					}
					sce_paf_memset(dst, 0, freeBytes);
				}
				shiftTimer.Mark();
				uint32_t left = buffered - freeBytes;
				if (left + readLen <= 0x100000u) {
					sce_paf_memcpy(ringBuf + left, recvBuf, readLen);
					sce_paf_memset(recvBuf, 0, 0x10000);
					buffered = left + readLen;
				} else {
					buffered = left;
					err = (int32_t)0x80104828;
					respCode = 0x2002;
				}
			} else {
				respCode = 0x2002;
			}
		} else {
			if (buffered + readLen <= 0x100000u) {
				sce_paf_memcpy(ringBuf + buffered, recvBuf, readLen);
				sce_paf_memset(recvBuf, 0, 0x10000);
				buffered += readLen;
				for (uint32_t waitIter = 0; waitIter < 0xEA6u; ++waitIter) {
					if (s_mtpPkgCanceled) {
						err = (int32_t)0x80104806;
						respCode = 0xA020;
						break;
					}
					if ((waitIter & 0x3Fu) == 0) {
						int32_t st = 1;
						pipe->GetState(&st, NULL);
						if (st == 2) {
							err = (int32_t)0x80104829;
							respCode = 0x2002;
							break;
						}
					}
					if (pipe->m_writableBytes != freeBytes)
						break;
					paf::thread::Sleep(16);
				}
			} else {
				err = (int32_t)0x80104828;
				respCode = 0x2002;
			}
		}

		if (err < 0)
			break;
		err = 0;
		totalRead += readLen;
		if (remaining == 0 && buffered == 0)
			break;
	}

	SceMtpClient_041DE727(client, tx, respCode);
	int32_t endRet = SceMtpClient_FD780F8B(client, tx);
	if (recvBuf != NULL)
		sce_paf_free(recvBuf);

	if (err >= 0) {
		pipe->GetState(&endRet, NULL);
		if (endRet != 2)
			pipe->SetState(3, err);
	} else {
		pipe->GetState(&endRet, NULL);
		if (endRet == 0 || endRet == 3)
			pipe->SetState(2, err);
	}

	SceThreadmgrCoredumpTime_sceKernelExitThread(err);
	timer.Mark();
	return 0;
}

static int32_t pkgWriteThreadEntry(SceSize args, void *argp)
{
	(void)args;
	if (argp == NULL) {
		SceThreadmgrCoredumpTime_sceKernelExitThread((int32_t)0x80104800);
		return 0;
	}

	PkgWriteThreadArg *param = *static_cast<PkgWriteThreadArg **>(argp);
	GameDataPipe *pipe = param->pipe;
	if (pipe == NULL) {
		SceThreadmgrCoredumpTime_sceKernelExitThread((int32_t)0x80104801);
		return 0;
	}

	uint8_t *buf = static_cast<uint8_t *>(sce_paf_malloc(0x30A00));
	if (buf == NULL) {
		int32_t st = 0;
		pipe->GetState(&st, NULL);
		if (st == 0 || st == 3)
			pipe->SetState(2, (int32_t)0x80104802);
		SceThreadmgrCoredumpTime_sceKernelExitThread((int32_t)0x80104802);
		return 0;
	}

	sceNpDrmInstallSetDefaultSlot(5);
	const char *dstPath = param->dstPath;
	s_mtpPkgFd = sceNpDrmInstallOpenDefault(dstPath, 0x12702, 6);
	if (s_mtpPkgFd < 0) {
		int32_t openErr = s_mtpPkgFd;
		s_mtpPkgFd = -1;
		sce_paf_free(buf);
		int32_t st = 0;
		pipe->GetState(&st, NULL);
		if (st == 0 || st == 3)
			pipe->SetState(openErr < 0 ? 2 : 3, openErr);
		SceThreadmgrCoredumpTime_sceKernelExitThread(openErr);
		return 0;
	}

	int32_t err = 0;
	{
		paf::string pathCopy(dstPath);
		sceNpDrmInstallSetThreadModeAlloc(s_mtpPkgFd, buf + 0x30000, 0xA00, 0x40000, 5, 0);

		uint32_t chunkLen = 0;
		uint64_t totalWritten = 0;
		uint64_t totalSize = param->totalSize;
		for (;;) {
			if (s_mtpPkgCanceled) {
				err = (int32_t)0x80104806;
				break;
			}
			err = pipe->Read(buf, 0x30000, &chunkLen);
			if (err < 0) {
				int32_t st = 1;
				pipe->GetState(&st, NULL);
				if (st == 2)
					err = (int32_t)0x80104829;
				break;
			}
			err = writePkgChunk(s_mtpPkgFd, buf, &chunkLen, &totalWritten, &totalSize);
			if (err < 0)
				break;
			totalWritten += chunkLen;
			if (totalWritten >= totalSize) {
				err = 0;
				break;
			}
		}

		if (s_mtpPkgFd != -1) {
			sceNpDrmInstallClose(s_mtpPkgFd);
			s_mtpPkgFd = -1;
		}
	}

	sce_paf_free(buf);
	int32_t st = 0;
	if (err >= 0) {
		pipe->GetState(&st, NULL);
		if (st != 2)
			pipe->SetState(3, err);
	} else {
		pipe->GetState(&st, NULL);
		if (st == 0 || st == 3)
			pipe->SetState(2, err);
	}

	SceThreadmgrCoredumpTime_sceKernelExitThread(err);
	return 0;
}

static void onMtpSizeParsed(const void *parsed, void *userData)
{
	const MtpParsedObjectMeta *src = static_cast<const MtpParsedObjectMeta *>(parsed);
	MtpParsedObjectMeta *dst = static_cast<MtpParsedObjectMeta *>(userData);
	dst->size = src->size;
}

static void onMtpObjectInfoParsed(const void *parsed, void *userData)
{
	const MtpParsedObjectMeta *src = static_cast<const MtpParsedObjectMeta *>(parsed);
	MtpObjectInfo *dst = static_cast<MtpObjectInfo *>(userData);

	dst->format = src->format;
	dst->handle = src->handle;
	dst->size = src->size;
	dst->storageId = src->storageId;
	dst->name = src->name;
	dst->dateCreated = src->dateCreated;
	dst->dateModified = src->dateModified;
	dst->keywords = src->keywords;
	dst->parentName = src->parentName;
	if (src->altFullPath.size() != 0)
		dst->fullPath = src->altFullPath;
	else
		dst->fullPath = src->fullPath;
}
