/*
 * backup_restore_tar.cpp: the tree walk that makes a .psvimg's entries and the restore that
 * reads them back (a file name of ours). parse_main2, Processor, GenerateTarData, TarTree,
 * PrepareRestoreDir, RestorePath and RestoreTree are Sony's names (its messages).
 */
#include <stddef.h>
#include <scetypes.h>
#include <sceerror.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <kernel/iofilemgr_dirent.h>
#include <kernel/threadmgr.h>
#include <ces/libces_ucs.h>
#include <bXCe/bxce_internal.h>
extern "C" {
#include <kernel/openpsid.h>
#include <libkernel/libkernel.h>
#include <appmgr/appmgr.h>
#include <vshbridge/vshbridge.h>
}

#include "backup_restore_internal.h"

#define TAR_BUF_SIZE		0x100000	/* what one read or write moves */
#define TAR_BUF_ALIGN		64
#define TAR_BLOCK_SIZE		0x400		/* an entry's data is padded to this */
#define TAR_PADDING_CHAR	'+'

#define XML_PATH_MAX		256
#define XML_VALUE_MAX		128

#define CHECK_PATH_MAX		256
#define CHECK_MOUNT_POINT_MAX	64

/* what parse_main2's Processor matches: the element and its attributes */
static const char *s_xmlTargetPath = NULL;
static const XmlAttribute *s_xmlConditions = NULL;
static int s_xmlConditionCount = 0;
static int s_xmlMatchCount = 0;
static int s_xmlResultCount = 0;
static XmlResult *s_xmlResults = NULL;
static char s_xmlPathLength = 0;

TarHeader *g_tarHeader = NULL;
TarTailer *g_tarTailer = NULL;
const char *g_restoreErrorTest = NULL;	/* the restore error test file (SceBackupRestore_5FFEA932) */

static char s_xmlValue[XML_VALUE_MAX];
static char s_xmlPath[XML_PATH_MAX + 1];

SceUInt64 g_tarDataSize;		/* what GenerateTarData read from files */

/* bXCe's handler for parse_main2: copies the attribute named by the first result of each
 * element at the target path whose attributes hold all the conditions */
class Processor : public bXCe::Sax::DocumentHandler {
public:
	Processor(const char *targetPath, const XmlAttribute *conditions, int conditionCount,
		  XmlResult *results)
	{
		s_xmlTargetPath = targetPath;
		s_xmlConditions = conditions;
		s_xmlConditionCount = conditionCount;
		s_xmlResults = results;
		s_xmlMatchCount = 0;
		s_xmlResultCount = 0;
		s_xmlPath[0] = '\0';
		s_xmlValue[0] = '\0';
	}

	virtual int startDocument(void *userData);
	virtual int startElement(void *userData, const char *name, int length,
				 const bXCe::AttributeList *attrList);
	virtual int characters(void *userData, const char *ch, int length);
	virtual int endElement(void *userData, const char *name, int length);
	virtual int endDocument(void *userData);
	virtual int skippedText(void *userData, int tokenType, const char *text, int length);
	virtual int entityData(void *userData, int entityType, const char *name, int length);
	virtual void fatalError(void *userData, int errCode);
};

int Processor::startDocument(void *userData)
{
	sce_paf_strncat(s_xmlPath, "/", sizeof(s_xmlPath));
	s_xmlPathLength = 1;
	return 0;
}

int Processor::startElement(void *userData, const char *name, int length,
			    const bXCe::AttributeList *attrList)
{
	int i;
	int j;

	if (s_xmlPathLength + length > XML_PATH_MAX)
		return 0;
	sce_paf_strncat(s_xmlPath, name, length);
	sce_paf_strncat(s_xmlPath, "/", 1);
	s_xmlPathLength += length + 1;
	if (sce_paf_strcmp(s_xmlPath, s_xmlTargetPath) == 0) {
		s_xmlMatchCount = 0;
		for (i = 0; i < attrList->getLength(); i++) {
			const bXCe::Attr *attr = (const bXCe::Attr *)attrList->getAttribute(i);
			const char *attrName = attr->getName();
			const char *attrValue = attr->getValue();

			if (s_xmlConditionCount != 0) {
				for (j = 0; j < s_xmlConditionCount; j++) {
					const XmlAttribute *condition = &s_xmlConditions[j];

					if (sce_paf_strcmp(attrName, condition->name) == 0 &&
					    sce_paf_strcmp(attrValue, condition->value) == 0)
						s_xmlMatchCount++;
				}
			}
			if (sce_paf_strcmp(attrName, s_xmlResults[0].name) == 0)
				sce_paf_strncpy(s_xmlValue, attrValue, sizeof(s_xmlValue));
		}
		if (s_xmlMatchCount == s_xmlConditionCount || s_xmlConditionCount == 0) {
			char *value = s_xmlResults[s_xmlResultCount++].value;

			sce_paf_strncpy(value, s_xmlValue, sce_paf_strlen(s_xmlValue) + 1);
		}
	} else {
		/* what the debug build printed */
		for (i = 0; i < attrList->getLength(); i++)
			attrList->getAttribute(i);
	}
	return 0;
}

int Processor::characters(void *userData, const char *ch, int length)
{
	return 0;
}

int Processor::endElement(void *userData, const char *name, int length)
{
	s_xmlPathLength -= length;
	s_xmlPath[s_xmlPathLength - 1] = '\0';
	s_xmlPathLength--;
	return 0;
}

int Processor::endDocument(void *userData)
{
	return 0;
}

int Processor::skippedText(void *userData, int tokenType, const char *text, int length)
{
	return 0;
}

int Processor::entityData(void *userData, int entityType, const char *name, int length)
{
	return 0;
}

void Processor::fatalError(void *userData, int errCode)
{
}

int parse_main2(const char *xml, int size, bool skipWhiteSpace, bool resolveEntity,
		const char *targetPath, const XmlAttribute *conditions, int conditionCount,
		XmlResult *results, int resultCount)
{
	int ret;
	bXCe::Sax::Parser *parser = new bXCe::Sax::Parser();

	if (parser == NULL) {
		ret = SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		ret = parser->initialize(NULL);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			parser->setResolveEntity(resolveEntity);
			parser->setSkipIgnorableWhiteSpace(skipWhiteSpace);
			Processor *processor = new Processor(targetPath, conditions, conditionCount,
							     results);
			if (processor == NULL) {
				ret = SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
				BACKUP_RESTORE_PRINT_ERROR();
			} else {
				parser->setDocumentHandler(processor);
				ret = parser->parse(xml, size, true);
				if (ret != 0)
					BACKUP_RESTORE_PRINT_ERROR();
			}
			if (processor != NULL)
				delete processor;
		}
	}
	if (parser != NULL) {
		parser->terminate();
		delete parser;
	}
	return ret;
}

/* the path is UTF-8 without a byte order mark */
static inline int checkPathEncoding(const char *path, SceSize length)
{
	SceCesUcsContext context;
	uint32_t size = 0;
	uint32_t ucs2Length = 0;
	uint32_t code = 0;
	int ret;

	ret = sceCesUtf8ToUtf32((const uint8_t *)path, length, &size, &code);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (size == 3 && code == 0xFEFF) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	sceClibMemset(&context, 0, sizeof(context));
	ret = sceCesUcsContextInit(&context);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = sceCesUtf8StrGetUcs2Len(&context, (const uint8_t *)path, length, &size, &ucs2Length);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* the path is under the mount point once both are resolved */
int checkPathInMountPoint(const char *path, const char *mountPoint)
{
	char rawPath[CHECK_PATH_MAX];
	char rawMountPoint[CHECK_MOUNT_POINT_MAX];
	SceSize length;
	int ret;

	sce_paf_memset(rawPath, 0, sizeof(rawPath));
	sce_paf_memset(rawMountPoint, 0, sizeof(rawMountPoint));
	sce_paf_printf_dummy();
	if (path == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	if (mountPoint == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	length = sceClibStrnlen(path, CHECK_PATH_MAX);
	if (length > CHECK_PATH_MAX - 1) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	if (sceClibStrnlen(mountPoint, CHECK_MOUNT_POINT_MAX) > CHECK_MOUNT_POINT_MAX - 1) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	ret = checkPathEncoding(path, length);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = sceAppMgrGetRawPath(path, rawPath, sizeof(rawPath));
	if (ret < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = sceAppMgrGetRawPath(mountPoint, rawMountPoint, sizeof(rawMountPoint));
	if (ret < 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	length = sceClibStrnlen(rawMountPoint, sizeof(rawMountPoint));
	sce_paf_printf_dummy();
	if (sce_paf_strncmp(rawPath, rawMountPoint, length) != 0) {
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		sce_paf_printf_dummy();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	return 0;
}

static char s_tarBufferArea[TAR_BUF_SIZE + TAR_BUF_ALIGN];

SceUIntPtr roundUp(SceUIntPtr value, SceSize align)
{
	return (value + align - 1) / align * align;
}

static char *s_tarBuffer = (char *)roundUp((SceUIntPtr)s_tarBufferArea, TAR_BUF_ALIGN);

/* an entry: its header, a regular file's data padded to a block, and its tailer */
int GenerateTarData(const char *path, SceIoStat *stat, bool psidBound, BackupTarget *target,
		    Pipe *out)
{
	const char *relativePath = path + sce_paf_strlen(target->path);
	int readError = 0;
	int result;
	int ret;

	g_tarHeader->init();
	result = 0;
	if (psidBound)
		g_tarHeader->setPsidBound();
	g_tarHeader->setStat(stat);
	g_tarHeader->setPaths(target->getImagePath(), target->enabled, relativePath);
	ret = out->write2(g_tarHeader->getData(), g_tarHeader->getSize(), NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (SCE_STM_ISREG(stat->st_mode)) {
		SceUInt64 dataSize = 0;
		SceUInt64 padding;
		SceUID fd = sceIoOpen(path, BACKUP_O_PWLOCK | SCE_O_RDONLY, 0);

		if (fd < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			readError = fd;
		} else {
			for (;;) {
				int readSize = sceIoRead(fd, s_tarBuffer, TAR_BUF_SIZE);

				if (readSize < 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					readError = readSize;
					break;
				}
				if (readSize == 0)
					break;
				ret = out->write2(s_tarBuffer, readSize, NULL);
				if (ret != 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					break;
				}
				dataSize += readSize;
				g_tarDataSize += readSize;
			}
			if (sceIoClose(fd) != 0)
				BACKUP_RESTORE_PRINT_ERROR();
			if (ret != 0)
				return ret;
		}
		if (readError != 0) {
			if (readError == SCE_ERROR_ERRNO_ENODEV)
				return readError;
			/* what could not be read is written as it stands in the buffer */
			while (dataSize < stat->st_size) {
				int size = stat->st_size - dataSize <= TAR_BUF_SIZE ?
					   stat->st_size - dataSize : TAR_BUF_SIZE;

				ret = out->write2(s_tarBuffer, size, NULL);
				if (ret != 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					return ret;
				}
				dataSize += size;
			}
		}
		padding = 0;
		if ((dataSize & (TAR_BLOCK_SIZE - 1)) != 0)
			padding = TAR_BLOCK_SIZE - (dataSize & (TAR_BLOCK_SIZE - 1));
		if (padding != 0) {
			sce_paf_memset(s_tarBuffer, TAR_PADDING_CHAR, padding);
			s_tarBuffer[padding - 1] = '\n';
			ret = out->write2(s_tarBuffer, padding, NULL);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				return ret;
			}
		}
	}
	g_tarTailer->init();
	if (readError != 0)
		g_tarTailer->setError();
	ret = out->write2(g_tarTailer->getData(), g_tarTailer->getSize(), NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return result;
}

/* the backup's first stage thread: every white-listed tree into the pipe */
int TarTree(SceSize argSize, void *argp)
{
	int i;
	TarTreeArg *arg = *(TarTreeArg **)argp;
	BackupWhiteList *whiteList = arg->whiteList;
	Pipe *out = arg->out;
	bool checkPfs = arg->checkPfs;
	TarTailer **tailer = NULL;
	TarHeader **header = NULL;
	DirIterator iterator;
	SceIoDirent dirent;
	SceIoStat stat;
	SceKernelOpenPsId psid;
	char path[DIR_ITERATOR_PATH_MAX];
	SceUID dir = -1;
	int status = 0;
	bool isEmpty;
	bool abort;
	int ret;

	ret = createTarHeader(TAR_FORMAT_VERSION_2, &g_tarHeader);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto exit;
	}
	header = &g_tarHeader;
	ret = createTarTailer(TAR_FORMAT_VERSION_2, &g_tarTailer);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto exit;
	}
	tailer = &g_tarTailer;
	ret = sceKernelGetOpenPsId(&psid);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto exit;
	}
	for (i = 0; ; i++) {
		BackupTarget *target = whiteList->items[i];

		if (target == NULL) {
			ret = 0;
			break;
		}
		if (target->fpBefore != NULL) {
			abort = false;
			ret = target->fpBefore(&abort);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				if (abort)
					break;
				continue;
			}
		}
		ret = sceIoGetstat(target->path, &stat);
		if (ret != 0 && ret != SCE_ERROR_ERRNO_ENOENT) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto final;
		}
		if (dir != -1) {
			sceIoDclose(dir);
			dir = -1;
		}
		if (checkPfs) {
			ret = sceIoDopen(target->path);
			if (ret < 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				goto final;
			}
			dir = ret;
			ret = vshAppMgrCheckPfsMounted(target->path);
			if (ret < 0) {
				BACKUP_RESTORE_PRINT_ERROR();
			} else if (ret > 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				ret = SCE_BACKUP_RESTORE_ERROR_PFS_MOUNTED;
			}
			if (ret < 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				sceIoDclose(dir);
				dir = -1;
				goto final;
			}
		}
		if (SCE_STM_ISREG(stat.st_mode)) {
			ret = GenerateTarData(target->path, &stat, false, target, out);
			if (ret == 0)
				continue;
			BACKUP_RESTORE_PRINT_ERROR();
			goto final;
		}
		ret = iterator.init(target->path);
		if (ret == 0) {
			for (;;) {
				ret = iterator.getEntry(&dirent, &isEmpty);
				if (ret == SCE_ERROR_ERRNO_ENODEV)
					break;
				if (ret != 0 || isEmpty) {
					if (iterator.depth != 0) {
						iterator.decrementDepth();
						continue;
					}
				} else {
					if (sce_paf_strlen(iterator.path) + sce_paf_strlen(dirent.d_name) + 1 >
					    sizeof(path)) {
						BACKUP_RESTORE_PRINT_ERROR();
						continue;
					}
					sce_paf_strncpy(path, iterator.path, sizeof(path));
					sce_paf_strncat(path, dirent.d_name,
							sizeof(path) - sce_paf_strlen(dirent.d_name));
					if (target->skipList != NULL &&
					    matchPatternList(target->skipList, path) != 0 &&
					    sce_paf_strlen(path) != sce_paf_strlen(target->path))
						continue;
					bool psidBound = false;
					if (target->psidBoundList != NULL)
						psidBound = matchPatternList(target->psidBoundList, path) != 0;
					ret = GenerateTarData(path, &dirent.d_stat, psidBound, target, out);
					if (ret == SCE_ERROR_ERRNO_ENODEV)
						break;
					if (ret == 0) {
						if (SCE_STM_ISDIR(dirent.d_stat.st_mode))
							iterator.incrementDepth(dirent.d_name);
						continue;
					}
					BACKUP_RESTORE_PRINT_ERROR();
				}
				ret = iterator.final();
				break;
			}
		}
final:
		if (target->fpFinal != NULL) {
			abort = false;
			status = target->fpFinal(&abort, ret);
			if (status != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				if (!abort && ret == 0)
					continue;
				if (ret == 0)
					ret = status;
				break;
			}
		}
		if (ret != 0)
			break;
	}
	if (dir != -1)
		sceIoDclose(dir);
exit:
	if (ret != 0) {
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		status = out->setStatus(PIPE_STATUS_EOF, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret != 0 ? ret : status);
	if (*tailer != NULL) {
		delete *tailer;
		*tailer = NULL;
	}
	if (*header != NULL) {
		delete *header;
		*header = NULL;
	}
	return 0;
}

/* a PSP game's license restored to the PSP emulator's temporary game directory */
#define RESTORE_LICENSE_PATH	"ux0:pspemu/temp/game/PSP/LICENSE"

/* vshIoChstat: the attribute word (st_attr) too */
#define RESTORE_CST_ATTR	0x10000

/* a failed read of the image: a cancel stays one; otherwise a short read is a broken image */
static inline int readError(int ret, SceSize readSize, SceSize expected)
{
	if (ret != SCE_BACKUP_RESTORE_ERROR_CANCELED)
		ret = readSize == expected ? ret : SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	return ret;
}

/* RestorePath: an entry to its file or directory; from replaces to at the front of its path */
int RestorePath(TarHeader *header, Pipe *in, RestoreErrorList *errorList, SceInt64 maxFileSize,
		const char *from, const char *to)
{
	int bits = 0;
	SceIoStat *stat;
	SceSize readSize;
	char path[DIR_ITERATOR_PATH_MAX];
	SceUInt64 remaining;
	SceUID fd;
	bool tooLarge;
	int ret;

	header->getStat(&stat);
	ret = header->getTargetPath(path, sizeof(path));
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	tooLarge = false;
	paf::string targetPath(path);
	if (from != NULL && to != NULL) {
		ret = checkPathInMountPoint(path, from);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = checkPathInMountPoint(path, RESTORE_LICENSE_PATH);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				return ret;
			}
		}
		int pos = targetPath.find(from, 0, sce_paf_strlen(from));
		if (pos >= 0) {
			targetPath.replace(pos, sce_paf_strlen(from), to, 0, sce_paf_strlen(to));
			sce_paf_strncpy(path, targetPath.c_str(), sizeof(path));
		}
	}
	if (maxFileSize > 0 && stat->st_size > maxFileSize) {
		BACKUP_RESTORE_PRINT_ERROR();
		errorList->add(path, SCE_BACKUP_RESTORE_ERROR_FILE_TOO_LARGE);
		tooLarge = true;
	}
	if (SCE_STM_ISDIR(stat->st_mode)) {
		ret = sceIoMkdir(path, 06);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
	} else {
		fd = sceIoOpen(path, BACKUP_O_PWLOCK | SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 06);
		if (fd < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			return fd;
		}
		remaining = stat->st_size;
		while (remaining != 0) {
			/* an entry's data in the image is a whole number of blocks */
			SceSize size = TAR_BUF_SIZE;

			if (remaining < TAR_BUF_SIZE)
				size = (remaining + TAR_BLOCK_SIZE - 1) & ~(TAR_BLOCK_SIZE - 1);

			ret = in->read2(s_tarBuffer, size, &readSize);
			if (ret != 0 || readSize != size) {
				BACKUP_RESTORE_PRINT_ERROR();
				if (ret == 0)
					ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
				break;
			}
			int length = remaining >= readSize ? readSize : remaining;
			if (!tooLarge) {
				ret = sceIoWrite(fd, s_tarBuffer, length);
				if (ret < 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					break;
				}
			}
			ret = 0;
			remaining -= length;
		}
		sceIoClose(fd);
		if (ret != 0)
			return ret;
	}
	if (!tooLarge) {
		if ((stat->st_mode & SCE_STM_RWU) != 0)
			bits = SCE_CST_MODE;
		bits |= SCE_CST_CT | SCE_CST_AT | SCE_CST_MT;
		if (SCE_STM_ISREG(stat->st_mode))
			bits |= SCE_CST_SIZE;
		if (stat->st_attr != 0)
			bits |= RESTORE_CST_ATTR;
		ret = vshIoChstat(path, stat, bits);
		if (ret < 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			dumpStat(stat);
			return ret;
		}
	}
	ret = in->read2(g_tarTailer->getData(), g_tarTailer->getSize(), &readSize);
	if (ret != 0 || readSize != TAR_BLOCK_SIZE) {
		BACKUP_RESTORE_PRINT_ERROR();
		/* Sony compares with the size of the tailer's pointer */
		ret = readError(ret, readSize, sizeof(g_tarTailer));
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (!g_tarTailer->isValid()) {
		BACKUP_RESTORE_PRINT_ERROR();
		g_tarTailer->dump();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	if (g_tarTailer->hasError()) {
		/* its data was not read when the image was made */
		if (SCE_STM_ISREG(stat->st_mode)) {
			ret = sceIoRemove(path);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				return ret;
			}
		} else {
			ret = sceIoRmdir(path);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				return ret;
			}
		}
		errorList->add(path, SCE_BACKUP_RESTORE_ERROR_FILE_BROKEN);
		BACKUP_RESTORE_PRINT_ERROR();
	}
	return ret;
}

/* an entry another console's image holds for its own OpenPsId: read past, not restored */
int SkipPath(TarHeader *header, Pipe *in)
{
	SceIoStat *stat;
	SceSize readSize;
	char path[DIR_ITERATOR_PATH_MAX];
	int ret;

	header->getStat(&stat);
	ret = header->getTargetPath(path, sizeof(path));
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	if (!SCE_STM_ISDIR(stat->st_mode)) {
		SceUInt64 remaining = stat->st_size;

		while (remaining != 0) {
			/* an entry's data in the image is a whole number of blocks */
			SceSize size = TAR_BUF_SIZE;

			if (remaining < TAR_BUF_SIZE)
				size = (remaining + TAR_BLOCK_SIZE - 1) & ~(TAR_BLOCK_SIZE - 1);

			ret = in->read2(s_tarBuffer, size, &readSize);
			if (ret != 0 || readSize != size) {
				BACKUP_RESTORE_PRINT_ERROR();
				ret = readError(ret, readSize, size);
				BACKUP_RESTORE_PRINT_ERROR();
				break;
			}
			int length = remaining >= readSize ? readSize : remaining;
			remaining -= length;
		}
		if (ret != 0)
			return ret;
	}
	ret = in->read2(g_tarTailer->getData(), g_tarTailer->getSize(), &readSize);
	if (ret == 0 && readSize == TAR_BLOCK_SIZE) {
		if (!g_tarTailer->isValid()) {
			BACKUP_RESTORE_PRINT_ERROR();
			g_tarTailer->dump();
			ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
		}
		return ret;
	}
	BACKUP_RESTORE_PRINT_ERROR();
	ret = readError(ret, readSize, sizeof(g_tarTailer));
	BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

/* the directories down to an entry's parent; from replaces to at the front of the path */
int PrepareRestoreDir(TarHeader *header, const char *from, const char *to)
{
	char *parentPath;
	SceIoStat *stat = NULL;
	char *relativePath = NULL;
	char dir[DIR_ITERATOR_PATH_MAX];
	int ret;

	header->getParentPath(&parentPath);
	paf::string targetPath(parentPath);
	if (from != NULL && to != NULL) {
		ret = checkPathInMountPoint(parentPath, from);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = checkPathInMountPoint(parentPath, RESTORE_LICENSE_PATH);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				return ret;
			}
		}
		int pos = targetPath.find(from, 0, sce_paf_strlen(from));
		if (pos >= 0) {
			targetPath.replace(pos, sce_paf_strlen(from), to, 0, sce_paf_strlen(to));
			parentPath = (char *)targetPath.c_str();
		}
	}
	const char *next = parentPath;
	bool last = false;
	for (;;) {
		const char *slash = sce_paf_strchr(next, '/');

		if (slash == NULL) {
			if (parentPath[sce_paf_strlen(parentPath) - 1] == '/' || last)
				break;
			slash = parentPath + sce_paf_strlen(parentPath);
			last = true;
		}
		int length = slash - parentPath;
		sce_paf_strncpy(dir, parentPath, length);
		dir[length] = '\0';
		header->getStat(&stat);
		header->getRelativePath(&relativePath);
		if (sce_paf_strlen(relativePath) == 0 && SCE_STM_ISREG(stat->st_mode))
			break;
		ret = sceIoMkdir(dir, 06);
		if (ret != 0 && ret != SCE_ERROR_ERRNO_EEXIST) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
		if (vshIoChstat(dir, stat, SCE_CST_MT) < 0)
			BACKUP_RESTORE_PRINT_ERROR();
		next = slash + 1;
	}
	return 0;
}

/* a white-list target's own directory, each level with the target's mode for it */
static inline int prepareTargetDir(TarHeader *header, BackupTarget *target, const char *from,
				   const char *to)
{
	SceIoStat *stat = NULL;
	char *relativePath = NULL;
	const char *imagePath = target->getImagePath();
	const char *targetDir = imagePath;
	char dir[DIR_ITERATOR_PATH_MAX];
	paf::string targetPath(imagePath);
	int ret;

	if (from != NULL && to != NULL) {
		int pos = targetPath.find(from, 0, sce_paf_strlen(from));
		if (pos >= 0) {
			targetPath.replace(pos, sce_paf_strlen(from), to, 0, sce_paf_strlen(to));
			targetDir = targetPath.c_str();
		} else if (sce_paf_strncmp(from, imagePath, sce_paf_strlen(imagePath)) == 0) {
			targetDir = to;
		}
	}
	const char *next = targetDir;
	int level = 0;
	bool last = false;
	for (;;) {
		const char *slash = sce_paf_strchr(next, '/');

		if (slash == NULL) {
			if (targetDir[sce_paf_strlen(targetDir) - 1] == '/' || last)
				break;
			slash = targetDir + sce_paf_strlen(targetDir);
			last = true;
		}
		int length = slash - targetDir;
		sce_paf_strncpy(dir, targetDir, length);
		dir[length] = '\0';
		header->getStat(&stat);
		header->getRelativePath(&relativePath);
		if (sce_paf_strlen(relativePath) == 0 && SCE_STM_ISREG(stat->st_mode))
			break;
		SceMode mode = 06;
		if (target->dirModes != NULL)
			mode = target->dirModes[level];
		ret = sceIoMkdir(dir, mode);
		if (ret != 0 && ret != SCE_ERROR_ERRNO_EEXIST) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
		if (vshIoChstat(dir, stat, SCE_CST_MT) < 0)
			BACKUP_RESTORE_PRINT_ERROR();
		next = slash + 1;
		level++;
	}
	return 0;
}

/* the restore's last stage thread: the image's entries from the pipe to their paths */
int RestoreTree(SceSize argSize, void *argp)
{
	int status = 0;
	BackupTarget *target = NULL;
	TarHeader *header = NULL;
	RestoreTreeArg *arg = *(RestoreTreeArg **)argp;
	BackupWhiteList *whiteList = arg->whiteList;
	const SceKernelOpenPsId *imagePsid = arg->psid;
	SceUInt64 version = arg->version;
	Pipe *in = arg->in;
	RestoreErrorList *errorList = arg->errorList;
	SceInt64 maxFileSize = arg->maxFileSize;
	const char *from = arg->from;
	const char *to = arg->to;
	TarTailer **tailer = NULL;
	TarHeader **headerRef = NULL;
	SceKernelOpenPsId psid;
	SceSize readSize;
	char *parentPath;
	char *relativePath;
	int attr;
	int ret;

	(void)argSize;
	ret = createTarHeader(version, &header);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto exit;
	}
	headerRef = &header;
	ret = createTarTailer(version, &g_tarTailer);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto exit;
	}
	tailer = &g_tarTailer;
	ret = sceKernelGetOpenPsId(&psid);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto exit;
	}
	for (;;) {
		ret = in->read2(header->getData(), header->getSize(), &readSize);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			break;
		}
		if (readSize != 0 && readSize < header->getSize()) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
			break;
		}
		if (readSize == 0)
			break;
		if (!header->isValid()) {
			BACKUP_RESTORE_PRINT_ERROR();
			header->dump();
			ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
			break;
		}
		header->getPaths(&parentPath, &attr, &relativePath);
		if (target == NULL || sce_paf_strncmp(target->getImagePath(), parentPath,
						      sce_paf_strlen(target->getImagePath())) != 0) {
			/* the next target */
			if (target != NULL && target->fpRestoreFinal != NULL) {
				ret = target->fpRestoreFinal(attr, 0);
				/* Sony tests status, not what the callback returned */
				if (status != 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					goto exit;
				}
			}
			find(whiteList, parentPath, &target);
			if (target == NULL) {
				BACKUP_RESTORE_PRINT_ERROR();
				ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
				goto exit;
			}
			ret = prepareTargetDir(header, target, from, to);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				goto exit;
			}
			if (target->fpRestoreBefore != NULL) {
				ret = target->fpRestoreBefore(attr);
				if (ret != 0)
					goto exit;
			}
		}
		bool otherConsole = false;
		if (header->isPsidBound() && sce_paf_memcmp(&psid, imagePsid, sizeof(psid)) != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			otherConsole = true;
		}
		if (otherConsole) {
			ret = SkipPath(header, in);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				break;
			}
		} else {
			ret = PrepareRestoreDir(header, from, to);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				break;
			}
			ret = RestorePath(header, in, errorList, maxFileSize, from, to);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				break;
			}
		}
	}
	if (target != NULL && target->fpRestoreFinal != NULL) {
		status = target->fpRestoreFinal(attr, ret);
		if (status != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			if (ret == 0)
				ret = status;
		}
	}
exit:
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			status = in->setStatus(PIPE_STATUS_CLOSED, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	if (*tailer != NULL) {
		delete *tailer;
		*tailer = NULL;
	}
	if (*headerRef != NULL) {
		delete *headerRef;
		*headerRef = NULL;
	}
	return 0;
}
