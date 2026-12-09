/*
 * SceSblFirstImageWriter eMMC subsystem: EXT_CSD partitioning support/validation/
 * configuration, eMMC vendor/CID query, and Toshiba/Samsung NAND firmware updates.
 */

#include "fiw_private.h"

static int fiwSdifReadExtCsd(SceUInt8 extCsd[512])
{
	SceSdifCommand cmd;

	cmd.flags = 0x114u;
	cmd.opcode = 8;
	cmd.arg = 0;
	cmd.buffer = extCsd;
	cmd.blockSize = 512;
	cmd.blockCount = 0;
	return sceSdifSendCmd(0, &cmd);
}

static int fiwSdifSwitchExtCsdByte(SceUInt8 index, SceUInt8 value)
{
	SceSdifCommand cmd;

	cmd.flags = 0x2bu;
	cmd.opcode = 6;
	cmd.arg = 0x03000000u | ((SceUInt32)index << 16) | ((SceUInt32)value << 8);
	cmd.buffer = SCE_NULL;
	cmd.blockSize = 0;
	cmd.blockCount = 0;
	return sceSdifSendCmd(0, &cmd);
}

static int fiwSdifValidatePartitionCapableMmc(SceSdifCardContext **outCtx, SceUInt8 extCsd[512])
{
	SceSdifHostInfo hostInfo;
	SceSdifCardContext *ctx;

	ctx = sceSdifGetSdContextPartValidateMmc(0);
	if (ctx == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	if (sceSdifGetHostInfo(0, &hostInfo) < 0)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	if (hostInfo.cardType != 1u)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	if (fiwSdifReadExtCsd(extCsd) < 0)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	if ((extCsd[160] & 1u) == 0 || (extCsd[160] & 2u) == 0 || extCsd[175] == 0)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	if (outCtx != SCE_NULL)
		*outCtx = ctx;
	return SCE_OK;
}

static SceUInt64 fiwExtCsdUnitSize(const SceUInt8 extCsd[512])
{
	return ((SceUInt64)extCsd[221] * (SceUInt64)extCsd[224]) << 19;
}

static SceUInt32 fiwReadLe24(const SceUInt8 *p)
{
	return (SceUInt32)p[0] | ((SceUInt32)p[1] << 8) | ((SceUInt32)p[2] << 16);
}

static SceUInt32 fiwReadLe32(const SceUInt8 *p)
{
	return (SceUInt32)p[0] | ((SceUInt32)p[1] << 8) |
	       ((SceUInt32)p[2] << 16) | ((SceUInt32)p[3] << 24);
}

int fiwIsSupportPartitioning(SceUInt64 *outUnitSize)
{
	SceUInt8 extCsd[512];

	if (outUnitSize == SCE_NULL)
		return 0;
	if (fiwSdifValidatePartitionCapableMmc(SCE_NULL, extCsd) < 0)
		return 0;
	*outUnitSize = fiwExtCsdUnitSize(extCsd);
	return 1;
}

static int fiwComparePartitionExtCsd(const SceUInt8 extCsd[512],
				     const SceSblFIWGpPartitionConfig *gpCfg,
				     const SceSblFIWEnhancedAreaConfig *enhCfg,
				     int isSectorAddressed)
{
	SceUInt64 unitSize = fiwExtCsdUnitSize(extCsd);
	SceUInt64 gpSize[4];
	SceUInt64 enhSize;
	SceUInt32 enhStart;
	SceUInt8 partAttr = extCsd[156];
	int ret = 0;

	gpSize[0] = unitSize * (SceUInt64)fiwReadLe24(&extCsd[143]);
	gpSize[1] = unitSize * (SceUInt64)fiwReadLe24(&extCsd[146]);
	gpSize[2] = unitSize * (SceUInt64)fiwReadLe24(&extCsd[149]);
	gpSize[3] = unitSize * (SceUInt64)fiwReadLe24(&extCsd[152]);
	enhSize = unitSize * (SceUInt64)fiwReadLe24(&extCsd[140]);
	enhStart = fiwReadLe32(&extCsd[136]);
	if (isSectorAddressed != 0)
		enhStart <<= 9;

	if (gpSize[0] != gpCfg->gp[0].size)
		ret = -1;
	if (((partAttr & 0x02u) != 0) != (gpCfg->gp[0].enhanced != 0))
		ret = -1;
	if (gpSize[1] != gpCfg->gp[1].size)
		ret = -1;
	if (((partAttr & 0x04u) != 0) != (gpCfg->gp[1].enhanced != 0))
		ret = -1;
	if (gpSize[2] != gpCfg->gp[2].size)
		ret = -1;
	if (((partAttr & 0x08u) != 0) != (gpCfg->gp[2].enhanced != 0))
		ret = -1;
	if (gpSize[3] != gpCfg->gp[3].size)
		ret = -1;
	if (((partAttr & 0x10u) != 0) != (gpCfg->gp[3].enhanced != 0))
		ret = -1;
	if (enhSize != enhCfg->size && enhSize != 0x03000000ull)
		ret = -1;
	if (enhCfg->startAddr != enhStart)
		ret = -1;
	if (enhCfg->enhanced != (partAttr & 0x01u))
		return -1;
	return ret;
}

int fiwCheckPartitionInfo(const SceSblFIWGpPartitionConfig *gpCfg,
			  const SceSblFIWEnhancedAreaConfig *enhCfg)
{
	SceSdifCardContext *ctx = SCE_NULL;
	SceUInt8 extCsd[512];
	int ret;

	if (gpCfg == SCE_NULL || enhCfg == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	if (fiwSdifValidatePartitionCapableMmc(&ctx, extCsd) < 0)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	ret = fiwSdifReadExtCsd(extCsd);
	if (ret < 0)
		return ret;
	if (fiwComparePartitionExtCsd(extCsd, gpCfg, enhCfg, (int)(ctx->flags & 1u)) < 0)
		return SCE_SBL_FIW_DEV_ERROR_NOT_FOUND;
	return SCE_OK;
}

int fiwConfigurePartitions(const SceSblFIWGpPartitionConfig *gpCfg,
			   const SceSblFIWEnhancedAreaConfig *enhCfg)
{
	SceSdifCardContext *ctx = SCE_NULL;
	SceUInt8 extCsd[512];
	SceUInt64 unitSize;
	SceUInt32 partAttr = 0;
	SceUInt32 mult;
	SceUInt32 startAddr;
	int i;
	int ret;

	if (gpCfg == SCE_NULL || enhCfg == SCE_NULL)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;
	if (fiwSdifValidatePartitionCapableMmc(&ctx, extCsd) < 0)
		return SCE_SBL_FIW_DEV_ERROR_INVAL;

	unitSize = fiwExtCsdUnitSize(extCsd);

	/* Program GP1..GP4 sizes (EXT_CSD[143..154] = 0x8F..0x9A) */
	for (i = 0; i < 4; i++) {
		if (gpCfg->gp[i].size != 0) {
			SceUInt8 baseIdx = (SceUInt8)(0x8fu + (SceUInt32)(i * 3));
			mult = (SceUInt32)(gpCfg->gp[i].size / unitSize);
			ret = fiwSdifSwitchExtCsdByte(baseIdx, (SceUInt8)(mult & 0xffu));
			if (ret < 0)
				return ret;
			ret = fiwSdifSwitchExtCsdByte((SceUInt8)(baseIdx + 1u),
						      (SceUInt8)((mult >> 8) & 0xffu));
			if (ret < 0)
				return ret;
			ret = fiwSdifSwitchExtCsdByte((SceUInt8)(baseIdx + 2u),
						      (SceUInt8)((mult >> 16) & 0xffu));
			if (ret < 0)
				return ret;
			if (gpCfg->gp[i].enhanced != 0)
				partAttr |= (1u << (i + 1));
		}
	}

	/* Program ENH_SIZE_MULT (EXT_CSD[140..142] = 0x8C..0x8E) */
	mult = (SceUInt32)(enhCfg->size / unitSize);
	ret = fiwSdifSwitchExtCsdByte(0x8cu, (SceUInt8)(mult & 0xffu));
	if (ret < 0)
		return ret;
	ret = fiwSdifSwitchExtCsdByte(0x8du, (SceUInt8)((mult >> 8) & 0xffu));
	if (ret < 0)
		return ret;
	ret = fiwSdifSwitchExtCsdByte(0x8eu, (SceUInt8)((mult >> 16) & 0xffu));
	if (ret < 0)
		return ret;

	/* Program ENH_START_ADDR (EXT_CSD[139..136] = 0x8B..0x88) */
	startAddr = enhCfg->startAddr;
	if ((ctx->flags & 1u) != 0)
		startAddr >>= 9;
	ret = fiwSdifSwitchExtCsdByte(0x8bu, (SceUInt8)((startAddr >> 24) & 0xffu));
	if (ret < 0)
		return ret;
	ret = fiwSdifSwitchExtCsdByte(0x8au, (SceUInt8)((startAddr >> 16) & 0xffu));
	if (ret < 0)
		return ret;
	ret = fiwSdifSwitchExtCsdByte(0x89u, (SceUInt8)((startAddr >> 8) & 0xffu));
	if (ret < 0)
		return ret;
	ret = fiwSdifSwitchExtCsdByte(0x88u, (SceUInt8)(startAddr & 0xffu));
	if (ret < 0)
		return ret;

	/* Program PARTITIONS_ATTRIBUTE (EXT_CSD[156] = 0x9C) */
	if (enhCfg->enhanced != 0)
		partAttr |= 1u;
	ret = fiwSdifSwitchExtCsdByte(0x9cu, (SceUInt8)partAttr);
	if (ret < 0)
		return ret;

	/* Verify programmed EXT_CSD before OTP commit */
	ret = fiwSdifReadExtCsd(extCsd);
	if (ret < 0)
		return ret;
	ret = fiwComparePartitionExtCsd(extCsd, gpCfg, enhCfg, (int)(ctx->flags & 1u));
	if (ret < 0)
		return ret;

	/* Commit PARTITION_SETTING_COMPLETED (EXT_CSD[155] = 0x9B = 1) */
	return fiwSdifSwitchExtCsdByte(0x9bu, 0x01u);
}

/* ===== eMMC Vendor / CID / NAND Firmware Update ===== */

int fiwGetVendorId(SceUInt8 *outVendorId)
{
	SceSdifCardContext *ctx = sceSdifGetSdContextPartValidateMmc(0);
	*outVendorId = ctx->cid[15];
	return SCE_OK;
}

int fiwGetCid(void *outCid, SceSize length)
{
	SceSdifCardContext *ctx;

	if (outCid == SCE_NULL || length < 16u)
		return SCE_SBL_FIW_ERROR_INVAL;
	ctx = sceSdifGetSdContextPartValidateMmc(0);
	memcpy(outCid, ctx->cid, 16u);
	return SCE_OK;
}

int fiwNandFirmInitUpdate(void)
{
	SceSdifCardContext *ctx = sceSdifGetSdContextPartValidateMmc(0);
	SceUInt8 mid = ctx->cid[15];
	int ret;

	if (mid == 0x11u)
		g_fiwNandVendor = SCE_FIW_NAND_VENDOR_TOSHIBA;
	else if (mid == 0x15u)
		g_fiwNandVendor = SCE_FIW_NAND_VENDOR_SAMSUNG;

	ret = sceSdifGetHostInfo(0, &g_fiwSdifHostInfo);
	if (ret == 0)
		return sceSblSmSchedProxySuspendForUpdate(1, 0, 0, 0);
	return ret;
}

static int fiwSdifSendVendorCmd(SceUInt32 flags, SceUInt32 opcode, SceUInt32 arg)
{
	SceSdifCommand cmd;

	cmd.flags = flags;
	cmd.opcode = opcode;
	cmd.arg = arg;
	cmd.buffer = SCE_NULL;
	cmd.blockSize = 512;
	cmd.blockCount = 1;
	return sceSdifSendCmd(0, &cmd);
}

static int fiwSdifCmd28(SceUInt32 arg)
{
	return fiwSdifSendVendorCmd(0x2bu, 28, arg);
}

static int fiwSdifCmd62(SceUInt32 arg)
{
	return fiwSdifSendVendorCmd(0x2bu, 62, arg);
}

static int fiwSdifCmd38(SceUInt32 arg)
{
	return fiwSdifSendVendorCmd(0x2bu, 38, arg);
}

static int fiwSdifCmd7(int selectCard)
{
	SceUInt32 flags = (selectCard != 0) ? 0x13u : 0x03u;
	SceUInt32 arg = (selectCard != 0) ? ((SceUInt32)g_fiwSdifHostInfo.rca << 16) : 0u;

	return fiwSdifSendVendorCmd(flags, 7, arg);
}

static int fiwSdifCmd10(SceUInt32 outResp[4])
{
	SceSdifCommand cmd;
	int ret;

	cmd.flags = 0x33u;
	cmd.opcode = 10;
	cmd.arg = (SceUInt32)g_fiwSdifHostInfo.rca << 16;
	cmd.buffer = SCE_NULL;
	cmd.blockSize = 512;
	cmd.blockCount = 1;
	ret = sceSdifSendCmd(0, &cmd);
	if (ret == 0) {
		outResp[0] = cmd.response[0];
		outResp[1] = cmd.response[1];
		outResp[2] = cmd.response[2];
		outResp[3] = cmd.response[3];
	}
	return ret;
}

int fiwNandFirmDoUpdate(const void *data, SceSize length)
{
	SceSdifCardContext *ctx;
	SceSdifCommand cmd;
	SceUInt32 sectors;
	int ret;

	if (data == SCE_NULL || length == 0 || (length & 0x1ffu) != 0)
		return SCE_SBL_FIW_ERROR_INVAL;

	ctx = sceSdifGetSdContextPartValidateMmc(0);
	if (ctx == SCE_NULL)
		return SCE_SBL_FIW_ERROR_INVAL;

	sectors = length >> 9;

	if (g_fiwNandVendor == SCE_FIW_NAND_VENDOR_TOSHIBA) {
		SceUInt8 *pkt = (SceUInt8 *)sceKernelAllocHeapMemory(g_fiwHeapUid, 0x200u);
		SceUInt32 cardStatus = 0;

		if (pkt == SCE_NULL)
			return SCE_SBL_FIW_ERROR_NOMEM;

		memset(pkt, 0, 0x200u);
		pkt[0] = 0x01u;
		pkt[4] = 0xcau;
		pkt[5] = 0xdcu;
		pkt[6] = 0x6cu;
		pkt[7] = 0xeau; /* 0xea6cdcca */
		pkt[32] = (SceUInt8)(((sectors - 1u) >> 8) & 0xffu);
		pkt[33] = (SceUInt8)((sectors - 1u) & 0xffu);
		pkt[34] = 0x01u;
		pkt[35] = 0x01u;

		if (ctx->sectorSize != 512u) {
			ret = SCE_SBL_FIW_ERROR_INVAL;
		} else {
			cmd.flags = 0x00010214u;
			cmd.opcode = 56;
			cmd.arg = 0;
			cmd.buffer = pkt;
			cmd.blockSize = 512;
			cmd.blockCount = 1;
			ret = sceSdifSendCmd(0, &cmd);
			if (ret == 0) {
				ret = fiwSdifSendVendorCmd(0x13u, 23, sectors);
				if (ret == 0) {
					ret = sceMmcWriteSectorInternal(ctx, 0, data, (SceUInt16)sectors);
					if (ret == 0)
						ret = sceSdifGetCardStatus(ctx->hostCtx, &cardStatus);
				}
			}
		}

		sceKernelFreeHeapMemory(g_fiwHeapUid, pkt);
		return ret;
	}

	if (g_fiwNandVendor == SCE_FIW_NAND_VENDOR_SAMSUNG) {
		ret = fiwSdifSendVendorCmd(0x2bu, 60, 0xefac60fcu);
		if (ret == 0) {
			ret = fiwSdifSendVendorCmd(0x2bu, 60, 0x1bfc3360u);
			if (ret == 0) {
				ret = fiwSdifSendVendorCmd(0x13u, 23, sectors);
				if (ret == 0) {
					ret = sceMmcWriteSectorInternal(ctx, 0, data, (SceUInt16)sectors);
					if (ret == 0)
						return fiwSdifCmd28(250u);
				}
			}
		}
		return ret;
	}

	return SCE_SBL_FIW_ERROR_UNSUPPORTED;
}

int fiwNandFirmGetVersion(SceUInt32 *outVer1, SceUInt32 *outVer2)
{
	SceSdifCardContext *ctx;
	SceSdifCommand cmd;
	int ret;

	if (outVer1 == SCE_NULL)
		return SCE_SBL_FIW_ERROR_INVAL;

	ctx = sceSdifGetSdContextPartValidateMmc(0);
	if (ctx == SCE_NULL)
		return SCE_SBL_FIW_ERROR_INVAL;

	if (g_fiwNandVendor == SCE_FIW_NAND_VENDOR_TOSHIBA) {
		SceUInt8 *pkt = (SceUInt8 *)sceKernelAllocHeapMemory(g_fiwHeapUid, 0x200u);
		if (pkt == SCE_NULL)
			return SCE_SBL_FIW_ERROR_NOMEM;

		memset(pkt, 0, 0x200u);
		pkt[0] = 0x09u;
		pkt[4] = 0x7bu;
		pkt[5] = 0x66u;
		pkt[6] = 0x2bu;
		pkt[7] = 0xf5u; /* 0xf52b667b */

		if (ctx->sectorSize != 512u) {
			ret = SCE_SBL_FIW_ERROR_INVAL;
		} else {
			cmd.flags = 0x00010214u;
			cmd.opcode = 56;
			cmd.arg = 0;
			cmd.buffer = pkt;
			cmd.blockSize = 512;
			cmd.blockCount = 1;
			ret = sceSdifSendCmd(0, &cmd);
			if (ret == 0) {
				memset(pkt, 0, 0x200u);
				if (ctx->sectorSize != 512u) {
					ret = SCE_SBL_FIW_ERROR_INVAL;
				} else {
					cmd.flags = 0x00010114u;
					cmd.opcode = 56;
					cmd.arg = 1;
					cmd.buffer = pkt;
					cmd.blockSize = 512;
					cmd.blockCount = 1;
					ret = sceSdifSendCmd(0, &cmd);
					if (ret == 0) {
						if (pkt[0] == 0x09u && pkt[3] == 0xa0u) {
							*outVer1 = pkt[8];
							*outVer2 = pkt[4];
						} else {
							ret = SCE_SBL_FIW_ERROR_IO;
						}
					}
				}
			}
		}

		sceKernelFreeHeapMemory(g_fiwHeapUid, pkt);
		return ret;
	}

	if (g_fiwNandVendor == SCE_FIW_NAND_VENDOR_SAMSUNG) {
		SceUInt32 cidResp[4];

		ret = fiwSdifCmd62(0xefac62ecu);
		if (ret == 0) {
			ret = fiwSdifCmd62(0x10210003u);
			if (ret == 0) {
				ret = fiwSdifSendVendorCmd(0x13u, 35, 0x0004ffacu);
				if (ret == 0) {
					ret = fiwSdifSendVendorCmd(0x13u, 36, 0u);
					if (ret == 0) {
						ret = fiwSdifCmd38(0u);
						if (ret == 0) {
							ret = fiwSdifCmd7(0);
							if (ret == 0) {
								ret = fiwSdifCmd10(cidResp);
								if (ret == 0) {
									const SceUInt8 *b = (const SceUInt8 *)&cidResp[1];
									*outVer1 = fiwReadLe32(b);
									*outVer2 = 0;
									ret = fiwSdifCmd7(1);
									if (ret == 0) {
										ret = fiwSdifCmd62(0xefac62ecu);
										if (ret == 0)
											return fiwSdifCmd62(0x00decceeu);
									}
								}
							}
						}
					}
				}
			}
		}
		return ret;
	}

	return SCE_SBL_FIW_ERROR_UNSUPPORTED;
}
