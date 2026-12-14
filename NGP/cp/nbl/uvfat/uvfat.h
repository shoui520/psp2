/*
 * UVFAT: Sony's FAT file system library (FAT12, FAT16 and FAT32, with long names), with
 * UVFAT12 and UVFAT16, FATs that keep a Unix file's mode, type, owner and device number in
 * the bytes of its directory entry that FAT leaves to the creation time. NBL's uvfat.c
 * mounts it on its disk devices.
 */
#ifndef _UVFAT_H_
#define _UVFAT_H_

#include <sys/types.h>

#define	UVFAT_MAX_VOLUME	6	/* volumes mounted at once */
#define	UVFAT_MAX_FILE		3	/* files: 0 the library's own, 1 and 2 opened */
#define	UVFAT_MAX_BUSY		6
#define	UVFAT_PATH_MAX		256
#define	UVFAT_SECTOR_SIZE	512
#define	UVFAT_FILE_BUFSIZE	0x20000		/* a file's cluster buffer */
#define	UVFAT_FAT_BUFSIZE	0x1fffd0	/* a volume's FAT, a word per cluster */
#define	UVFAT_MAX_CLUSTER	0x7fff4		/* the clusters that FAT holds */

/* the FAT's last-cluster mark, as the library keeps it whatever the FAT */
#define	UVFAT_EOC		0x0fffffff

/* the root directory's cluster in a path's lookup */
#define	UVFAT_ROOT		0xfff0

/* the library's errors */
#define	UVFAT_EOPEN		(-1)	/* the file is open */
#define	UVFAT_EBADF		(-2)	/* the file is not open that way */
#define	UVFAT_ENOENT		(-4)	/* no such file */
#define	UVFAT_EPATH		(-5)	/* the path is not on a volume */
#define	UVFAT_ETYPE		(-6)	/* a directory where a file is wanted, or not one */
#define	UVFAT_ECHAIN		(-7)	/* past the cluster chain's end */
#define	UVFAT_EROFS		(-8)	/* the volume is read-only */
#define	UVFAT_EEXIST		(-9)	/* the file exists */
#define	UVFAT_ENOSPC		(-10)	/* no free cluster, or no free volume */
#define	UVFAT_ENOMEM		(-15)
#define	UVFAT_E2BIG		(-16)	/* more clusters than the FAT buffer holds */
#define	UVFAT_ESECSIZE		(-17)	/* a sector or FAT size the volume cannot take */
#define	UVFAT_EFORMAT		(-21)	/* no such FAT type to format */
#define	UVFAT_EMFILE		(-22)	/* every file is open */
#define	UVFAT_ENOTEMPTY		(-31)	/* the directory holds files */
#define	UVFAT_EINVAL		(-32)
#define	UVFAT_EIO		(-34)
#define	UVFAT_EBUSY		(-48)	/* the volume is mounted */

/* how a file is opened (UVFAT_FILE's State) */
#define	UVFAT_CLOSED		0
#define	UVFAT_READ		1
#define	UVFAT_WRITE		2	/* created or truncated */
#define	UVFAT_DIR		3	/* a directory, read */
#define	UVFAT_RDWR		6	/* written in place */
#define	UVFAT_SCAN		7

/* a file's type (UVFAT_STAT's Type) */
#define	UVFAT_TYPE_REG		0
#define	UVFAT_TYPE_LNK		1
#define	UVFAT_TYPE_BLK		2
#define	UVFAT_TYPE_CHR		3
#define	UVFAT_TYPE_FIFO		4
#define	UVFAT_TYPE_SOCK		5
#define	UVFAT_TYPE_DIR		6

/* a directory entry's attributes */
#define	UVFAT_ATTR_RDONLY	0x01
#define	UVFAT_ATTR_HIDDEN	0x02
#define	UVFAT_ATTR_SYSTEM	0x04
#define	UVFAT_ATTR_VOLUME	0x08
#define	UVFAT_ATTR_DIR		0x10
#define	UVFAT_ATTR_ARCHIVE	0x20
#define	UVFAT_ATTR_UNIX		0x80	/* the sticky bit */
#define	UVFAT_ATTR_LFN		0x0f	/* a long name's entry */

#define	UVFAT_DELETED		0xe5	/* a deleted entry's first byte */
#define	UVFAT_LFN_LAST		0x40	/* the last of a long name's entries */
#define	UVFAT_LFN_CHARS		13	/* a long name's characters per entry */

/* the partition boot record's FAT32 part */
typedef struct {
	u_int32_t	SectorsPerFAT32;
	u_int16_t	ExtFlags;
	u_int16_t	FSVersion;
	u_int32_t	RootCluster;
	u_int16_t	FSInfo;
	u_int16_t	BackupBoot;
	u_int8_t	reserved[12];
	u_int8_t	DriveNum;
	u_int8_t	Reserve1;
	u_int8_t	ExtraBootID;
	u_int8_t	VolumeSerial[4];
	char		Label[11];
	char		FileSystem[8];
} UVFAT_PBR32;

/* the partition boot record's FAT12 and FAT16 part */
typedef struct {
	u_int8_t	DriveNum;
	u_int8_t	Reserve1;
	u_int8_t	ExtraBootID;
	u_int8_t	VolumeSerial[4];
	char		Label[11];
	char		FileSystem[8];
} UVFAT_PBR16;

/* the partition boot record, its first 92 bytes */
typedef struct {
	u_int8_t	Jmp[3];
	char		Version[8];
	u_int8_t	SectorSizeLo;
	u_int8_t	SectorSizeHi;
	u_int8_t	SectorsPerCluster;
	u_int16_t	ReserveSectorNum;
	u_int8_t	FATNum;
	u_int8_t	RootDirEntryLo;
	u_int8_t	RootDirEntryHi;
	u_int8_t	LogicalSectorLo;
	u_int8_t	LogicalSectorHi;
	u_int8_t	MediaID;
	u_int16_t	SectorsPerFAT;
	u_int16_t	SectorsPerHead;
	u_int16_t	HeadNum;
	u_int32_t	HiddenSectors;
	u_int32_t	LogicalSector2;
	union {
		UVFAT_PBR16	Fat16;
		UVFAT_PBR32	Fat32;
	} Ext;
} UVFAT_PBR;

/* a FAT12 or FAT16 volume's partition boot record: the 64 bytes such a volume keeps */
typedef struct {
	u_int8_t	Jmp[3];
	char		Version[8];
	u_int8_t	SectorSizeLo;
	u_int8_t	SectorSizeHi;
	u_int8_t	SectorsPerCluster;
	u_int16_t	ReserveSectorNum;
	u_int8_t	FATNum;
	u_int8_t	RootDirEntryLo;
	u_int8_t	RootDirEntryHi;
	u_int8_t	LogicalSectorLo;
	u_int8_t	LogicalSectorHi;
	u_int8_t	MediaID;
	u_int16_t	SectorsPerFAT;
	u_int16_t	SectorsPerHead;
	u_int16_t	HeadNum;
	u_int32_t	HiddenSectors;
	u_int32_t	LogicalSector2;
	UVFAT_PBR16	Fat16;
} UVFAT_PBR_FAT16;

/* a partition's entry in the master boot record */
typedef struct {
	u_int8_t	BootID;
	u_int8_t	StartCHS[3];		/* head, sector, cylinder */
	u_int8_t	SystemID;
	u_int8_t	EndCHS[3];
	u_int32_t	StartSector;
	u_int32_t	Sectors;
} UVFAT_PARTITION;

/* a directory entry */
typedef struct {
	u_int8_t	Name[8];
	u_int8_t	Ext[3];
	u_int8_t	Attr;
	u_int8_t	NTRes;
	u_int8_t	CrtTimeTenth;	/* UVFAT: the group's mode, the type and the owner */
	u_int16_t	CrtTime;	/* UVFAT: a device's number */
	u_int16_t	CrtDate;
	u_int16_t	AccDate;
	u_int16_t	ClusterHi;	/* FAT32 */
	u_int16_t	WrtTime;
	u_int16_t	WrtDate;
	u_int16_t	Cluster;
	u_int32_t	Size;
} UVFAT_DIRENT;

/* a long name's entry */
typedef struct {
	u_int8_t	Ord;
	u_int8_t	Name1[10];
	u_int8_t	Attr;
	u_int8_t	Type;
	u_int8_t	Checksum;
	u_int8_t	Name2[12];
	u_int16_t	Cluster;
	u_int8_t	Name3[4];
} UVFAT_LFNENT;

/* a time */
typedef struct {
	u_int16_t	Year;
	u_int16_t	Month;
	u_int16_t	Day;
	u_int16_t	Hour;
	u_int16_t	Minute;
	u_int16_t	Second;
} UVFAT_TIME;

/* a file's status */
typedef struct {
	u_int16_t	Mode;		/* its permissions */
	u_int16_t	Type;		/* UVFAT_TYPE_* */
	u_int16_t	Dev;		/* a device's number */
	u_int16_t	Uid;
	u_int32_t	Size;
	UVFAT_TIME	Time;		/* its last write */
	u_int32_t	Cluster;	/* its first cluster */
} UVFAT_STAT;

/* a volume */
typedef struct {
	char		*Name;		/* the path it is mounted at */
	int		Removable;	/* its FAT is read again on each use */
	int		State;		/* 2 mounted */
	u_int16_t	DataStart;	/* the root directory's sector; FAT32: the data's */
	u_int16_t	RootSectors;
	u_int32_t	Clusters;
	UVFAT_PBR	*Pbr;
	int		PbrDirty;
	u_int32_t	*Fat;		/* the FAT, a word per cluster */
	int		FatDirty;
	int		FatType;	/* 12, 16 or 32 */
	u_int32_t	MaxCluster;	/* the first cluster number past the FAT's */
} UVFAT_VOLUME;

/* a file */
typedef struct {
	char		Path[UVFAT_PATH_MAX];
	char		*Name;		/* its name, after Path's last '/' */
	int		State;		/* UVFAT_CLOSED, UVFAT_READ, ... */
	int		reserved;
	u_int32_t	DirCluster;	/* its directory's first cluster */
	UVFAT_VOLUME	*Volume;
	UVFAT_STAT	Stat;
	u_int32_t	Position;
	u_int8_t	*Buffer;	/* a cluster's */
	u_int32_t	BufCluster;	/* the cluster in Buffer */
	u_int32_t	BufIndex;	/* its index in the file, UVFAT_EOC for none */
	int		BufDirty;
} UVFAT_FILE;

typedef struct {
	int		State;
	UVFAT_VOLUME	*Volume;
} UVFAT_BUSY;

/* the library's state */
typedef struct {
	UVFAT_VOLUME	Volume[UVFAT_MAX_VOLUME];
	UVFAT_PBR	Pbr[UVFAT_MAX_VOLUME];
	u_int32_t	*FatBuf[UVFAT_MAX_VOLUME];
	UVFAT_FILE	File[UVFAT_MAX_FILE];
	UVFAT_BUSY	Busy[UVFAT_MAX_BUSY];
	char		Cwd[UVFAT_PATH_MAX];
	struct open_file *Device;	/* the device the volumes are on */
} UVFAT_CONTEXT;

/* UVFAT_Fsck()'s options */
#define	UVFAT_FSCK_REPAIR	0x01	/* repair what the check finds */

/* UVFAT_Format()'s modes */
#define	UVFAT_FORMAT_NORMAL	4
#define	UVFAT_FORMAT_CLEAR	5	/* the device is cleared first */

/* UVFAT_FORMAT_OPT's FatType */
#define	UVFAT_FORMAT_FAT12	0x01
#define	UVFAT_FORMAT_FAT16	0x02
#define	UVFAT_FORMAT_UVFAT12	0x11
#define	UVFAT_FORMAT_UVFAT16	0x12

/* UVFAT_Format()'s options */
typedef struct {
	u_int8_t	Verbose;
	u_int8_t	NoWrite;
	u_int8_t	FatType;
	u_int8_t	FatNum;
	u_int32_t	BlockSize;
	u_int32_t	reserved;	/* nothing reads or writes it (mkfs clears it) */
} UVFAT_FORMAT_OPT;

/* whether a file or a busy slot uses vol, in `busy' */
#define	UVFAT_VOLUME_BUSY(ctx, vol, busy) do {					\
	int i_;									\
										\
	(busy) = (ctx)->File[0].State != UVFAT_CLOSED && (ctx)->File[0].Volume == (vol); \
	if ((ctx)->File[1].State != UVFAT_CLOSED && (ctx)->File[1].Volume == (vol))	\
		(busy) = 1;							\
	if ((ctx)->File[2].State != UVFAT_CLOSED && (ctx)->File[2].Volume == (vol))	\
		(busy) = 1;							\
	for (i_ = 0; i_ < UVFAT_MAX_BUSY; i_++)					\
		if ((ctx)->Busy[i_].State != 0 && (ctx)->Busy[i_].Volume == (vol))	\
			(busy) = 1;						\
} while (0)

/* uvfat_if.c */
int	UVFAT_Initialize __P((UVFAT_CONTEXT *));
int	UVFAT_Mount __P((UVFAT_CONTEXT *, char *, int));
int	UVFAT_Open __P((UVFAT_CONTEXT *, const char *, u_int));
int	UVFAT_Close __P((UVFAT_CONTEXT *, u_int));
int	UVFAT_Read __P((UVFAT_CONTEXT *, u_int, void *, u_int));
int	UVFAT_Write __P((UVFAT_CONTEXT *, u_int, const void *, u_int));
int	UVFAT_Seek __P((UVFAT_CONTEXT *, u_int, u_int, u_int, int *));
int	UVFAT_OpenDir __P((UVFAT_CONTEXT *, const char *));
int	UVFAT_ReadDir __P((UVFAT_CONTEXT *, u_int, char *, UVFAT_STAT *));
int	UVFAT_CloseDir __P((UVFAT_CONTEXT *, u_int));
int	UVFAT_GetClusterSize __P((UVFAT_CONTEXT *, char *));
int	UVFAT_GetFreeSectors __P((UVFAT_CONTEXT *, char *, u_int32_t *));
u_int32_t	UVFAT_GetNextCluster __P((UVFAT_CONTEXT *, u_int32_t, UVFAT_VOLUME *));
int	UVFAT_GetSectorSize __P((UVFAT_CONTEXT *));
u_int32_t	UVFAT_GetSectors __P((UVFAT_CONTEXT *));
u_int32_t	UVFAT_GetFreeCluster __P((UVFAT_CONTEXT *, UVFAT_VOLUME *));
void	UVFAT_GetShortName __P((UVFAT_CONTEXT *, const u_int8_t *, char *));
int	UVFAT_MakeShortName __P((UVFAT_CONTEXT *, const char *, u_int8_t *, u_int));
int	UVFAT_StartDir __P((UVFAT_CONTEXT *, u_int, u_int32_t, UVFAT_VOLUME *));
int	UVFAT_BackDir __P((UVFAT_CONTEXT *, u_int));
int	UVFAT_GetFullPath __P((UVFAT_CONTEXT *, const char *, char *));
int	UVFAT_FlushDir __P((UVFAT_CONTEXT *, u_int));
int	UVFAT_WriteDirEntry __P((UVFAT_CONTEXT *, u_int, const UVFAT_DIRENT *,
	    const UVFAT_LFNENT *));
int	UVFAT_ReadDirEntry __P((UVFAT_CONTEXT *, u_int, UVFAT_DIRENT *, UVFAT_LFNENT *));
u_int32_t	UVFAT_GetClusterBytes __P((UVFAT_VOLUME *));
int	UVFAT_LookupDir __P((UVFAT_CONTEXT *, const char *, u_int32_t, UVFAT_VOLUME *,
	    UVFAT_STAT *));
int	UVFAT_LookupPath __P((UVFAT_CONTEXT *, const char *, u_int32_t *, UVFAT_VOLUME **,
	    UVFAT_STAT *));
int	UVFAT_GetDefaultTime __P((UVFAT_CONTEXT *, UVFAT_TIME *));
int	UVFAT_GetTime __P((UVFAT_CONTEXT *, UVFAT_TIME *));
u_int16_t	UVFAT_PackDate __P((UVFAT_CONTEXT *, const UVFAT_TIME *));
u_int16_t	UVFAT_PackTime __P((UVFAT_CONTEXT *, const UVFAT_TIME *));
int	UVFAT_SetEntryStat __P((UVFAT_CONTEXT *, const UVFAT_STAT *, UVFAT_DIRENT *,
	    UVFAT_VOLUME *));
int	UVFAT_Flush __P((UVFAT_CONTEXT *, u_int));
int	UVFAT_OpenDevice __P((UVFAT_CONTEXT *, int));
int	UVFAT_CloseDevice __P((UVFAT_CONTEXT *));
int	UVFAT_ClearDevice __P((UVFAT_CONTEXT *));
int	UVFAT_ReadSector __P((UVFAT_CONTEXT *, daddr_t, size_t, void *));
int	UVFAT_WriteSector __P((UVFAT_CONTEXT *, daddr_t, size_t, const void *));
u_int32_t	UVFAT_GetDeviceSize __P((UVFAT_CONTEXT *));
int	UVFAT_GetBlockSize __P((UVFAT_CONTEXT *));
int	UVFAT_CloseAll __P((UVFAT_CONTEXT *));
int	UVFAT_GetFreeSize __P((UVFAT_CONTEXT *, char *));
int	UVFAT_ReleaseVolume __P((UVFAT_CONTEXT *, UVFAT_VOLUME *, int));
void	UVFAT_FreeFAT __P((UVFAT_CONTEXT *, UVFAT_VOLUME *));
int	UVFAT_ReadFAT __P((UVFAT_CONTEXT *, UVFAT_VOLUME *));
int	UVFAT_WriteFAT __P((UVFAT_CONTEXT *, UVFAT_VOLUME *));
int	UVFAT_CreateEntry __P((UVFAT_CONTEXT *, const char *, u_int32_t, UVFAT_VOLUME *,
	    UVFAT_STAT *));
int	UVFAT_UpdateEntry __P((UVFAT_CONTEXT *, const char *, u_int32_t, UVFAT_VOLUME *,
	    UVFAT_STAT *));
int	UVFAT_DeleteEntry __P((UVFAT_CONTEXT *, const char *, u_int32_t, UVFAT_VOLUME *,
	    u_int32_t *));
int	UVFAT_GetEntryStat __P((UVFAT_CONTEXT *, const UVFAT_DIRENT *, UVFAT_STAT *,
	    UVFAT_VOLUME *));
void	UVFAT_UnpackTime __P((UVFAT_CONTEXT *, UVFAT_TIME *, u_int16_t, u_int16_t));

/* uvfat_rawio.c */
int	UVFAT_AllocateFATBuf __P((UVFAT_CONTEXT *, UVFAT_VOLUME *));
u_int32_t	UVFAT_GetDeviceClusters __P((UVFAT_CONTEXT *, UVFAT_VOLUME *));
int	UVFAT_LoadVolume __P((UVFAT_CONTEXT *, const char *, int));
int	UVFAT_ReadCluster __P((UVFAT_CONTEXT *, u_int32_t, UVFAT_VOLUME *, void *));
int	UVFAT_WriteCluster __P((UVFAT_CONTEXT *, u_int32_t, UVFAT_VOLUME *, const void *));
int	UVFAT_FStat __P((UVFAT_CONTEXT *, u_int, UVFAT_STAT *));

/* uvfat_util.c */
int	UVFAT_Fsck __P((UVFAT_CONTEXT *, char *, u_int *));
int	UVFAT_Format __P((UVFAT_CONTEXT *, char *, int, UVFAT_FORMAT_OPT *));
int	UVFAT_SetStat __P((UVFAT_CONTEXT *, const char *, UVFAT_STAT *));
int	UVFAT_GetStat __P((UVFAT_CONTEXT *, const char *, UVFAT_STAT *));
int	UVFAT_Remove __P((UVFAT_CONTEXT *, const char *));
int	UVFAT_Rename __P((UVFAT_CONTEXT *, const char *, const char *));
int	UVFAT_MakeDir __P((UVFAT_CONTEXT *, const char *));
int	UVFAT_RemoveDir __P((UVFAT_CONTEXT *, const char *));

#endif /* _UVFAT_H_ */
