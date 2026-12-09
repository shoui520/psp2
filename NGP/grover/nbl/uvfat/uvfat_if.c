#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "uvfat.h"

/*
 * UVFAT: a FAT12, FAT16 and FAT32 file system with long names, that keeps a Unix file's
 * mode, type, owner and device number in its directory entry. Its volumes are the
 * partitions of one device, each mounted at a path; its files are the context's three
 * handles, of which the first is the library's own for walking directories.
 */

/* a short name's ~N character */
#define	UVFAT_DIGIT(n)	((n) <= 9 ? '0' + (n) : (n) <= 35 ? 'A' + (n) - 10 : 'a' + (n) - 36)

/*
 * A long name entry's 13 characters (their low bytes) into its row of lfn; nlfn is the
 * name's count of entries, from its last.
 */
#define	UVFAT_GET_LFN(lfn, ent, nlfn) do {					\
	int row, k;								\
										\
	row = ((ent)->Ord & 0x0f) - 1;						\
	if (((ent)->Ord & UVFAT_LFN_LAST) != 0)					\
		(nlfn) = row + 1;						\
	for (k = 0; k < 5; k++)						\
		(lfn)[row][k] = (ent)->Name1[k * 2];				\
	for (k = 0; k < 6; k++)						\
		(lfn)[row][5 + k] = (ent)->Name2[k * 2];			\
	(lfn)[row][11] = (ent)->Name3[0];					\
	(lfn)[row][12] = (ent)->Name3[2];					\
	(lfn)[row][13] = '\0';							\
} while (0)

/*
 * The cluster after `cluster' in vol's FAT, or UVFAT_EOC. Clusters 0 and 1 are the
 * FAT12 and FAT16 root directory's, counted in clusters from its first sector.
 */
u_int32_t
UVFAT_GetNextCluster(UVFAT_CONTEXT *ctx, u_int32_t cluster, UVFAT_VOLUME *vol)
{
	u_int32_t next = cluster + 1;
	int spc;

	if (cluster <= 1) {
		spc = vol->Pbr->SectorsPerCluster;
		if (next >= (vol->RootSectors + spc - 1) / spc)
			return (UVFAT_EOC);
		return (next);
	}
	if (cluster >= vol->Clusters + 2)
		return (UVFAT_EOC);
	return (vol->Fat[cluster]);
}

/* the first free cluster of vol, or UVFAT_EOC */
u_int32_t
UVFAT_GetFreeCluster(UVFAT_CONTEXT *ctx, UVFAT_VOLUME *vol)
{
	u_int32_t cluster;

	for (cluster = 2; cluster < vol->Clusters + 2; cluster++)
		if (vol->Fat[cluster] == 0)
			return (cluster);
	return (UVFAT_EOC);
}

/* a short name ("README  TXT") as a file name ("readme.txt") */
void
UVFAT_GetShortName(UVFAT_CONTEXT *ctx, const u_int8_t *sfn, char *name)
{
	char *p = name;
	char c;
	int i;

	for (i = 0; i < 8; i++)
		if (sfn[i] != ' ')
			*p++ = sfn[i];
	if (sfn[8] != ' ')
		*p++ = '.';
	if (sfn[8] != ' ')
		*p++ = sfn[8];
	if (sfn[9] != ' ')
		*p++ = sfn[9];
	if (sfn[10] != ' ')
		*p++ = sfn[10];
	*p = '\0';
	for (; (c = *name) != '\0'; name++)
		if (c >= 'A' && c <= 'Z')
			*name = c | 0x20;
}

/*
 * A file name's short name, its n'th "~N" if it is too long; the short name's checksum
 * if the name needs long name entries, -1 if the short name holds it.
 */
int
UVFAT_MakeShortName(UVFAT_CONTEXT *ctx, const char *name, u_int8_t *sfn, u_int n)
{
	int lossy;
	int i, j;
	u_int8_t sum;

	for (i = 0;; i++) {
		if (name[i] == '\0' || name[i] == '.') {
			for (j = i; j < 8; j++)
				sfn[j] = ' ';
			lossy = 0;
			break;
		}
		if (i == 8) {
			sfn[6] = '~';
			sfn[7] = UVFAT_DIGIT(n);
			lossy = 1;
			break;
		}
		sfn[i] = name[i];
	}
	while (name[i] != '.' && name[i] != '\0')
		i++;
	if (name[i] != '\0')
		i++;
	for (j = 0; j < 3 && name[i + j] != '\0'; j++)
		sfn[8 + j] = name[i + j];
	if (name[i + j] != '\0') {
		sfn[9] = '~';
		sfn[10] = UVFAT_DIGIT(n);
		lossy = 1;
	} else
		for (; j < 3; j++)
			sfn[8 + j] = ' ';
	for (i = 0; i < 11; i++)
		if (sfn[i] >= 'A' && sfn[i] <= 'Z')
			lossy = 1;
	for (i = 0; i < 11; i++)
		if (sfn[i] >= 'a' && sfn[i] <= 'z')
			sfn[i] &= ~0x20;
	if (!lossy)
		return (-1);
	sum = 0;
	for (i = 0; i < 11; i++)
		sum = ((sum >> 1) | (sum << 7)) + sfn[i];
	return (sum);
}

/* file fd walks the directory at `cluster' of vol from its start */
int
UVFAT_StartDir(UVFAT_CONTEXT *ctx, u_int fd, u_int32_t cluster, UVFAT_VOLUME *vol)
{

	ctx->File[fd].DirCluster = cluster;
	ctx->File[fd].BufIndex = UVFAT_EOC;
	ctx->File[fd].Position = 0;
	ctx->File[fd].BufDirty = 0;
	ctx->File[fd].Volume = vol;
	ctx->File[fd].BufCluster = 0;
	return (0);
}

/* file fd's directory walk goes back an entry */
int
UVFAT_BackDir(UVFAT_CONTEXT *ctx, u_int fd)
{

	if (ctx->File[fd].Position >= sizeof(UVFAT_DIRENT))
		ctx->File[fd].Position -= sizeof(UVFAT_DIRENT);
	return (0);
}

/*
 * `path' as an absolute path without "." and ".." and without a trailing '/', in buf;
 * a relative path is the current directory's.
 */
int
UVFAT_GetFullPath(UVFAT_CONTEXT *ctx, const char *path, char *buf)
{
	char full[UVFAT_PATH_MAX];
	char *last, *start;
	int n;
	size_t i, len;

	if (path[0] == '/')
		strcpy(full, path);
	else {
		strcpy(full, ctx->Cwd);
		if (full[strlen(full) - 1] != '/')
			strcat(full, "/");
		strcat(full, path);
	}
	for (;;) {
		last = full;
		start = full;
		len = strlen(full);
		n = 0;
		for (i = 0; i != len; i++) {
			n++;
			if (full[i] == '/') {
				last = start;
				start = &full[i];
				n = 0;
			} else if (n == 1 && full[i] == '.') {
				if (full[i + 1] == '.' &&
				    (full[i + 2] == '/' || full[i + 2] == '\0')) {
					strcpy(last, &full[i + 2]);
					break;
				}
				if (full[i + 1] == '/' || full[i + 1] == '\0') {
					strcpy(start, &full[i + 1]);
					break;
				}
			}
		}
		if (i == len)
			break;
	}
	if (full[0] == '\0')
		strcpy(full, "/");
	len = strlen(full);
	if (len != 1 && full[len - 1] == '/')
		full[len - 1] = '\0';
	strcpy(buf, full);
	return (0);
}

/* file fd's directory cluster is written back if it was changed */
int
UVFAT_FlushDir(UVFAT_CONTEXT *ctx, u_int fd)
{
	int error = ctx->File[fd].BufDirty;

	if (error != 0) {
		error = UVFAT_WriteCluster(ctx, ctx->File[fd].BufCluster, ctx->File[fd].Volume,
		    ctx->File[fd].Buffer);
		if (error == 0)
			ctx->File[fd].BufDirty = 0;
	}
	return (error);
}

/*
 * File fd's directory walk writes an entry: the short name entry `dirent', else the long
 * name entry `lfnent', else a cleared entry; the directory grows by a cluster at its end.
 */
int
UVFAT_WriteDirEntry(UVFAT_CONTEXT *ctx, u_int fd, const UVFAT_DIRENT *dirent,
    const UVFAT_LFNENT *lfnent)
{
	u_int32_t csize, position;
	u_int32_t cluster, next;
	u_int32_t i, j, offset;
	UVFAT_VOLUME *vol;
	const u_int8_t *src;
	int error;

	csize = UVFAT_GetClusterBytes(ctx->File[fd].Volume);
	position = ctx->File[fd].Position;
	if (position / csize != ctx->File[fd].BufIndex) {
		if (ctx->File[fd].BufDirty != 0) {
			error = UVFAT_WriteCluster(ctx, ctx->File[fd].BufCluster,
			    ctx->File[fd].Volume, ctx->File[fd].Buffer);
			if (error != 0)
				return (error);
			ctx->File[fd].BufDirty = 0;
		}
		cluster = ctx->File[fd].DirCluster;
		for (i = 0; i < ctx->File[fd].Position / csize; i++) {
			vol = ctx->File[fd].Volume;
			next = UVFAT_GetNextCluster(ctx, cluster, vol);
			if (next >= vol->MaxCluster) {
				next = UVFAT_GetFreeCluster(ctx, vol);
				if (next >= ctx->File[fd].Volume->MaxCluster)
					return (UVFAT_ENOSPC);
				ctx->File[fd].Volume->Fat[cluster] = next;
				ctx->File[fd].Volume->FatDirty = 1;
				ctx->File[fd].Volume->Fat[next] = UVFAT_EOC;
			}
			cluster = next;
		}
		error = UVFAT_ReadCluster(ctx, cluster, ctx->File[fd].Volume,
		    ctx->File[fd].Buffer);
		if (error != 0)
			return (error);
		ctx->File[fd].BufIndex = i;
		ctx->File[fd].BufCluster = cluster;
	}
	offset = position % csize;
	if (dirent != NULL) {
		src = (const u_int8_t *)dirent;
		for (j = 0; j < sizeof(*dirent); j++)
			ctx->File[fd].Buffer[offset++] = src[j];
	} else if (lfnent != NULL) {
		src = (const u_int8_t *)lfnent;
		for (j = 0; j < sizeof(*lfnent); j++)
			ctx->File[fd].Buffer[offset++] = src[j];
	} else
		for (j = 0; j < sizeof(UVFAT_DIRENT); j++)
			ctx->File[fd].Buffer[offset++] = 0;
	ctx->File[fd].BufDirty = 1;
	ctx->File[fd].Position += sizeof(UVFAT_DIRENT);
	return (0);
}

/*
 * File fd's directory walk reads the next entry, as a short name entry and as a long
 * name entry; UVFAT_ECHAIN past the directory's last cluster.
 */
int
UVFAT_ReadDirEntry(UVFAT_CONTEXT *ctx, u_int fd, UVFAT_DIRENT *dirent, UVFAT_LFNENT *lfnent)
{
	u_int32_t csize, count;
	u_int32_t cluster;
	u_int32_t i, j, offset;
	UVFAT_VOLUME *vol;
	u_int8_t *dst;
	int error;

	csize = UVFAT_GetClusterBytes(ctx->File[fd].Volume);
	if (ctx->File[fd].Position / csize != ctx->File[fd].BufIndex) {
		if (ctx->File[fd].BufDirty != 0) {
			error = UVFAT_WriteCluster(ctx, ctx->File[fd].BufCluster,
			    ctx->File[fd].Volume, ctx->File[fd].Buffer);
			if (error != 0)
				return (error);
			ctx->File[fd].BufDirty = 0;
		}
		count = ctx->File[fd].Position / csize;
		cluster = ctx->File[fd].DirCluster;
		i = 0;
		while (i != count) {
			vol = ctx->File[fd].Volume;
			i++;
			cluster = UVFAT_GetNextCluster(ctx, cluster, vol);
			if (cluster >= vol->MaxCluster)
				return (UVFAT_ECHAIN);
		}
		error = UVFAT_ReadCluster(ctx, cluster, ctx->File[fd].Volume,
		    ctx->File[fd].Buffer);
		if (error != 0)
			return (error);
		ctx->File[fd].BufIndex = i;
		ctx->File[fd].BufCluster = cluster;
	}
	offset = ctx->File[fd].Position % csize;
	if (dirent != NULL) {
		dst = (u_int8_t *)dirent;
		for (j = 0; j < sizeof(*dirent); j++)
			dst[j] = ctx->File[fd].Buffer[offset + j];
	}
	if (lfnent != NULL) {
		dst = (u_int8_t *)lfnent;
		for (j = 0; j < sizeof(*lfnent); j++)
			dst[j] = ctx->File[fd].Buffer[offset + j];
	}
	ctx->File[fd].Position += sizeof(UVFAT_DIRENT);
	return (0);
}

/*
 * The entry `name' (a short or a long name, in any case) of the directory at `cluster'
 * of vol, in stat; UVFAT_ENOENT if it has none.
 */
int
UVFAT_LookupDir(UVFAT_CONTEXT *ctx, const char *name, u_int32_t cluster, UVFAT_VOLUME *vol,
    UVFAT_STAT *stat)
{
	char sfn[16];
	UVFAT_DIRENT dirent;
	UVFAT_LFNENT lfnent;
	char target[UVFAT_PATH_MAX];
	char lfn[16][16];
	char lname[UVFAT_PATH_MAX];
	u_int i;
	int nlfn, n;
	int error;

	strcpy(target, name);
	for (i = 0; i < strlen(target); i++)
		if (target[i] >= 'A' && target[i] <= 'Z')
			target[i] |= 0x20;
	UVFAT_StartDir(ctx, 0, cluster, vol);
	for (;;) {
		nlfn = 0;
		for (;;) {
			error = UVFAT_ReadDirEntry(ctx, 0, &dirent, &lfnent);
			if (error != 0) {
				if (error != UVFAT_ECHAIN)
					return (error);
				return (UVFAT_ENOENT);
			}
			if (lfnent.Ord == 0)
				return (UVFAT_ENOENT);
			if (lfnent.Ord == UVFAT_DELETED)
				continue;
			if (lfnent.Attr == UVFAT_ATTR_LFN) {
				UVFAT_GET_LFN(lfn, &lfnent, nlfn);
				continue;
			}
			if (lfnent.Ord > 0x1f)
				break;
		}
		UVFAT_GetShortName(ctx, dirent.Name, sfn);
		lname[0] = '\0';
		for (n = 0; n < nlfn; n++)
			strcat(lname, lfn[n]);
		for (i = 0; i < strlen(lname); i++)
			if (lname[i] >= 'A' && lname[i] <= 'Z')
				lname[i] |= 0x20;
		if (strcmp(sfn, target) == 0 || strcmp(lname, target) == 0)
			break;
	}
	UVFAT_GetEntryStat(ctx, &dirent, stat, vol);
	UVFAT_UnpackTime(ctx, &stat->Time, dirent.WrtDate, dirent.WrtTime);
	stat->Cluster = dirent.Cluster;
	stat->Size = dirent.Size;
	if (vol->FatType == 32)
		stat->Cluster = dirent.Cluster | (dirent.ClusterHi << 16);
	return (error);
}

/*
 * The volume of the absolute path `path', the first cluster of its directory and its
 * status; the root directory's cluster is UVFAT_ROOT.
 */
int
UVFAT_LookupPath(UVFAT_CONTEXT *ctx, const char *path, u_int32_t *cluster,
    UVFAT_VOLUME **vol, UVFAT_STAT *stat)
{
	char elem[UVFAT_PATH_MAX];
	const char *p;
	char *q;
	int len, best;
	int i, more;
	int error;

	if (path[0] != '/')
		return (UVFAT_EPATH);
	best = 0;
	for (i = 0; ctx->Volume[i].Name != NULL && i < UVFAT_MAX_VOLUME; i++) {
		len = strlen(ctx->Volume[i].Name);
		if (strncmp(path, ctx->Volume[i].Name, len) == 0) {
			if (len > best) {
				best = len;
				*vol = &ctx->Volume[i];
			}
		}
	}
	if (best == 0 || (*vol)->State == 0 || (*vol)->Name == NULL)
		return (UVFAT_ENOENT);
	p = &path[best];
	len = strlen(p);
	if (len <= 1) {
		*cluster = UVFAT_ROOT;
		stat->Mode = 0777;
		stat->Type = UVFAT_TYPE_DIR;
		stat->Uid = 0;
		UVFAT_GetDefaultTime(ctx, &stat->Time);
		stat->Size = 0;
		if ((*vol)->FatType == 32)
			stat->Cluster = (*vol)->Pbr->Ext.Fat32.RootCluster;
		else
			stat->Cluster = 0;
		return (0);
	}
	if (p[len - 1] == '/')
		return (UVFAT_EPATH);
	p++;
	for (*cluster = 0;; *cluster = stat->Cluster) {
		for (q = elem; *p != '\0' && *p != '/'; p++)
			*q++ = *p;
		*q = '\0';
		if (*p == '/') {
			error = UVFAT_LookupDir(ctx, elem, *cluster, *vol, stat);
			if (error == UVFAT_ENOENT)
				return (UVFAT_EPATH);
			p++;
			more = 1;
		} else {
			error = UVFAT_LookupDir(ctx, elem, *cluster, *vol, stat);
			more = 0;
		}
		if (error != 0 || !more)
			break;
		if (stat->Type != UVFAT_TYPE_DIR)
			return (UVFAT_ETYPE);
	}
	return (error);
}

/*
 * A long name entry's characters from name[c]: the name's, its terminator, then 0xffff;
 * UCS-2, of which UVFAT keeps the low byte.
 */
#define	UVFAT_LFN_CHAR(p, name, c) do {						\
	if ((c) <= strlen(name)) {						\
		(p)[0] = (name)[c];						\
		(p)[1] = 0;							\
	} else {								\
		(p)[1] = 0xff;							\
		(p)[0] = 0xff;							\
	}									\
} while (0)

/*
 * Makes the entry `name' with stat in the directory at `cluster' of vol, with the long
 * name entries it needs, in the first run of free entries long enough or at its end.
 */
int
UVFAT_CreateEntry(UVFAT_CONTEXT *ctx, const char *name, u_int32_t cluster, UVFAT_VOLUME *vol,
    UVFAT_STAT *stat)
{
	u_int8_t sfn[12];
	char name1[16], name2[16];
	UVFAT_DIRENT newent;
	UVFAT_DIRENT dirent;
	UVFAT_LFNENT lfnent;
	size_t len;
	int sum, n, need, count, atend, last;
	u_int i, c;
	int error;

	sum = UVFAT_MakeShortName(ctx, name, sfn, 1);
	len = strlen(name);
	if (sum < 0)
		need = 1;
	else {
		UVFAT_StartDir(ctx, 0, cluster, vol);
		n = 1;
		for (;;) {
			error = UVFAT_ReadDirEntry(ctx, 0, &dirent, &lfnent);
			if (error != 0) {
				if (error == UVFAT_ECHAIN)
					return (UVFAT_ENOENT);
				return (error);
			}
			if (lfnent.Ord == 0)
				break;
			if (lfnent.Ord != UVFAT_DELETED && lfnent.Attr != UVFAT_ATTR_LFN &&
			    lfnent.Ord > 0x1f) {
				UVFAT_GetShortName(ctx, dirent.Name, name1);
				UVFAT_GetShortName(ctx, sfn, name2);
				if (strcmp(name1, name2) == 0)
					sum = UVFAT_MakeShortName(ctx, name, sfn, ++n);
			}
		}
		need = len / UVFAT_LFN_CHARS + 2;
	}
	UVFAT_StartDir(ctx, 0, cluster, vol);
	count = 0;
	for (;;) {
		error = UVFAT_ReadDirEntry(ctx, 0, NULL, &lfnent);
		if (error != 0) {
			if (error == UVFAT_ECHAIN)
				return (UVFAT_ENOENT);
			return (error);
		}
		if (lfnent.Ord == 0) {
			count++;
			atend = 1;
			break;
		}
		count++;
		if (lfnent.Ord != UVFAT_DELETED)
			count = 0;
		else if (count >= need) {
			atend = 0;
			break;
		}
	}
	for (i = 0; i < count; i++)
		UVFAT_BackDir(ctx, 0);
	last = UVFAT_LFN_LAST;
	for (n = need - 1; n > 0; n--) {
		lfnent.Ord = n | last;
		lfnent.Attr = UVFAT_ATTR_LFN;
		lfnent.Cluster = 0;
		lfnent.Type = 0;
		lfnent.Checksum = sum;
		c = (n - 1) * UVFAT_LFN_CHARS;
		for (i = 0; i < sizeof(lfnent.Name1); i += 2, c++)
			UVFAT_LFN_CHAR(&lfnent.Name1[i], name, c);
		for (i = 0; i < sizeof(lfnent.Name2); i += 2, c++)
			UVFAT_LFN_CHAR(&lfnent.Name2[i], name, c);
		for (i = 0; i < sizeof(lfnent.Name3); i += 2, c++)
			UVFAT_LFN_CHAR(&lfnent.Name3[i], name, c);
		error = UVFAT_WriteDirEntry(ctx, 0, NULL, &lfnent);
		if (error != 0)
			return (error);
		last = 0;
	}
	for (i = 0; i < sizeof(newent.Name); i++)
		newent.Name[i] = sfn[i];
	for (i = 0; i < sizeof(newent.Ext); i++)
		newent.Ext[i] = sfn[8 + i];
	newent.NTRes = 0;
	newent.CrtDate = UVFAT_PackDate(ctx, &stat->Time);
	newent.CrtTime = UVFAT_PackTime(ctx, &stat->Time);
	newent.AccDate = UVFAT_PackDate(ctx, &stat->Time);
	newent.ClusterHi = 0;
	UVFAT_SetEntryStat(ctx, stat, &newent, vol);
	newent.WrtDate = UVFAT_PackDate(ctx, &stat->Time);
	newent.WrtTime = UVFAT_PackTime(ctx, &stat->Time);
	newent.Cluster = stat->Cluster;
	if (vol->FatType == 32)
		newent.ClusterHi = stat->Cluster >> 16;
	newent.Size = stat->Size;
	error = UVFAT_WriteDirEntry(ctx, 0, &newent, NULL);
	if (error != 0)
		return (error);
	if (atend > 0) {
		error = UVFAT_WriteDirEntry(ctx, 0, NULL, NULL);
		if (error != 0)
			return (error);
	}
	return (UVFAT_FlushDir(ctx, 0));
}

/* The entry `name' of the directory at `cluster' of vol takes stat */
int
UVFAT_UpdateEntry(UVFAT_CONTEXT *ctx, const char *name, u_int32_t cluster, UVFAT_VOLUME *vol,
    UVFAT_STAT *stat)
{
	char sfn[16];
	UVFAT_DIRENT dirent;
	UVFAT_LFNENT lfnent;
	char target[UVFAT_PATH_MAX];
	char lfn[16][16];
	char lname[UVFAT_PATH_MAX];
	u_int i;
	int nlfn, n;
	int error;

	strcpy(target, name);
	for (i = 0; i < strlen(target); i++)
		if (target[i] >= 'A' && target[i] <= 'Z')
			target[i] |= 0x20;
	UVFAT_StartDir(ctx, 0, cluster, vol);
	for (;;) {
		nlfn = 0;
		for (;;) {
			error = UVFAT_ReadDirEntry(ctx, 0, &dirent, &lfnent);
			if (error != 0) {
				if (error != UVFAT_ECHAIN)
					return (error);
				return (UVFAT_ENOENT);
			}
			if (lfnent.Ord == 0)
				return (UVFAT_ENOENT);
			if (lfnent.Ord == UVFAT_DELETED)
				continue;
			if (lfnent.Attr == UVFAT_ATTR_LFN) {
				UVFAT_GET_LFN(lfn, &lfnent, nlfn);
				continue;
			}
			if (lfnent.Ord > 0x1f)
				break;
		}
		UVFAT_GetShortName(ctx, dirent.Name, sfn);
		lname[0] = '\0';
		for (n = 0; n < nlfn; n++)
			strcat(lname, lfn[n]);
		for (i = 0; i < strlen(lname); i++)
			if (lname[i] >= 'A' && lname[i] <= 'Z')
				lname[i] |= 0x20;
		if (strcmp(sfn, target) == 0 || strcmp(lname, target) == 0)
			break;
	}
	UVFAT_BackDir(ctx, 0);
	dirent.CrtDate = UVFAT_PackDate(ctx, &stat->Time);
	dirent.CrtTime = UVFAT_PackTime(ctx, &stat->Time);
	dirent.AccDate = UVFAT_PackDate(ctx, &stat->Time);
	dirent.WrtDate = UVFAT_PackDate(ctx, &stat->Time);
	dirent.WrtTime = UVFAT_PackTime(ctx, &stat->Time);
	dirent.ClusterHi = 0;
	dirent.Cluster = stat->Cluster;
	if (vol->FatType == 32)
		dirent.ClusterHi = stat->Cluster >> 16;
	dirent.Size = stat->Size;
	UVFAT_SetEntryStat(ctx, stat, &dirent, vol);
	error = UVFAT_WriteDirEntry(ctx, 0, &dirent, NULL);
	if (error != 0)
		return (error);
	return (UVFAT_FlushDir(ctx, 0));
}

/*
 * Deletes the entry `name' of the directory at `cluster' of vol and its long name
 * entries; its first cluster in *first.
 */
int
UVFAT_DeleteEntry(UVFAT_CONTEXT *ctx, const char *name, u_int32_t cluster, UVFAT_VOLUME *vol,
    u_int32_t *first)
{
	char sfn[16];
	UVFAT_DIRENT dirent;
	UVFAT_LFNENT lfnent;
	char target[UVFAT_PATH_MAX];
	char lfn[16][16];
	char lname[UVFAT_PATH_MAX];
	u_int i;
	int nlfn, n;
	u_int8_t ord;
	int error;

	strcpy(target, name);
	for (i = 0; i < strlen(target); i++)
		if (target[i] >= 'A' && target[i] <= 'Z')
			target[i] |= 0x20;
	UVFAT_StartDir(ctx, 0, cluster, vol);
	for (;;) {
		nlfn = 0;
		for (;;) {
			error = UVFAT_ReadDirEntry(ctx, 0, &dirent, &lfnent);
			if (error != 0) {
				if (error != UVFAT_ECHAIN)
					return (error);
				return (UVFAT_ENOENT);
			}
			if (lfnent.Ord == 0)
				return (UVFAT_ENOENT);
			if (lfnent.Ord == UVFAT_DELETED)
				continue;
			if (lfnent.Attr == UVFAT_ATTR_LFN) {
				UVFAT_GET_LFN(lfn, &lfnent, nlfn);
				continue;
			}
			if (lfnent.Ord > 0x1f)
				break;
		}
		UVFAT_GetShortName(ctx, dirent.Name, sfn);
		lname[0] = '\0';
		for (n = 0; n < nlfn; n++)
			strcat(lname, lfn[n]);
		for (i = 0; i < strlen(lname); i++)
			if (lname[i] >= 'A' && lname[i] <= 'Z')
				lname[i] |= 0x20;
		if (strcmp(sfn, target) == 0 || strcmp(lname, target) == 0)
			break;
	}
	*first = dirent.Cluster;
	if (vol->FatType == 32)
		*first = dirent.Cluster | (dirent.ClusterHi << 16);
	dirent.Name[0] = UVFAT_DELETED;
	UVFAT_BackDir(ctx, 0);
	error = UVFAT_WriteDirEntry(ctx, 0, &dirent, NULL);
	if (error != 0)
		return (error);
	UVFAT_BackDir(ctx, 0);
	for (;;) {
		UVFAT_BackDir(ctx, 0);
		error = UVFAT_ReadDirEntry(ctx, 0, NULL, &lfnent);
		if (error != 0) {
			if (error != UVFAT_ECHAIN)
				return (error);
			return (UVFAT_ENOENT);
		}
		UVFAT_BackDir(ctx, 0);
		if (lfnent.Attr != UVFAT_ATTR_LFN)
			break;
		ord = lfnent.Ord;
		lfnent.Ord = UVFAT_DELETED;
		error = UVFAT_WriteDirEntry(ctx, 0, NULL, &lfnent);
		if (error != 0)
			return (error);
		UVFAT_BackDir(ctx, 0);
		if ((ord & UVFAT_LFN_LAST) != 0)
			break;
	}
	return (UVFAT_FlushDir(ctx, 0));
}

/*
 * File fd's position goes to `offset' from its start, its position or its end (whence
 * 0, 1, 2), into *newpos; past the end of a file read only is UVFAT_ECHAIN.
 */
int
UVFAT_Seek(UVFAT_CONTEXT *ctx, u_int fd, u_int offset, u_int whence, int *newpos)
{

	if (fd >= UVFAT_MAX_FILE)
		return (UVFAT_EINVAL);
	if (ctx->File[fd].State != UVFAT_READ && ctx->File[fd].State != UVFAT_WRITE &&
	    ctx->File[fd].State != UVFAT_RDWR)
		return (UVFAT_EBADF);
	switch (whence) {
	case 0:
		break;
	case 1:
		offset += ctx->File[fd].Position;
		break;
	case 2:
		offset += ctx->File[fd].Stat.Size;
		break;
	default:
		return (UVFAT_EINVAL);
	}
	if (ctx->File[fd].State == UVFAT_READ && offset > ctx->File[fd].Stat.Size)
		return (UVFAT_ECHAIN);
	ctx->File[fd].Position = offset;
	if (newpos != NULL)
		*newpos = offset;
	return (0);
}

/* the cluster size of the volume mounted at `path', in bytes */
int
UVFAT_GetClusterSize(UVFAT_CONTEXT *ctx, char *path)
{
	UVFAT_VOLUME *vol;
	size_t len;
	int i;
	int size;
	int error;

	len = strlen(path);
	if (path[len - 1] == '/') {
		if (len != 1)
			path[len - 1] = '\0';
	}
	vol = NULL;
	for (i = 0; ctx->Volume[i].Name != NULL && i < UVFAT_MAX_VOLUME; i++) {
		if (strncmp(path, ctx->Volume[i].Name, strlen(ctx->Volume[i].Name)) == 0) {
			vol = &ctx->Volume[i];
			break;
		}
	}
	if (vol == NULL || vol->Name == NULL)
		return (UVFAT_EPATH);
	error = UVFAT_LoadVolume(ctx, path, UVFAT_READ);
	if (error == 0) {
		size = UVFAT_GetClusterBytes(vol);
		error = UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
		if (error == 0)
			return (size);
	}
	return (error);
}

/* the free sectors of the volume mounted at `path', in *sectors */
int
UVFAT_GetFreeSectors(UVFAT_CONTEXT *ctx, char *path, u_int32_t *sectors)
{
	UVFAT_VOLUME *vol;
	u_int32_t cluster, n;
	size_t len;
	int i;
	int error;

	len = strlen(path);
	if (path[len - 1] == '/') {
		if (len != 1)
			path[len - 1] = '\0';
	}
	vol = NULL;
	for (i = 0; ctx->Volume[i].Name != NULL && i < UVFAT_MAX_VOLUME; i++) {
		if (strncmp(path, ctx->Volume[i].Name, strlen(ctx->Volume[i].Name)) == 0) {
			vol = &ctx->Volume[i];
			break;
		}
	}
	if (vol == NULL || vol->Name == NULL)
		return (UVFAT_EPATH);
	error = UVFAT_LoadVolume(ctx, path, UVFAT_READ);
	if (error == 0) {
		n = 0;
		for (cluster = 2; cluster < vol->Clusters + 2; cluster++)
			if (vol->Fat[cluster] == 0)
				n++;
		error = UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
		if (error == 0) {
			if (sectors != NULL)
				*sectors = n * vol->Pbr->SectorsPerCluster;
		}
	}
	return (error);
}

/* the free bytes of the volume mounted at `path' */
int
UVFAT_GetFreeSize(UVFAT_CONTEXT *ctx, char *path)
{
	UVFAT_VOLUME *vol;
	u_int32_t cluster, n;
	size_t len;
	int size;
	int i;
	int error;

	len = strlen(path);
	if (path[len - 1] == '/') {
		if (len != 1)
			path[len - 1] = '\0';
	}
	vol = NULL;
	for (i = 0; ctx->Volume[i].Name != NULL && i < UVFAT_MAX_VOLUME; i++) {
		if (strncmp(path, ctx->Volume[i].Name, strlen(ctx->Volume[i].Name)) == 0) {
			vol = &ctx->Volume[i];
			break;
		}
	}
	if (vol == NULL || vol->Name == NULL)
		return (UVFAT_EPATH);
	error = UVFAT_LoadVolume(ctx, path, UVFAT_READ);
	if (error == 0) {
		n = 0;
		for (cluster = 2; cluster < vol->Clusters + 2; cluster++)
			if (vol->Fat[cluster] == 0)
				n++;
		size = UVFAT_GetClusterBytes(vol);
		error = UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
		if (error == 0)
			return (n * size);
	}
	return (error);
}

/* closes directory fd */
int
UVFAT_CloseDir(UVFAT_CONTEXT *ctx, u_int fd)
{

	if (fd >= UVFAT_MAX_FILE)
		return (UVFAT_EINVAL);
	if (ctx->File[fd].State != UVFAT_DIR)
		return (UVFAT_EBADF);
	ctx->File[fd].State = UVFAT_CLOSED;
	return (UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, UVFAT_READ));
}

/*
 * Directory fd's next entry: its name (a directory's with a '/') and its status, of
 * which a directory's size is its clusters' bytes; UVFAT_ECHAIN after the last.
 */
int
UVFAT_ReadDir(UVFAT_CONTEXT *ctx, u_int fd, char *name, UVFAT_STAT *stat)
{
	UVFAT_DIRENT dirent;
	UVFAT_LFNENT lfnent;
	char lfn[16][16];
	UVFAT_VOLUME *vol;
	u_int32_t csize, cluster;
	int nlfn, i;
	int error;

	if (fd >= UVFAT_MAX_FILE)
		return (UVFAT_EINVAL);
	if (ctx->File[fd].State != UVFAT_DIR)
		return (UVFAT_EBADF);
	if (ctx->File[fd].Volume->Name == NULL)
		return (UVFAT_ECHAIN);
	nlfn = 0;
	csize = UVFAT_GetClusterBytes(ctx->File[fd].Volume);
	for (;;) {
		error = UVFAT_ReadDirEntry(ctx, fd, &dirent, &lfnent);
		if (error != 0)
			break;
		if (lfnent.Ord == 0)
			return (UVFAT_ECHAIN);
		if (lfnent.Ord == UVFAT_DELETED)
			continue;
		if (lfnent.Attr == UVFAT_ATTR_LFN) {
			UVFAT_GET_LFN(lfn, &lfnent, nlfn);
			continue;
		}
		if (dirent.Name[0] <= 0x1f)
			continue;
		name[0] = '\0';
		if (nlfn != 0)
			for (i = 0; i < nlfn; i++)
				strcat(name, lfn[i]);
		else
			UVFAT_GetShortName(ctx, dirent.Name, name);
		UVFAT_GetEntryStat(ctx, &dirent, stat, ctx->File[fd].Volume);
		UVFAT_UnpackTime(ctx, &stat->Time, dirent.WrtDate, dirent.WrtTime);
		stat->Cluster = dirent.Cluster;
		stat->Size = dirent.Size;
		if (ctx->File[fd].Volume->FatType == 32)
			stat->Cluster = dirent.Cluster | (dirent.ClusterHi << 16);
		if (stat->Type == UVFAT_TYPE_DIR) {
			cluster = dirent.Cluster;
			if (ctx->File[fd].Volume->FatType == 32)
				cluster = dirent.Cluster | (dirent.ClusterHi << 16);
			strcat(name, "/");
			vol = ctx->File[fd].Volume;
			if (cluster <= 1)
				stat->Size = csize * vol->RootSectors;
			else {
				for (i = 0; cluster > 1 && cluster < vol->Clusters + 2; i++)
					cluster = vol->Fat[cluster];
				stat->Size = i * csize;
			}
		}
		return (error);
	}
	return (error);
}

/* opens the directory `path'; its file */
int
UVFAT_OpenDir(UVFAT_CONTEXT *ctx, const char *path)
{
	char full[UVFAT_PATH_MAX];
	u_int32_t cluster;
	UVFAT_VOLUME *vol;
	u_int fd;
	int error;

	if (ctx->File[1].State != UVFAT_CLOSED) {
		if (ctx->File[2].State != UVFAT_CLOSED)
			return (UVFAT_EMFILE);
		fd = 2;
	} else
		fd = 1;
	UVFAT_GetFullPath(ctx, path, full);
	error = UVFAT_LoadVolume(ctx, full, UVFAT_READ);
	if (error != 0)
		return (error);
	error = UVFAT_LookupPath(ctx, full, &cluster, &vol, &ctx->File[fd].Stat);
	if (error == 0) {
		if (ctx->File[fd].Stat.Type != UVFAT_TYPE_DIR) {
			UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
			return (UVFAT_ETYPE);
		}
		strcpy(ctx->File[fd].Path, full);
		ctx->File[fd].Name = &ctx->File[fd].Path[strlen(full)];
		while (*--ctx->File[fd].Name != '/')
			;
		ctx->File[fd].Name++;
		ctx->File[fd].State = UVFAT_DIR;
		error = UVFAT_StartDir(ctx, fd, ctx->File[fd].Stat.Cluster, vol);
		if (error == 0)
			return (fd);
		ctx->File[fd].State = UVFAT_CLOSED;
	}
	UVFAT_ReleaseVolume(ctx, vol, UVFAT_READ);
	return (error);
}

/* file fd's buffered cluster is written back if it was changed */
int
UVFAT_Flush(UVFAT_CONTEXT *ctx, u_int fd)
{
	int error;

	error = UVFAT_EINVAL;
	if (fd < UVFAT_MAX_FILE) {
		error = UVFAT_EBADF;
		if (ctx->File[fd].State == UVFAT_RDWR || ctx->File[fd].State == UVFAT_WRITE) {
			error = ctx->File[fd].BufDirty;
			if (error != 0) {
				error = UVFAT_WriteCluster(ctx, ctx->File[fd].BufCluster,
				    ctx->File[fd].Volume, ctx->File[fd].Buffer);
				if (error == 0)
					ctx->File[fd].BufDirty = 0;
			}
		}
	}
	return (error);
}

/*
 * Reads up to `size' bytes of file fd into buf; the bytes read. A whole cluster within
 * the file is read straight into buf, the rest through the file's buffer.
 */
int
UVFAT_Read(UVFAT_CONTEXT *ctx, u_int fd, void *buf, u_int size)
{
	u_int8_t *dst = buf;
	u_int8_t *p;
	u_int32_t csize, position, offset;
	u_int32_t cluster, n;
	int total;
	int error;

	if (fd >= UVFAT_MAX_FILE)
		return (UVFAT_EINVAL);
	if (ctx->File[fd].State != UVFAT_READ && ctx->File[fd].State != UVFAT_RDWR)
		return (UVFAT_EBADF);
	total = 0;
	csize = UVFAT_GetClusterBytes(ctx->File[fd].Volume);
	while (size != 0) {
		position = ctx->File[fd].Position;
		p = ctx->File[fd].Buffer;
		if (position >= ctx->File[fd].Stat.Size)
			break;
		offset = position % csize;
		if (position / csize != ctx->File[fd].BufIndex) {
			if (ctx->File[fd].BufDirty != 0 && ctx->File[fd].State == UVFAT_RDWR) {
				if (UVFAT_WriteCluster(ctx, ctx->File[fd].BufCluster,
				    ctx->File[fd].Volume, p) != 0) {
					ctx->File[fd].State = UVFAT_CLOSED;
					UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, 0);
				}
				ctx->File[fd].BufDirty = 0;
			}
			cluster = ctx->File[fd].Stat.Cluster;
			for (n = 0; n < ctx->File[fd].Position / csize;) {
				cluster = UVFAT_GetNextCluster(ctx, cluster,
				    ctx->File[fd].Volume);
				n++;
				if (cluster == 0 || cluster >= ctx->File[fd].Volume->MaxCluster)
					return (total);
			}
			if (size >= csize && offset == 0 &&
			    ctx->File[fd].Stat.Size - ctx->File[fd].Position >= size)
				p = dst;
			error = UVFAT_ReadCluster(ctx, cluster, ctx->File[fd].Volume, p);
			if (error != 0) {
				ctx->File[fd].State = UVFAT_CLOSED;
				UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, 0);
				return (error);
			}
			if (p == dst) {
				size -= csize;
				ctx->File[fd].Position += csize;
				total += csize;
				dst += csize;
				continue;
			}
			ctx->File[fd].BufCluster = cluster;
			ctx->File[fd].BufIndex = n;
		}
		n = csize - offset;
		if (n >= size)
			n = size;
		if (ctx->File[fd].Position + n > ctx->File[fd].Stat.Size)
			n = ctx->File[fd].Stat.Size - ctx->File[fd].Position;
		memcpy(dst, &p[offset], n);
		dst += n;
		size -= n;
		total += n;
		ctx->File[fd].Position += n;
	}
	return (total);
}

/*
 * Closes file fd; a file written has its buffer and the FAT written back and its entry
 * updated, stamped with the time.
 */
int
UVFAT_Close(UVFAT_CONTEXT *ctx, u_int fd)
{
	int state;
	int error;

	if (fd >= UVFAT_MAX_FILE)
		return (UVFAT_EINVAL);
	state = ctx->File[fd].State;
	if (state != UVFAT_READ && state != UVFAT_WRITE && state != UVFAT_RDWR)
		return (UVFAT_EBADF);
	if (state == UVFAT_WRITE || state == UVFAT_RDWR) {
		error = UVFAT_Flush(ctx, fd);
		if (error == 0) {
			UVFAT_WriteFAT(ctx, ctx->File[fd].Volume);
			UVFAT_GetTime(ctx, &ctx->File[fd].Stat.Time);
			error = UVFAT_UpdateEntry(ctx, ctx->File[fd].Name,
			    ctx->File[fd].DirCluster, ctx->File[fd].Volume,
			    &ctx->File[fd].Stat);
		}
		if (error != 0) {
			ctx->File[fd].State = UVFAT_CLOSED;
			UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, state);
			return (error);
		}
	}
	ctx->File[fd].State = UVFAT_CLOSED;
	return (UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, state));
}

/*
 * Writes `size' bytes of buf to file fd; the bytes written. The file grows by free
 * clusters, its new clusters cleared; a whole cluster is written straight from buf.
 */
int
UVFAT_Write(UVFAT_CONTEXT *ctx, u_int fd, const void *buf, u_int size)
{
	const u_int8_t *src = buf;
	u_int32_t csize, position, offset;
	u_int32_t cluster, prev, next, n;
	int total, fresh;
	int error;

	if (fd >= UVFAT_MAX_FILE)
		return (UVFAT_EINVAL);
	if (ctx->File[fd].State != UVFAT_WRITE && ctx->File[fd].State != UVFAT_RDWR)
		return (UVFAT_EBADF);
	total = 0;
	csize = UVFAT_GetClusterBytes(ctx->File[fd].Volume);
	while (size != 0) {
		position = ctx->File[fd].Position;
		offset = position % csize;
		if (position / csize != ctx->File[fd].BufIndex) {
			if (ctx->File[fd].BufDirty != 0) {
				if (UVFAT_WriteCluster(ctx, ctx->File[fd].BufCluster,
				    ctx->File[fd].Volume, ctx->File[fd].Buffer) != 0) {
					ctx->File[fd].State = UVFAT_CLOSED;
					UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, 0);
				}
				ctx->File[fd].BufDirty = 0;
			}
			prev = ctx->File[fd].Stat.Cluster;
			if (prev != 0) {
				cluster = prev;
				fresh = 0;
			} else {
				cluster = UVFAT_GetFreeCluster(ctx, ctx->File[fd].Volume);
				if (cluster >= ctx->File[fd].Volume->MaxCluster) {
					UVFAT_Close(ctx, fd);
					return (UVFAT_ENOSPC);
				}
				ctx->File[fd].Volume->Fat[cluster] = UVFAT_EOC;
				fresh = 1;
				ctx->File[fd].Volume->FatDirty = 1;
				ctx->File[fd].Stat.Cluster = cluster;
			}
			for (n = 0; n < ctx->File[fd].Position / csize; n++) {
				next = UVFAT_GetNextCluster(ctx, cluster, ctx->File[fd].Volume);
				if (next >= ctx->File[fd].Volume->MaxCluster) {
					next = UVFAT_GetFreeCluster(ctx, ctx->File[fd].Volume);
					if (next >= ctx->File[fd].Volume->MaxCluster) {
						UVFAT_Close(ctx, fd);
						return (UVFAT_ENOSPC);
					}
					if (ctx->File[fd].Stat.Cluster != 0) {
						ctx->File[fd].Volume->Fat[cluster] = next;
						ctx->File[fd].Volume->FatDirty = 1;
					} else
						ctx->File[fd].Stat.Cluster = next;
					fresh = 1;
					ctx->File[fd].Volume->Fat[next] = UVFAT_EOC;
					ctx->File[fd].Volume->FatDirty = 1;
					ctx->File[fd].Stat.Size = ctx->File[fd].Position;
				}
				prev = cluster;
				cluster = next;
			}
			if (size >= csize && offset == 0) {
				error = UVFAT_WriteCluster(ctx, cluster, ctx->File[fd].Volume,
				    src);
				if (error != 0) {
					ctx->File[fd].Volume->Fat[cluster] = 0;
					ctx->File[fd].Volume->FatDirty = 1;
					if (prev != 0)
						ctx->File[fd].Volume->Fat[prev] = UVFAT_EOC;
					else
						ctx->File[fd].Stat.Cluster = 0;
					UVFAT_Close(ctx, fd);
					return (error);
				}
				ctx->File[fd].Position += csize;
				size -= csize;
				total += csize;
				if (ctx->File[fd].Position >= ctx->File[fd].Stat.Size)
					ctx->File[fd].Stat.Size = ctx->File[fd].Position;
				src += csize;
				continue;
			}
			if (fresh)
				memset(ctx->File[fd].Buffer, 0, csize);
			else {
				error = UVFAT_ReadCluster(ctx, cluster, ctx->File[fd].Volume,
				    ctx->File[fd].Buffer);
				if (error != 0) {
					UVFAT_Close(ctx, fd);
					return (error);
				}
			}
			ctx->File[fd].BufIndex = n;
			ctx->File[fd].BufCluster = cluster;
		}
		n = csize - offset;
		if (n >= size)
			n = size;
		memcpy(&ctx->File[fd].Buffer[offset], src, n);
		position = ctx->File[fd].Position + n;
		src += n;
		size -= n;
		total += n;
		if (position >= ctx->File[fd].Stat.Size)
			ctx->File[fd].Stat.Size = position;
		ctx->File[fd].Position = position;
		if (n != 0)
			ctx->File[fd].BufDirty = 1;
	}
	return (total);
}

/* closes every open file */
int
UVFAT_CloseAll(UVFAT_CONTEXT *ctx)
{
	u_int fd;
	int error;

	for (fd = 0; fd < UVFAT_MAX_FILE; fd++) {
		if (ctx->File[fd].State != UVFAT_CLOSED) {
			error = UVFAT_Close(ctx, fd);
			if (error != 0)
				return (error);
		}
	}
	return (0);
}

/*
 * Mounts the volume `name' (its path, "/emmcaa5"), whose FAT is read again on each use
 * if it is removable; its PBR and FAT buffers are the context's next.
 */
int
UVFAT_Mount(UVFAT_CONTEXT *ctx, char *name, int removable)
{
	UVFAT_VOLUME *vol;
	int i, n;

	if (name == NULL)
		return (UVFAT_EINVAL);
	n = 0;
	for (i = 0; ctx->Volume[i].Name != NULL && i < UVFAT_MAX_VOLUME; i++) {
		if (strcmp(ctx->Volume[i].Name, name) == 0)
			return (UVFAT_EBUSY);
		if (ctx->Volume[i].Name != NULL)
			n++;
	}
	if (i >= UVFAT_MAX_VOLUME)
		return (UVFAT_ENOSPC);
	vol = &ctx->Volume[i];
	vol->Name = name;
	vol->Removable = removable;
	vol->RootSectors = 0;
	vol->Pbr = &ctx->Pbr[n];
	vol->State = 0;
	vol->DataStart = 0;
	vol->Clusters = 0;
	vol->PbrDirty = 0;
	vol[1].Name = NULL;
	vol->Fat = ctx->FatBuf[n];
	vol->FatDirty = 0;
	return (0);
}

/*
 * Opens the file `path' to read, to write (made anew) or to read and write (at its end,
 * or made anew if it is empty); its file.
 */
int
UVFAT_Open(UVFAT_CONTEXT *ctx, const char *path, u_int mode)
{
	char full[UVFAT_PATH_MAX];
	u_int32_t cluster, next;
	u_int fd, i, whence;
	int create;
	int error;

	if (ctx->File[1].State != UVFAT_CLOSED) {
		if (ctx->File[2].State != UVFAT_CLOSED)
			return (UVFAT_EMFILE);
		fd = 2;
	} else
		fd = 1;
	if (mode != UVFAT_READ && mode != UVFAT_WRITE && mode != UVFAT_RDWR)
		return (UVFAT_EINVAL);
	UVFAT_GetFullPath(ctx, path, full);
	error = UVFAT_LoadVolume(ctx, full, mode);
	if (error != 0)
		return (error);
	for (i = 1; i < UVFAT_MAX_FILE; i++)
		if (strcmp(full, ctx->File[i].Path) == 0 && ctx->File[i].State != UVFAT_CLOSED)
			return (UVFAT_EOPEN);
	strcpy(ctx->File[fd].Path, full);
	ctx->File[fd].Name = &ctx->File[fd].Path[strlen(full)];
	while (*--ctx->File[fd].Name != '/')
		;
	ctx->File[fd].Name++;
	ctx->File[fd].State = mode;
	error = UVFAT_LookupPath(ctx, full, &ctx->File[fd].DirCluster, &ctx->File[fd].Volume,
	    &ctx->File[fd].Stat);
	whence = 0;
	create = 0;
	if (error == 0) {
		if (ctx->File[fd].Stat.Type == UVFAT_TYPE_DIR) {
			ctx->File[fd].State = UVFAT_CLOSED;
			UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, UVFAT_READ);
			return (UVFAT_ETYPE);
		}
		if (mode == UVFAT_RDWR && ctx->File[fd].Stat.Cluster != 0)
			whence = 2;
		else if (mode != UVFAT_READ) {
			error = UVFAT_DeleteEntry(ctx, ctx->File[fd].Name,
			    ctx->File[fd].DirCluster, ctx->File[fd].Volume, &cluster);
			if (error != 0) {
				ctx->File[fd].State = UVFAT_CLOSED;
				UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, UVFAT_READ);
				return (error);
			}
			for (; cluster < ctx->File[fd].Volume->Clusters + 2; cluster = next) {
				next = ctx->File[fd].Volume->Fat[cluster];
				ctx->File[fd].Volume->Fat[cluster] = 0;
				ctx->File[fd].Volume->FatDirty = 1;
			}
			create = 1;
		}
	} else {
		if (mode == UVFAT_READ || error != UVFAT_ENOENT) {
			ctx->File[fd].State = UVFAT_CLOSED;
			UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, UVFAT_READ);
			return (error);
		}
		create = 1;
	}
	if (create) {
		ctx->File[fd].Stat.Mode = 0666;
		ctx->File[fd].Stat.Uid = 0;
		ctx->File[fd].Stat.Type = UVFAT_TYPE_REG;
		UVFAT_GetTime(ctx, &ctx->File[fd].Stat.Time);
		ctx->File[fd].Stat.Size = ~0;
		ctx->File[fd].Stat.Cluster = 0;
		error = UVFAT_CreateEntry(ctx, ctx->File[fd].Name, ctx->File[fd].DirCluster,
		    ctx->File[fd].Volume, &ctx->File[fd].Stat);
		if (error != 0) {
			ctx->File[fd].State = UVFAT_CLOSED;
			UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, UVFAT_READ);
			return (error);
		}
		ctx->File[fd].Stat.Size = 0;
	}
	ctx->File[fd].BufIndex = UVFAT_EOC;
	ctx->File[fd].BufDirty = 0;
	ctx->File[fd].BufCluster = 0;
	ctx->File[fd].Position = 0;
	error = UVFAT_Seek(ctx, fd, 0, whence, NULL);
	if (error != 0) {
		ctx->File[fd].State = UVFAT_CLOSED;
		UVFAT_ReleaseVolume(ctx, ctx->File[fd].Volume, UVFAT_READ);
		return (error);
	}
	return (fd);
}

static int uvfat_initialized;

/*
 * The context's files get their buffers, its volumes none and its current directory
 * '/', once.
 */
int
UVFAT_Initialize(UVFAT_CONTEXT *ctx)
{
	int i;

	if (uvfat_initialized == 1)
		return (0);
	for (i = 0; i < UVFAT_MAX_FILE; i++) {
		ctx->File[i].State = UVFAT_CLOSED;
		ctx->File[i].Buffer = salloc(UVFAT_FILE_BUFSIZE);
		if (ctx->File[i].Buffer == NULL) {
#line 47
			NBL_ERR("%s:%s() cannot allocate a file buffer!\n", basename(__FILE__),
			    __func__);
			return (UVFAT_ENOMEM);
		}
		ctx->File[i].Name = ctx->File[i].Path;
	}
	for (i = 0; i < UVFAT_MAX_BUSY; i++)
		ctx->Busy[i].State = 0;
	ctx->Volume[0].Name = NULL;
	strcpy(ctx->Cwd, "/");
	uvfat_initialized = 1;
	return (0);
}
