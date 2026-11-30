#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "uvfat.h"

/*
 * UVFAT's utilities: checking and formatting a volume, and the operations on a file by
 * its path (its status, removing, renaming, and making and removing a directory).
 */

/*
 * A card's partition and partition boot record by its size, 4 MB to 256 MB, their 16-bit and
 * 32-bit numbers big-endian: tables UVFAT's source carries, which nothing in NBL reads
 * (UVFAT_Format() works a volume's record out from Pbr16Template).
 */
#define	UVFAT_BE16(x)	((u_int16_t)((x) >> 8 | (x) << 8))
#define	UVFAT_BE32(x)							\
	((u_int32_t)(x) >> 24 | ((x) >> 8 & 0xff00) | ((x) & 0xff00) << 8 | (x) << 24)

const UVFAT_PARTITION UVFAT_FormatPartition[] = {
	{ 0, { 0, 0, 0 }, 0, { 0, 0, 0 }, 0, 0 },
	{ 0x80, { 1, 12, 0 }, 0x01, { 1, 16, 0xf5 }, UVFAT_BE32(27), UVFAT_BE32(7845) },
	{ 0x80, { 1, 10, 0 }, 0x01, { 1, 80, 0xed }, UVFAT_BE32(25), UVFAT_BE32(15783) },
	{ 0x80, { 1, 10, 0 }, 0x01, { 3, 80, 0xed }, UVFAT_BE32(25), UVFAT_BE32(31591) },
	{ 0x80, { 1, 4, 0 }, 0x01, { 3, 208, 0xdd }, UVFAT_BE32(19), UVFAT_BE32(63341) },
	{ 0x80, { 1, 4, 0 }, 0x01, { 3, 208, 0xdd }, UVFAT_BE32(57), UVFAT_BE32(63303) },
	{ 0x80, { 2, 8, 0 }, 0x01, { 7, 208, 0xdd }, UVFAT_BE32(39), UVFAT_BE32(126681) },
	{ 0x80, { 2, 8, 0 }, 0x01, { 7, 208, 0xdd }, UVFAT_BE32(51), UVFAT_BE32(126669) },
	{ 0x80, { 2, 2, 0 }, 0x06, { 15, 208, 0xdd }, UVFAT_BE32(33), UVFAT_BE32(253407) },
	{ 0x80, { 2, 2, 0 }, 0x06, { 15, 208, 0xdd }, UVFAT_BE32(31), UVFAT_BE32(250752) },
	{ 0x80, { 2, 2, 0 }, 0x06, { 15, 208, 0xdd }, UVFAT_BE32(63), UVFAT_BE32(501632) },
};

#define	UVFAT_FORMAT_PBR(cluster, entries, sectors, fat, track, heads, hidden, large, type) \
	{ { 0xe9, 0x00, 0x00 }, "ABK     ", 0x00, 0x02, cluster, UVFAT_BE16(1), 2,	\
	    (entries) & 0xff, (entries) >> 8, (sectors) & 0xff, (sectors) >> 8, 0xf8,	\
	    UVFAT_BE16(fat), UVFAT_BE16(track), UVFAT_BE16(heads), UVFAT_BE32(hidden),	\
	    UVFAT_BE32(large), { 0, 0, 0x29, { 0, 0, 0, 0 }, "", type } }

const UVFAT_PBR_FAT16 UVFAT_FormatPbr[] = {
	UVFAT_FORMAT_PBR(16, 512, 7845, 2, 16, 2, 27, 0, "FAT12   "),
	UVFAT_FORMAT_PBR(16, 512, 15783, 3, 16, 2, 25, 0, "FAT12   "),
	UVFAT_FORMAT_PBR(32, 512, 31591, 3, 32, 4, 25, 0, "FAT12   "),
	UVFAT_FORMAT_PBR(32, 512, 63341, 6, 32, 4, 19, 0, "FAT12   "),
	UVFAT_FORMAT_PBR(64, 1024, 63303, 3, 64, 4, 57, 0, "UVFAT12 "),
	UVFAT_FORMAT_PBR(32, 512, 0, 12, 32, 8, 39, 126681, "FAT12   "),
	UVFAT_FORMAT_PBR(64, 1024, 0, 6, 64, 8, 51, 126669, "UVFAT12 "),
	UVFAT_FORMAT_PBR(32, 512, 0, 31, 32, 16, 33, 253407, "FAT16   "),
	UVFAT_FORMAT_PBR(64, 1024, 0, 16, 64, 16, 31, 250752, "UVFAT16 "),
	UVFAT_FORMAT_PBR(64, 1024, 0, 32, 64, 32, 63, 501632, "UVFAT16 "),
};

/* the partition boot record UVFAT_Format() starts a volume's from */
static const UVFAT_PBR_FAT16 Pbr16Template = {
	{ 0xe9, 0x00, 0x00 },		/* Jmp */
	"uvformat",			/* Version */
	0x00, 0x02,			/* SectorSizeLo, SectorSizeHi: 512 */
	0,				/* SectorsPerCluster */
	1,				/* ReserveSectorNum */
	0,				/* FATNum */
	0, 0,				/* RootDirEntryLo, RootDirEntryHi */
	0, 0,				/* LogicalSectorLo, LogicalSectorHi */
	0xf8,				/* MediaID: a fixed disk */
	0, 0, 0,			/* SectorsPerFAT, SectorsPerHead, HeadNum */
	0, 0,				/* HiddenSectors, LogicalSector2 */
	{
		0, 0,			/* DriveNum, Reserve1 */
		0x29,			/* ExtraBootID: the serial, label and type follow */
		{ 0, 0, 0, 0 },		/* VolumeSerial */
		"",			/* Label */
		"UVFAT16 "		/* FileSystem */
	}
};

/* the directories the fast check has still to read, by their first cluster */
static u_int32_t *DirClusterList;

#define	UVFAT_DIRCLUSTERS	(UVFAT_FAT_BUFSIZE / sizeof(u_int32_t))

/* cluster is added to the directories to read */
static int
PutDirCluster(u_int32_t cluster)
{
	u_int i;

	for (i = 0; i < UVFAT_DIRCLUSTERS; i++) {
		if (DirClusterList[i] == UVFAT_EOC || DirClusterList[i] == 0) {
			DirClusterList[i] = cluster;
			return (0);
		}
	}
#line 52
	NBL_ERR("DirClusterList overflow!!\n");
	return (-1);
}

/* the next directory to read, 0 when none is left */
static u_int32_t
GetDirCluster(void)
{
	u_int32_t cluster;
	u_int i;

	for (i = 0; i < UVFAT_DIRCLUSTERS; i++) {
		cluster = DirClusterList[i];
		if (cluster != 0 && cluster != UVFAT_EOC) {
			DirClusterList[i] = UVFAT_EOC;
			return (cluster);
		}
		if (cluster == 0)
			return (0);
	}
#line 71
	NBL_ERR("DirClusterList is empty!!\n");
	return (0);
}

/* the volumes other than vol, hidden while the check runs, are shown again */
#define	UVFAT_FSCK_SHOW(ctx, vol, names, n) do {				\
	int i_;									\
										\
	for (i_ = 0; i_ < (n); i_++)						\
		if (&(ctx)->Volume[i_] != (vol))				\
			(ctx)->Volume[i_].Name = (names)[i_];			\
} while (0)

/* the sectors a FAT of clusters entries of bits each takes */
#define	UVFAT_FAT_SECTORS(clusters, bits)					\
	(((clusters) * (bits) / 8 + UVFAT_SECTOR_SIZE - 1) / UVFAT_SECTOR_SIZE)

/* the clusters a file of size bytes takes */
#define	UVFAT_FSCK_CLUSTERS(vol, size)						\
	((size) / UVFAT_GetClusterBytes(vol) +					\
	    ((size) % UVFAT_GetClusterBytes(vol) != 0 ? 1 : 0))

/*
 * The root directory's cluster chain from root is followed into fat (only FAT32 keeps
 * the root directory in clusters): 1 when it is broken.
 */
static __inline int CheckRoot(UVFAT_CONTEXT *, UVFAT_VOLUME *, u_int32_t *, u_int32_t)
    __attribute__((__always_inline__));

static __inline int
CheckRoot(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol, u_int32_t *fat, u_int32_t root)
{
	u_int32_t c, next;

	for (c = root; ; c = next) {
		next = UVFAT_GetNextCluster(ctx, c, vol);
		if (fat[c] != 0) {
			printf("\033[31mFAT link error : root cluster %04x\n", c);
			return (1);
		}
		if (next == 0) {
			printf("\033[31mFAT cluster error : root cluster %04x\n", c);
			return (1);
		}
		fat[c] = next;
		if (next >= UVFAT_MAX_CLUSTER)
			return (0);
	}
}

/*
 * The fast check of the entry name, with status st, of the directory at cluster: its
 * cluster chain is followed into fat, and a directory is kept to read; 1 when it finds
 * something wrong, or when bad and the entry has clusters.
 */
static int
FastCheckEntry(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol, u_int32_t *fat, int bad,
    const char *name, UVFAT_STAT *st, u_int32_t cluster)
{
	u_int32_t c, next, n, clusters;

	if ((st->Mode & 01000) != 0) {
		printf("\033[31mrenaming error : %s cluster %04x\n", name, cluster);
		return (1);
	}
	n = 0;
	if (st->Cluster != 0) {
		c = st->Cluster;
		do {
			next = UVFAT_GetNextCluster(ctx, c, vol);
			n++;
			if (fat[c] != 0) {
				printf("\033[31mFAT link error : %s cluster %04x\n", name, c);
				return (1);
			}
			if (next == 0) {
				printf("\033[31mFAT cluster error : %s cluster %04x\n", name,
				    c);
				return (1);
			}
			fat[c] = next;
			c = next;
		} while (next < UVFAT_MAX_CLUSTER);
		if (bad == 1)
			return (1);
	}
	if (st->Type == UVFAT_TYPE_DIR) {
		if (st->Cluster == 0) {
			printf("\033[31mdirectory start cluster error : %s\n", name);
			return (1);
		}
		PutDirCluster(st->Cluster);
		return (0);
	}
	clusters = UVFAT_FSCK_CLUSTERS(vol, st->Size);
	if (st->Cluster != 0 ? n != clusters : st->Size != 0) {
		printf("\033[31mfile size error : %s %d %d\n", name, n, clusters);
		return (1);
	}
	return (0);
}

/*
 * The fast check: every file's cluster chain is followed once, through the directories
 * from root, into fat; 1 when it finds something wrong.
 */
static int
FastCheck(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol, u_int fd, u_int32_t *fat, u_int32_t root)
{
	UVFAT_STAT st;
	char name[UVFAT_PATH_MAX];
	u_int32_t cluster;
	int bad, error;

	bad = 0;
	if (root != 0 && vol->FatType == 32)
		bad = CheckRoot(ctx, vol, fat, root);
	cluster = root;
	for (;;) {
		UVFAT_StartDir(ctx, fd, cluster, vol);
		while ((error = UVFAT_ReadDir(ctx, fd, name, &st)) == 0) {
			if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
				continue;
			if (st.Type == UVFAT_TYPE_DIR)
				name[strlen(name) - 1] = '\0';
			if (FastCheckEntry(ctx, vol, fat, bad, name, &st, cluster) != 0)
				return (1);
		}
		if (error != UVFAT_ECHAIN || bad == 1)
			return (1);
		cluster = GetDirCluster();
		if (cluster == 0)
			return (0);
	}
}

/*
 * The full check of the entry name, with status st, of the directory dir (cur as it is
 * printed) at dircluster: 1 when it is a directory to go into.
 */
static int
CheckEntry(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol, u_int *opt, u_int32_t *fat, int *found,
    const char *dir, const char *cur, const char *name, UVFAT_STAT *st, u_int32_t dircluster)
{
	u_int32_t c, next, first, n, clusters;

	if ((st->Mode & 01000) != 0) {
		if (*found == 0)
			printf("<<< file-system check >>>\n");
		printf("\033[31mrenaming error : %s/%s ", cur, name);
		if ((*opt & UVFAT_FSCK_REPAIR) != 0) {
			st->Mode &= ~01000;
			UVFAT_UpdateEntry(ctx, name, dircluster, vol, st);
		}
		printf("\033[0m--> recoverd\n");
		*found = 1;
	}
	n = 0;
	if (st->Cluster != 0) {
		for (c = st->Cluster; ; c = next) {
			next = UVFAT_GetNextCluster(ctx, c, vol);
			n++;
			if (fat[c] != 0 || next == 0) {
				if (*found == 0)
					printf("<<< file-system check >>>\n");
				if (fat[c] != 0)
					printf("\033[31mFAT link error : %s/%s cluster %04x ",
					    cur, name, c);
				else
					printf(
					    "\033[31mFAT cluster error : %s/%s cluster %04x ",
					    cur, name, c);
				if ((*opt & UVFAT_FSCK_REPAIR) != 0) {
					/* the file goes, and its clusters up to c */
					UVFAT_DeleteEntry(ctx, name, dircluster, vol, &first);
					while (first != 0 && first != c) {
						next = UVFAT_GetNextCluster(ctx, first, vol);
						fat[first] = 0;
						vol->Fat[first] = 0;
						vol->FatDirty = 1;
						first = next;
						if (first >= ctx->File[1].Volume->MaxCluster)
							break;
					}
				}
				printf("\033[0m--> removed\n");
				*found = 1;
				return (0);
			}
			fat[c] = next;
			if (next >= UVFAT_MAX_CLUSTER)
				break;
		}
	}
	if (st->Type == UVFAT_TYPE_DIR) {
		if (st->Cluster != 0)
			return (1);
		if (*found == 0)
			printf("<<< file-system check >>>\n");
		printf("\033[31mdirectory start cluster error : %s/%s", dir, name);
		if ((*opt & UVFAT_FSCK_REPAIR) != 0)
			UVFAT_DeleteEntry(ctx, name, dircluster, vol, &first);
		printf("\033[0m--> removed\n");
		*found = 1;
		return (0);
	}
	clusters = UVFAT_FSCK_CLUSTERS(vol, st->Size);
	if (st->Cluster != 0 ? n == clusters : st->Size == 0)
		return (0);
	if (*found == 0)
		printf("<<< file-system check >>>\n");
	printf("\033[31mfile size error : %s/%s %d %d ", cur, name, n, clusters);
	if ((*opt & UVFAT_FSCK_REPAIR) != 0) {
		/* the file goes, and all its clusters */
		first = 0;
		if (UVFAT_DeleteEntry(ctx, name, dircluster, vol, &first) == 0)
			while (first != 0) {
				next = UVFAT_GetNextCluster(ctx, first, vol);
				printf("FAT[%04x] = %04x, ", first, vol->Fat[first]);
				fat[first] = 0;
				vol->Fat[first] = 0;
				vol->FatDirty = 1;
				first = next;
				if (first >= ctx->File[1].Volume->MaxCluster)
					break;
			}
	}
	printf("\033[0m--> removed\n");
	*found = 1;
	return (0);
}

/*
 * The full check: the directories are walked by their paths from path, and what is
 * wrong is reported, and removed or recovered with UVFAT_FSCK_REPAIR; *found becomes 1
 * when something was. The walk's error, if it stops on one.
 */
static int
FullCheck(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol, const char *path, u_int *opt,
    u_int32_t *fat, int *found)
{
	UVFAT_STAT st;
	char dir[UVFAT_PATH_MAX];	/* the directory read */
	char cur[UVFAT_PATH_MAX];	/* it as printed, "" for the root */
	char skip[UVFAT_PATH_MAX];	/* the directory come back from */
	char name[UVFAT_PATH_MAX];
	u_int32_t dircluster;
	int fd, error, i;

	strcpy(dir, path);
	strcpy(skip, "");
	for (;;) {
		strcpy(cur, dir);
		if (strcmp(cur, "/") == 0)
			cur[0] = '\0';
		fd = UVFAT_OpenDir(ctx, dir);
		if (fd < 0) {
			UVFAT_CloseDir(ctx, fd);
			return (fd);
		}
		dircluster = ctx->File[fd].Stat.Cluster;
		if (skip[0] != '\0') {
			while ((error = UVFAT_ReadDir(ctx, fd, name, &st)) == 0) {
				if (st.Type == UVFAT_TYPE_DIR)
					name[strlen(name) - 1] = '\0';
				if (strcmp(name, skip) == 0)
					break;
			}
			if (error != 0) {
				UVFAT_CloseDir(ctx, fd);
				return (error == UVFAT_ECHAIN ? 0 : error);
			}
		}
		while ((error = UVFAT_ReadDir(ctx, fd, name, &st)) == 0) {
			if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
				continue;
			if (st.Type == UVFAT_TYPE_DIR)
				name[strlen(name) - 1] = '\0';
			if (CheckEntry(ctx, vol, opt, fat, found, dir, cur, name, &st,
			    dircluster) != 0)
				break;
		}
		if (error == 0) {
			/* down into the directory name */
			if (strlen(dir) != 1)
				strcat(dir, "/");
			strcat(dir, name);
			strcpy(skip, "");
			UVFAT_CloseDir(ctx, fd);
			continue;
		}
		if (error != UVFAT_ECHAIN) {
			UVFAT_CloseDir(ctx, fd);
			return (error);
		}
		UVFAT_CloseDir(ctx, fd);
		if (dir[0] == '\0')
			strcpy(dir, "/");
		if (strcmp(dir, path) == 0)
			return (0);
		/* up to the parent, past the directory left */
		i = strlen(dir);
		do
			i--;
		while (dir[i] != '/' && i > 0);
		if (dir[i] == '/') {
			strcpy(skip, &dir[i + 1]);
			dir[i] = '\0';
		}
		if (dir[0] == '\0')
			strcpy(dir, "/");
	}
}

/*
 * The volume mounted at path is checked: a fast check first, and a full one, which
 * repairs with UVFAT_FSCK_REPAIR in *opt, if the fast one finds something wrong.
 */
int
UVFAT_Fsck(UVFAT_CONTEXT *ctx, char *path, u_int *opt)
{
	char *names[UVFAT_MAX_VOLUME];
	char dir[UVFAT_PATH_MAX];
	UVFAT_VOLUME *vol;
	u_int32_t *fat;
	u_int32_t mask, root, i;
	size_t len;
	int nvol, fd, found, bad, error;

	len = strlen(path);
	if (len != 1) {
		if (path[len - 1] == '/')
			path[len - 1] = '\0';
	}
	vol = NULL;
	for (nvol = 0; ctx->Volume[nvol].Name != NULL && nvol < UVFAT_MAX_VOLUME; nvol++) {
		len = strlen(ctx->Volume[nvol].Name);
		if (strcmp(path, ctx->Volume[nvol].Name) == 0) {
			vol = &ctx->Volume[nvol];
			break;
		}
	}
	if (vol == NULL || vol->Name == NULL)
		return (UVFAT_ENOENT);
	for (fd = 0; fd < UVFAT_MAX_FILE; fd++)
		if (ctx->File[fd].State != UVFAT_CLOSED &&
		    strncmp(ctx->File[fd].Path, vol->Name, len) == 0)
			return (UVFAT_EOPEN);
	error = UVFAT_LoadVolume(ctx, path, UVFAT_WRITE);
	if (error != 0)
		return (error);
	if (ctx->File[1].State != UVFAT_CLOSED)
		return (UVFAT_EOPEN);
	ctx->File[1].State = UVFAT_WRITE;
	ctx->File[1].Volume = vol;
	for (nvol = 0; ctx->Volume[nvol].Name != NULL && nvol < UVFAT_MAX_VOLUME; nvol++)
		if (&ctx->Volume[nvol] != vol) {
			names[nvol] = ctx->Volume[nvol].Name;
			ctx->Volume[nvol].Name = "";
		}
	DirClusterList = salloc(UVFAT_FAT_BUFSIZE);
	if (DirClusterList == NULL)
		return (UVFAT_ENOMEM);
	memset(DirClusterList, 0, UVFAT_FAT_BUFSIZE);
	fat = salloc(UVFAT_FAT_BUFSIZE);
	memset(fat, 0, UVFAT_FAT_BUFSIZE);
	fat[0] = 0xfff8;
	fat[1] = 0xffff;
	if (vol->FatType == 32) {
		mask = 0x0fffffff;
		fat[0] = 0x0ffffff8;
		fat[1] = 0x0fffffff;
	} else
		mask = 0xffff;

	strcpy(dir, path);
	fd = UVFAT_OpenDir(ctx, dir);
	if (fd < 0) {
		UVFAT_CloseDir(ctx, fd);
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
		sfree(fat, UVFAT_FAT_BUFSIZE);
		sfree(DirClusterList, UVFAT_FAT_BUFSIZE);
		ctx->File[1].State = UVFAT_CLOSED;
		UVFAT_FSCK_SHOW(ctx, vol, names, nvol);
		return (fd);
	}
	root = ctx->File[fd].Stat.Cluster;
	bad = FastCheck(ctx, vol, fd, fat, root);
	UVFAT_CloseDir(ctx, fd);
	if (bad == 0) {
		for (i = 0; i < vol->Clusters + 2; i++)
			if ((fat[i] & mask) != (vol->Fat[i] & mask)) {
				if (bad == 0)
					printf("\033[31mFAT floating entry error : ");
				bad = 1;
				printf("FAT[%04x] = %04x, ", i, vol->Fat[i]);
			}
		if (bad == 0) {
			sfree(fat, UVFAT_FAT_BUFSIZE);
			sfree(DirClusterList, UVFAT_FAT_BUFSIZE);
			ctx->File[1].State = UVFAT_CLOSED;
			UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
			UVFAT_FSCK_SHOW(ctx, vol, names, nvol);
			return (error);
		}
	}

	printf("\033[0mAbort fast check and switch to full check\n\n");
	memset(fat, 0, UVFAT_FAT_BUFSIZE);
	fat[0] = 0xfff8;
	fat[1] = 0xffff;
	if (vol->FatType == 32) {
		fat[0] = 0x0ffffff8;
		fat[1] = 0x0fffffff;
		if (root != 0)
			CheckRoot(ctx, vol, fat, root);
	}
	found = 0;
	error = FullCheck(ctx, vol, path, opt, fat, &found);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
		sfree(fat, UVFAT_FAT_BUFSIZE);
		sfree(DirClusterList, UVFAT_FAT_BUFSIZE);
		ctx->File[1].State = UVFAT_CLOSED;
		UVFAT_FSCK_SHOW(ctx, vol, names, nvol);
		printf("Aborted during file system check. Possibly I/O error occurred.\n");
		return (error);
	}
	for (i = 0; i < vol->Clusters + 2; i++) {
		if ((fat[i] & mask) != (vol->Fat[i] & mask)) {
			if (found == 0)
				printf("<<< file-system check >>>\n");
			if (found < 2)
				printf("\033[31mFAT floating entry error : ");
			found = 2;
			printf("FAT[%04x] = %04x, ", i, vol->Fat[i]);
			if ((*opt & UVFAT_FSCK_REPAIR) != 0) {
				vol->Fat[i] = fat[i];
				vol->FatDirty = 1;
			}
		}
	}
	if (found == 2)
		printf("\033[0m--> removed\n");
	sfree(fat, UVFAT_FAT_BUFSIZE);
	sfree(DirClusterList, UVFAT_FAT_BUFSIZE);
	ctx->File[1].State = UVFAT_CLOSED;
	UVFAT_ReleaseVolume(ctx, vol,
	    (*opt & UVFAT_FSCK_REPAIR) != 0 ? UVFAT_WRITE : UVFAT_READ);
	UVFAT_FSCK_SHOW(ctx, vol, names, nvol);
	printf("Error is found");
	if ((*opt & UVFAT_FSCK_REPAIR) != 0)
		printf(" and repaired");
	printf(".\n");
	return (error);
}

/*
 * The volume mounted at path is formatted FAT12 or FAT16 as opt asks, its PBR dumped
 * when opt->Verbose is 1: its size in megabytes, or an error.
 */
int
UVFAT_Format(UVFAT_CONTEXT *ctx, char *path, int mode, UVFAT_FORMAT_OPT *opt)
{
	struct dkpart part;
	struct dkgeom geom;
	UVFAT_VOLUME *vol;
	UVFAT_PBR_FAT16 *pbr;
	u_int32_t bytes, sectors, clusters, csize, i, n;
	u_int16_t fatsectors, entries;
	size_t len;
	int nvol, fd, error;

	if (mode != UVFAT_FORMAT_NORMAL && mode != UVFAT_FORMAT_CLEAR)
		return (UVFAT_EFORMAT);
	len = strlen(path);
	if (len != 1) {
		if (path[len - 1] == '/')
			path[len - 1] = '\0';
	}
	vol = NULL;
	for (nvol = 0; ctx->Volume[nvol].Name != NULL && nvol < UVFAT_MAX_VOLUME; nvol++) {
		len = strlen(ctx->Volume[nvol].Name);
		if (strncmp(path, ctx->Volume[nvol].Name, len) == 0) {
			vol = &ctx->Volume[nvol];
			break;
		}
	}
	if (vol == NULL || vol->Name == NULL)
		return (UVFAT_ENOENT);
	for (fd = 0; fd < UVFAT_MAX_FILE; fd++)
		if (ctx->File[fd].State != UVFAT_CLOSED &&
		    strncmp(ctx->File[fd].Path, vol->Name, len) == 0)
			return (UVFAT_EOPEN);
	if (mode == UVFAT_FORMAT_CLEAR) {
		error = UVFAT_ClearDevice(ctx);
		if (error != 0)
			return (error);
	}
	error = UVFAT_OpenDevice(ctx, UVFAT_WRITE);
	if (error != 0)
		return (error);
	pbr = (UVFAT_PBR_FAT16 *)vol->Pbr;
	if ((*ctx->Device->f_dev->dv_ioctl)(ctx->Device, DIOCGPART, &part) != 0 ||
	    part.dp_size == 0) {
		printf("ERROR: Cannot get partition info.\n");
		return (UVFAT_EIO);
	}
	memset(&geom, 0, sizeof(geom));
	if ((*ctx->Device->f_dev->dv_ioctl)(ctx->Device, DIOCGGEOM, &geom) != 0) {
		printf("ERROR: Cannot get geometry.\n");
		return (UVFAT_EIO);
	}
	*pbr = Pbr16Template;
	pbr->ReserveSectorNum = 1;
	if (opt->BlockSize == 0)
		opt->BlockSize = UVFAT_GetBlockSize(ctx);
	if ((opt->BlockSize & (UVFAT_SECTOR_SIZE - 1)) != 0)
		opt->BlockSize = (opt->BlockSize + UVFAT_SECTOR_SIZE - 1) &
		    ~(UVFAT_SECTOR_SIZE - 1);
	if (opt->BlockSize - 1 >= UVFAT_FILE_BUFSIZE ||
	    ((opt->BlockSize - 1) & opt->BlockSize) != 0) {
		printf("ERROR: block size is illegal: %u\n", opt->BlockSize);
		return (UVFAT_EINVAL);
	}
	bytes = part.dp_size * UVFAT_SECTOR_SIZE;
	if (opt->FatNum == 0)
		opt->FatNum = 1;
	pbr->SectorsPerCluster = opt->BlockSize / UVFAT_SECTOR_SIZE;
	pbr->FATNum = opt->FatNum;
	entries = opt->BlockSize / sizeof(UVFAT_DIRENT);
	pbr->RootDirEntryLo = entries;
	pbr->RootDirEntryHi = entries >> 8;
	clusters = bytes / opt->BlockSize;
	if (opt->FatType == UVFAT_FORMAT_UVFAT16 || opt->FatType == UVFAT_FORMAT_FAT16) {
		fatsectors = UVFAT_FAT_SECTORS(clusters, 16);
		memcpy(pbr->Fat16.FileSystem, "FAT16   ", 8);
	} else {
		n = UVFAT_GetDeviceClusters(ctx, vol);
		vol->Clusters = n - 2;
		if (n > 0xff6) {
			printf("FAT type was changed to FAT16.\n");
			fatsectors = UVFAT_FAT_SECTORS(clusters, 16);
			memcpy(pbr->Fat16.FileSystem, "FAT16   ", 8);
			opt->FatType = UVFAT_FORMAT_FAT16;
		} else {
			fatsectors = UVFAT_FAT_SECTORS(clusters, 12);
			memcpy(pbr->Fat16.FileSystem, "FAT12   ", 8);
			opt->FatType = UVFAT_FORMAT_FAT12;
		}
	}
	if (fatsectors * (pbr->FATNum * UVFAT_SECTOR_SIZE) >= opt->BlockSize)
		return (UVFAT_ESECSIZE);
	switch (opt->FatType) {
	case UVFAT_FORMAT_FAT12:
	case UVFAT_FORMAT_UVFAT12:
		vol->FatType = 12;
		vol->MaxCluster = 0xff7;
		break;
	case UVFAT_FORMAT_FAT16:
	case UVFAT_FORMAT_UVFAT16:
		vol->FatType = 16;
		vol->MaxCluster = 0xfff7;
		break;
	default:
		printf("ERROR: unknown fat type is selected: %d\n", opt->FatType);
		return (UVFAT_ESECSIZE);
	}
	pbr->SectorsPerFAT = fatsectors;
	pbr->SectorsPerHead = geom.dg_sectors;
	pbr->HeadNum = geom.dg_heads;
	pbr->HiddenSectors = part.dp_start;
	vol->PbrDirty = 1;
	vol->DataStart = pbr->FATNum * pbr->SectorsPerFAT + 1;
	vol->RootSectors = (sizeof(UVFAT_DIRENT) *
	    (pbr->RootDirEntryLo + (pbr->RootDirEntryHi << 8)) + UVFAT_SECTOR_SIZE - 1) /
	    UVFAT_SECTOR_SIZE;
	n = UVFAT_GetDeviceClusters(ctx, vol);
	vol->Clusters = n - 2;
	if (n > UVFAT_MAX_CLUSTER)
		return (UVFAT_E2BIG);
	if (vol->State == 0 || vol->Removable == 1) {
		error = UVFAT_AllocateFATBuf(ctx, vol);
		if (error != 0)
			return (error);
	}
	for (i = 2; i < vol->Clusters + 2; i++)
		vol->Fat[i] = 0;
	sectors = bytes / UVFAT_SECTOR_SIZE;
	vol->FatDirty = 1;
	if (sectors < 0x10000) {
		pbr->LogicalSectorLo = sectors;
		pbr->LogicalSectorHi = sectors >> 8;
		pbr->LogicalSector2 = 0;
	} else {
		pbr->LogicalSectorLo = 0;
		pbr->LogicalSectorHi = 0;
		pbr->LogicalSector2 = sectors;
	}
	csize = UVFAT_GetClusterBytes(vol);
	for (i = 0; i < csize; i++)
		ctx->File[0].Buffer[i] = 0;
	if (opt->NoWrite == 0) {
		/* the root directory is cleared, and the FAT written */
		for (n = 0; n < vol->RootSectors / pbr->SectorsPerCluster;
		    n += pbr->SectorsPerCluster) {
			error = UVFAT_WriteSector(ctx, n + vol->DataStart, csize,
			    ctx->File[0].Buffer);
			if (error != 0)
				break;
			for (i = 0; i < csize; i++)
				ctx->File[0].Buffer[i] = 0;
		}
		if (error == 0) {
			vol->State = 2;
			error = UVFAT_WriteFAT(ctx, vol);
		}
		if (error != 0) {
			UVFAT_FreeFAT(ctx, vol);
			vol->State = 0;
			UVFAT_CloseDevice(ctx);
			return (error);
		}
	}
	if (vol->State == 0 || vol->Removable == 1)
		UVFAT_FreeFAT(ctx, vol);
	UVFAT_CloseDevice(ctx);
	if (opt->Verbose == 1) {
		printf("===== device info =====\n");
		printf("block size                %d (%d KB)\n", UVFAT_GetBlockSize(ctx),
		    UVFAT_GetBlockSize(ctx) >> 10);
		printf("total sectors             %d (%d MB)\n", part.dp_size,
		    (part.dp_size * UVFAT_SECTOR_SIZE) >> 20);
		printf("CHS heads                 %d\n", geom.dg_heads);
		printf("CHS sectors               %d\n", geom.dg_sectors);
		printf("CHS cylinders             %d\n\n", geom.dg_cylinders);
		printf("===== format info =====\n");
		printf("block size                %d (%d KB)\n", opt->BlockSize,
		    opt->BlockSize >> 10);
		printf("FAT type                  %s\n", pbr->Fat16.FileSystem);
		printf("num of FAT                %d\n\n", opt->FatNum);
		printf("===== sector map info =====\n");
		printf("num of sectors per block  %lu\n", pbr->SectorsPerCluster);
		printf("PBR offset in block       %lu\n",
		    part.dp_start % pbr->SectorsPerCluster);
		printf("num of sectors in root    %lu\n", vol->RootSectors);
		printf("num of entries in root    %lu\n", entries);
		printf("\n");
		printf("===== PBR =====\n");
		printf("Jmp                  0x%02x 0x%02x 0x%02x\n", pbr->Jmp[0], pbr->Jmp[1],
		    pbr->Jmp[2]);
		printf("Version              \"%8s\"\n", pbr->Version);
		printf("SectorSizeLo         0x%02x\n", pbr->SectorSizeLo);
		printf("SectorSizeHi         0x%02x\n", pbr->SectorSizeHi);
		printf("SectorsPerCluster    0x%02x\n", pbr->SectorsPerCluster);
		printf("ReserveSectorNum     0x%04x\n", pbr->ReserveSectorNum);
		printf("FATNum               0x%02x\n", pbr->FATNum);
		printf("RootDirEntryLo       0x%02x\n", pbr->RootDirEntryLo);
		printf("RootDirEntryHi       0x%02x\n", pbr->RootDirEntryHi);
		printf("LogicalSectorLo      0x%02x\n", pbr->LogicalSectorLo);
		printf("LogicalSectorHi      0x%02x\n", pbr->LogicalSectorHi);
		printf("MediaID              0x%02x\n", pbr->MediaID);
		printf("SectorsPerFAT        0x%04x\n", pbr->SectorsPerFAT);
		printf("SectorsPerHead       0x%04x\n", pbr->SectorsPerHead);
		printf("HeadNum              0x%04x\n", pbr->HeadNum);
		printf("HiddenSectors        0x%08lx\n", pbr->HiddenSectors);
		printf("LogicalSector2       0x%08lx\n", pbr->LogicalSector2);
		printf("DriveNum             0x%02x\n", pbr->Fat16.DriveNum);
		printf("Reserve1             0x%02x\n", pbr->Fat16.Reserve1);
		printf("ExtraBootID          0x%02x\n", pbr->Fat16.ExtraBootID);
		printf("VolumeSerial         0x%08lx\n",
		    (pbr->Fat16.VolumeSerial[0] << 24) | (pbr->Fat16.VolumeSerial[1] << 16) |
		    (pbr->Fat16.VolumeSerial[2] << 8) | pbr->Fat16.VolumeSerial[3]);
		printf("Label                \"%11s\"\n", pbr->Fat16.Label);
		printf("FileSystem           \"%8s\"\n", pbr->Fat16.FileSystem);
	}
	return (sectors >> 11);
}

/* the status of the file at path is set from stat's mode, owner and time */
int
UVFAT_SetStat(UVFAT_CONTEXT *ctx, const char *path, UVFAT_STAT *stat)
{
	u_int32_t cluster;
	UVFAT_VOLUME *vol;
	UVFAT_STAT st;
	char full[UVFAT_PATH_MAX];
	char *name;
	int error;

	if (ctx->File[0].State != UVFAT_CLOSED)
		return (UVFAT_EOPEN);
	UVFAT_GetFullPath(ctx, path, full);
	error = UVFAT_LoadVolume(ctx, full, UVFAT_WRITE);
	if (error != 0)
		return (error);
	error = UVFAT_LookupPath(ctx, full, &cluster, &vol, &st);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
		return (error);
	}
	st.Mode = stat->Mode;
	st.Type = stat->Type;
	st.Dev = stat->Dev;
	st.Uid = stat->Uid;
	st.Time = stat->Time;
	name = &full[strlen(full)];
	while (*--name != '/')
		;
	error = UVFAT_UpdateEntry(ctx, name + 1, cluster, vol, &st);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
		return (error);
	}
	return (UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE));
}

/* the status of the file at path */
int
UVFAT_GetStat(UVFAT_CONTEXT *ctx, const char *path, UVFAT_STAT *stat)
{
	u_int32_t cluster;
	UVFAT_VOLUME *vol;
	char full[UVFAT_PATH_MAX];
	int error;

	error = UVFAT_EOPEN;
	if (ctx->File[0].State == UVFAT_CLOSED) {
		UVFAT_GetFullPath(ctx, path, full);
		error = UVFAT_LoadVolume(ctx, full, UVFAT_READ);
		if (error == 0) {
			error = UVFAT_LookupPath(ctx, full, &cluster, &vol, stat);
			if (error != 0)
				UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
			else
				return (UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ));
		}
	}
	return (error);
}

/* the file at path is removed, and its clusters freed */
int
UVFAT_Remove(UVFAT_CONTEXT *ctx, const char *path)
{
	u_int32_t cluster, next, chain;
	UVFAT_VOLUME *vol;
	UVFAT_STAT st;
	char full[UVFAT_PATH_MAX];
	char name[UVFAT_PATH_MAX];
	char *p;
	u_int fd;
	int error;

	if (ctx->File[0].State != UVFAT_CLOSED)
		return (UVFAT_EOPEN);
	UVFAT_GetFullPath(ctx, path, full);
	error = UVFAT_LoadVolume(ctx, full, UVFAT_WRITE);
	if (error != 0)
		return (error);
	for (fd = 1; fd < UVFAT_MAX_FILE; fd++)
		if (strcmp(full, ctx->File[fd].Path) == 0 &&
		    ctx->File[fd].State != UVFAT_CLOSED)
			return (UVFAT_EOPEN);
	error = UVFAT_LookupPath(ctx, full, &cluster, &vol, &st);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (error);
	}
	if (st.Type == UVFAT_TYPE_DIR) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (UVFAT_ETYPE);
	}
	p = &full[strlen(full)];
	while (*--p != '/')
		;
	strcpy(name, p + 1);
	error = UVFAT_DeleteEntry(ctx, name, cluster, vol, &chain);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (error);
	}
	while (chain < vol->Clusters + 2) {
		next = vol->Fat[chain];
		vol->Fat[chain] = 0;
		vol->FatDirty = 1;
		chain = next;
	}
	return (UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE));
}

/* the file at from is renamed to, which is removed first if it is a file */
int
UVFAT_Rename(UVFAT_CONTEXT *ctx, const char *from, const char *to)
{
	u_int32_t fromcluster, tocluster, chain;
	UVFAT_VOLUME *fromvol, *tovol;
	UVFAT_STAT fromst, tost;
	char fromfull[UVFAT_PATH_MAX];
	char tofull[UVFAT_PATH_MAX];
	char fromname[UVFAT_PATH_MAX];
	char toname[UVFAT_PATH_MAX];
	char *p;
	int error;

	if (ctx->File[0].State != UVFAT_CLOSED)
		return (UVFAT_EOPEN);
	UVFAT_GetFullPath(ctx, from, fromfull);
	UVFAT_GetFullPath(ctx, to, tofull);
	if (strcmp(fromfull, tofull) == 0)
		return (UVFAT_EEXIST);
	error = UVFAT_GetStat(ctx, tofull, &tost);
	if (error != 0) {
		if (error != UVFAT_ENOENT)
			return (error);
	} else {
		if (tost.Type == UVFAT_TYPE_DIR)
			return (UVFAT_ETYPE);
		error = UVFAT_Remove(ctx, tofull);
		if (error != 0)
			return (error);
	}
	error = UVFAT_LoadVolume(ctx, fromfull, UVFAT_WRITE);
	if (error != 0)
		return (error);
	if (UVFAT_LookupPath(ctx, fromfull, &fromcluster, &fromvol, &fromst) != 0) {
		UVFAT_ReleaseVolume(ctx, fromvol, UVFAT_READ);
		return (UVFAT_ENOENT);
	}
	error = UVFAT_LoadVolume(ctx, tofull, UVFAT_WRITE);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, fromvol, UVFAT_READ);
		return (error);
	}
	error = UVFAT_LookupPath(ctx, tofull, &tocluster, &tovol, &tost);
	if (error != UVFAT_ENOENT) {
		UVFAT_ReleaseVolume(ctx, fromvol, UVFAT_READ);
		UVFAT_ReleaseVolume(ctx, tovol, UVFAT_READ);
		return (error);
	}
	if (fromvol != tovol) {
		UVFAT_ReleaseVolume(ctx, fromvol, UVFAT_READ);
		UVFAT_ReleaseVolume(ctx, tovol, UVFAT_READ);
		return (UVFAT_EPATH);
	}
	p = &fromfull[strlen(fromfull)];
	while (*--p != '/')
		;
	strcpy(fromname, p + 1);
	fromst.Mode |= 01000;
	error = UVFAT_UpdateEntry(ctx, fromname, fromcluster, fromvol, &fromst);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, fromvol, UVFAT_WRITE);
		return (error);
	}
	p = &tofull[strlen(tofull)];
	while (*--p != '/')
		;
	strcpy(toname, p + 1);
	fromst.Mode &= ~01000;
	error = UVFAT_CreateEntry(ctx, toname, tocluster, tovol, &fromst);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, tovol, UVFAT_WRITE);
		return (error);
	}
	error = UVFAT_DeleteEntry(ctx, fromname, fromcluster, fromvol, &chain);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, fromvol, UVFAT_WRITE);
		return (error);
	}
	return (UVFAT_ReleaseVolume(ctx, fromvol, UVFAT_WRITE));
}

/* a directory entry for a directory's `.' (dots 1) or `..' (dots 2), at cluster */
#define	UVFAT_DOT_ENTRY(ctx, dirent, dots, time, vol, cluster) do {		\
	int i_;									\
										\
	for (i_ = 0; i_ < 8; i_++)						\
		(dirent)->Name[i_] = ' ';					\
	(dirent)->Name[0] = '.';						\
	if ((dots) == 2)							\
		(dirent)->Name[1] = '.';					\
	for (i_ = 0; i_ < 3; i_++)						\
		(dirent)->Ext[i_] = ' ';					\
	(dirent)->Attr = UVFAT_ATTR_DIR;					\
	(dirent)->WrtTime = UVFAT_PackTime(ctx, time);				\
	(dirent)->WrtDate = UVFAT_PackDate(ctx, time);				\
	(dirent)->CrtTime = UVFAT_PackTime(ctx, time);				\
	(dirent)->CrtDate = UVFAT_PackDate(ctx, time);				\
	(dirent)->AccDate = UVFAT_PackDate(ctx, time);				\
	(dirent)->Cluster = (cluster);						\
	if ((vol)->FatType == 32)						\
		(dirent)->ClusterHi = (cluster) >> 16;				\
} while (0)

/* a directory is made at path, with its `.' and `..' */
int
UVFAT_MakeDir(UVFAT_CONTEXT *ctx, const char *path)
{
	u_int32_t dircluster, cluster, size, i;
	UVFAT_VOLUME *vol;
	UVFAT_STAT st;
	UVFAT_DIRENT *dirent;
	char full[UVFAT_PATH_MAX];
	char name[UVFAT_PATH_MAX];
	char *p;
	int error;

	if (ctx->File[0].State != UVFAT_CLOSED)
		return (UVFAT_EOPEN);
	UVFAT_GetFullPath(ctx, path, full);
	error = UVFAT_LoadVolume(ctx, full, UVFAT_WRITE);
	if (error != 0)
		return (error);
	error = UVFAT_LookupPath(ctx, full, &dircluster, &vol, &st);
	if (error == 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (UVFAT_EEXIST);
	}
	if (vol->Name == NULL)
		return (UVFAT_EPATH);
	if (error != UVFAT_ENOENT) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (error);
	}
	p = &full[strlen(full)];
	while (*--p != '/')
		;
	strcpy(name, p + 1);
	st.Mode = 0777;
	st.Type = UVFAT_TYPE_DIR;
	st.Uid = 0;
	UVFAT_GetTime(ctx, &st.Time);
	st.Size = 0;
	cluster = UVFAT_GetFreeCluster(ctx, vol);
	if (cluster >= vol->MaxCluster) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (UVFAT_ENOSPC);
	}
	vol->Fat[cluster] = UVFAT_EOC;
	vol->FatDirty = 1;
	st.Cluster = cluster;
	error = UVFAT_CreateEntry(ctx, name, dircluster, vol, &st);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (error);
	}
	size = UVFAT_GetClusterBytes(vol);
	for (i = 0; i < size; i++)
		ctx->File[0].Buffer[i] = 0;
	dirent = (UVFAT_DIRENT *)ctx->File[0].Buffer;
	UVFAT_DOT_ENTRY(ctx, dirent, 1, &st.Time, vol, cluster);
	dirent++;
	UVFAT_DOT_ENTRY(ctx, dirent, 2, &st.Time, vol, dircluster);
	error = UVFAT_WriteCluster(ctx, cluster, vol, ctx->File[0].Buffer);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (error);
	}
	return (UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE));
}

/* the empty directory at path is removed */
int
UVFAT_RemoveDir(UVFAT_CONTEXT *ctx, const char *path)
{
	u_int32_t cluster, next, chain;
	UVFAT_VOLUME *vol;
	UVFAT_STAT st;
	UVFAT_DIRENT dirent;
	char sfn[16];
	char full[UVFAT_PATH_MAX];
	char name[UVFAT_PATH_MAX];
	char *p;
	u_int fd;
	int error;

	if (ctx->File[0].State != UVFAT_CLOSED)
		return (UVFAT_EOPEN);
	UVFAT_GetFullPath(ctx, path, full);
	error = UVFAT_LoadVolume(ctx, full, UVFAT_WRITE);
	if (error != 0)
		return (error);
	for (fd = 1; fd < UVFAT_MAX_FILE; fd++)
		if (strncmp(full, ctx->File[fd].Path, strlen(full)) == 0 &&
		    ctx->File[fd].State != UVFAT_CLOSED)
			return (UVFAT_EOPEN);
	if (UVFAT_LookupPath(ctx, full, &cluster, &vol, &st) != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (UVFAT_ENOENT);
	}
	if (vol->Name == NULL)
		return (UVFAT_EPATH);
	if (st.Type != UVFAT_TYPE_DIR) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (UVFAT_ETYPE);
	}
	UVFAT_StartDir(ctx, 0, st.Cluster, vol);
	for (;;) {
		error = UVFAT_ReadDirEntry(ctx, 0, &dirent, NULL);
		if (error != 0) {
			UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
			if (error == UVFAT_ECHAIN)
				return (UVFAT_ENOENT);
			return (error);
		}
		if (dirent.Name[0] == '\0')
			break;
		if (dirent.Name[0] == UVFAT_DELETED)
			continue;
		UVFAT_GetShortName(ctx, dirent.Name, sfn);
		if (strcmp(sfn, ".") != 0 && strcmp(sfn, "..") != 0) {
			UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
			return (UVFAT_ENOTEMPTY);
		}
	}
	p = &full[strlen(full)];
	while (*--p != '/')
		;
	strcpy(name, p + 1);
	error = UVFAT_DeleteEntry(ctx, name, cluster, vol, &chain);
	if (error != 0) {
		UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE);
		return (error);
	}
	while (chain < vol->Clusters + 2) {
		next = vol->Fat[chain];
		vol->Fat[chain] = 0;
		vol->FatDirty = 1;
		chain = next;
	}
	return (UVFAT_ReleaseVolume(ctx, vol, UVFAT_WRITE));
}
