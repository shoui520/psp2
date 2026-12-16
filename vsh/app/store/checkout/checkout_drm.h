/*
 * SceStoreCheckoutPlugin: DRM activation and license acquisition client
 * (0x8100E62C..0x8100FA20, vtable 0x810A7C34).
 */
#ifndef STORE_CHECKOUT_DRM_H
#define STORE_CHECKOUT_DRM_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmodule.h>
#include <std/string>
#include <common/shared_ptr.h>

namespace paf {
class Module;
class File;
}

struct CheckoutDrmModuleHandle {
	paf::Module *module;
	SceSysmoduleInternalModuleId sysmodId;

	explicit CheckoutDrmModuleHandle(const char *path);
	explicit CheckoutDrmModuleHandle(SceSysmoduleInternalModuleId id);
	~CheckoutDrmModuleHandle();
};

struct CheckoutDrmPsmActParam {
	uint32_t *outTotal;
	uint32_t *outUsed;
};

struct CheckoutDrmActivateParam {
	union {
		const void *serviceParam;
		uint32_t *outTotal;
	};
	union {
		const void *callback;
		uint32_t *outUsed;
	};
	const void *callbackArg;
};

struct CheckoutDrmLicenseParam {
	const char *contentId;		/* +0x00 */
	const void *licenseParam;	/* +0x04 */
	union {
		const void *callback;
		uint32_t *outPsmTotal;
	};				/* +0x08 */
	union {
		const void *callbackArg;
		uint32_t *outPsmUsed;
	};				/* +0x0C */
	uint32_t *outStorageInfo;	/* +0x10 */
	const char *serviceId;		/* +0x14 */
	bool hasDirectUrl;		/* +0x18 */
	const char *directUrl;		/* +0x1C */
	bool isRftt;			/* +0x20 */
	uint64_t startTime;		/* +0x28 */
	uint64_t endTime;		/* +0x30 */
	uint32_t rfttFlags;		/* +0x38 */
	const char *rfttSrcFile;	/* +0x3C */
};

struct CheckoutRfttInfo {
	uint64_t accountId;		/* +0x00 */
	char contentId[48];		/* +0x08 */
	uint64_t startTime;		/* +0x38 */
	uint64_t endTime;		/* +0x40 */
	uint32_t flags;			/* +0x48 */
	uint32_t reserved;		/* +0x4C */
};

typedef char CheckoutRfttInfoSizeCheck[sizeof(CheckoutRfttInfo) == 0x50 ? 1 : -1];

int CheckoutRfttWriteFile(const paf::string &outPath, const void *info,
	paf::common::SharedPtr<paf::File> srcFile);

class CheckoutDrmClient {
public:
	CheckoutDrmClient();
	virtual ~CheckoutDrmClient();

	int Init(int32_t mode);
	int Term();
	int CheckPsmActivation(CheckoutDrmPsmActParam *param);
	void Abort();
	int Activate(CheckoutDrmActivateParam *param, bool force);
	int AcquireLicense(CheckoutDrmLicenseParam *param);

	int DoActivate(CheckoutDrmActivateParam *param, bool force);
	int SaveLicenseData(const char *rootDir, const void *data, uint32_t size);
	int DownloadLicenseFile(const char *rootDir, const char *url);
	int CreateRfttLicense(const CheckoutDrmLicenseParam *param);
	int DoAcquireLicense(const CheckoutDrmLicenseParam *param);

	CheckoutDrmModuleHandle *m_mod1;	/* +0x04 */
	CheckoutDrmModuleHandle *m_mod2;	/* +0x08 */
	void *m_kdcBuf;				/* +0x0C */
	uint8_t *m_ticketBuf;			/* +0x10 */
	uint32_t m_ticketSize;			/* +0x14 */
	int32_t m_mode;				/* +0x18 */
	paf::string m_licensePath;		/* +0x1C */
};

typedef char CheckoutDrmClientSizeCheck[sizeof(CheckoutDrmClient) == 0x28 ? 1 : -1];

#endif
