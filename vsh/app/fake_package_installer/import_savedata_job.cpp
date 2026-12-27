/*
 * fake_package_installer (vs0:app/NPXS10031/eboot.bin): Job_ImportPsp2RawSavedata
 * (0x8100679E..0x81008D00, FPKG/IMPRSD).
 */
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <appmgr.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include <std/vector>
#include <std/string>
#include "fpkg_common.h"

#define FPKG_RAW_SD_TEMP_MOUNT_PATH	"ux0:temp/game/fpkginst_sdcp_raw"
#define FPKG_RAW_SD_BACKUP_PATH		"ux0:temp/game/TMP_PSP2RAWSD"
#define FPKG_RAW_SD_DATA_DIR		"ux0:data"
#define FPKG_RAW_SD_DST_PATH		"ux0:data/savedata"
#define FPKG_RAW_SD_COPY_BUF_SIZE	0x10000
#define FPKG_RAW_SD_MAX_DEPTH		4
#define FPKG_RAW_SD_MAX_FILE_SIZE	0x100000000ULL
#define FPKG_RAW_SD_FINISH_SLEEP_MS	1500
#define FPKG_RAW_SD_UNMOUNT_SLEEP_MS	1000
#define FPKG_RAW_SD_WRITE_FLAGS		(SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC)

static const struct {
	const char *path;
	bool required;
} s_rawFiles[] = {
	{ "sce_sys/param.sfo", true },
	{ "sce_sys/sdslot.dat", true },
	{ "sce_sys/safemem.dat", false }
};

static int ChangeSystemFolderStatus(const char *path)
{
	SceIoStat st;
	int ret = sceIoGetstat(path, &st);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoGetstat = 0x%08x, path = %s\n",
			      "FPKG", "IMPRSD", "ChangeSystemFolderStatus", 135, ret, path);
		return ret;
	}

	if ((st.st_mode & 0x1000) == 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) invalid mode: mode = 0x%08x, path = %s\n",
			      "FPKG", "IMPRSD", "ChangeSystemFolderStatus", 140, st.st_mode, path);
		return FPKG_ERROR_IO_FAILED;
	}

	st.st_mode |= 0x186;
	ret = sceIoChstat(path, &st, 1);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoChstat = 0x%08x, path = %s\n",
			      "FPKG", "IMPRSD", "ChangeSystemFolderStatus", 147, ret, path);
		return ret;
	}
	return 0;
}

struct Job_ImportPsp2RawSavedata::CopyFileParam {
	paf::string path;
	uint32_t mode;
	uint32_t flags;
};

int Job_ImportPsp2RawSavedata::CopyFile(const CopyFileParam &src, const CopyFileParam &dst,
				       uint64_t *copiedBytes)
{
	int ret = 0;
	paf::common::SharedPtr<paf::File> srcFile =
		paf::LocalFile::Open(src.path.c_str(), src.flags, src.mode, &ret);
	if (!srcFile) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Open(src) = 0x%08x, path = %s, flag = 0x%08x, mode = 0x%08x\n",
			      "FPKG", "IMPRSD", "CopyFile", 817, ret, src.path.c_str(), src.flags, src.mode);
		if (ret == 0)
			ret = FPKG_ERROR_IO_FAILED;
		return ret;
	}
	paf::common::SharedPtr<paf::File> dstFile =
		paf::LocalFile::Open(dst.path.c_str(), dst.flags, dst.mode, &ret);
	if (!dstFile) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Open(dst) = 0x%08x, path = %s, flag = 0x%08x, mode = 0x%08x\n",
			      "FPKG", "IMPRSD", "CopyFile", 826, ret, dst.path.c_str(), dst.flags, dst.mode);
		if (ret == 0)
			ret = FPKG_ERROR_IO_FAILED;
		return ret;
	}

	paf::FileStat st;
	ret = srcFile->Getstat(&st);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) GetStat = 0x%08x, src = %s\n",
			      "FPKG", "IMPRSD", "CopyFile", 835, ret, src.path.c_str());
		return ret;
	}

	uint64_t remaining = st.st_size;
	paf::common::SharedPtr<paf::MallocBuffer> buf =
		paf::MallocBuffer::Allocate(FPKG_RAW_SD_COPY_BUF_SIZE);
	if (buf->GetAddr() == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) buffer(using fileCopy) allocate failed.\n",
			      "FPKG", "IMPRSD", "CopyFile", 843);
		return FPKG_ERROR_ALLOC_FAILED;
	}

	do {
		sceClibMemset(buf->GetAddr(), 0, FPKG_RAW_SD_COPY_BUF_SIZE);
		uint32_t chunk = remaining > FPKG_RAW_SD_COPY_BUF_SIZE
			? FPKG_RAW_SD_COPY_BUF_SIZE : static_cast<uint32_t>(remaining);
		ret = srcFile->Read(buf->GetAddr(), chunk);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Read = 0x%08x, path = %s\n",
				      "FPKG", "IMPRSD", "CopyFile", 862, ret, src.path.c_str());
			break;
		}
		if (static_cast<uint32_t>(ret) != chunk) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Read = failed, size = %u, ret = %u, path = %s\n",
				      "FPKG", "IMPRSD", "CopyFile", 867, chunk, ret, src.path.c_str());
			ret = FPKG_ERROR_COPY_FAILED;
			break;
		}
		ret = dstFile->Write(buf->GetAddr(), chunk);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Write = 0x%08x, path = %s\n",
				      "FPKG", "IMPRSD", "CopyFile", 875, ret, dst.path.c_str());
			break;
		}
		if (static_cast<uint32_t>(ret) != chunk) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Write = failed, size = %u, ret = %u, path = %s\n",
				      "FPKG", "IMPRSD", "CopyFile", 880, chunk, ret, dst.path.c_str());
			ret = FPKG_ERROR_COPY_FAILED;
			break;
		}
		remaining -= chunk;
		if (copiedBytes != NULL)
			*copiedBytes += chunk;
		ret = 0;
	} while (remaining > 0);
	if (st.st_size == 0 && copiedBytes != NULL)
		++*copiedBytes;
	if (ret < 0)
		return ret;
	return 0;
}

int Job_ImportPsp2RawSavedata::CopyFolderRecursive(const char *srcDir, const char *dstDir,
		uint64_t *copiedBytes, const CopyFileParam *options, paf::vector<paf::string> *excludes)
{
	if (srcDir == NULL || dstDir == NULL) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Invalid argument.\n",
			      "FPKG", "IMPRSD", "CopyFolderRecursive", 694);
		return FPKG_ERROR_INVALID_PARAM;
	}
	paf::Dir dir;
	int ret = dir.Open(srcDir);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Open = 0x%08x, path = %s\n",
			      "FPKG", "IMPRSD", "CopyFolderRecursive", 702, ret, srcDir);
		return ret;
	}

	paf::DirEnt entry;
	do {
		entry.type = paf::DirEnt::Type_Lnk;
		entry.size = 0;
		entry.name.assign(NULL, 0);
		ret = dir.Read(&entry);
		if (ret < 0) {
			if (ret == SCE_PAF_ERROR_DIR_NO_MORE_ENTRY)
				break;
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Read = 0x%08x, path = %s\n",
				      "FPKG", "IMPRSD", "CopyFolderRecursive", 716, ret, srcDir);
			return ret;
		}

		if (entry.type == paf::DirEnt::Type_File) {
			paf::string path;
			path = paf::string(srcDir) + "/" + entry.name;
			CopyFileParam src = { path.c_str(), 0, SCE_O_RDONLY };
			if (excludes != NULL) {
				paf::vector<paf::string>::iterator it = excludes->begin();
				for (; it != excludes->end(); ++it) {
					if (sce_paf_strcmp(path.c_str(), (*it).c_str()) == 0)
						break;
				}
				if (it != excludes->end())
					continue;
			}
			path = paf::string(dstDir) + "/" + entry.name;
			CopyFileParam dst = { path.c_str(), options ? options->mode : 6,
					      options ? options->flags : FPKG_RAW_SD_WRITE_FLAGS };
			ret = CopyFile(src, dst, copiedBytes);
			if (ret < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CopyFile = 0x%08x, name = %s, src = %s, dst = %s\n",
					      "FPKG", "IMPRSD", "CopyFolderRecursive", 760, ret,
					      entry.name.c_str(), srcDir, dstDir);
				return ret;
			}
		} else if (entry.type == paf::DirEnt::Type_Dir) {
			paf::string src = paf::string(srcDir) + "/" + entry.name;
			paf::string dst = paf::string(dstDir) + "/" + entry.name;
			if (!paf::Dir::IsDirectory(dst.c_str())) {
				ret = paf::Dir::CreateRecursive(dst.c_str(), options ? options->mode : 6);
				if (ret < 0) {
					sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CreateRecursive = 0x%08x, path = %s\n",
						      "FPKG", "IMPRSD", "CopyFolderRecursive", 780, ret, dst.c_str());
					return ret;
				}
				if (copiedBytes != NULL)
					++*copiedBytes;
			}
			ret = CopyFolderRecursive(src.c_str(), dst.c_str(), copiedBytes, options, excludes);
			if (ret < 0)
				return ret;
		}
	} while (ret >= 0);
	return 0;
}

int Job_ImportPsp2RawSavedata::CheckFolderRecursive(const char *path, unsigned *depth,
		uint64_t *total, uint64_t *allocated, const uint64_t &cluster)
{
	if (depth != NULL)
		++*depth;
	paf::Dir dir;
	int ret = dir.Open(path);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Open = 0x%08x, src = %s\n",
			      "FPKG", "IMPRSD", "CheckFolderRecursive", 587, ret, path);
		return ret;
	}

	paf::DirEnt entry;
	for (;;) {
		entry.type = paf::DirEnt::Type_Lnk;
		entry.size = 0;
		entry.name.assign(NULL, 0);
		ret = dir.Read(&entry);
		if (ret == SCE_PAF_ERROR_DIR_NO_MORE_ENTRY)
			break;
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) Read = 0x%08x, path = %s\n",
				      "FPKG", "IMPRSD", "CheckFolderRecursive", 602, ret, path);
			return ret;
		}

		if (entry.type == paf::DirEnt::Type_File) {
			if (entry.size > static_cast<int64_t>(FPKG_RAW_SD_MAX_FILE_SIZE)) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) size max: %s/%s, size = %lld\n",
					      "FPKG", "IMPRSD", "CheckFolderRecursive", 617,
					      path, entry.name.c_str(), entry.size);
				return FPKG_ERROR_FILE_TOO_LARGE;
			}
			uint64_t size = entry.size > 0 ? entry.size : 1;
			if (total != NULL)
				*total += size;
			if (allocated != NULL) {
				uint64_t unit = cluster > 1 ? cluster : 1;
				*allocated += (size + unit - 1) / unit * unit + unit;
			}
		} else if (entry.type == paf::DirEnt::Type_Dir) {
			if (depth != NULL && *depth + 1 > FPKG_RAW_SD_MAX_DEPTH) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) depth max: %s/%s\n",
					      "FPKG", "IMPRSD", "CheckFolderRecursive", 644,
					      path, entry.name.c_str());
				return FPKG_ERROR_DEPTH_EXCEEDED;
			}
			if (total != NULL)
				++*total;
			if (allocated != NULL) {
				uint64_t unit = cluster > 1 ? cluster : 1;
				*allocated += (1 + unit - 1) / unit * unit + unit;
			}
			paf::string child = paf::string(path) + "/" + entry.name;
			ret = CheckFolderRecursive(child.c_str(), depth, total, allocated, cluster);
			if (ret < 0)
				return ret;
		}
	}
	if (depth != NULL && *depth != 0)
		--*depth;
	return 0;
}

Job_ImportPsp2RawSavedata::Job_ImportPsp2RawSavedata(const char *srcPath, FpkgSavedataJobCallback callback)
	: Psp2SavedataJob("Job_ImportPsp2RawSavedata", srcPath, NULL, -1, 2, callback)
{
	SetState(0);
	sceClibMemset(&m_totalBytes, 0, sizeof(m_totalBytes) + sizeof(m_copiedBytes));
}

void Job_ImportPsp2RawSavedata::GetProgress(float *outProgress)
{
	if (outProgress == NULL)
		return;

	float val = 0.0f;
	switch (m_state) {
	case 0:
	case 1:
		val = 1.0f;
		break;
	case 2:
		if (m_totalBytes != 0) {
			float ratio = static_cast<float>(static_cast<double>(m_copiedBytes)) /
				      static_cast<float>(static_cast<double>(m_totalBytes));
			if (ratio > 1.0f)
				ratio = 1.0f;
			if (ratio > 0.0f && ratio < 0.01f)
				ratio = 0.01f;
			val = ratio * 75.0f;
		}
		val += 5.0f;
		break;
	case 3:
		val = 80.0f;
		break;
	case 4:
		val = 100.0f;
		break;
	default:
		val = m_progress;
		break;
	}
	if (val < m_progress)
		val = m_progress;
	*outProgress = val;
	m_progress = val;
}

int Job_ImportPsp2RawSavedata::ValidateRawSavedata(void)
{
	if (!paf::Dir::IsDirectory(m_srcPath.c_str())) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) path \"%s\" is not found.\n",
			      "FPKG", "IMPRSD", "ValidateRawSavedata", 323, m_srcPath.c_str());
		return FPKG_ERROR_DIR_NOT_FOUND;
	}

	for (int i = 0; i < 3; i++) {
		if (!s_rawFiles[i].required)
			continue;
		char path[260];
		sceClibMemset(path, 0, sizeof(path));
		sceClibSnprintf(path, sizeof(path), "%s/%s", m_srcPath.c_str(), s_rawFiles[i].path);
		if (!paf::LocalFile::IsFile(path)) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) file \"%s\" is not found.\n",
				      "FPKG", "IMPRSD", "ValidateRawSavedata", 342, path);
			return FPKG_ERROR_FILE_NOT_FOUND;
		}
	}

	struct {
		uint64_t maxSize;
		uint64_t freeSize;
		uint32_t clusterSize;
		uint32_t pad;
	} devInfo;
	sceClibMemset(&devInfo, 0, sizeof(devInfo));
	int ret = sceIoDevctl("ux0:", 0x3001, NULL, 0, &devInfo, sizeof(devInfo));
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) sceIoDevCtl = 0x%08x\n",
			      "FPKG", "IMPRSD", "ValidateRawSavedata", 355, ret);
		return ret;
	}

	uint64_t cluster = devInfo.clusterSize;
	unsigned depth = 0;
	uint64_t size = 0, needed = 0;
	ret = CheckFolderRecursive(m_srcPath.c_str(), &depth, &size, &needed, cluster);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CheckTargetFolderRecursive = 0x%08x\n",
			      "FPKG", "IMPRSD", "ValidateRawSavedata", 366, ret);
		return ret;
	}
	m_totalBytes = size;
	if (needed > devInfo.freeSize) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) size is empty: size_total(src) = %llu, unused = %llu\n",
			      "FPKG", "IMPRSD", "ValidateRawSavedata", 376, size, devInfo.freeSize);
		return FPKG_ERROR_NO_SPACE;
	}
	return 0;
}

int Job_ImportPsp2RawSavedata::CopyRawSavedata(void)
{
	struct Mount {
		char point[16];

		int Unmount()
		{
			if (point[0] == 0)
				return 0;
			int result = sceAppMgrUmount(point);
			if (result < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) umount = 0x%08x\n",
					      "FPKG", "IMPRSD", "Unmount", 106, result);
				return result;
			}
			sceClibMemset(point, 0, sizeof(point));
			return 0;
		}

		~Mount() { Unmount(); }
	} mount;
	sceClibMemset(mount.point, 0, sizeof(mount.point));
	int ret = vshAppMgrFakeSaveDataCreateMount(FPKG_RAW_SD_TEMP_MOUNT_PATH, mount.point);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) vshAppMgrFakeSaveDataCreateMount = 0x%08x, path = %s\n",
			      "FPKG", "IMPRSD", "CopyRawSavedata", 395, ret, FPKG_RAW_SD_TEMP_MOUNT_PATH);
		return ret;
	}

	paf::vector<paf::string> excludes;
	int error = 0;
	for (int i = 0; i < 3; i++) {
		char path[260];
		sceClibMemset(path, 0, sizeof(path));
		sceClibSnprintf(path, sizeof(path), "%s/%s", m_srcPath.c_str(), s_rawFiles[i].path);
		CopyFileParam src = { path, 0, SCE_O_RDONLY };
		sceClibMemset(path, 0, sizeof(path));
		sceClibSnprintf(path, sizeof(path), "%s/%s", mount.point, s_rawFiles[i].path);
		CopyFileParam dst = { path, 6, FPKG_RAW_SD_WRITE_FLAGS };
		ret = CopyFile(src, dst, &m_copiedBytes);
		if (ret < 0 && s_rawFiles[i].required) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CopyFile = 0x%08x, src = %s, dst = %s\n",
				      "FPKG", "IMPRSD", "CopyRawSavedata", 425, ret, src.path.c_str(), dst.path.c_str());
			error = ret;
		}
		excludes.push_back(src.path);
	}
	if (error < 0)
		return error;
	CopyFileParam options = { static_cast<const char *>(NULL), 0x186, FPKG_RAW_SD_WRITE_FLAGS };
	ret = CopyFolderRecursive(m_srcPath.c_str(), mount.point, &m_copiedBytes, &options, &excludes);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CopyFolderRecursive = 0x%08x, src = %s, dst = %s\n",
			      "FPKG", "IMPRSD", "CopyRawSavedata", 448, ret, m_srcPath.c_str(), mount.point);
		return ret;
	}
	sceClibPrintf("[%4s/%6s: %-26s] Err(%d) not implemented yet.\n",
		      "FPKG", "IMPRSD", "CheckRawSavedataFormat", 910);
	paf::thread::Sleep(FPKG_RAW_SD_UNMOUNT_SLEEP_MS);
	return mount.Unmount();
}

int Job_ImportPsp2RawSavedata::ReplaceRawSavedata(void)
{
	char dst[0x104];
	sceClibMemset(dst, 0, sizeof(dst));
	sceClibSnprintf(dst, sizeof(dst), "%s/%s", "ux0:temp/game", "TMP_PSP2RAWSD");

	if (paf::Dir::IsDirectory(FPKG_RAW_SD_DST_PATH)) {
		int ret = paf::LocalFile::RenameFile(FPKG_RAW_SD_DST_PATH, dst);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RenameFile = 0x%08x, src = %s, dst = %s\n",
				      "FPKG", "IMPRSD", "ReplaceRawSavedata", 488,
				      ret, FPKG_RAW_SD_DST_PATH, dst);
			return ret;
		}
	}

	if (!paf::Dir::IsDirectory(FPKG_RAW_SD_DATA_DIR)) {
		int ret = paf::Dir::CreateRecursive(FPKG_RAW_SD_DATA_DIR, 0x186);
		if (ret < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) CreateRecursive = 0x%08x, path = %s\n",
				      "FPKG", "IMPRSD", "ReplaceRawSavedata", 497,
				      ret, FPKG_RAW_SD_DATA_DIR);
		}
	}

	int ret = ChangeSystemFolderStatus(FPKG_RAW_SD_TEMP_MOUNT_PATH);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) ChangeSystemFolderStatus = 0x%08x, path = %s\n",
			      "FPKG", "IMPRSD", "ReplaceRawSavedata", 505,
			      ret, FPKG_RAW_SD_TEMP_MOUNT_PATH);
		if (paf::Dir::IsDirectory(FPKG_RAW_SD_TEMP_MOUNT_PATH)) {
			int rmRet = paf::Dir::RemoveRecursive(FPKG_RAW_SD_TEMP_MOUNT_PATH);
			if (rmRet < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive = 0x%08x, path = %s\n",
					      "FPKG", "IMPRSD", "ReplaceRawSavedata", 511,
					      rmRet, FPKG_RAW_SD_TEMP_MOUNT_PATH);
			}
		}
		if (paf::Dir::IsDirectory(dst)) {
			int mvRet = paf::LocalFile::RenameFile(dst, FPKG_RAW_SD_DST_PATH);
			if (mvRet < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RenameFile = 0x%08x, src = %s, dst = %s\n",
					      "FPKG", "IMPRSD", "ReplaceRawSavedata", 519,
					      mvRet, dst, FPKG_RAW_SD_DST_PATH);
			}
		}
		return ret;
	}

	ret = paf::LocalFile::RenameFile(FPKG_RAW_SD_TEMP_MOUNT_PATH, FPKG_RAW_SD_DST_PATH);
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RenameFile = 0x%08x, src = %s, dst = %s\n",
			      "FPKG", "IMPRSD", "ReplaceRawSavedata", 530,
			      ret, FPKG_RAW_SD_TEMP_MOUNT_PATH, FPKG_RAW_SD_DST_PATH);
		if (paf::Dir::IsDirectory(FPKG_RAW_SD_DST_PATH)) {
			int rmRet = paf::Dir::RemoveRecursive(FPKG_RAW_SD_DST_PATH);
			if (rmRet < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive = 0x%08x, path = %s\n",
					      "FPKG", "IMPRSD", "ReplaceRawSavedata", 536,
					      rmRet, FPKG_RAW_SD_DST_PATH);
			}
		}
		if (paf::Dir::IsDirectory(dst)) {
			int mvRet = paf::LocalFile::RenameFile(dst, FPKG_RAW_SD_DST_PATH);
			if (mvRet < 0) {
				sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RenameFile = 0x%08x, src = %s, dst = %s\n",
					      "FPKG", "IMPRSD", "ReplaceRawSavedata", 543,
					      mvRet, dst, FPKG_RAW_SD_DST_PATH);
			}
		}
		return ret;
	}

	if (paf::Dir::IsDirectory(dst)) {
		int rmRet = paf::Dir::RemoveRecursive(dst);
		if (rmRet < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveRecursive = 0x%08x, path = %s\n",
				      "FPKG", "IMPRSD", "ReplaceRawSavedata", 557,
				      rmRet, dst);
		}
	}
	return 0;
}

int32_t Job_ImportPsp2RawSavedata::Run()
{
	int state = 1;
	SetState(state);

	int ret = RemoveTempFolder();
	if (ret < 0) {
		sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
			      "FPKG", "IMPRSD", "Run", 244, ret);
		state = -1;
		SetState(state);
		return ret;
	}

	ret = ValidateRawSavedata();
	if (ret < 0) {
		state = -1;
		SetState(state);
		if (RemoveTempFolder() < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
				      "FPKG", "IMPRSD", "Run", 256, ret);
		}
		return ret;
	}

	state = 2;
	SetState(state);
	ret = CopyRawSavedata();
	if (ret < 0) {
		state = -1;
		SetState(state);
		if (RemoveTempFolder() < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
				      "FPKG", "IMPRSD", "Run", 272, ret);
		}
		return ret;
	}

	state = 3;
	SetState(state);
	ret = ReplaceRawSavedata();
	if (ret < 0) {
		state = -1;
		SetState(state);
		if (RemoveTempFolder() < 0) {
			sceClibPrintf("[%4s/%6s: %-26s] Err(%d) RemoveTempFolder = 0x%08x\n",
				      "FPKG", "IMPRSD", "Run", 289, ret);
		}
		return ret;
	}

	CleanupTempFolder();
	state = 4;
	SetState(state);
	paf::thread::Sleep(FPKG_RAW_SD_FINISH_SLEEP_MS);
	return 0;
}

void Job_ImportPsp2RawSavedata::Finish(int32_t result)
{
	sceClibPrintf("[%4s/%6s: %-26s] result = 0x%08x\n",
		      "FPKG", "IMPRSD", "Finish", result);
	Psp2SavedataJob::Finish(result);
}
