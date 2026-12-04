/* Package implementation; the original source filename is unavailable. */
#include "package_internal.h"
#include <string.h>
#include <sceerror.h>
#include <sysmem/utils.h>
#include <npdrm/npdrm.h>
#include <sysmem/sblaimgr.h>
#include <acmgr/acmgr.h>
#include <sysmem/sysmem.h>
#include <intrmgr/syscall.h>
#include <intrmgr/syscall_copy.h>
#include <npdrm/npdrmpackage.h>


#define NPDRM_ACT_INFO_BODY(_call) \
	struct NpDrmCheckActDataArgs args; \
	int *kernelActType = actType, *kernelVersionFlag = versionFlag; \
	uint64_t *kernelAccountId = accountId; \
	uint64_t *kernelStartTime, *kernelExpirationTime; \
	int ret, result; \
 \
	ARGS_IN(args, userArgs); \
	if (actType) { \
		kernelActType = __builtin_alloca(sizeof(*kernelActType)); \
		*kernelActType = 0; \
	} \
	if (versionFlag) { \
		kernelVersionFlag = __builtin_alloca(sizeof(*kernelVersionFlag)); \
		*kernelVersionFlag = 0; \
	} \
	if (accountId) { \
		kernelAccountId = __builtin_alloca(sizeof(*kernelAccountId)); \
		*kernelAccountId = 0; \
	} \
	kernelStartTime = args.startTime; \
	if (args.startTime) { \
		kernelStartTime = __builtin_alloca(sizeof(*kernelStartTime)); \
		*kernelStartTime = 0; \
	} \
	kernelExpirationTime = args.expirationTime; \
	if (args.expirationTime) { \
		kernelExpirationTime = __builtin_alloca(sizeof(*kernelExpirationTime)); \
		*kernelExpirationTime = 0; \
	} \
	result = _call(kernelActType, kernelVersionFlag, kernelAccountId, \
		kernelStartTime, kernelExpirationTime); \
	if (actType) { \
		ret = sceKernelCopyToUser(actType, kernelActType, sizeof(*actType)); \
		if (ret < 0) \
			return ret; \
	} \
	if (versionFlag) { \
		ret = sceKernelCopyToUser(versionFlag, kernelVersionFlag, sizeof(*versionFlag)); \
		if (ret < 0) \
			return ret; \
	} \
	if (accountId) { \
		ret = sceKernelCopyToUser(accountId, kernelAccountId, sizeof(*accountId)); \
		if (ret < 0) \
			return ret; \
	} \
	if (args.startTime) { \
		ret = sceKernelCopyToUser(args.startTime, kernelStartTime, \
			sizeof(*args.startTime)); \
		if (ret < 0) \
			return ret; \
	} \
	if (args.expirationTime) \
		return copyResult(result, sceKernelCopyToUser(args.expirationTime, \
			kernelExpirationTime, sizeof(*args.expirationTime))); \
	return result; \

int _sceNpDrmCheckActData(int *actType, int *versionFlag, uint64_t *accountId,
	const struct NpDrmCheckActDataArgs *userArgs)
{
	NPDRM_ACT_INFO_BODY(NpDrmCheckActData);
}

int _sceNpDrmRemoveActData(uint64_t *accountId)
{
	int ret;

	BLOCK_OUT(accountId, sizeof(*accountId), NpDrmRemoveActData(NULL),
		NpDrmRemoveActData((uint64_t *)k));
}

int _sceNpDrmGetRifInfo(const SceNpDrmLicense *license, unsigned int license_size,
	int check_sign, const struct NpDrmGetRifInfoArgs *userArgs)
{
	struct NpDrmGetRifInfoArgs args, kernel;
	SceNpDrmLicense *kernelLicense = NULL;
	int ret, result;

	ARGS_IN(args, userArgs);
	BLOCK_IN(kernelLicense, license, sizeof(*kernelLicense));
	kernel.content_id = args.content_id;
	if (args.content_id) {
		kernel.content_id = __builtin_alloca(48);
		__builtin_memset(kernel.content_id, 0, 48);
	}
	kernel.account_id = args.account_id;
	if (args.account_id) {
		kernel.account_id = __builtin_alloca(8);
		*kernel.account_id = 0;
	}
	kernel.license_version = args.license_version;
	if (args.license_version) {
		kernel.license_version = __builtin_alloca(4);
		*kernel.license_version = 0;
	}
	kernel.license_flags = args.license_flags;
	if (args.license_flags) {
		kernel.license_flags = __builtin_alloca(4);
		*kernel.license_flags = 0;
	}
	kernel.flags = args.flags;
	if (args.flags) {
		kernel.flags = __builtin_alloca(4);
		*kernel.flags = 0;
	}
	kernel.sku_flags = args.sku_flags;
	if (args.sku_flags) {
		kernel.sku_flags = __builtin_alloca(4);
		*kernel.sku_flags = 0;
	}
	kernel.lic_start_time = args.lic_start_time;
	if (args.lic_start_time) {
		kernel.lic_start_time = __builtin_alloca(8);
		*kernel.lic_start_time = 0;
	}
	kernel.lic_exp_time = args.lic_exp_time;
	if (args.lic_exp_time) {
		kernel.lic_exp_time = __builtin_alloca(8);
		*kernel.lic_exp_time = 0;
	}
	kernel.extendedFlags = args.extendedFlags;
	if (args.extendedFlags) {
		kernel.extendedFlags = __builtin_alloca(8);
		*kernel.extendedFlags = 0;
	}
	result = NpDrmGetRifInfo(kernelLicense, license_size, check_sign,
		kernel.content_id, kernel.account_id, kernel.license_version,
		kernel.license_flags, kernel.flags, kernel.sku_flags,
		kernel.lic_start_time, kernel.lic_exp_time, kernel.extendedFlags);
	if (args.content_id) {
		ret = sceKernelCopyToUser(args.content_id, kernel.content_id, 48);
		if (ret < 0)
			return ret;
	}
	if (args.account_id) {
		ret = sceKernelCopyToUser(args.account_id, kernel.account_id, 8);
		if (ret < 0)
			return ret;
	}
	if (args.license_version) {
		ret = sceKernelCopyToUser(args.license_version, kernel.license_version, 4);
		if (ret < 0)
			return ret;
	}
	if (args.license_flags) {
		ret = sceKernelCopyToUser(args.license_flags, kernel.license_flags, 4);
		if (ret < 0)
			return ret;
	}
	if (args.flags) {
		ret = sceKernelCopyToUser(args.flags, kernel.flags, 4);
		if (ret < 0)
			return ret;
	}
	if (args.sku_flags) {
		ret = sceKernelCopyToUser(args.sku_flags, kernel.sku_flags, 4);
		if (ret < 0)
			return ret;
	}
	if (args.lic_start_time) {
		ret = sceKernelCopyToUser(args.lic_start_time, kernel.lic_start_time, 8);
		if (ret < 0)
			return ret;
	}
	if (args.lic_exp_time) {
		ret = sceKernelCopyToUser(args.lic_exp_time, kernel.lic_exp_time, 8);
		if (ret < 0)
			return ret;
	}
	if (args.extendedFlags)
		return copyResult(result, sceKernelCopyToUser(args.extendedFlags,
			kernel.extendedFlags, 8));
	return result;
}

int _sceNpDrmGetRifName(char *rif_name, uint64_t aid)
{
	int ret;

	BLOCK_OUT(rif_name, 48, NpDrmGetRifName(NULL, aid),
		NpDrmGetRifName((char *)k, aid));
}

int _sceNpDrmGetFixedRifName(char *rif_name, uint64_t aid)
{
	int ret;

	BLOCK_OUT(rif_name, 48, NpDrmGetFixedRifName(NULL, aid),
		NpDrmGetFixedRifName((char *)k, aid));
}

int _sceNpDrmGetRifNameForInstall(char *rif_name,
	const SceNpDrmLicense *license, unsigned int is_fixed)
{
	char *kernelName = rif_name;
	SceNpDrmLicense *kernelLicense = NULL;
	int ret;

	if (rif_name) {
		kernelName = __builtin_alloca(48);
		__builtin_memset(kernelName, 0, 48);
	}
	BLOCK_IN(kernelLicense, license, sizeof(*kernelLicense));
	ret = NpDrmGetRifNameForInstall(kernelName, kernelLicense, is_fixed);
	if (rif_name)
		return copyResult(ret, sceKernelCopyToUser(rif_name, kernelName, 48));
	return ret;
}

unsigned int _sceNpDrmCheckDrmReset(const void *in_addr, unsigned int size,
	const SceNpDrmCheckDrmResetOpt *pOpt)
{
	SceNpDrmCheckDrmResetOpt args;
	void *kernelInput = (void *)in_addr;
	uint64_t account_id;
	int *pReset;
	int ret;

	ARGS_IN(args, pOpt);
	account_id = args.account_id;
	pReset = args.pReset;
	BLOCK_IN_SIZED(kernelInput, in_addr, args.in_size, 64);
	BLOCK_OUT(pReset, 4,
		NpDrmCheckDrmReset(kernelInput, size, account_id, NULL),
		NpDrmCheckDrmReset(kernelInput, size, account_id, (int *)k));
}

int _sceNpDrmPresetRifProvisionalFlag(SceNpDrmLicense *license)
{
	SceNpDrmLicense *kernelLicense;
	int ret;

	if (!license)
		return NpDrmPresetRifProvisionalFlag(NULL);
	kernelLicense = __builtin_alloca(sizeof(*kernelLicense));
	memset(kernelLicense, 0, sizeof(*kernelLicense));
	ret = sceKernelCopyFromUser(kernelLicense, license, sizeof(*kernelLicense));
	if (ret < 0)
		return ret;
	ret = NpDrmPresetRifProvisionalFlag(kernelLicense);
	return copyResult(ret, sceKernelCopyToUser(license, kernelLicense,
		sizeof(*kernelLicense)));
}

__attribute__((noinline)) int NpDrmRemoveActData(uint64_t *accountId)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = SceNpDrmForDriver_8B85A509(accountId);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmCheckActData(int *actType, int *versionFlag,
	uint64_t *accountId, uint64_t *startTime, uint64_t *expirationTime)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = SceNpDrmForDriver_9265B350(actType, versionFlag, accountId,
		startTime, expirationTime);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmGetRifName(char *name, uint64_t aid)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = sceNpDrmGetRifName(name, aid);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmGetFixedRifName(char *name, uint64_t aid)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = sceNpDrmGetFixedRifName(name, aid);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmGetRifNameForInstall(char *rif_name,
	const SceNpDrmLicense *license, unsigned int is_fixed)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = SceNpDrmForDriver_17573133(rif_name, license, is_fixed);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmGetRifInfo(const SceNpDrmLicense *license,
	unsigned int license_size, int check_sign, char *content_id,
	uint64_t *account_id, int *license_version, int *license_flags, int *flags,
	unsigned int *sku_flags, uint64_t *lic_start_time, uint64_t *lic_exp_time,
	uint64_t *extendedFlags)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = sceNpDrmGetRifInfo(license, license_size, check_sign, content_id,
		account_id, license_version, license_flags, flags, sku_flags,
		lic_start_time, lic_exp_time, extendedFlags);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmCheckDrmReset(const void *in_addr,
	unsigned int size, uint64_t account_id, int *pReset)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = NpDrmCheckDrmResetForDriver(in_addr, size, account_id, pReset);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmPresetRifProvisionalFlag(SceNpDrmLicense *license)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = SceNpDrmForDriver_C070FE89(license, 1);

	sceSyscallLeave(syscall);
	return ret;
}

int scePsmDrmRemoveActData(uint64_t *accountId)
{
	int ret;

	BLOCK_OUT(accountId, 8, PsmDrmRemoveActData(NULL),
		PsmDrmRemoveActData((uint64_t *)k));
}

int scePsmDrmGetActInfo(int *actType, int *versionFlag, uint64_t *accountId,
	const struct NpDrmCheckActDataArgs *userArgs)
{
	NPDRM_ACT_INFO_BODY(PsmDrmGetActInfo);
}

int scePsmDrmGetRifInfo(const ScePsmDrmLicense *license, char *contentId,
	uint64_t *accountId, const struct NpDrmCheckActDataArgs *userArgs)
{
	struct NpDrmCheckActDataArgs args;
	ScePsmDrmLicense *kernelLicense = NULL;
	char *kernelContentId = contentId;
	uint64_t *kernelAccountId = accountId;
	uint64_t *kernelStartTime, *kernelExpirationTime;
	int ret, result;

	ARGS_IN(args, userArgs);
	kernelExpirationTime = args.expirationTime;
	kernelStartTime = args.startTime;
	BLOCK_IN(kernelLicense, license, sizeof(*kernelLicense));
	if (contentId) {
		kernelContentId = __builtin_alloca(48);
		__builtin_memset(kernelContentId, 0, 48);
	}
	if (accountId) {
		kernelAccountId = __builtin_alloca(sizeof(*kernelAccountId));
		*kernelAccountId = 0;
	}
	if (kernelStartTime) {
		kernelStartTime = __builtin_alloca(sizeof(*kernelStartTime));
		*kernelStartTime = 0;
	}
	if (kernelExpirationTime) {
		kernelExpirationTime = __builtin_alloca(sizeof(*kernelExpirationTime));
		*kernelExpirationTime = 0;
	}
	result = PsmDrmGetRifInfo(kernelLicense, kernelContentId, kernelAccountId,
		kernelStartTime, kernelExpirationTime);
	if (contentId) {
		ret = sceKernelCopyToUser(contentId, kernelContentId, 48);
		if (ret < 0)
			return ret;
	}
	if (accountId) {
		ret = sceKernelCopyToUser(accountId, kernelAccountId, sizeof(*accountId));
		if (ret < 0)
			return ret;
	}
	if (args.startTime) {
		ret = sceKernelCopyToUser(args.startTime, kernelStartTime,
			sizeof(*args.startTime));
		if (ret < 0)
			return ret;
	}
	if (args.expirationTime)
		return copyResult(result, sceKernelCopyToUser(args.expirationTime,
			kernelExpirationTime, sizeof(*args.expirationTime)));
	return result;
}

int scePsmDrmGetRifName(char *name, SceUInt64 accountId)
{
	int ret;

	BLOCK_OUT(name, 48, PsmDrmGetRifName(NULL, 0, accountId),
		PsmDrmGetRifName((char *)k, 0, accountId));
}

int scePsmDrmGetRifNameForInstall(char *name, const ScePsmDrmLicense *license)
{
	char *kernelName = name;
	ScePsmDrmLicense *kernelLicense = NULL;
	int ret;

	if (name) {
		kernelName = __builtin_alloca(48);
		__builtin_memset(kernelName, 0, 48);
	}
	BLOCK_IN(kernelLicense, license, sizeof(*kernelLicense));
	ret = PsmDrmGetRifNameForInstall(kernelName, kernelLicense);
	if (name)
		return copyResult(ret, sceKernelCopyToUser(name, kernelName, 48));
	return ret;
}

int scePsmDrmGetRifKey(const ScePsmDrmLicense *license_buf,
	ScePsmDrmKeySet *keydata, int *flags, const ScePsmDrmExpireTime *exp_time)
{
	ScePsmDrmExpireTime args;
	ScePsmDrmLicense *kernelLicense = NULL;
	ScePsmDrmKeySet *kernelKeydata = keydata;
	int *kernelFlags = flags;
	SceRtcTick *kernelStartTime, *kernelExpirationTime;
	int ret, result;

	ARGS_IN(args, exp_time);
	kernelStartTime = args.start_date;
	kernelExpirationTime = args.end_date;
	BLOCK_IN(kernelLicense, license_buf, sizeof(*kernelLicense));
	if (keydata) {
		kernelKeydata = __builtin_alloca(sizeof(*kernelKeydata));
		memset(kernelKeydata, 0, sizeof(*kernelKeydata));
	}
	if (flags) {
		kernelFlags = __builtin_alloca(sizeof(*kernelFlags));
		*kernelFlags = 0;
	}
	if (kernelStartTime) {
		kernelStartTime = __builtin_alloca(sizeof(*kernelStartTime));
		kernelStartTime->tick = 0;
	}
	if (kernelExpirationTime) {
		kernelExpirationTime = __builtin_alloca(sizeof(*kernelExpirationTime));
		kernelExpirationTime->tick = 0;
	}
	result = PsmDrmGetRifKey(kernelLicense, kernelKeydata, kernelFlags,
		kernelStartTime, kernelExpirationTime);
	if (keydata) {
		ret = sceKernelCopyToUser(keydata, kernelKeydata, sizeof(*keydata));
		if (ret < 0)
			return ret;
	}
	if (flags) {
		ret = sceKernelCopyToUser(flags, kernelFlags, sizeof(*flags));
		if (ret < 0)
			return ret;
	}
	if (args.start_date) {
		ret = sceKernelCopyToUser(args.start_date, kernelStartTime,
			sizeof(*args.start_date));
		if (ret < 0)
			return ret;
	}
	if (args.end_date)
		return copyResult(result, sceKernelCopyToUser(args.end_date,
			kernelExpirationTime, sizeof(*args.end_date)));
	return result;
}

__attribute__((noinline)) int PsmDrmRemoveActData(uint64_t *accountId)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = ScePsmDrmForDriver_4CD5375C(accountId);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int PsmDrmGetActInfo(int *actType, int *versionFlag,
	uint64_t *accountId, uint64_t *startTime, uint64_t *expirationTime)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = ScePsmDrmForDriver_B09003A7(actType, versionFlag, accountId,
		startTime, expirationTime);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int PsmDrmGetRifInfo(const ScePsmDrmLicense *license,
	char *contentId, uint64_t *accountId, uint64_t *startTime,
	uint64_t *expirationTime)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = ScePsmDrmForDriver_984F9017(license, contentId, accountId,
		startTime, expirationTime);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int PsmDrmGetRifName(char *name, int size,
	SceUInt64 accountId)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = PsmDrmGetRifNameForDriver(name, syscall << 16, accountId);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int PsmDrmGetRifNameForInstall(char *name,
	const ScePsmDrmLicense *license)
{
	unsigned int syscall = sceSyscallEnter();
	int ret = PsmDrmGetRifNameForInstallForDriver(name, license);

	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int PsmDrmGetRifKey(const ScePsmDrmLicense *license,
	ScePsmDrmKeySet *keydata, int *flags, SceRtcTick *startTime,
	SceRtcTick *expirationTime)
{
	unsigned int syscall = sceSyscallEnter();
	int ret;

	if (!SceSblACMgrForDriver_091F7247(0)) {
		sceSyscallLeave(syscall);
		return SCE_ERROR_ERRNO_ENOSYS;
	}
	ret = ScePsmDrmForDriver_8C8CFD01(license, keydata, flags, startTime,
		expirationTime);
	sceSyscallLeave(syscall);
	return ret;
}

int _sceNpDrmPackageCheck(const void *buffer, unsigned int size,
	const unsigned char *digest, unsigned int identifier)
{
	unsigned char *kernelDigest = NULL;
	int ret;

	BLOCK_IN(kernelDigest, digest, 32);
	return NpDrmPackageCheckForUser(buffer, size, kernelDigest, identifier);
}

int _sceNpDrmPackageDecrypt(void *buffer, unsigned int size,
	const _sceNpDrmPackageDecrypt_opt *opt)
{
	_sceNpDrmPackageDecrypt_opt args;
	int ret;

	ARGS_IN(args, opt);
	return NpDrmPackageDecryptForUser(buffer, size, args.offset, args.identifier);
}

int _sceNpDrmPackageTransform(void *buffer, unsigned int size,
	SceSblDmac5HashTransformContext *context, unsigned int flags)
{
	SceSblDmac5HashTransformContext *kernelContext;
	int ret, result;

	if (context) {
		kernelContext = __builtin_alloca(sizeof(*kernelContext));
		*kernelContext = (SceSblDmac5HashTransformContext){ 0 };
		ret = sceKernelCopyFromUser(kernelContext, context,
			sizeof(*kernelContext));
		if (ret < 0)
			return ret;
		result = NpDrmPackageTransformForUser(buffer, size, kernelContext,
			flags);
		return copyResult(result, sceKernelCopyToUser(context,
			kernelContext, sizeof(*kernelContext)));
	}
	return NpDrmPackageTransformForUser(buffer, size, NULL, flags);
}

#define NPDRM_PACKAGE_STARTED_BODY(_call) \
	struct NpDrmPackageInstallStartedArgs args; \
	char *kernelMsg = NULL; \
	int ret, len; \
	ARGS_IN(args, opt); \
	len = args.len; \
	BLOCK_IN_SIZED(kernelMsg, msg, args.size, 64); \
	return _call(kind, total, kernelMsg, len)

int _sceNpDrmPackageInstallStarted(int kind, unsigned int total,
	const char *msg, const struct NpDrmPackageInstallStartedArgs *opt)
{
	NPDRM_PACKAGE_STARTED_BODY(NpDrmPackageInstallStarted);
}

#define NPDRM_PACKAGE_FINISHED_BODY(_call) \
	SyscallSizeArgs args; \
	char *kernelMsg = NULL; \
	int ret; \
	ARGS_IN(args, opt); \
	BLOCK_IN_SIZED(kernelMsg, msg, args.size, 64); \
	return _call(result, kernelMsg, len)

int _sceNpDrmPackageInstallFinished(unsigned int result, const char *msg,
	int len, const SyscallSizeArgs *opt)
{
	NPDRM_PACKAGE_FINISHED_BODY(NpDrmPackageInstallFinished);
}

int _sceNpDrmPackageUninstallStarted(int kind, unsigned int total,
	const char *msg, const struct NpDrmPackageInstallStartedArgs *opt)
{
	NPDRM_PACKAGE_STARTED_BODY(NpDrmPackageUninstallStarted);
}

int _sceNpDrmPackageUninstallFinished(unsigned int result, const char *msg,
	int len, const SyscallSizeArgs *opt)
{
	NPDRM_PACKAGE_FINISHED_BODY(NpDrmPackageUninstallFinished);
}

int _sceNpDrmSaveDataInstallStarted(int kind, unsigned int total,
	const char *msg, const struct NpDrmPackageInstallStartedArgs *opt)
{
	NPDRM_PACKAGE_STARTED_BODY(NpDrmSaveDataInstallStarted);
}

int _sceNpDrmSaveDataInstallFinished(unsigned int result, const char *msg,
	int len, const SyscallSizeArgs *opt)
{
	NPDRM_PACKAGE_FINISHED_BODY(NpDrmSaveDataInstallFinished);
}

int _sceNpDrmSaveDataFormatStarted(int kind, unsigned int total,
	const char *msg, const struct NpDrmPackageInstallStartedArgs *opt)
{
	NPDRM_PACKAGE_STARTED_BODY(NpDrmSaveDataFormatStarted);
}

int _sceNpDrmSaveDataFormatFinished(unsigned int result, const char *msg,
	int len, const SyscallSizeArgs *opt)
{
	NPDRM_PACKAGE_FINISHED_BODY(NpDrmSaveDataFormatFinished);
}

int NpDrmPackageCheckOnStack(void *argp)
{
	const struct NpDrmPackageCheckArgs *args = argp;

	return NpDrmPackageProcessHeader(args->data, args->size, args->digest,
		args->flags);
}

int NpDrmPackageDecryptOnStack(void *argp)
{
	const struct NpDrmPackageDecryptArgs *args = argp;

	return NpDrmPackageTransformData(args->data, args->size, args->offset,
		args->flags);
}

__attribute__((noinline)) int NpDrmPackageAesInitialize(
	SceAesCompactContext *context, const void *key, unsigned int keySize)
{
	return SceKernelUtilsForDriver_EDA97D6D(context, 128, keySize * 8, key);
}

__attribute__((noinline)) int NpDrmPackageAesEncrypt(
	SceAesCompactContext *context, void *output, const void *input)
{
	return SceKernelUtilsForDriver_302947B6(context, input, output);
}

__attribute__((noinline)) int NpDrmPackageAesCtr(const void *input,
	void *output, unsigned int size, const void *key, unsigned int keyBits,
	void *counter)
{
	return SceSblSsMgrForDriver_82B5DCEF(input, output, size, key, keyBits, counter, 1);
}

int NpDrmPackageHashTransform(const void *input,
	void *digest, unsigned int size, SceSblDmac5HashTransformContext *context,
	unsigned int flags)
{
	unsigned int command = (int)(flags << 1) < 0 ? 3 : 0x13;
	unsigned int mode;

	if (context->length == 0)
		mode = digest ? 0 : 0x400;
	else
		mode = digest ? 0x800 : 0xc00;
	return sceSblDmac5HashTransform(input, digest, size, context,
		1, command, mode);
}

__attribute__((noinline)) int NpDrmPackageIsHardwareAllowed(unsigned int retail)
{
	if (retail) {
		if (SceSblAIMgrForDriver_D78B04A2())
			return 1;
		if (SceSblPostSsMgrForDriver_9D2E2D39())
			return 1;
		return SceQafMgrForDriver_AE033133() != 0;
	}
	if (SceSblAIMgrForDriver_F4B98F66())
		return 1;
	return SceSblAIMgrForDriver_274663A0() != 0;
}

__attribute__((noinline)) int NpDrmPackageCheckForUser(const void *buffer,
	unsigned int size, const unsigned char *digest, unsigned int identifier)
{
	unsigned int syscall = sceSyscallEnter();
	uint64_t authId = 0;
	struct NpDrmPackageCheckArgs args;
	void *kernelPage;
	SceSize kernelSize;
	unsigned int kernelOffset;
	SceUID mapId;
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		ret = SCE_ERROR_ERRNO_ENOSYS;
		goto out;
	}
	ret = sceSblACMgrGetPaid(0, &authId);
	if (ret < 0)
		goto out;
	if (authId != UINT64_C(0x2800000000000001) &&
		authId - UINT64_C(0x280000000000002d) >= 2 &&
		authId != UINT64_C(0x2800000000000039)) {
		ret = SCE_ERROR_ERRNO_EACCES;
		goto out;
	}
	if (!size) {
		ret = SCE_ERROR_ERRNO_EINVAL;
		goto out;
	}
	ret = sceKernelIsAccessibleRangeProc(0, 0x10, buffer, size);
	if (ret < 0)
		goto out;
	mapId = sceKernelUserMap("SceNpDrmPackageChk", 1, buffer, size,
		&kernelPage, &kernelSize, &kernelOffset);
	if (mapId < 0) {
		ret = mapId;
		goto out;
	}
	args.data = (unsigned char *)kernelPage + kernelOffset;
	ret = NpDrmPackageSetAesWorkspace(gNpDrmPackageAesWorkspaces,
		sizeof(gNpDrmPackageAesWorkspaces[0]), 6, identifier);
	if (!ret) {
		args.size = size;
		args.digest = digest;
		args.flags = identifier;
		ret = SceThreadmgrForDriver_E54FD746(0x2000, NpDrmPackageCheckOnStack, &args);
	}
	sceKernelUserUnmap(mapId, buffer, size);
out:
	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmPackageDecryptForUser(void *buffer,
	unsigned int size, int64_t offset, unsigned int identifier)
{
	unsigned int syscall = sceSyscallEnter();
	uint64_t authId = 0;
	struct NpDrmPackageDecryptArgs args;
	void *kernelPage;
	SceSize kernelSize;
	unsigned int kernelOffset;
	SceUID mapId;
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		ret = SCE_ERROR_ERRNO_ENOSYS;
		goto out;
	}
	ret = sceSblACMgrGetPaid(0, &authId);
	if (ret < 0)
		goto out;
	if (authId != UINT64_C(0x2800000000000001) &&
		authId - UINT64_C(0x280000000000002d) >= 2 &&
		authId != UINT64_C(0x2800000000000039)) {
		ret = SCE_ERROR_ERRNO_EACCES;
		goto out;
	}
	if (!size) {
		ret = SCE_ERROR_ERRNO_EINVAL;
		goto out;
	}
	ret = sceKernelIsAccessibleRangeProc(0, 0x30, buffer, size);
	if (ret < 0)
		goto out;
	mapId = sceKernelUserMap("SceNpDrmPackageDec", 3, buffer, size,
		&kernelPage, &kernelSize, &kernelOffset);
	if (mapId < 0) {
		ret = mapId;
		goto out;
	}
	args.data = (unsigned char *)kernelPage + kernelOffset;
	args.size = size;
	args.offset = offset;
	args.flags = identifier;
	args.reserved = 0;
	ret = SceThreadmgrForDriver_E54FD746(0x2000, NpDrmPackageDecryptOnStack, &args);
	sceKernelUserUnmap(mapId, buffer, size);
out:
	sceSyscallLeave(syscall);
	return ret;
}

__attribute__((noinline)) int NpDrmPackageTransformForUser(void *buffer,
	unsigned int size, SceSblDmac5HashTransformContext *context,
	unsigned int flags)
{
	unsigned int syscall = sceSyscallEnter();
	uint64_t authId = 0;
	void *kernelPage;
	SceSize kernelSize;
	unsigned int kernelOffset;
	SceUID mapId;
	int ret;

	if (!sceSblACMgrIsSystemProgram(0)) {
		ret = SCE_ERROR_ERRNO_ENOSYS;
		goto out;
	}
	ret = sceSblACMgrGetPaid(0, &authId);
	if (ret < 0)
		goto out;
	if (authId != UINT64_C(0x2800000000000001) &&
		authId - UINT64_C(0x280000000000002d) >= 2 &&
		authId != UINT64_C(0x2800000000000039)) {
		ret = SCE_ERROR_ERRNO_EACCES;
		goto out;
	}
	if (!size) {
		ret = SCE_ERROR_ERRNO_EINVAL;
		goto out;
	}
	ret = sceKernelIsAccessibleRangeProc(0, 0x10, buffer, size);
	if (ret < 0)
		goto out;
	mapId = sceKernelUserMap("SceNpDrmPackageTrans", 1, buffer, size,
		&kernelPage, &kernelSize, &kernelOffset);
	if (mapId < 0) {
		ret = mapId;
		goto out;
	}
	ret = NpDrmPackageHashData((unsigned char *)kernelPage + kernelOffset,
		size, context, flags);
	sceKernelUserUnmap(mapId, buffer, size);
out:
	sceSyscallLeave(syscall);
	return ret;
}

int SceNpDrmForDriver_3BFD2850(int value)
{
	gNpDrmPackageGameExist = value;
	return 0;
}

int sceNpDrmPackageIsGameExist(void)
{
	return gNpDrmPackageGameExist;
}

#define NPDRM_PACKAGE_PROGRESS_BODY(_call) \
	unsigned int syscall = sceSyscallEnter(); \
	uint64_t authId = 0; \
	int ret; \
	if (!sceSblACMgrIsSystemProgram(0)) { \
		ret = SCE_ERROR_ERRNO_ENOSYS; \
		goto out; \
	} \
	ret = sceSblACMgrGetPaid(0, &authId); \
	if (ret < 0) \
		goto out; \
	if (authId == UINT64_C(0x2800000000000001)) \
		goto notify; \
	if (authId - UINT64_C(0x280000000000002d) < 2) \
		goto notify; \
	if (authId != UINT64_C(0x2800000000000039)) { \
		ret = SCE_ERROR_ERRNO_EACCES; \
		goto out; \
	} \
notify: \
	ret = (_call); \
out: \
	sceSyscallLeave(syscall); \
	return ret

__attribute__((noinline)) int NpDrmPackageInstallStarted(int kind,
	unsigned int total, const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(
		SceSysrootForDriver_70A60BBA(kind, total, msg, len));
}

int sceNpDrmPackageInstallOngoing(int kind, unsigned int percent)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_79458ACB(kind, percent));
}

__attribute__((noinline)) int NpDrmPackageInstallFinished(unsigned int result,
	const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_D03741B8(result, msg, len));
}

__attribute__((noinline)) int NpDrmPackageUninstallStarted(int kind,
	unsigned int total, const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(
		SceSysrootForDriver_56C4C949(kind, total, msg, len));
}

int sceNpDrmPackageUninstallOngoing(int kind, unsigned int percent)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_7998F5B5(kind, percent));
}

__attribute__((noinline)) int NpDrmPackageUninstallFinished(unsigned int result,
	const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_0F59B369(result, msg, len));
}

__attribute__((noinline)) int NpDrmSaveDataInstallStarted(int kind,
	unsigned int total, const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_97E2FB77(kind, total, msg, len));
}

int sceNpDrmSaveDataInstallOngoing(int kind, unsigned int percent)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_F0C91CD3(kind, percent));
}

__attribute__((noinline)) int NpDrmSaveDataInstallFinished(unsigned int result,
	const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_E384DD93(result, msg, len));
}

__attribute__((noinline)) int NpDrmSaveDataFormatStarted(int kind,
	unsigned int total, const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_E8EBF179(kind, total, msg, len));
}

int sceNpDrmSaveDataFormatOngoing(int kind, unsigned int percent)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_1BA0C6C1(kind, percent));
}

__attribute__((noinline)) int NpDrmSaveDataFormatFinished(unsigned int result,
	const char *msg, int len)
{
	NPDRM_PACKAGE_PROGRESS_BODY(SceSysrootForDriver_D04C7723(result, msg, len));
}
