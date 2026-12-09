/*
 * NGP/kermit/src/application/manufacturing_updater/format.c
 *
 * Self-contained partition formatting & unmount helpers
 * (0x8100175c..0x81001e44 in manu_updater_peri1.elf).
 */

#include "manufacturing_updater.h"

extern int vshIoUmount(int id, int force, int unk2, int unk3);

typedef struct __attribute__((packed)) SceMbrPartEntry {
	SceUInt32 offset;
	SceUInt32 size;
	SceUInt8  partId;
	SceUInt8  partType;
	SceUInt8  active;
	SceUInt8  flags;
	SceUInt8  pad[5];
} SceMbrPartEntry;

typedef struct ScePartFormatConfig {
	SceUInt8  partId;
	SceUInt8  partType;
	SceUInt16 reserved0;
	SceUInt32 clusterSize;
	SceUInt8  formatFlag;
	SceUInt8  optionalFlag;
	SceUInt8  skipIfMissing;
	SceUInt8  reserved1;
} ScePartFormatConfig;

/* Exact 16-entry Sony partition table @ 0x8101d4a8 */
static const SceMbrPartEntry s_partTable[16] = {
	{ 0x00000200u, 0x00000400u,  1, 0xDA, 0, 0x1F, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00004000u, 0x00002000u,  2, 0xDA, 1, 0x0F, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00006000u, 0x00002000u,  2, 0xDA, 0, 0x0F, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00008000u, 0x00008000u,  3, 0x06, 1, 0x0F, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00010000u, 0x00008000u,  3, 0x06, 0, 0x0F, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00018000u, 0x00030000u, 12, 0x06, 0, 0xFF, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00048000u, 0x00010000u,  6, 0x06, 0, 0xFF, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00058000u, 0x00080000u,  4, 0x06, 0, 0x0F, { 0x0F, 0, 0, 0, 0 } },
	{ 0x000D8000u, 0x00010000u,  5, 0x06, 0, 0xFF, { 0x0F, 0, 0, 0, 0 } },
	{ 0x000E8000u, 0x00080000u, 11, 0x06, 0, 0xFF, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00168000u, 0x00098000u, 14, 0x07, 0, 0xFF, { 0x0F, 0, 0, 0, 0 } },
	{ 0x00200000u, 0x00000000u,  7, 0x07, 0, 0xFF, { 0x0F, 0, 0, 0, 0 } },
	{ 0, 0, 0, 0, 0, 0, { 0, 0, 0, 0, 0 } },
	{ 0, 0, 0, 0, 0, 0, { 0, 0, 0, 0, 0 } },
	{ 0, 0, 0, 0, 0, 0, { 0, 0, 0, 0, 0 } },
	{ 0, 0, 0, 0, 0, 0, { 0, 0, 0, 0, 0 } }
};

/* Exact 16-entry Sony format configuration table @ 0x8101d5b8 */
static const ScePartFormatConfig s_formatConfig[16] = {
	{  1, 0xDA, 0, 0x0000u, 0, 0, 0, 0 },
	{  2, 0xDA, 0, 0x0000u, 0, 0, 0, 0 },
	{  2, 0xDA, 0, 0x0000u, 0, 0, 0, 0 },
	{  3, 0x06, 0, 0x1000u, 0, 0, 0, 0 },
	{  3, 0x06, 0, 0x1000u, 0, 0, 0, 0 },
	{ 12, 0x06, 0, 0x4000u, 0, 0, 0, 0 },
	{  6, 0x06, 0, 0x1000u, 1, 0, 0, 1 },
	{  4, 0x06, 0, 0x1000u, 1, 0, 0, 0 },
	{  5, 0x06, 0, 0x1000u, 1, 1, 0, 1 },
	{ 11, 0x06, 0, 0x4000u, 1, 1, 0, 1 },
	{ 14, 0x06, 0, 0x4000u, 0, 0, 0, 0 },
	{  7, 0x07, 0, 0x8000u, 1, 1, 0, 1 },
	{  0, 0x00, 0, 0x0000u, 0, 0, 0, 0 },
	{  0, 0x00, 0, 0x0000u, 0, 0, 0, 0 },
	{  0, 0x00, 0, 0x0000u, 0, 0, 0, 0 },
	{  0, 0x00, 0, 0x0000u, 0, 0, 0, 0 }
};

/* 0x8100175c */
int get_dev_name(SceUInt32 partId, SceUInt8 active, char *dst, SceSize len)
{
	const char *slot = ((active & 1u) != 0u) ? "act-" : "ina-";

	sceClibMemset(dst, 0, len);
	switch (partId) {
	case 1:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "idstor");
		return 0;
	case 2:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", slot, "sloader");
		return 0;
	case 3:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", slot, "os");
		return 0;
	case 4:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "vsh");
		return 0;
	case 5:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "vshdata");
		return 0;
	case 6:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "vtrm");
		return 0;
	case 7:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "user");
		return 0;
	case 8:
		sceClibSnprintf(dst, len - 1u, "sdstor0:xmc-lp-%s%s", "ign-", "userext");
		return 0;
	case 9:
		sceClibSnprintf(dst, len - 1u, "sdstor0:gcd-lp-%s%s", "ign-", "gamero");
		return 0;
	case 10:
		sceClibSnprintf(dst, len - 1u, "sdstor0:gcd-lp-%s%s", "ign-", "gamerw");
		return 0;
	case 11:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "updater");
		return 0;
	case 12:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "sysdata");
		return 0;
	case 14:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", "ign-", "pidata");
		return 0;
	case 0xFFu:
		sceClibSnprintf(dst, len - 1u, "sdstor0:int-lp-%s%s", slot, "entire");
		return 0;
	default:
		return (int)0x800F0216u;
	}
}

/* 0x81001938 */
SceUID open_part_dev(SceUInt32 partId, SceUInt8 active)
{
	char devName[1024];
	int ret;

	sceClibMemset(devName, 0, sizeof(devName));
	ret = get_dev_name(partId, active, devName, sizeof(devName));
	if (ret < 0)
		return ret;
	return sceIoOpen(devName, SCE_O_RDWR, 0);
}

/* 0x8100198c */
int do_format_by_part_id(int partId)
{
	void *workBuf;
	char devName[1024];
	int ret = 0;
	int i;

	workBuf = sblLibcStubMemalign(0x1000u, 0x40000u);
	if (workBuf == SCE_NULL) {
		sceClibPrintf("[ERROR]memalign() failure\n");
		return (int)0x800F020Cu;
	}

	for (i = 0; i < 16; i++) {
		SceUInt8 ptype = s_partTable[i].partType;

		if ((ptype == 6u || ptype == 7u || ptype == 11u) &&
		    s_formatConfig[i].partId == (SceUInt8)partId) {
			SceUInt32 pid = s_partTable[i].partId;
			SceUInt8 active = s_partTable[i].active;
			SceUID fd;
			SceDateTime now;
			SceFsUtilFormatParam fmt;

			sceClibPrintf("[INFO]format part_id = 0x%x, part_type = 0x%x\n", pid, ptype);
			ret = get_dev_name(pid, active, devName, sizeof(devName));
			if (ret != 0) {
				sceClibPrintf("[ERROR]unknown partition type\n");
				break;
			}
			sceClibPrintf("[INFO]dev_name = %s\n", devName);

			fd = open_part_dev(pid, active);
			if (fd < 0 && s_formatConfig[i].skipIfMissing != 0) {
				sceClibPrintf("[INFO]dev_name = %s not found, skipped\n", devName);
				continue;
			}
			sceIoClose(fd);

			sceClibMemset(&now, 0, sizeof(now));
			sceRtcGetCurrentClockLocalTime(&now);

			sceClibMemset(&fmt, 0, sizeof(fmt));
			fmt.volumeSize = 0;
			fmt.blockDevice = devName;
			fmt.workBuf = workBuf;
			fmt.workBufSize = 0x40000u;
			fmt.clusterSize = s_formatConfig[i].clusterSize;
			fmt.volumeId = sceFsUtilDateTimeToFat(&now);
			if (ptype == 11u)
				fmt.fsType = 3u;
			else if (ptype == 6u)
				fmt.fsType = 2u;
			else
				fmt.fsType = 4u;

			ret = sceFsUtilFatFormat(&fmt);
			if (ret < 0) {
				sceClibPrintf("[ERROR]FatFormat() FAILURE(ret = 0x%x)\n", ret);
				break;
			}
			sceIoSync(fmt.blockDevice, 0);
			sceClibPrintf("[INFO]FatFormat() SUCCESS\n");
		}
	}

	sblLibcStubFree(workBuf);
	return ret;
}

/* 0x81001c30 */
int do_format(void)
{
	static const int kPartOrder[5] = { 6, 4, 5, 11, 7 };
	int i;
	int ret = 0;

	for (i = 0; i < 5; i++) {
		ret = do_format_by_part_id(kPartOrder[i]);
		if (ret < 0) {
			sceClibPrintf("[ERROR] do_format_by_part_id(0x%x) failure = 0x%x\n",
			              kPartOrder[i], ret);
			return ret;
		}
	}
	return ret;
}

/* 0x81001c88 */
int umount_all(void)
{
	static const struct {
		int         mountId;
		const char *name;
	} kMounts[7] = {
		{ SCE_VSH_MOUNT_VS0, "vs0" },
		{ SCE_VSH_MOUNT_VD0, "vd0" },
		{ SCE_VSH_MOUNT_TM0, "tm0" },
		{ SCE_VSH_MOUNT_UR0, "ur0" },
		{ SCE_VSH_MOUNT_UD0, "ud0" },
		{ SCE_VSH_MOUNT_SA0, "sa0" },
		{ SCE_VSH_MOUNT_SA0, "pd0" } /* authentic 2.000.081 mount ID */
	};
	int i;

	for (i = 0; i < 7; i++) {
		int ret = vshIoUmount(kMounts[i].mountId, 1, 0, 0);
		if (ret != 0)
			sceClibPrintf("[INFO]force umount %s error = 0x%x\n", kMounts[i].name, ret);
		else
			sceClibPrintf("[INFO]force umount %s sucess\n", kMounts[i].name);
	}
	return 0;
}
