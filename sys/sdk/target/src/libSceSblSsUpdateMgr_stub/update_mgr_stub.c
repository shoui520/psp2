/*
 * The user side of SceSblSsUpdateMgr's system calls, as the stub library links them into a
 * program: each wrapper reaches the system call of its name with a leading underscore, the
 * package calls with their arguments in a SceKernelSpackageArgs block (the library's and the
 * file's names ours; the order is cui_setupper's). UPDATE_MGR_STUB_ALL_CALLS builds the
 * library with every call of the service, as dbrecovery_plugin links it.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <modulemgr/certified_file.h>
#include <update_mgr/update_mgr.h>
#ifdef UPDATE_MGR_STUB_VSH
#include <libdeflt.h>
#endif


int sceSblUsVerifyPup(const char *path)
{
	return _sceSblUsVerifyPup(path);
}

int sceSblUsVerifyPupHeader(const char *path)
{
	return _sceSblUsVerifyPupHeader(path);
}

#ifdef UPDATE_MGR_STUB_ALL_CALLS
int sceSblUsVerifyPupSegment(const char *path, SceUInt64 segmentIndex)
{
	return _sceSblUsVerifyPupSegment(path, segmentIndex);
}
#endif

int sceSblUsVerifyPupSegmentById(const char *path, SceUInt64 segmentId)
{
	return _sceSblUsVerifyPupSegmentById(path, segmentId);
}

#ifdef UPDATE_MGR_STUB_ALL_CALLS
int sceSblUsVerifyPupWatermark(const char *path)
{
	return _sceSblUsVerifyPupWatermark(path);
}

int sceSblUsVerifyPupAdditionalSign(const char *path)
{
	return _sceSblUsVerifyPupAdditionalSign(path);
}
#endif

int sceSblUsUpdateSpackage(int packageType, void *addr, SceSize size, uint32_t flags,
			   uint32_t *requestId)
{
	SceKernelSpackageArgs args;

	sceClibMemset(&args, 0, sizeof(args));
	args.arg_size = sizeof(args);
	args.package_type = packageType;
	args.addr = addr;
	args.size = size;
	args.flags = flags;
	return _sceSblUsUpdateSpackage(packageType, &args, requestId);
}

int sceSblUsInspectSpackage(int packageType, void *addr, SceSize size, uint32_t flags,
			    uint32_t *requestId)
{
	SceKernelSpackageArgs args;

	sceClibMemset(&args, 0, sizeof(args));
	args.arg_size = sizeof(args);
	args.package_type = packageType;
	args.addr = addr;
	args.size = size;
	args.flags = flags;
	return _sceSblUsInspectSpackage(packageType, &args, requestId);
}

int sceSblUsExtractSpackage(int packageType, void *addr, SceSize size, uint32_t flags,
			    uint32_t *requestId)
{
	SceKernelSpackageArgs args;

	sceClibMemset(&args, 0, sizeof(args));
	args.arg_size = sizeof(args);
	args.package_type = packageType;
	args.addr = addr;
	args.size = size;
	args.flags = flags;
	return _sceSblUsExtractSpackage(packageType, &args, requestId);
}

/*
 * The extracted package comes back as a buffer of the update service's: its chunk's data, past
 * the certified-file header and the package's two records, is copied to the caller's buffer.
 */
#ifdef UPDATE_MGR_STUB_VSH
/* The VSH's library also takes a deflated chunk, where the package's sizes differ. */
int sceSblUsGetExtractSpackage(int nodeType, uint32_t requestId, uint32_t extension,
			       SceSize bufferSize, void *buffer)
{
	SceKernelSpackageArgs args;
	const SceSblUsExtractedSpackage *package;
	const char *file;
	uint64_t offset;
	uint64_t dataOffset;
	unsigned int adler = 0;
	int ret;

	if (buffer == NULL)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	sceClibMemset(&args, 0, sizeof(args));
	args.package_type = nodeType;
	args.extension[0] = extension;
	args.extension[1] = bufferSize;
	args.arg_size = sizeof(args);
	ret = _sceSblUsGetExtractSpackage(nodeType, requestId, &args);
	if (ret != 0)
		return ret;
	file = args.addr;
	offset = ((const cf_header *)file)->file_offset;
	package = (const SceSblUsExtractedSpackage *)(file + offset);
	dataOffset = offset + sizeof(*package);
	if (bufferSize < package->chunk.size)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (package->info.decryptedSize == package->info.finalSize) {
		sceClibMemcpy(buffer, file + dataOffset, package->chunk.size);
		return 0;
	}
	if (sceZlibDecompress(buffer, bufferSize, file + dataOffset,
			      &adler) < 0) {
		sceClibMemset(buffer, 0, bufferSize);
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	}
	return ret;
}
#else
int sceSblUsGetExtractSpackage(int nodeType, uint32_t requestId, uint32_t extension,
			       SceSize bufferSize, void *buffer)
{
	SceKernelSpackageArgs args;
	const SceSblUsExtractedSpackage *package;
	const char *file;
	SceSize offset;
	int ret;

	sceClibMemset(&args, 0, sizeof(args));
	args.arg_size = sizeof(args);
	args.package_type = nodeType;
	args.extension[0] = extension;
	args.extension[1] = bufferSize;
	ret = _sceSblUsGetExtractSpackage(nodeType, requestId, &args);
	if (ret == 0) {
		file = args.addr;
		offset = ((const cf_header *)file)->file_offset;
		package = (const SceSblUsExtractedSpackage *)(file + offset);
		if (bufferSize < offset + sizeof(*package))
			ret = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		else if (bufferSize < package->chunk.size)
			ret = SCE_SBL_US_ERROR_INVALID_ARGUMENT;
		else
			sceClibMemcpy(buffer, file + offset + sizeof(*package), package->chunk.size);
	}
	return ret;
}
#endif

int sceSblUsAllocateBuffer(SceSize size, void **buffer)
{
	return _sceSblUsAllocateBuffer(size, buffer);
}

int sceSblUsReleaseBuffer(void *buffer)
{
	return _sceSblUsReleaseBuffer(buffer);
}

int sceSblUsGetStatus(int nodeType, uint32_t requestId, uint32_t *seqNo, uint32_t *result,
		      uint32_t *progress, uint32_t *writtenRates)
{
	SceKernelSpackageArgs args;

	sceClibMemset(&args, 0, sizeof(args));
	args.arg_size = sizeof(args);
	args.seq_no = seqNo;
	args.result = result;
	args.progress = progress;
	args.written_rates = writtenRates;
	return _sceSblUsGetStatus(nodeType, requestId, &args);
}

int sceSblUsGetSpkgInfo(int packageType, SceSblUsSpkgInfo *info)
{
	return _sceSblUsGetSpkgInfo(packageType, info);
}

int sceSblUsGetUpdateMode(SceUInt8 *mode)
{
	return _sceSblUsGetUpdateMode(mode);
}

int sceSblUsSetUpdateMode(SceUInt8 mode)
{
	return _sceSblUsSetUpdateMode(mode);
}

#ifdef UPDATE_MGR_STUB_ALL_CALLS
int sceSblUsCheckSystemIntegrity(void)
{
	return _sceSblUsCheckSystemIntegrity();
}
#endif

int sceSblUsPowerControl(int operation, int flags)
{
	return _sceSblUsPowerControl(operation, flags);
}

#ifdef UPDATE_MGR_STUB_ALL_CALLS
int sceSblUsGetApplicableVersion(int type, struct UpdateApplicableVersion *version)
{
	return _sceSblUsGetApplicableVersion(type, version);
}
#endif

int sceSblUsInformUpdateStarted(int number1, int number2, const char *str, SceSize len)
{
	return _sceSblUsInformUpdateStarted(number1, number2, str, len);
}

int sceSblUsInformUpdateOngoing(int number1, int number2)
{
	return _sceSblUsInformUpdateOngoing(number1, number2);
}

int sceSblUsInformUpdateFinished(int number, const char *str, SceSize len)
{
	return _sceSblUsInformUpdateFinished(number, str, len);
}

int sceSblUsSetSwInfoInt(const char *name, SceSize nameLength, SceUInt32 value)
{
	return _sceSblUsSetSwInfoInt(name, nameLength, value);
}

int sceSblUsSetSwInfoStr(const char *name, SceSize nameLength, const char *value,
			 SceSize valueLength)
{
	return _sceSblUsSetSwInfoStr(name, nameLength, value, valueLength);
}

#ifdef UPDATE_MGR_STUB_ALL_CALLS
int sceSblUsSetSwInfoBin(const char *name, SceSize nameLength, const void *value,
			 SceSize valueLength)
{
	return _sceSblUsSetSwInfoBin(name, nameLength, value, valueLength);
}
#endif
