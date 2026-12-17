#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/vector>
#include <kernel/threadmgr.h>
#include <kernel/update_mgr.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <livespace_db/lsdb_keys.h>
#include "gamedata_plugin.h"

extern "C" {
int vshSblUtMgrHasStoreFlag(void);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
int sceKernelDelayThread(SceUInt32 usec);
}

int32_t gamedataWriteBufferToFile(const char *path, const void *buf, uint32_t size);
bool gamedataIsAllowLoadPspEmuWhiteList(void);

struct EmuListEntry {
	char titleId[10];
};
typedef char EmuListEntrySize[sizeof(EmuListEntry) == 10 ? 1 : -1];

struct SceCertifiedFileHeader {
	uint32_t magic;
	uint32_t version;
	uint16_t platform;
	uint16_t keyType;
	uint32_t headerType;
	uint64_t headerLength;
};

struct EmuListBinaryFile {
	uint32_t mode;
	EmuListEntry entries[10000];
};

int32_t gamedataEmuListLoad(paf::vector<EmuListEntry> *outList, uint32_t *outMode)
{
	int32_t err = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open("ur0:emu_list/list.dat", 1, 0, &err);
	if (file.get() == NULL)
		return err;

	EmuListEntry *buf = static_cast<EmuListEntry *>(sce_paf_malloc(0x186A0));
	if (buf != NULL) {
		sce_paf_memset(buf, 0, 0x186A0);
		int32_t readRet = file->Read(outMode, 4);
		if (readRet >= 0) {
			if (readRet == 4) {
				int32_t bodyRet = file->Read(buf, 100000);
				if (bodyRet >= 0) {
					uint32_t count = static_cast<uint32_t>(bodyRet) / 10u;
					if (count > 10000u)
						count = 10000u;
					for (uint32_t i = 0; i < count; ++i) {
						outList->push_back(buf[i]);
					}
				} else {
					err = bodyRet;
				}
			} else {
				err = (int32_t)0x80104804;
			}
		} else {
			err = readRet;
		}
	} else {
		err = (int32_t)0x80104802;
	}

	if (file.get() != NULL)
		file->Close();
	if (buf != NULL)
		sce_paf_free(buf);
	return err;
}

bool gamedataEmuListContains(const char *titleId, const paf::vector<EmuListEntry> *list,
			     int32_t mode)
{
	if (titleId == NULL || titleId[0] == '\0')
		return false;

	for (int32_t i = 0; static_cast<uint32_t>(i) < list->size() && i < 10000; ++i) {
		if (sce_paf_strncmp((*list)[i].titleId, titleId, 10) == 0)
			return mode == 0;
	}
	return mode != 0;
}

bool gamedataEmuListIsEnabled(void)
{
	int32_t regVal = 0;
	if (!gamedataIsAllowLoadPspEmuWhiteList() && vshSblUtMgrHasStoreFlag() == 0)
		return true;
	if (sceRegMgrGetKeyInt("/CONFIG/PSPEMU", "enable_list", &regVal) != 0)
		return true;
	return regVal != 0;
}

int32_t gamedataEmuListReadVersion(EmuListVersion *outVer)
{
	int32_t err = 0;
	sce_paf_memset(outVer, 0, sizeof(EmuListVersion));
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open("ur0:emu_list/version.dat", 1, 0, &err);
	if (file.get() == NULL)
		return err;

	int32_t readRet = file->Read(outVer, sizeof(EmuListVersion));
	if (readRet >= 0) {
		if (readRet != (int32_t)sizeof(EmuListVersion))
			err = (int32_t)0x80104804;
	} else {
		err = readRet;
	}
	file->Close();
	return err;
}

int32_t gamedataEmuListWriteVersion(const EmuListVersion *ver)
{
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat("ur0:emu_list", &st) != 0) {
		int32_t ret = paf::Dir::CreateRecursive("ur0:emu_list", 6);
		if (ret < 0)
			return ret;
	}
	return gamedataWriteBufferToFile("ur0:emu_list/version.dat", ver, sizeof(EmuListVersion));
}

int32_t gamedataEmuListParseTextFile(const char *path, paf::vector<EmuListEntry> *outList)
{
	paf::LocalFileStat st;
	int32_t err = paf::LocalFile::Getstat(path, &st);
	if (err < 0)
		return err;

	char *buf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(st.st_size)));
	if (buf == NULL)
		return (int32_t)0x80104802;

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (file.get() != NULL) {
		int32_t readRet = file->Read(buf, static_cast<SceSize>(st.st_size));
		if (readRet >= 0) {
			if (static_cast<int64_t>(readRet) == st.st_size) {
				const char *cur = buf;
				for (;;) {
					EmuListEntry entry;
					sce_paf_memset(entry.titleId, 0, sizeof(entry.titleId));
					char *nl = sce_paf_strchr(cur, '\n');
					if (nl == NULL)
						break;
					cur = nl + 1;
					if (readRet - (cur - buf) < 9)
						break;
					sce_paf_strncpy(entry.titleId, cur, 9);
					outList->push_back(entry);
				}
			} else {
				err = (int32_t)0x80104804;
			}
		} else {
			err = readRet;
		}
	}

	if (file.get() != NULL)
		file->Close();
	sce_paf_free(buf);
	return err;
}

int32_t gamedataEmuListConvertAndSave(const char *srcPath, uint32_t mode)
{
	paf::LocalFileStat st;
	if (paf::LocalFile::Getstat("ur0:emu_list", &st) != 0) {
		int32_t ret = paf::Dir::CreateRecursive("ur0:emu_list", 6);
		if (ret < 0)
			return ret;
	}

	paf::vector<EmuListEntry> entries;
	int32_t ret = gamedataEmuListParseTextFile(srcPath, &entries);
	if (ret < 0)
		return ret;

	EmuListBinaryFile *outBuf =
		static_cast<EmuListBinaryFile *>(sce_paf_malloc(sizeof(EmuListBinaryFile)));
	if (outBuf == NULL)
		return (int32_t)0x80104802;

	outBuf->mode = mode;
	uint32_t count = 0;
	for (int32_t i = 0; static_cast<uint32_t>(i) < entries.size() && i < 10000; ++i) {
		outBuf->entries[i] = entries[i];
		++count;
	}

	ret = gamedataWriteBufferToFile("ur0:emu_list/list.dat", outBuf, 10u * count + 4u);
	if (outBuf == NULL)
		sce_paf_free(outBuf);
	return ret;
}

int32_t gamedataEmuListParseVersionFile(const char *path, EmuListVersionFile *outVer)
{
	paf::LocalFileStat st;
	sce_paf_memset(outVer, 0, sizeof(EmuListVersionFile));
	int32_t err = paf::LocalFile::Getstat(path, &st);
	if (err < 0)
		return err;

	char *buf = static_cast<char *>(sce_paf_malloc(static_cast<SceSize>(st.st_size)));
	if (buf == NULL)
		return (int32_t)0x80104802;

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (file.get() != NULL) {
		int32_t readRet = file->Read(buf, static_cast<SceSize>(st.st_size));
		if (readRet >= 0) {
			if (static_cast<int64_t>(readRet) == st.st_size) {
				char *p = sce_paf_strchr(buf, ':');
				if (p != NULL) {
					const char *verStart = p + 1;
					char verBuf[4];
					sce_paf_strncpy(verBuf, verStart, 3);
					verBuf[3] = '\0';
					uint32_t fmtVer =
						static_cast<uint32_t>(sce_paf_atoi(verBuf));
					outVer->header.formatVersion = fmtVer;
					if (fmtVer <= 1u) {
						char *verColon = sce_paf_strchr(verStart, ':');
						if (verColon != NULL) {
							const char *numStart = verColon + 1;
							char numBuf[12];
							sce_paf_strncpy(numBuf, numStart, 10);
							numBuf[10] = '\0';
							outVer->header.version =
								static_cast<uint32_t>(
									sce_paf_atoi(numBuf));
							char *modeColon = sce_paf_strchr(numStart, ':');
							if (modeColon != NULL) {
								const char *modeStart = modeColon + 1;
								bool modeValid = true;
								if (*modeStart == 'w') {
									outVer->header.listMode = 0;
								} else if (*modeStart == 'b') {
									outVer->header.listMode = 1;
								} else {
									err = (int32_t)0x80104804;
									modeValid = false;
								}
								if (modeValid) {
									char *urlColon = sce_paf_strchr(
										modeStart, ':');
									if (urlColon != NULL) {
										const char *urlStart =
											urlColon + 1;
										char *nl = sce_paf_strchr(
											urlStart, '\n');
										if (nl != NULL) {
											sce_paf_strncpy(
												outVer->url,
												urlStart,
												nl - urlStart);
										} else {
											err = (int32_t)0x80104804;
										}
									} else {
										err = (int32_t)0x80104804;
									}
								}
							} else {
								err = (int32_t)0x80104804;
							}
						} else {
							err = (int32_t)0x80104804;
						}
					} else {
						err = (int32_t)0x80104815;
					}
				} else {
					err = (int32_t)0x80104804;
				}
			} else {
				err = (int32_t)0x80104804;
			}
		} else {
			err = readRet;
		}
	}

	if (file.get() != NULL)
		file->Close();
	sce_paf_free(buf);
	return err;
}

int32_t gamedataEmuListRemoveFiles(void)
{
	int32_t ret = paf::LocalFile::RemoveFile("ur0:emu_list/version.dat");
	if (ret >= 0)
		return paf::LocalFile::RemoveFile("ur0:emu_list/list.dat");
	return ret;
}

int32_t gamedataEmuListExtractSpackage(const char *srcPath, const char *dstPath)
{
	paf::LocalFileStat st;
	void *pkgBuf = NULL;
	uint32_t handle = 0;
	uint32_t seqNo = 0;
	uint32_t extractResult = 0;
	uint32_t statusProgress = 0;
	uint32_t writtenRates = 0;

	int32_t err = paf::LocalFile::Getstat(srcPath, &st);
	if (err < 0)
		return err;

	err = sceSblUsAllocateBuffer(static_cast<SceSize>(st.st_size), &pkgBuf);
	if (err != 0)
		return (int32_t)0x80104802;

	paf::common::SharedPtr<paf::File> file;
	file = paf::LocalFile::Open(srcPath, 1, 0, &err);
	if (file.get() != NULL) {
		int32_t readRet = file->Read(pkgBuf, static_cast<SceSize>(st.st_size));
		if (readRet >= 0) {
			if (static_cast<int64_t>(readRet) == st.st_size) {
				err = sceSblUsExtractSpackage(27, pkgBuf,
							      static_cast<SceSize>(st.st_size),
							      9, &handle);
				if (err == 0) {
					for (;;) {
						err = sceSblUsGetStatus(3, handle, &seqNo,
									&extractResult,
									&statusProgress,
									&writtenRates);
						if (err != 0)
							break;
						if (statusProgress == 5) {
							err = static_cast<int32_t>(extractResult);
							if (extractResult == 0) {
								if (pkgBuf != NULL) {
									SceCertifiedFileHeader *hdr =
										static_cast<SceCertifiedFileHeader *>(
											pkgBuf);
									SceSblUsExtractedSpackage *spkg =
										reinterpret_cast<SceSblUsExtractedSpackage *>(
											static_cast<uint8_t *>(pkgBuf) +
											static_cast<size_t>(
												hdr->headerLength));
									if (&spkg->info != NULL) {
										SpkgChunkInfo *chunk =
											&spkg->chunk;
										if (chunk != NULL) {
											void *outBuf =
												sce_paf_malloc(
													0x19000);
											if (outBuf !=
											    NULL) {
												err = sceSblUsGetExtractSpackage(
													3, handle,
													static_cast<uint32_t>(
														spkg->info.decryptedSize),
													102400,
													outBuf);
												if (err == 0) {
													err = gamedataWriteBufferToFile(
														dstPath,
														outBuf,
														static_cast<uint32_t>(
															chunk->size));
												}
												sceSblUsReleaseBuffer(
													outBuf);
											}
										} else {
											err = (int32_t)0x80104801;
										}
									} else {
										err = (int32_t)0x80104801;
									}
								} else {
									err = (int32_t)0x80104801;
								}
							}
							break;
						}
						sceKernelDelayThread(500000);
					}
				}
			} else {
				err = (int32_t)0x80104804;
			}
		} else {
			err = readRet;
		}
	}

	if (pkgBuf != NULL)
		sceSblUsReleaseBuffer(pkgBuf);
	if (file.get() != NULL)
		file->Close();
	return err;
}
