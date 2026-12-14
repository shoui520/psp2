#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "uvfat.h"

/*
 * UVFAT's raw I/O: a volume's FAT buffer, its clusters on the device, its loading on
 * first use, and an open file's status.
 */

/* vol gets a FAT buffer */
int
UVFAT_AllocateFATBuf(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol)
{

	vol->Fat = salloc(UVFAT_FAT_BUFSIZE);
	if (vol->Fat == NULL) {
#line 35
		NBL_ERR("%s:%s() cannot allocate a FAT buffer!\n", basename(__FILE__),
		    __func__);
		return (UVFAT_ENOMEM);
	}
	return (0);
}

/* the first sector of vol's `cluster'; clusters 0 and 1 are the root directory's */
#define	UVFAT_CLUSTER_SECTOR(vol, cluster)					\
	((cluster) > 1 ?							\
	    (vol)->DataStart + (vol)->RootSectors +				\
	    ((cluster) - 2) * (vol)->Pbr->SectorsPerCluster :			\
	    (vol)->DataStart + (vol)->Pbr->SectorsPerCluster * (cluster))

/* reads vol's `cluster' into buf */
int
UVFAT_ReadCluster(UVFAT_CONTEXT *ctx, u_int32_t cluster, UVFAT_VOLUME *vol, void *buf)
{

	return (UVFAT_ReadSector(ctx, UVFAT_CLUSTER_SECTOR(vol, cluster),
	    vol->Pbr->SectorsPerCluster << 9, buf));
}

/* the clusters the device holds */
u_int32_t
UVFAT_GetDeviceClusters(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol)
{

	return ((UVFAT_GetSectors(ctx) + vol->Pbr->SectorsPerCluster - 1) /
	    vol->Pbr->SectorsPerCluster);
}

/* writes buf to vol's `cluster' */
int
UVFAT_WriteCluster(UVFAT_CONTEXT *ctx, u_int32_t cluster, UVFAT_VOLUME *vol, const void *buf)
{

	return (UVFAT_WriteSector(ctx, UVFAT_CLUSTER_SECTOR(vol, cluster),
	    vol->Pbr->SectorsPerCluster << 9, buf));
}

/*
 * The volume `path' is on is loaded to be used to `mode': its FAT read, unless a file
 * uses it or it is not removable and already loaded; a volume without a name is used
 * only to read.
 */
int
UVFAT_LoadVolume(UVFAT_CONTEXT *ctx, const char *path, int mode)
{
	int len, best;
	UVFAT_VOLUME *vol;
	int i, busy;
	int error;

	if (path[0] != '/')
		return (UVFAT_EPATH);
	best = 0;
	vol = NULL;
	for (i = 0; ctx->Volume[i].Name != NULL && i < UVFAT_MAX_VOLUME; i++) {
		len = strlen(ctx->Volume[i].Name);
		if (strncmp(path, ctx->Volume[i].Name, len) == 0) {
			if (len > best) {
				best = len;
				vol = &ctx->Volume[i];
			}
		}
	}
	if (best == 0)
		return (UVFAT_ENOENT);
	if (vol->Name != NULL) {
		UVFAT_VOLUME_BUSY(ctx, vol, busy);
		if (busy || (vol->Removable != 1 && vol->State != 0))
			return (0);
		error = UVFAT_AllocateFATBuf(ctx, vol);
		if (error != 0) {
			vol->State = 0;
			return (error);
		}
		error = UVFAT_ReadFAT(ctx, vol);
		if (error != 0) {
			vol->State = 0;
			UVFAT_ReleaseVolume(ctx, vol, mode);
			UVFAT_FreeFAT(ctx, vol);
			return (error);
		}
	} else {
		if (mode != UVFAT_READ && mode != UVFAT_DIR && mode != UVFAT_SCAN)
			return (UVFAT_EROFS);
		error = 0;
	}
	vol->State = 2;
	return (error);
}

/* open file fd's status */
int
UVFAT_FStat(UVFAT_CONTEXT *ctx, u_int fd, UVFAT_STAT *stat)
{

	if (fd >= UVFAT_MAX_FILE)
		return (UVFAT_EINVAL);
	if (ctx->File[fd].State != UVFAT_READ && ctx->File[fd].State != UVFAT_RDWR)
		return (UVFAT_EBADF);
	if (stat != NULL)
		*stat = ctx->File[fd].Stat;
	return (0);
}
