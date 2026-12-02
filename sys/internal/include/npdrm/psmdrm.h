#pragma once

#include <stdint.h>
#include <npdrm/npdrm.h>

/* ScePsmDrm error codes (facility 0x08F). */
#define SCE_PSMDRM_ERROR_INVALID_ARGUMENT	-2138111743 /* 0x808F0101 */
#define SCE_PSMDRM_ERROR_INVALID_SIGNATURE	-2138111740 /* 0x808F0104 */
#define SCE_PSMDRM_ERROR_INVALID_FORMAT		-2138111739 /* 0x808F0105 */
#define SCE_PSMDRM_ERROR_NOT_ACTIVATED		-2138111738 /* 0x808F0106 */
#define SCE_PSMDRM_ERROR_ACCOUNT_MISMATCH	-2138111736 /* 0x808F0108 */
#define SCE_PSMDRM_ERROR_BINDING_MISMATCH	-2138111735 /* 0x808F0109 */

struct NpDrmCheckActDataArgs;

int scePsmDrmGetActInfo(int *actType, int *versionFlag, uint64_t *accountId, const struct NpDrmCheckActDataArgs *userArgs);
int scePsmDrmGetRifName(char *name, SceUInt64 accountId);
int scePsmDrmRemoveActData(uint64_t *accountId);

int scePsmDrmGetRifInfo(const ScePsmDrmLicense *license, char *contentId, uint64_t *accountId, const struct NpDrmCheckActDataArgs *userArgs);
int scePsmDrmGetRifKey(const ScePsmDrmLicense *license_buf, ScePsmDrmKeySet *keydata, int *flags, const ScePsmDrmExpireTime *exp_time);
int scePsmDrmGetRifNameForInstall(char *name, const ScePsmDrmLicense *license);

/* ScePsmDrmForDriver */
int ScePsmDrmForDriver_4CD5375C(SceUInt64 *accountId);	/* vitasdk: kscePsmDrmRemoveActData */
/* vitasdk: kscePsmDrmGetRifKey */
int ScePsmDrmForDriver_8C8CFD01(const ScePsmDrmLicense *license, ScePsmDrmKeySet *keydata,
				int *flags, SceRtcTick *startTime, SceRtcTick *expirationTime);
/* vitasdk: kscePsmDrmGetRifInfo */
int ScePsmDrmForDriver_984F9017(const ScePsmDrmLicense *license, char *contentId,
				SceUInt64 *accountId, SceUInt64 *startTime,
				SceUInt64 *expirationTime);
/* vitasdk: kscePsmDrmGetActInfo */
int ScePsmDrmForDriver_B09003A7(int *actType, int *versionFlag, SceUInt64 *accountId,
				SceUInt64 *startTime, SceUInt64 *expirationTime);
/* vitasdk: kscePsmDrmWriteActData */
int ScePsmDrmForDriver_CB73E9D3(void *activation, const char *aesKey);
