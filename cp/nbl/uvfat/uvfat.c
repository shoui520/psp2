#include <sys/param.h>
#include <sys/stat.h>
#include <dev/clock_subr.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "uvfat.h"

/*
 * The uvfat file system: UVFAT's volumes on the disk devices ("emmca5:uvfat:/vmlinux.trf").
 * A device's volume is mounted, at "/<device><unit><slice><partition>" ("/emmcaa5"), when a
 * file on it is first opened; every call names the device it acts on to the library.
 */

/* the file system's ioctls */
#define	FIOMKFS		0x4604	/* make it (UVFAT_FORMAT_OPT) */
#define	FIOFSCK		0x4608	/* check it */
#define	FIOSTATFS	0x4609	/* its sector size, sectors and free sectors */
#define	FIOBLKSIZE	0x460b	/* its cluster size */
#define	FIONEXTCLUSTER	0x4681	/* the cluster after one (struct uvfat_cluster) */

/* an open flag: the file is written in place */
#define	F_UPDATE	0x0100

struct uvfat_statfs {
	u_int32_t	us_secsize;
	u_int32_t	us_sectors;
	u_int32_t	us_free;
};

struct uvfat_cluster {
	u_int16_t	uc_cluster;
	u_int16_t	uc_next;
};

static UVFAT_CONTEXT uvfat_ctx;

/*
 * The library's path of `path' on f's device: "/<device>" (with its unit, slice and
 * partition if it is a disk) and `path', or `path' itself if it is relative.
 */
static int
uvfat_path(f, path, buf)
	struct open_file *f;
	const char *path;
	char *buf;
{
	struct devsw *dv = f->f_dev;
	struct dkpart part;
	size_t len, pathlen;
	int error;

	len = strlen(dv->dv_name);
	pathlen = strlen(path);
	error = (*dv->dv_ioctl)(f, DIOCGPART, &part);
	if (error == 0)
		len += 3;
	len++;
	if (len + pathlen >= UVFAT_PATH_MAX)
		return (ENAMETOOLONG);

	if (path[0] == '/' || path[0] == '\0') {
		strcpy(buf, "/");
		strcat(buf, f->f_dev->dv_name);
		if (error == 0) {
			buf[len - 3] = 'a' + f->f_devunit;
			buf[len - 2] = 'a' + f->f_devslice;
			buf[len - 1] = '0' + f->f_devpart;
			buf[len] = '\0';
		}
		strcat(buf, path);
	} else
		strcpy(buf, path);
	return (0);
}

/*
 * Mount f's device's volume, if it is not.
 */
static int
uvfat_mount(f)
	struct open_file *f;
{
	char *path;
	int access, error, rv;

	if ((path = alloc(UVFAT_PATH_MAX)) == NULL)
		return (ENOMEM);
	if ((error = uvfat_path(f, "", path)) == 0) {
		uvfat_ctx.Device = f;
		access = f->f_dev->dv_type & DV_ACCESS;
		if (access == DV_RDWR)
			rv = UVFAT_Mount(&uvfat_ctx, path, 1);
		else if (access == DV_RDONLY)
			rv = UVFAT_Mount(&uvfat_ctx, path, 0);
		else
			return (ENODEV);
		if (rv == 0)
			return (rv);
		if (rv != UVFAT_EBUSY) {
#line 97
			NBL_ERR("%s(): UVFAT_Mount() failed: %d\n", __func__, rv);
			return (EIO);
		}
	}
	free(path, UVFAT_PATH_MAX);
	return (error);
}

/*
 * Make f's device's file system.
 */
static int
uvfat_format(f, opt)
	struct open_file *f;
	UVFAT_FORMAT_OPT *opt;
{
	char path[UVFAT_PATH_MAX];
	int error, rv;

	if ((error = uvfat_mount(f)) != 0)
		return (error);
	if ((error = uvfat_path(f, "", path)) != 0)
		return (error);
	uvfat_ctx.Device = f;
	rv = UVFAT_Format(&uvfat_ctx, path, 5, opt);
	if (rv == UVFAT_EINVAL)
		return (EINVAL);
	if (rv < 0) {
#line 121
		NBL_ERR("%s(): UVFAT_Format() failed: %d\n", __func__, rv);
		return (EIO);
	}
	return (error);
}

/*
 * f's device's sector size, its sectors and the sectors free.
 */
static int
uvfat_statfs(f, sfs)
	struct open_file *f;
	struct uvfat_statfs *sfs;
{
	char path[UVFAT_PATH_MAX];
	int error, rv;

	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, "", path)) == 0) {
		uvfat_ctx.Device = f;
		if ((sfs->us_secsize = UVFAT_GetSectorSize(&uvfat_ctx)) == 0)
			return (EIO);
		sfs->us_sectors = UVFAT_GetSectors(&uvfat_ctx);
		if ((rv = UVFAT_GetFreeSectors(&uvfat_ctx, path, &sfs->us_free)) < 0) {
#line 148
			NBL_ERR("%s(): UVFAT_GetFreeSectors() failed: %d\n", __func__, rv);
			return (EIO);
		}
	}
	return (error);
}

/*
 * Check f's device's file system.
 */
static int
uvfat_fsck(f, arg)
	struct open_file *f;
	void *arg;
{
	char path[UVFAT_PATH_MAX];
	int error, rv;

	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, "", path)) == 0) {
		uvfat_ctx.Device = f;
		if ((rv = UVFAT_Fsck(&uvfat_ctx, path, arg)) != 0) {
#line 177
			NBL_ERR("%s(): UVFAT_Fsck() failed: %d\n", __func__, rv);
			return (EIO);
		}
	}
	return (error);
}

/*
 * The cluster after uc->uc_cluster on f's device's volume.
 */
static int
uvfat_nextcluster(f, uc)
	struct open_file *f;
	struct uvfat_cluster *uc;
{
	char path[UVFAT_PATH_MAX];
	UVFAT_VOLUME *vol;
	int i, error;

	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, "", path)) == 0) {
		uvfat_ctx.Device = f;
		vol = NULL;
		for (i = 0; uvfat_ctx.Volume[i].Name != NULL && i < UVFAT_MAX_VOLUME; i++) {
			if (strcmp(path, uvfat_ctx.Volume[i].Name) == 0) {
				vol = &uvfat_ctx.Volume[i];
				break;
			}
		}
		if (vol == NULL || vol->Name == NULL)
			return (ENOENT);
		uc->uc_next = UVFAT_GetNextCluster(&uvfat_ctx, uc->uc_cluster, vol);
	}
	return (error);
}

/*
 * f's device's cluster size.
 */
static int
uvfat_blocksize(f, size)
	struct open_file *f;
	u_int32_t *size;
{
	char path[UVFAT_PATH_MAX];
	int error, rv;

	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, "", path)) == 0) {
		uvfat_ctx.Device = f;
		if ((rv = UVFAT_GetClusterSize(&uvfat_ctx, path)) < 0) {
#line 230
			NBL_ERR("%s(): UVFAT_GetClusterSize() failed: %d\n", __func__, rv);
			return (EIO);
		}
		*size = rv;
	}
	return (error);
}

int
uvfat_open(path, f)
	char *path;
	struct open_file *f;
{
	char name[UVFAT_PATH_MAX];
	int *fd;
	u_int mode;
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((fd = alloc(sizeof(*fd))) == NULL)
		return (ENOMEM);
	do {
		if ((error = uvfat_mount(f)) != 0)
			break;
		if ((f->f_flags & F_UPDATE) != 0)
			mode = UVFAT_RDWR;
		else if ((f->f_flags & (F_READ | F_WRITE)) == F_WRITE)
			mode = UVFAT_WRITE;
		else if ((f->f_flags & (F_READ | F_WRITE)) == (F_READ | F_WRITE))
			mode = UVFAT_RDWR;
		else if ((f->f_flags & (F_READ | F_WRITE)) == F_READ)
			mode = UVFAT_READ;
		else {
			error = EINVAL;
			break;
		}
		if ((error = uvfat_path(f, path, name)) != 0)
			break;
		uvfat_ctx.Device = f;
		if ((*fd = UVFAT_Open(&uvfat_ctx, name, mode)) >= 0) {
			f->f_fsdata = fd;
			return (0);
		}
		error = EIO;
	} while (0);
	free(fd, sizeof(*fd));
	return (error);
}

int
uvfat_close(f)
	struct open_file *f;
{
	int *fd;
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if (f == NULL || (fd = f->f_fsdata) == NULL)
		return (EBADF);
	uvfat_ctx.Device = f;
	error = UVFAT_Close(&uvfat_ctx, *fd);
	free(fd, sizeof(*fd));
	f->f_fsdata = NULL;
	if (error != 0)
		return (EIO);
	return (0);
}

int
uvfat_read(f, buf, size, resid)
	struct open_file *f;
	void *buf;
	size_t size;
	size_t *resid;
{
	int *fd;
	int n;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if (f == NULL || (fd = f->f_fsdata) == NULL)
		return (EBADF);
	uvfat_ctx.Device = f;
	if ((n = UVFAT_Read(&uvfat_ctx, *fd, buf, size)) < 0)
		return (EIO);
	if (resid != NULL)
		*resid = size - n;
	return (0);
}

int
uvfat_write(f, buf, size, resid)
	struct open_file *f;
	void *buf;
	size_t size;
	size_t *resid;
{
	int *fd;
	int n;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if (f == NULL || (fd = f->f_fsdata) == NULL)
		return (EBADF);
	uvfat_ctx.Device = f;
	if ((n = UVFAT_Write(&uvfat_ctx, *fd, buf, size)) < 0)
		return (EIO);
	if (resid != NULL)
		*resid = n;
	return (0);
}

off_t
uvfat_seek(f, offset, where)
	struct open_file *f;
	off_t offset;
	int where;
{
	int pos = -1;
	int *fd;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (-1);
	if (f == NULL || (fd = f->f_fsdata) == NULL)
		return (-1);
	uvfat_ctx.Device = f;
	if (UVFAT_Seek(&uvfat_ctx, *fd, offset, where, &pos) != 0)
		return (-1);
	return (pos);
}

int
uvfat_stat(f, sb)
	struct open_file *f;
	struct stat *sb;
{
	struct clock_ymdhms dt;
	UVFAT_STAT st;
	int *fd;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if (f == NULL || (fd = f->f_fsdata) == NULL)
		return (EBADF);
	uvfat_ctx.Device = f;
	if (UVFAT_FStat(&uvfat_ctx, *fd, &st) != 0)
		return (EIO);
	if (sb == NULL)
		return (0);
	memset(sb, 0, sizeof(*sb));
	sb->st_dev = st.Dev;
	sb->st_mode = st.Mode;
	switch (st.Type) {
	case UVFAT_TYPE_REG:
		sb->st_mode |= S_IFREG;
		break;
	case UVFAT_TYPE_LNK:
		sb->st_mode |= S_IFLNK;
		break;
	case UVFAT_TYPE_BLK:
		sb->st_mode |= S_IFBLK;
		break;
	case UVFAT_TYPE_CHR:
		sb->st_mode |= S_IFCHR;
		break;
	case UVFAT_TYPE_FIFO:
		sb->st_mode |= S_IFIFO;
		break;
	case UVFAT_TYPE_SOCK:
		sb->st_mode |= S_IFSOCK;
		break;
	case UVFAT_TYPE_DIR:
		sb->st_mode |= S_IFDIR;
		break;
	}
	sb->st_size = st.Size;
	sb->st_uid = st.Uid;
	dt.dt_year = st.Time.Year;
	dt.dt_mon = st.Time.Month;
	dt.dt_day = st.Time.Day;
	dt.dt_hour = st.Time.Hour;
	dt.dt_min = st.Time.Minute;
	dt.dt_sec = st.Time.Second;
	sb->st_mtimespec.tv_sec = clock_ymdhms_to_secs(&dt);
	sb->st_mtimespec.tv_nsec = 0;
	return (0);
}

int
uvfat_ioctl(f, cmd, data)
	struct open_file *f;
	u_long cmd;
	void *data;
{
	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	switch (cmd) {
	case FIOMKFS:
		return (uvfat_format(f, data));
	case FIOFSCK:
		return (uvfat_fsck(f, data));
	case FIOSTATFS:
		return (uvfat_statfs(f, data));
	case FIONEXTCLUSTER:
		return (uvfat_nextcluster(f, data));
	case FIOBLKSIZE:
		return (uvfat_blocksize(f, data));
	}
	return (EIO);
}

int
uvfat_opendir(f, path)
	struct open_file *f;
	const char *path;
{
	char name[UVFAT_PATH_MAX];
	int *fd;
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((fd = alloc(sizeof(*fd))) == NULL)
		return (ENOMEM);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if ((*fd = UVFAT_OpenDir(&uvfat_ctx, name)) >= 0) {
			f->f_fsdata = fd;
			return (0);
		}
		error = EIO;
	}
	free(fd, sizeof(*fd));
	return (error);
}

int
uvfat_readdir(f, name, sb)
	struct open_file *f;
	char *name;
	struct stat *sb;
{
	struct clock_ymdhms dt;
	UVFAT_STAT st;
	int *fd;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if (f == NULL || (fd = f->f_fsdata) == NULL)
		return (EBADF);
	uvfat_ctx.Device = f;
	if (UVFAT_ReadDir(&uvfat_ctx, *fd, name, &st) != 0)
		return (EIO);
	if (sb == NULL)
		return (0);
	memset(sb, 0, sizeof(*sb));
	sb->st_dev = st.Dev;
	sb->st_mode = st.Mode;
	switch (st.Type) {
	case UVFAT_TYPE_REG:
		sb->st_mode |= S_IFREG;
		break;
	case UVFAT_TYPE_LNK:
		sb->st_mode |= S_IFLNK;
		break;
	case UVFAT_TYPE_BLK:
		sb->st_mode |= S_IFBLK;
		break;
	case UVFAT_TYPE_CHR:
		sb->st_mode |= S_IFCHR;
		break;
	case UVFAT_TYPE_FIFO:
		sb->st_mode |= S_IFIFO;
		break;
	case UVFAT_TYPE_SOCK:
		sb->st_mode |= S_IFSOCK;
		break;
	case UVFAT_TYPE_DIR:
		sb->st_mode |= S_IFDIR;
		break;
	}
	sb->st_size = st.Size;
	sb->st_uid = st.Uid;
	dt.dt_year = st.Time.Year;
	dt.dt_mon = st.Time.Month;
	dt.dt_day = st.Time.Day;
	dt.dt_hour = st.Time.Hour;
	dt.dt_min = st.Time.Minute;
	dt.dt_sec = st.Time.Second;
	sb->st_mtimespec.tv_sec = clock_ymdhms_to_secs(&dt);
	sb->st_mtimespec.tv_nsec = 0;
	return (0);
}

int
uvfat_closedir(f)
	struct open_file *f;
{
	int *fd;
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if (f == NULL || (fd = f->f_fsdata) == NULL)
		return (EBADF);
	uvfat_ctx.Device = f;
	error = UVFAT_CloseDir(&uvfat_ctx, *fd);
	free(fd, sizeof(*fd));
	f->f_fsdata = NULL;
	if (error != 0)
		return (EIO);
	return (0);
}

/*
 * A symbolic link `to', to `from': a file of the name it points to.
 */
int
uvfat_link(f, from, to)
	struct open_file *f;
	const char *from, *to;
{
	char name[UVFAT_PATH_MAX];
	UVFAT_STAT st;
	int fd, n, error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, to, name)) == 0) {
		uvfat_ctx.Device = f;
		if ((fd = UVFAT_Open(&uvfat_ctx, name, UVFAT_WRITE)) < 0)
			return (EIO);
		n = UVFAT_Write(&uvfat_ctx, fd, from, strlen(from));
		UVFAT_Close(&uvfat_ctx, fd);
		if (n < 0)
			return (EIO);
		if (UVFAT_GetStat(&uvfat_ctx, name, &st) != 0)
			return (EIO);
		st.Type = UVFAT_TYPE_LNK;
		if ((error = UVFAT_SetStat(&uvfat_ctx, name, &st)) != 0)
			return (EIO);
	}
	return (error);
}

int
uvfat_mkdir(f, path, mode)
	struct open_file *f;
	const char *path;
	int mode;
{
	char name[UVFAT_PATH_MAX];
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if ((error = UVFAT_MakeDir(&uvfat_ctx, name)) != 0)
			return (EIO);
	}
	return (error);
}

int
uvfat_unlink(f, path)
	struct open_file *f;
	const char *path;
{
	char name[UVFAT_PATH_MAX];
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if ((error = UVFAT_Remove(&uvfat_ctx, name)) != 0)
			return (EIO);
	}
	return (error);
}

int
uvfat_rmdir(f, path)
	struct open_file *f;
	const char *path;
{
	char name[UVFAT_PATH_MAX];
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if ((error = UVFAT_RemoveDir(&uvfat_ctx, name)) != 0)
			return (EIO);
	}
	return (error);
}

int
uvfat_rename(f, from, to)
	struct open_file *f;
	const char *from, *to;
{
	char fromname[UVFAT_PATH_MAX];
	char toname[UVFAT_PATH_MAX];
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 &&
	    (error = uvfat_path(f, from, fromname)) == 0 &&
	    (error = uvfat_path(f, to, toname)) == 0) {
		uvfat_ctx.Device = f;
		if ((error = UVFAT_Rename(&uvfat_ctx, fromname, toname)) != 0)
			return (EIO);
	}
	return (error);
}

int
uvfat_mknod(f, path, mode, dev)
	struct open_file *f;
	const char *path;
	mode_t mode;
	int dev;
{
	char name[UVFAT_PATH_MAX];
	UVFAT_STAT st;
	u_int16_t type;
	int fd, error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) != 0)
		return (error);
	switch (mode & S_IFMT) {
	case S_IFIFO:
		type = UVFAT_TYPE_FIFO;
		break;
	case S_IFCHR:
		type = UVFAT_TYPE_CHR;
		break;
	case S_IFBLK:
		type = UVFAT_TYPE_BLK;
		break;
	case S_IFSOCK:
		type = UVFAT_TYPE_SOCK;
		break;
	default:
		return (EINVAL);
	}
	if ((error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if ((fd = UVFAT_Open(&uvfat_ctx, name, UVFAT_WRITE)) < 0)
			return (EIO);
		if (UVFAT_Close(&uvfat_ctx, fd) != 0)
			return (EIO);
		if (UVFAT_GetStat(&uvfat_ctx, name, &st) != 0)
			return (EIO);
		st.Type = type;
		st.Dev = dev;
		if ((error = UVFAT_SetStat(&uvfat_ctx, name, &st)) != 0)
			return (EIO);
	}
	return (error);
}

int
uvfat_chmod(f, path, mode)
	struct open_file *f;
	const char *path;
	int mode;
{
	char name[UVFAT_PATH_MAX];
	UVFAT_STAT st;
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if (UVFAT_GetStat(&uvfat_ctx, name, &st) != 0)
			return (EIO);
		st.Mode = mode & ALLPERMS;
		if ((error = UVFAT_SetStat(&uvfat_ctx, name, &st)) != 0)
			return (EIO);
	}
	return (error);
}

int
uvfat_chown(f, path, uid, gid)
	struct open_file *f;
	const char *path;
	int uid, gid;
{
	char name[UVFAT_PATH_MAX];
	UVFAT_STAT st;
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if (UVFAT_GetStat(&uvfat_ctx, name, &st) != 0)
			return (EIO);
		st.Uid = uid;
		if ((error = UVFAT_SetStat(&uvfat_ctx, name, &st)) != 0)
			return (EIO);
	}
	return (error);
}

/*
 * Set a file's time: `times' (struct timeval[2]) its access and modification times, or
 * NULL for 2000-01-01.
 */
int
uvfat_utimes(f, path, times)
	struct open_file *f;
	const char *path;
	const void *times;
{
	const struct timeval *tv = times;
	char name[UVFAT_PATH_MAX];
	UVFAT_STAT st;
	struct clock_ymdhms dt;
	int error;

	if (UVFAT_Initialize(&uvfat_ctx) != 0)
		return (EIO);
	if ((error = uvfat_mount(f)) == 0 && (error = uvfat_path(f, path, name)) == 0) {
		uvfat_ctx.Device = f;
		if (UVFAT_GetStat(&uvfat_ctx, name, &st) != 0)
			return (EIO);
		if (tv != NULL) {
			clock_secs_to_ymdhms(tv[1].tv_sec, &dt);
			st.Time.Year = dt.dt_year;
			st.Time.Month = dt.dt_mon;
			st.Time.Day = dt.dt_day;
			st.Time.Hour = dt.dt_hour;
			st.Time.Minute = dt.dt_min;
			st.Time.Second = dt.dt_sec;
		} else {
			st.Time.Year = 2000;
			st.Time.Month = 1;
			st.Time.Day = 1;
			st.Time.Hour = 0;
			st.Time.Minute = 0;
			st.Time.Second = 0;
		}
		if ((error = UVFAT_SetStat(&uvfat_ctx, name, &st)) != 0)
			return (EIO);
	}
	return (error);
}
