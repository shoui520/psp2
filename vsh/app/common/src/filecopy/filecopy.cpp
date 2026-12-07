/*
 * filecopy: walks the source tree and hands each file to a Replicator.
 */
#include <iofilemgr/iofilemgr_common.h>
#include <std/string>
#include <std/string.h>
#include "filecopy_internal.h"

using namespace paf;

extern "C" char *sce_paf_strtok(char *str, const char *delimiters);

int CopyFile(const char *srcPath, const char *dstPath, int64_t size);
int AsyncInstall(const char *srcDir, const char *dstDir, FileCopyFilter filter);

static SceUID s_ticket;		/* one count for each free Replicator slot */
static Replicator *s_replicator[FILECOPY_REPLICATOR_MAX];

int CopyFile(const char *srcPath, const char *dstPath, int64_t size)
{
	int ret = 0;

	ret = sceKernelWaitSema(s_ticket, 1, NULL);
	if (ret != 0) {
#line 229
		FILECOPY_PRINT_ERROR("sceKernelWaitSema Error\n");
		return ret;
	}
	for (uint32_t i = 0; i < FILECOPY_REPLICATOR_MAX; i++) {
		Replicator *replicator = s_replicator[i];

		if (replicator != NULL && replicator->isFinished()) {
			ret = replicator->join();
			delete replicator;
			s_replicator[i] = NULL;
			if (ret != 0) {
#line 241
				FILECOPY_PRINT_ERROR("Replicator join is Error...!\n");
				return ret;
			}
		}
	}

	Replicator **slot = NULL;

	for (uint32_t i = 0; i < FILECOPY_REPLICATOR_MAX; i++) {
		if (s_replicator[i] == NULL) {
			slot = &s_replicator[i];
			break;
		}
	}
	if (slot == NULL) {
		ret = FILECOPY_ERROR;
#line 257
		FILECOPY_PRINT_ERROR("gReplicator get Error...!\n");
		return ret;
	}
	*slot = new Replicator(srcPath, dstPath, size, s_ticket, &ret);
	if (*slot == NULL) {
		ret = FILECOPY_ERROR;
#line 264
		FILECOPY_PRINT_ERROR("Replicator create Error...!\n");
		return ret;
	}
	if (ret != 0) {
#line 268
		FILECOPY_PRINT_ERROR("Replicator is Error...!\n");
	}
	return ret;
}

int AsyncInstall(const char *srcDir, const char *dstDir, FileCopyFilter filter)
{
	Dir dir;
	DirEnt entry;
	int ret = dir.Open(srcDir);

	if (ret < 0) {
#line 167
		FILECOPY_PRINT_ERROR("pafDir.Open() Error srcDirPath = %s error = 0x%08x\n", srcDir,
				     ret);
		return ret;
	}
	for (;;) {
		ret = dir.Read(&entry);
		if (ret < 0) {
			if (ret == SCE_PAF_ERROR_DIR_NO_MORE_ENTRY) {
				ret = 0;
			} else {
#line 178
				FILECOPY_PRINT_ERROR("paf::Dir.Open Error\n");
			}
			break;
		}

		string srcPath(srcDir);

		srcPath += "/";
		srcPath.append(entry.name);

		string dstPath(dstDir);

		dstPath += "/";
		dstPath.append(entry.name);
		if (entry.type != DirEnt::Type_Dir) {
			if (filter == NULL || filter(&entry, srcDir))
				ret = CopyFile(srcPath.c_str(), dstPath.c_str(), entry.size);
		} else if (filter == NULL || filter(&entry, srcDir)) {
			SceIoStat stat;

			Dir::Create(dstPath.c_str(), 0407);
			FileCopyMemPool::SetDirectorySize();
			ret = AsyncInstall(srcPath.c_str(), dstPath.c_str(), filter);
			sce_paf_memset(&stat, 0, sizeof(stat));
			if (sceIoGetstat(srcPath.c_str(), &stat) == 0)
				ret = sceIoChstat(dstPath.c_str(), &stat,
						  SCE_CST_MODE | SCE_CST_CT | SCE_CST_AT | SCE_CST_MT);
		}
		if (ret < 0)
			break;
	}
	dir.Close();
	return ret;
}

static inline int initialize(common::SharedPtr<Buffer> *buffers, uint32_t bufferCount,
			     int32_t clusterSize)
{
	int ret = sceKernelCreateSema("SceFileCopyTicket", 0, FILECOPY_REPLICATOR_MAX,
				      FILECOPY_REPLICATOR_MAX, NULL);

	s_ticket = ret;
	if (ret < 0) {
#line 120
		FILECOPY_PRINT_ERROR("CreateSema Error\n");
		return ret;
	}
	ret = FileCopyMemPool::Initialize(buffers, bufferCount, clusterSize);
	for (uint32_t i = 0; i < FILECOPY_REPLICATOR_MAX; i++)
		s_replicator[i] = NULL;
	return ret;
}

int fileCopy(const char *srcDir, const char *dstDir, common::SharedPtr<Buffer> *buffers,
	     uint32_t bufferCount, FileCopyFilter filter)
{
	Dir dir;

	if (!Dir::IsExist(dstDir)) {
#line 63
		FILECOPY_PRINT_ERROR("File path(%s) is not exist...\n", dstDir);
		return FILECOPY_ERROR;
	}

	string path(srcDir);
	char *device = sce_paf_strtok(const_cast<char *>(path.c_str()), ":");
	SceIoDevInfo info;

	sceClibStrncat(device, ":", 1);

	int ret = sceIoDevctl(device, 0x3001, NULL, 0, &info, sizeof(info));

	if (ret == 0) {
		ret = initialize(buffers, bufferCount, info.clusterSize);
		if (ret == 0)
			ret = AsyncInstall(srcDir, dstDir, filter);
	}
	for (uint32_t i = 0; i < FILECOPY_REPLICATOR_MAX; i++) {
		Replicator *replicator = s_replicator[i];

		if (replicator != NULL) {
			if (ret == 0)
				replicator->join();
			delete replicator;
			s_replicator[i] = NULL;
		}
	}
	FileCopyMemPool::Finalize();
	if (s_ticket > 0)
		sceKernelDeleteSema(s_ticket);
	return ret;
}

int64_t fileCopyGetWroteSize(void)
{
	return FileCopyMemPool::GetWroteFileSize();
}
