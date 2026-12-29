/*
 * content_size_checker.h: Background size-calculation JobItem classes for
 * SceContentManager (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8101b5b4..0x8101e9ec).
 */
#ifndef CONTENT_MANAGER_CONTENT_SIZE_CHECKER_H
#define CONTENT_MANAGER_CONTENT_SIZE_CHECKER_H

#include <scetypes.h>
#include <job/job.h>
#include <std/string>

#define CM_SIZE_ERROR_CANCELED		((int)0x80108D01u)
#define CM_SIZE_ERROR_NO_CALLBACK	((int)0x80108D02u)
#define CM_SIZE_ERROR_OUT_OF_MEMORY	((int)0x80108D03u)

typedef void (*CmSizeCheckCallback)(SceUInt64 size, int result, void *userData);
typedef void (*CmMcFreeSpaceCallback)(SceUInt64 maxSize, SceUInt64 freeSize, int result,
				      void *userData);
typedef void (*CmPsp2SizeCallback)(SceUInt64 appSize, SceUInt64 umassSize, SceUInt64 bookSize,
				   int result, void *userData);

/* Shared helper (sub_8108E580): sceIoDevctl(dev, 0x3001, ...) */
int cmGetDeviceFreeSpace(const char *devName, SceUInt64 *outMaxSize, SceUInt64 *outFreeSize);

/* Base JobItem holding a single 64-bit size result (vt 0x810c9474). */
class ContentSizeJobBase : public paf::job::JobItem {
public:
	ContentSizeJobBase(const char *name, CmSizeCheckCallback cb, void *userData);
	virtual ~ContentSizeJobBase();

	SceUInt64 m_size;
	CmSizeCheckCallback m_callback;
	void *m_userData;
};

/* vt 0x810c931c */
class SceContentSizeDirectorySizeChecker : public ContentSizeJobBase {
public:
	SceContentSizeDirectorySizeChecker(const paf::string &path, CmSizeCheckCallback cb,
					   void *userData);
	virtual ~SceContentSizeDirectorySizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	paf::string m_path;
};

/* vt 0x810c9354 */
class SceMcFreeSpaceSizeChecker : public paf::job::JobItem {
public:
	SceMcFreeSpaceSizeChecker(CmMcFreeSpaceCallback cb, void *userData);
	virtual ~SceMcFreeSpaceSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_maxSize;
	SceUInt64 m_freeSize;
	CmMcFreeSpaceCallback m_callback;
	void *m_userData;
};

/* vt 0x810c9370 */
class SceContentSizePsp2SizeChecker : public paf::job::JobItem {
public:
	SceContentSizePsp2SizeChecker(CmPsp2SizeCallback cb, void *userData);
	virtual ~SceContentSizePsp2SizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_appSize;
	SceUInt64 m_umassSize;
	SceUInt64 m_bookSize;
	CmPsp2SizeCallback m_callback;
	void *m_userData;
};

/* vt 0x810c938c */
class SceContentSizePspSizeChecker : public paf::job::JobItem {
public:
	SceContentSizePspSizeChecker(CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizePspSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_size;
	CmSizeCheckCallback m_callback;
	void *m_userData;
};

/* vt 0x810c93a8 */
class SceContentSizePs1SizeChecker : public paf::job::JobItem {
public:
	SceContentSizePs1SizeChecker(CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizePs1SizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_size;
	CmSizeCheckCallback m_callback;
	void *m_userData;
};

/* vt 0x810c93c4 */
class SceContentSizePsmSizeChecker : public paf::job::JobItem {
public:
	SceContentSizePsmSizeChecker(CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizePsmSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_size;
	CmSizeCheckCallback m_callback;
	void *m_userData;
};

/* vt 0x810c93e0 */
class SceContentSizePspSavedataSizeChecker : public paf::job::JobItem {
public:
	SceContentSizePspSavedataSizeChecker(CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizePspSavedataSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_size;
	CmSizeCheckCallback m_callback;
	void *m_userData;
};

/* vt 0x810c93fc */
class SceContentSizePs1SavedataSizeChecker : public paf::job::JobItem {
public:
	SceContentSizePs1SavedataSizeChecker(CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizePs1SavedataSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_size;
	CmSizeCheckCallback m_callback;
	void *m_userData;
};

/* vt 0x810c9418 */
class SceContentSizeDownloadDirSizeChecker : public ContentSizeJobBase {
public:
	SceContentSizeDownloadDirSizeChecker(CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizeDownloadDirSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	char m_mountPoint[16];
	paf::string m_bgdlPath;
	paf::string m_pspBgdlPath;
};

/* vt 0x810c9434 */
class SceContentSizeThemeSizeChecker : public paf::job::JobItem {
public:
	SceContentSizeThemeSizeChecker(CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizeThemeSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	SceUInt64 m_size;
	CmSizeCheckCallback m_callback;
	void *m_userData;
};

/* vt 0x810c9450 */
class SceContentSizeMediaSizeChecker : public ContentSizeJobBase {
public:
	SceContentSizeMediaSizeChecker(int mediaType, CmSizeCheckCallback cb, void *userData);
	virtual ~SceContentSizeMediaSizeChecker();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

	int m_mediaType;
};

#endif /* CONTENT_MANAGER_CONTENT_SIZE_CHECKER_H */
