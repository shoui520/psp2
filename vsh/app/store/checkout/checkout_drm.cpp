/*
 * SceStoreCheckoutPlugin: DRM activation and license acquisition client
 * (0x8100E62C..0x8100FA20, vtable 0x810A7C34).
 */
#include "checkout_bgdl.h"
#include "checkout_drm.h"
#include "checkout_util.h"
#include "checkout_http.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/sysmodule.h>
#include <module/module.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string.h>
#include "livespace_db/lsdb_keys.h"

extern "C" {
int sceSysmoduleLoadModuleInternalWithArgUser(SceUInt32 id, SceSize args, void *argp,
	SceUInt32 flags, int *status);

int sceNpDrmCheckActData(int *actType, int *versionFlag, SceUInt64 *accountId,
	SceUInt64 *startTime, SceUInt64 *expirationTime);
int sceNpDrmPresetRifProvisionalFlag(void *license);

int sceAppMgrWorkDirMount(int id, char *mountPoint);
int sceAppMgrUmount(const char *mountPoint);

int SceNpManager_8D7981D4(void);
int SceNpManager_7CE94530(int handle, void *buf, uint32_t *size);
int SceNpManager_80036A44(int handle);
int SceNpManager_DDF30B0E(void *onlineId, void *npId, uint64_t *accountId);

int SceNpKdc_26F8A1B9(uint32_t size, void *buf);
int SceNpKdc_06CB1007(void);
int SceNpKdc_D8903721(const void *serviceParam, const void *callback, const void *callbackArg);
int SceNpKdc_78E56B9B(const char *contentId, const void *licenseParam, void *outBuf,
	uint32_t bufSize, uint32_t *outSize, const void *callback, const void *callbackArg);

int scePsmDrmKdcInit(uint32_t size, void *buf, const char *rootPath);
int SceDrmPsmKdc_7EE0F1BC(void);
int SceDrmPsmKdc_FB75B314(const void *ticket, uint32_t ticketSize, uint32_t *outTotal, uint32_t *outRemain);
int SceDrmPsmKdc_BEDD3A8B(const void *ticket, uint32_t ticketSize, uint32_t *outTotal, uint32_t *outRemain);
int scePsmDrmIsActivated(uint64_t accountId, void *outInfo);
int SceDrmPsmKdc_D342757C(const void *ticket, uint32_t ticketSize, const char *contentId,
	void *outBuf, uint32_t bufSize);

int mlndl_15B43EC9(int *outState);
int sceMlnDrmExecActivation(const void *serviceParam, const void *callback, const void *callbackArg);
int mlndl_84E05172(uint32_t *outSize);
int mlndl_05D8AAAD(const char *contentId, const void *licenseParam, uint32_t *ioSize, void **outBuf,
	const void *callback, const void *callbackArg);
int mlndl_8F409146(void *buf);

struct CheckoutNpAuthTicketParam {
	uint32_t size;
	uint16_t majorVersion;
	uint16_t minorVersion;
	const char *serviceId;
	uint32_t reserved[4];
	int (*callback)(int reqId, int result, void *userArg);
	void *callbackArg;
};

int sceNpAuthCreateStartRequest(const CheckoutNpAuthTicketParam *param);
int sceNpAuthDestroyRequest(int reqId);
int sceNpAuthGetTicket(int reqId, void *buf, size_t len);
}

struct CheckoutDrmTicketWait {
	bool completed;
	uint8_t *ticketBuf;
	uint32_t ticketSize;
	paf::thread::Mutex *mutex;
	paf::thread::Cond *cond;
	int32_t result;
};

static int CheckoutDrmTicketCallback(int reqId, int result, void *userArg)
{
	CheckoutDrmTicketWait *wait = static_cast<CheckoutDrmTicketWait *>(userArg);
	wait->result = result;
	if (result < 0)
		return 0;

	uint8_t *buf = new uint8_t[result];
	if (buf == NULL) {
		wait->result = (int)0x80AF0022u;
		return 0;
	}

	int ret = sceNpAuthGetTicket(reqId, buf, result);
	if (ret >= 0) {
		wait->ticketBuf = buf;
		wait->ticketSize = (uint32_t)result;
	} else {
		delete[] buf;
	}
	wait->result = ret;
	wait->cond->NotifyAll();
	return 0;
}

class CheckoutDrmCheckPsmActThread : public paf::thread::Thread {
public:
	CheckoutDrmCheckPsmActThread(CheckoutDrmClient *owner)
		: paf::thread::Thread(0x1000010A, 0x8000, "SceStoreCheckoutSub", NULL),
		  m_owner(owner), m_result(0), m_param(NULL)
	{
	}
	virtual ~CheckoutDrmCheckPsmActThread() {}
	virtual void EntryFunction();

	CheckoutDrmClient *m_owner;
	int m_result;
	CheckoutDrmPsmActParam *m_param;
};

class CheckoutDrmActivateThread : public paf::thread::Thread {
public:
	CheckoutDrmActivateThread(CheckoutDrmClient *owner)
		: paf::thread::Thread(0x1000010A, 0x8000, "SceStoreCheckoutSub", NULL),
		  m_owner(owner), m_result(0), m_param(NULL), m_force(false)
	{
	}
	virtual ~CheckoutDrmActivateThread() {}
	virtual void EntryFunction();

	CheckoutDrmClient *m_owner;
	int m_result;
	CheckoutDrmActivateParam *m_param;
	bool m_force;
};

class CheckoutDrmAcquireLicenseThread : public paf::thread::Thread {
public:
	CheckoutDrmAcquireLicenseThread(CheckoutDrmClient *owner)
		: paf::thread::Thread(0x1000010A, 0x8000, "SceStoreCheckoutSub", NULL),
		  m_owner(owner), m_result(0), m_param(NULL)
	{
	}
	virtual ~CheckoutDrmAcquireLicenseThread() {}
	virtual void EntryFunction();

	CheckoutDrmClient *m_owner;
	int m_result;
	CheckoutDrmLicenseParam *m_param;
};

inline CheckoutDrmModuleHandle::CheckoutDrmModuleHandle(const char *path)
	: module(new paf::Module(path, 0, 0, 0)), sysmodId((SceSysmoduleInternalModuleId)0)
{
}

inline CheckoutDrmModuleHandle::CheckoutDrmModuleHandle(SceSysmoduleInternalModuleId id)
	: module(NULL), sysmodId((SceSysmoduleInternalModuleId)0)
{
	uint32_t flags = (g_checkoutMode == 256) ? 16 : 0;
	if (sceSysmoduleLoadModuleInternalWithArgUser((SceUInt32)id, 0, NULL, flags, NULL) >= 0)
		sysmodId = id;
}

inline CheckoutDrmModuleHandle::~CheckoutDrmModuleHandle()
{
	if (module != NULL)
		delete module;
	if (sysmodId != 0)
		sceSysmoduleUnloadModuleInternal(sysmodId);
}

CheckoutDrmClient::CheckoutDrmClient()
	: m_kdcBuf(NULL), m_mode(-1)
{
	m_licensePath = "";
}

CheckoutDrmClient::~CheckoutDrmClient()
{
}

int CheckoutDrmClient::Init(int32_t mode)
{
	m_mode = mode;
	m_licensePath = "";
	m_mod1 = NULL;
	m_mod2 = NULL;

	int ret;
	switch (m_mode) {
	case 0:
		m_mod1 = new CheckoutDrmModuleHandle((SceSysmoduleInternalModuleId)0x8000001Eu);
		if (m_mod1 == NULL) {
			ret = (int)0x8010228Au;
			goto error;
		}
		m_kdcBuf = sce_paf_malloc(0x8000u);
		if (m_kdcBuf == NULL) {
			ret = (int)0x80102281u;
			goto error;
		}
		ret = SceNpKdc_26F8A1B9(0x8000u, m_kdcBuf);
		if (ret == 0)
			return 0;
		if (ret < 0)
			goto error;
		return ret;
	case 1:
	case 2:
		m_mod1 = new CheckoutDrmModuleHandle("vs0:vsh/common/libmarlin.suprx");
		if (m_mod1 == NULL) {
			ret = (int)0x8010228Au;
			goto error;
		}
		m_mod2 = new CheckoutDrmModuleHandle("vs0:vsh/common/libmarlindownloader.suprx");
		if (m_mod2 == NULL) {
			ret = (int)0x8010228Au;
			goto error;
		}
		return 0;
	case 3: {
		int handle = SceNpManager_8D7981D4();
		if (handle == -1) {
			ret = (int)0x80AF0080u;
			goto error;
		}
		ret = SceNpManager_7CE94530(handle, NULL, &m_ticketSize);
		if (ret == 0) {
			m_ticketBuf = new uint8_t[m_ticketSize];
			ret = SceNpManager_7CE94530(handle, m_ticketBuf, &m_ticketSize);
		}
		SceNpManager_80036A44(handle);
		if (ret < 0)
			goto error;

		m_mod1 = new CheckoutDrmModuleHandle((SceSysmoduleInternalModuleId)0x80000027u);
		if (m_mod1 == NULL) {
			ret = (int)0x8010228Au;
			goto error;
		}
		m_kdcBuf = sce_paf_malloc(0x8000u);
		if (m_kdcBuf == NULL) {
			ret = (int)0x80102281u;
			goto error;
		}
		ret = scePsmDrmKdcInit(0x8000u, m_kdcBuf, "ux0:psm");
		if (ret == 0)
			return 0;
		if (ret < 0)
			goto error;
		return ret;
	}
	default:
		ret = (int)0x80102282u;
		break;
	}

error:
	if (m_kdcBuf != NULL) {
		sce_paf_free(m_kdcBuf);
		m_kdcBuf = NULL;
	}
	if (m_mod2 != NULL)
		delete m_mod2;
	if (m_mod1 != NULL)
		delete m_mod1;
	m_mod1 = NULL;
	m_mod2 = NULL;
	return ret;
}

int CheckoutDrmClient::Term()
{
	int ret = 0;
	switch (m_mode) {
	case 0:
		ret = SceNpKdc_06CB1007();
		if (m_kdcBuf != NULL) {
			sce_paf_free(m_kdcBuf);
			m_kdcBuf = NULL;
		}
		break;
	case 1:
	case 2:
		break;
	case 3:
		ret = SceDrmPsmKdc_7EE0F1BC();
		if (m_kdcBuf != NULL) {
			sce_paf_free(m_kdcBuf);
			m_kdcBuf = NULL;
		}
		delete[] m_ticketBuf;
		m_ticketBuf = NULL;
		break;
	default:
		ret = (int)0x80102282u;
		break;
	}

	if (m_mod2 != NULL)
		delete m_mod2;
	if (m_mod1 != NULL)
		delete m_mod1;
	m_mod1 = NULL;
	m_mod2 = NULL;
	return ret;
}

int CheckoutDrmClient::CheckPsmActivation(CheckoutDrmPsmActParam *param)
{
	CheckoutDrmCheckPsmActThread *thread = new CheckoutDrmCheckPsmActThread(this);
	thread->m_param = param;
	int ret = thread->Start();
	if (ret >= 0) {
		thread->Join();
		ret = thread->m_result;
	}
	delete thread;
	return ret;
}

void CheckoutDrmClient::Abort()
{
}

int CheckoutDrmClient::Activate(CheckoutDrmActivateParam *param, bool force)
{
	CheckoutDrmActivateThread *thread = new CheckoutDrmActivateThread(this);
	thread->m_param = param;
	thread->m_force = force;
	int ret = thread->Start();
	if (ret >= 0) {
		thread->Join();
		ret = thread->m_result;
	}
	delete thread;
	return ret;
}

int CheckoutDrmClient::AcquireLicense(CheckoutDrmLicenseParam *param)
{
	CheckoutDrmAcquireLicenseThread *thread = new CheckoutDrmAcquireLicenseThread(this);
	thread->m_param = param;
	int ret = thread->Start();
	if (ret >= 0) {
		thread->Join();
		ret = thread->m_result;
	}
	delete thread;
	return ret;
}

int CheckoutDrmClient::DoActivate(CheckoutDrmActivateParam *param, bool force)
{
	switch (m_mode) {
	case 0: {
		int actType = 0;
		int versionFlag = 0;
		SceUInt64 accountId = 0;
		SceUInt64 startTime = 0;
		SceUInt64 expirationTime = 0;
		if (!force && sceNpDrmCheckActData(&actType, &versionFlag, &accountId, &startTime, &expirationTime) == 0)
			return 0;
		int ret = SceNpKdc_D8903721(param->serviceParam, param->callback, param->callbackArg);
		if (ret == 0)
			return 0;
		return ret;
	}
	case 1:
	case 2: {
		if (!force) {
			int state;
			int ret = mlndl_15B43EC9(&state);
			if (ret != 0)
				return ret;
			if (state == 0)
				return 0;
		}
		int ret = sceMlnDrmExecActivation(param->serviceParam, param->callback, param->callbackArg);
		if (ret == 0)
			return 0;
		return ret;
	}
	case 3: {
		uint32_t total = 0;
		uint32_t remain = 0;
		if (!force) {
			int ret = SceDrmPsmKdc_FB75B314(m_ticketBuf, m_ticketSize, &total, &remain);
			*param->outTotal = total;
			*param->outUsed = total - remain;
			if (ret == 0)
				return 0;
		}
		int ret = SceDrmPsmKdc_BEDD3A8B(m_ticketBuf, m_ticketSize, &total, &remain);
		*param->outTotal = total;
		*param->outUsed = total - remain;
		if (ret != 0) {
			if (ret == (int)0x80010013u && !paf::LocalFile::Exists("ux0:/"))
				ret = (int)0x801022AAu;
			return ret;
		}
		return 0;
	}
	default:
		return (int)0x80102282u;
	}
}

int CheckoutDrmClient::SaveLicenseData(const char *rootDir, const void *data, uint32_t size)
{
	char path[256];
	char mountPoint[16];
	int err = 0;

	sce_paf_snprintf(path, sizeof(path), "%s%s", rootDir, "temp");
	err = sceIoMkdir(path, 0x186);
	sce_paf_snprintf(path, sizeof(path), "%s%s", rootDir, "temp/checkout");
	err = sceIoMkdir(path, 0x186);

	int ret = sceAppMgrWorkDirMount(204, mountPoint);
	if (ret != 0)
		return ret;

	err = 0;
	sce_paf_snprintf(path, sizeof(path), "%s%s", mountPoint, "temp.dat");
	paf::common::SharedPtr<paf::File> file;
	file = paf::LocalFile::Open(path, 0x602, 0x186, &err);
	if (err == 0 && file.get() != NULL) {
		err = file->Write(data, size);
		file->Close();
		sce_paf_snprintf(path, sizeof(path), "%s%s/%s", rootDir, "temp/checkout", "temp.dat");
		m_licensePath = path;
	}
	sceAppMgrUmount(mountPoint);
	return err;
}

int CheckoutDrmClient::DownloadLicenseFile(const char *rootDir, const char *url)
{
	char path[256];
	char mountPoint[16];

	sce_paf_snprintf(path, sizeof(path), "%s%s", rootDir, "temp");
	sceIoMkdir(path, 0x186);
	sce_paf_snprintf(path, sizeof(path), "%s%s", rootDir, "temp/checkout");
	sceIoMkdir(path, 0x186);

	int ret = sceAppMgrWorkDirMount(204, mountPoint);
	if (ret != 0)
		return ret;

	sce_paf_snprintf(path, sizeof(path), "%s%s", mountPoint, "temp.dat");
	ret = CheckoutDownloadIconToWorkDir(url, path);
	if (ret == 0) {
		sce_paf_snprintf(path, sizeof(path), "%s%s/%s", rootDir, "temp/checkout", "temp.dat");
		m_licensePath = path;
	}
	sceAppMgrUmount(mountPoint);
	return ret;
}

int CheckoutDrmClient::CreateRfttLicense(const CheckoutDrmLicenseParam *param)
{
	uint8_t onlineId[68];
	uint8_t npId[36];
	uint64_t accountId;

	int ret = SceNpManager_DDF30B0E(onlineId, npId, &accountId);
	if (ret < 0)
		return ret;

	CheckoutRfttInfo info;
	sce_paf_memset(&info, 0, sizeof(info));
	info.accountId = accountId;
	sce_paf_strncpy(info.contentId, param->contentId, sizeof(info.contentId));
	info.startTime = param->startTime;
	info.endTime = param->endTime;
	info.flags = param->rfttFlags;

	paf::string tempDir;
	CheckoutEnsureTempDir(tempDir);

	char mountPoint[16];
	sceAppMgrWorkDirMount(204, mountPoint);

	paf::common::SharedPtr<paf::File> srcFile;
	if (param->rfttSrcFile != NULL) {
		paf::string srcPath(mountPoint);
		srcPath.append(param->rfttSrcFile);
		int openErr = 0;
		srcFile = paf::LocalFile::Open(srcPath.c_str(), 1, 0, &openErr);
	}

	paf::string outPath(mountPoint);
	outPath.append("temp.dat");

	ret = CheckoutRfttWriteFile(outPath, &info, srcFile);
	if (ret == 0) {
		outPath = "ur0:";
		outPath.append("temp/checkout/");
		outPath.append("temp.dat");
		m_licensePath = outPath;
	}
	if (srcFile.get() != NULL)
		srcFile->Close();
	sceAppMgrUmount(mountPoint);
	return ret;
}

int CheckoutDrmClient::DoAcquireLicense(const CheckoutDrmLicenseParam *param)
{
	int ret;
	switch (m_mode) {
	case 0: {
		char mountPoint[16];
		char path[256];
		if (sceAppMgrWorkDirMount(204, mountPoint) == 0) {
			sce_paf_snprintf(path, sizeof(path), "%s%s", mountPoint, "temp.dat");
			sceIoRemove(path);
			sceAppMgrUmount(mountPoint);
		}
		if (param->isRftt) {
			ret = CreateRfttLicense(param);
		} else if (param->hasDirectUrl && param->directUrl != NULL) {
			ret = DownloadLicenseFile("ur0:", param->directUrl);
		} else {
			void *rifBuf = sce_paf_malloc(0x200u);
			if (rifBuf != NULL) {
				uint32_t rifSize;
				ret = SceNpKdc_78E56B9B(param->contentId, param->licenseParam, rifBuf, 0x200u,
					&rifSize, param->callback, param->callbackArg);
				if (ret == 0) {
					ret = sceNpDrmPresetRifProvisionalFlag(rifBuf);
					if (ret == 0)
						ret = SaveLicenseData("ur0:", rifBuf, rifSize);
				}
				sce_paf_free(rifBuf);
			} else {
				ret = (int)0x80102281u;
			}
		}
		return ret;
	}
	case 1:
	case 2: {
		uint32_t licSize = 0;
		void *licBuf = NULL;
		char mountPoint[16];
		char path[256];
		if (sceAppMgrWorkDirMount(204, mountPoint) == 0) {
			sce_paf_snprintf(path, sizeof(path), "%s%s", mountPoint, "temp.dat");
			sceIoRemove(path);
			sceAppMgrUmount(mountPoint);
		}
		ret = mlndl_84E05172(&licSize);
		if (ret == 0) {
			uint32_t storageInfo[8];
			sce_paf_memset(storageInfo, 0, sizeof(storageInfo));
			ret = CheckoutBgdlGetSpaceInfo(licSize, storageInfo);
			if (param->outStorageInfo != NULL) {
				param->outStorageInfo[0] = storageInfo[0];
				param->outStorageInfo[1] = storageInfo[1];
			}
			if (ret == 0) {
				ret = mlndl_05D8AAAD(param->contentId, param->licenseParam, &licSize, &licBuf,
					param->callback, param->callbackArg);
				if (ret != 0) {
					if (ret == (int)0x8010382Fu)
						ret = 0;
				} else {
					ret = SaveLicenseData("ur0:", licBuf, licSize);
				}
				mlndl_8F409146(licBuf);
			}
		}
		return ret;
	}
	case 3: {
		char mountPoint[16];
		char path[256];
		if (sceAppMgrWorkDirMount(204, mountPoint) == 0) {
			sce_paf_snprintf(path, sizeof(path), "%s%s", mountPoint, "temp.dat");
			sceIoRemove(path);
			sceAppMgrUmount(mountPoint);
		}
		void *licBuf = sce_paf_malloc(0x400u);
		if (licBuf == NULL)
			return (int)0x80102281u;

		int retryCount = 0;
		for (;;) {
			CheckoutDrmTicketWait wait;
			wait.ticketBuf = NULL;
			wait.ticketSize = 0;
			wait.result = 0;
			wait.mutex = new paf::thread::Mutex("SceVshStoreCheckoutWaitTicket", 0);
			wait.cond = new paf::thread::Cond(*wait.mutex, "SceVshStoreCheckoutWaitTicket", 0);

			wait.mutex->Lock();
			CheckoutNpAuthTicketParam authParam;
			sce_paf_memset(&authParam, 0, sizeof(authParam));
			authParam.size = sizeof(authParam);
			authParam.majorVersion = 3;
			authParam.minorVersion = 0;
			authParam.serviceId = param->serviceId;
			authParam.callback = CheckoutDrmTicketCallback;
			authParam.callbackArg = &wait;

			int reqId = sceNpAuthCreateStartRequest(&authParam);
			if (reqId < 0) {
				ret = reqId;
				wait.mutex->Unlock();
			} else {
				wait.cond->Wait(0);
				ret = sceNpAuthDestroyRequest(reqId);
				if (ret >= 0)
					ret = wait.result;
				wait.mutex->Unlock();
			}

			if (ret < 0) {
				delete[] wait.ticketBuf;
				delete wait.mutex;
				delete wait.cond;
				break;
			}

			ret = SceDrmPsmKdc_D342757C(wait.ticketBuf, wait.ticketSize,
				param->contentId, licBuf, 0x400u);
			if (ret == 0) {
				delete[] wait.ticketBuf;
				delete wait.mutex;
				delete wait.cond;
				ret = SaveLicenseData("ur0:", licBuf, 0x400u);
				break;
			}

			if ((ret == (int)0x808F0106u || ret == (int)0x808F048Eu) && retryCount == 0) {
				uint32_t total = 0;
				uint32_t remain = 0;
				ret = SceDrmPsmKdc_BEDD3A8B(m_ticketBuf, m_ticketSize, &total, &remain);
				*param->outPsmTotal = total;
				*param->outPsmUsed = total - remain;
				if (ret == 0) {
					retryCount++;
					delete[] wait.ticketBuf;
					delete wait.mutex;
					delete wait.cond;
					continue;
				}
				if (ret == (int)0x80010013u && !paf::LocalFile::Exists("ux0:/"))
					ret = (int)0x801022AAu;
			}

			delete[] wait.ticketBuf;
			delete wait.mutex;
			delete wait.cond;
			break;
		}
		sce_paf_free(licBuf);
		return ret;
	}
	default:
		return (int)0x80102282u;
	}
}

void CheckoutDrmCheckPsmActThread::EntryFunction()
{
	CheckoutDrmClient *owner = m_owner;
	CheckoutDrmPsmActParam *param = m_param;
	int ret;
	if (owner->m_mode == 3) {
		uint32_t total = 0;
		uint32_t remain = 0;
		uint64_t accountId;
		uint8_t actInfo[8];
		ret = SceNpManager_DDF30B0E(NULL, NULL, &accountId);
		if (ret == 0) {
			if (scePsmDrmIsActivated(accountId, actInfo) != 0) {
				ret = SceDrmPsmKdc_FB75B314(owner->m_ticketBuf, owner->m_ticketSize, &total, &remain);
				*param->outTotal = total;
				*param->outUsed = total - remain;
			} else {
				ret = 0;
			}
		}
	} else {
		ret = (int)0x80102282u;
	}
	m_result = ret;
}

void CheckoutDrmActivateThread::EntryFunction()
{
	m_result = m_owner->DoActivate(m_param, m_force);
}

void CheckoutDrmAcquireLicenseThread::EntryFunction()
{
	m_result = m_owner->DoAcquireLicense(m_param);
}
