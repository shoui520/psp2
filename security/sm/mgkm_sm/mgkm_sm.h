/*
 * mgkm_sm.h: Internal types and cross-unit declarations for PlayStation Vita
 * MagicGate key manager secure module (os0:sm/mgkm_sm.self).
 *
 * Internal function, structure, and constant names (except sm_main) are ours.
 */

#ifndef MGKM_SM_H
#define MGKM_SM_H

#include "sm_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SCE_SBL_ERROR_BAD_DIGEST		((int)0x800f0027u)
#define SCE_SBL_ERROR_MGKM_INVALID_ARG		((int)0x800f1616u)
#define SCE_SBL_ERROR_MGKM_INIT_FAILED		((int)0x800f1628u)

#define MGKM_CMD_SET_KEYRING_KEY		1u
#define MGKM_CMD_DERIVE_KEYRING_KEY		2u
#define MGKM_CMD_CLEAR_FIXED_KEY		3u
#define MGKM_CMD_CLEAR_DERIVED_KEY		4u

#define MGKM_DERIVED_KEYRING_SLOT		30u
#define MGKM_FIXED_KEYRING_SLOT			31u

/* Mailbox communication packet at 0x80c180 (size 0x40) */
typedef struct SceMgkmCommPacket {
	uint32_t size;				/* 0x00: 0x40 */
	uint32_t cmdId;				/* 0x04: 1..4 */
	int32_t result;				/* 0x08 */
	uint32_t packetPad[13];			/* 0x0c..0x3f */
} SceMgkmCommPacket;

_Static_assert(sizeof(SceMgkmCommPacket) == 0x40, "SceMgkmCommPacket size");

int mgkmAddHook(SmServiceContext *srvCtx, uint32_t cmdId, void *mgr,
		const SmMemberFnPtr *fnPtr, SmServiceHookNode **outNode);
int mgkmWriteKeyringSlot(void *mgr, uint32_t slot, const void *src,
		uint32_t size);
void mgkmCmdClearDerivedKey(void *mgr, void *packetBuf);
void mgkmCmdClearFixedKey(void *mgr, void *packetBuf);
void mgkmCmdSetFixedKey(void *mgr, void *packetBuf);
int mgkmDeriveConsoleSeedSha256(void *mgr, void *outDigest, uint32_t outSize);
void mgkmCmdDeriveAndSetKey(void *mgr, void *packetBuf);

int bigmacSha256(void *outDigest, const void *src, uint32_t size);
int bigmacStartHash(void *outDigest, const void *src, uint32_t size,
		uint32_t hashAlgo, const uint32_t *bmCtrl);

#ifdef __cplusplus
}
#endif

#endif /* MGKM_SM_H */
