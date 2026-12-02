#ifndef MSIF_RMAUTH_H
#define MSIF_RMAUTH_H

#include <sm_comm/sm_comm.h>

#define SCE_SBL_RMAUTH_ERROR_SM_LOAD		-2146500586	/* 0x800f0016 */
#define SCE_SBL_RMAUTH_ERROR_INVALID_ARGUMENT	-2146494186	/* 0x800f1916 */
#define SCE_SBL_RMAUTH_ERROR_SM_CALL_FAILED	-2146494168	/* 0x800f1928 */

extern const SceSelfAuthInfo gMsifSmAuthInfo;
extern SceSblSmCommId gMsifSmId;

int invoke_rm_auth_secure_module(void);
int call_get_key_master_gen_no(uint32_t *generation);
int call_set_ind_key(const uint8_t *mediaId);

#endif
