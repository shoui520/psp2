/*
 * SceNpDrm activation and RIF user-side syscall wrappers (libSceNpDrm_stub).
 */
#include <scetypes.h>

typedef struct SceNpDrmCheckActDataOpt {
	SceUInt64 *startTime;
	SceUInt64 *expirationTime;
	SceUInt64 padding;
} SceNpDrmCheckActDataOpt;

typedef struct SceNpDrmGetRifInfoOpt {
	char *contentId;
	SceUInt64 *accountId;
	int *licenseVersion;
	int *drmType;
	int *flags;
	SceUInt32 *skuFlags;
	SceUInt64 *startTime;
	SceUInt64 *expirationTime;
	SceUInt64 *licenseExtFlags;
} SceNpDrmGetRifInfoOpt;

typedef struct SceNpDrmCheckDrmResetOpt {
	SceUInt64 accountId;
	int *isReset;
	SceSize inSize;
} SceNpDrmCheckDrmResetOpt;

extern int _sceNpDrmCheckActData(int *actType, int *versionFlag, SceUInt64 *accountId,
				 const SceNpDrmCheckActDataOpt *opt);
extern int _sceNpDrmRemoveActData(SceUInt64 *accountId);
extern int _sceNpDrmGetRifInfo(const void *license, SceSize licenseSize, int checkSign,
			       const SceNpDrmGetRifInfoOpt *opt);
extern int _sceNpDrmGetRifName(char *rifName, SceUInt64 accountId);
extern int _sceNpDrmGetFixedRifName(char *rifName, SceUInt64 accountId);
extern int _sceNpDrmGetRifNameForInstall(char *rifName, const void *license, SceUInt32 isFixed);
extern int _sceNpDrmCheckDrmReset(const void *inAddr, SceSize size,
				  const SceNpDrmCheckDrmResetOpt *opt);
extern int _sceNpDrmPresetRifProvisionalFlag(void *license);

int sceNpDrmCheckActData(int *actType, int *versionFlag, SceUInt64 *accountId,
			 SceUInt64 *startTime, SceUInt64 *expirationTime)
{
	SceNpDrmCheckActDataOpt opt;

	opt.startTime = startTime;
	opt.expirationTime = expirationTime;
	return _sceNpDrmCheckActData(actType, versionFlag, accountId, &opt);
}

int sceNpDrmRemoveActData(SceUInt64 *accountId)
{
	return _sceNpDrmRemoveActData(accountId);
}

int sceNpDrmGetRifInfo(const void *license, SceSize licenseSize, int checkSign,
		       char *contentId, SceUInt64 *accountId, int *licenseVersion, int *drmType,
		       int *flags, SceUInt32 *skuFlags, SceUInt64 *startTime,
		       SceUInt64 *expirationTime, SceUInt64 *licenseExtFlags)
{
	SceNpDrmGetRifInfoOpt opt;

	opt.contentId = contentId;
	opt.accountId = accountId;
	opt.licenseVersion = licenseVersion;
	opt.drmType = drmType;
	opt.flags = flags;
	opt.skuFlags = skuFlags;
	opt.startTime = startTime;
	opt.expirationTime = expirationTime;
	opt.licenseExtFlags = licenseExtFlags;
	return _sceNpDrmGetRifInfo(license, licenseSize, checkSign, &opt);
}

int sceNpDrmGetRifName(char *rifName, SceUInt64 accountId)
{
	return _sceNpDrmGetRifName(rifName, accountId);
}

int sceNpDrmGetFixedRifName(char *rifName, SceUInt64 accountId)
{
	return _sceNpDrmGetFixedRifName(rifName, accountId);
}

int sceNpDrmGetRifNameForInstall(char *rifName, const void *license, SceUInt32 isFixed)
{
	return _sceNpDrmGetRifNameForInstall(rifName, license, isFixed);
}

int sceNpDrmCheckDrmReset(const void *inAddr, SceSize size, SceUInt64 accountId, int *isReset)
{
	SceNpDrmCheckDrmResetOpt opt;

	opt.accountId = accountId;
	opt.isReset = isReset;
	opt.inSize = size;
	return _sceNpDrmCheckDrmReset(inAddr, size, &opt);
}

int sceNpDrmPresetRifProvisionalFlag(void *license)
{
	return _sceNpDrmPresetRifProvisionalFlag(license);
}
