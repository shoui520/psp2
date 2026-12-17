#include "plus_auto_upload.h"

#include <string.h>
extern "C" {
#include <kernel/openpsid.h>
}
#include <std/stdio.h>
#include <std/string.h>
#include <dir/dir.h>
#include <file/localfile.h>
#include <datetime/datetime.h>
#include <rtc/rtc.h>

extern "C" {
SceInt32 sceAppMgrGetUserDirPath(SceInt32 type, char *path, SceSize size);
SceInt32 sceRegMgrGetKeyInt(const char *category, const char *name, SceInt32 *buf);
SceInt32 sceRegMgrGetKeyBin(const char *category, const char *name, void *buf, SceSize size);
}

#define PLUS_ERR_INVALID_ARG   ((SceInt32)0x801048C0)
#define PLUS_ERR_NOT_FOUND     ((SceInt32)0x801048C1)
#define PLUS_ERR_IO_SHORT      ((SceInt32)0x801048C2)
#define PLUS_ERR_UNIQUE_NAME   ((SceInt32)0x801048C3)
#define PLUS_ERR_BAD_MAGIC     ((SceInt32)0x801048C5)
#define PLUS_ERR_EXIST         ((SceInt32)0x80010011)
#define PLUS_ERR_PAF_NOENT     ((SceInt32)0x80AF5022)

static paf::thread::RMutex s_appListMutex("SceGameDataAPPList", 0);

static inline __attribute__((always_inline)) SceInt32 validateShortId(const char *str)
{
	if (str == NULL || str[0] == '\0')
		return PLUS_ERR_INVALID_ARG;
	for (SceUInt32 i = 1; i < 16; ++i) {
		if (str[i] == '\0')
			return 0;
	}
	return PLUS_ERR_INVALID_ARG;
}

static inline __attribute__((always_inline)) SceInt32 buildSavedataPlusRoot(char *outPath)
{
	char userDir[32];
	sce_paf_memset(userDir, 0, sizeof(userDir));
	SceInt32 ret = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
	if (ret >= 0) {
		(void)sce_paf_strlen(userDir);
		sce_paf_strncat(outPath, userDir, sce_paf_strlen(userDir));
		outPath[sce_paf_strlen(outPath)] = '/';
		sce_paf_strncat(outPath, "savedata_plus", sce_paf_strlen("savedata_plus"));
	}
	return ret;
}

static SceInt32 generateUniqueAppTrashName(const char *dirPath, const char *prefix,
					   char *outName, SceSize maxLen)
{
	if (outName == NULL || maxLen < sce_paf_strlen(prefix) + 23)
		return PLUS_ERR_UNIQUE_NAME;

	paf::datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
	char fullPath[288];
	for (SceInt32 i = 0; i < 1000; ++i) {
		dt = paf::datetime::DateTime::UTC();
		sce_paf_snprintf(outName, maxLen, "%s%04u%02u%02u%02u%02u%02u%08u",
				 prefix,
				 (unsigned int)dt.m_year,
				 (unsigned int)dt.m_month,
				 (unsigned int)dt.m_day,
				 (unsigned int)dt.m_hour,
				 (unsigned int)dt.m_minute,
				 (unsigned int)dt.m_second,
				 (unsigned int)dt.m_microsecond);
		sce_paf_snprintf(fullPath, sizeof(fullPath), "%s%c%s", dirPath, '/', outName);
		paf::LocalFileStat st;
		if (paf::LocalFile::Getstat(fullPath, &st) != 0)
			return 0;
	}
	sce_paf_memset(outName, 0, maxLen);
	return PLUS_ERR_UNIQUE_NAME;
}

extern "C" SceInt32 plusInitSdutHeader(PlusSdutHeader *header)
{
	if (header == NULL)
		return PLUS_ERR_INVALID_ARG;

	sce_paf_memset(header, 0, sizeof(*header));
	sce_paf_memcpy(header->magic, "SDUT", 4);
	header->version = 1;

	if (sceRegMgrGetKeyInt("/CONFIG/NP2", "current_account2", &header->currentAccount) < 0)
		header->currentAccount = 0;

	SceKernelOpenPsId openPsId;
	memset(&openPsId, 0, sizeof(openPsId));
	SceInt32 ret = sceKernelGetOpenPsId(&openPsId);
	if (ret >= 0)
		sce_paf_memcpy(header->openPsId, &openPsId, sizeof(openPsId));
	if (ret != 0)
		return ret;

	header->accountId = 0;
	SceUInt8 accountBuf[8];
	ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", accountBuf, sizeof(accountBuf));
	if (ret >= 0)
		sce_paf_memcpy(&header->accountId, accountBuf, sizeof(accountBuf));
	return ret;
}

extern "C" SceInt32 plusSetAutoUploadAppSetting(const char *titleId, SceInt32 enabled, SceUInt8 *outCorrupted)
{
	SceInt32 err = 0;
	paf::LocalFileStat stat;
	paf::common::SharedPtr<paf::File> file;
	SceUInt8 corrupted = 0;

	err = validateShortId(titleId);
	if (err == 0) {
		char path[256];
		sce_paf_memset(path, 0, sizeof(path));
		err = buildSavedataPlusRoot(path);
		if (err >= 0) {
			SceInt32 dirRet = paf::Dir::CreateRecursive(path, 6);
			err = (dirRet == 0 || dirRet == PLUS_ERR_EXIST) ? 0 : dirRet;
			if (err == 0) {
				path[sce_paf_strlen(path)] = '/';
				sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
				dirRet = paf::Dir::CreateRecursive(path, 6);
				err = (dirRet == 0 || dirRet == PLUS_ERR_EXIST) ? 0 : dirRet;

				path[sce_paf_strlen(path)] = '/';
				sce_paf_strncat(path, "up_app_list.dat", sce_paf_strlen("up_app_list.dat"));

				err = paf::LocalFile::Getstat(path, &stat);
				bool existed = (err == 0);
				file = paf::LocalFile::Open(path, 0x203, 6, &err);
				if (err == 0 || err == PLUS_ERR_EXIST) {
					PlusSdutHeader header;
					PlusSdutEntry entry;
					sce_paf_memset(&header, 0, sizeof(header));
					sce_paf_memset(&entry, 0, sizeof(entry));

					if (existed) {
						SceUInt64 minTick = 0;
						SceUInt64 oldestDisabledTick = 0;
						SceInt32 readRet = file->Read(&header, sizeof(header));
						if (readRet < 0) {
							err = readRet;
							corrupted = 1;
						} else if (readRet != (SceInt32)sizeof(header)) {
							err = PLUS_ERR_IO_SHORT;
							corrupted = 1;
						} else if (sce_paf_strncmp(header.magic, "SDUT", 4) != 0) {
							err = PLUS_ERR_BAD_MAGIC;
							corrupted = 0;
						} else {
							SceInt64 curOffset = sizeof(header);
							SceInt64 evictOffset = sizeof(header);
							SceInt32 found = 0;
							SceUInt8 hasDisabled = 0;
							bool readFailed = false;

							for (SceUInt32 i = 0; i < header.entryCount; ++i) {
								sce_paf_memset(&entry, 0, sizeof(entry));
								readRet = file->Read(&entry, sizeof(entry));
								if (readRet < 0) {
									err = readRet;
									corrupted = 1;
									readFailed = true;
									break;
								}
								if (readRet != (SceInt32)sizeof(entry)) {
									err = PLUS_ERR_IO_SHORT;
									corrupted = 1;
									readFailed = true;
									break;
								}
								if (sce_paf_strncmp(entry.titleId, titleId, 15) == 0) {
									found = 1;
									break;
								}
								if (i == 0) {
									minTick = entry.tick;
									if (entry.enabled == 0) {
										hasDisabled = 1;
										oldestDisabledTick = entry.tick;
									}
								} else {
									if (entry.tick < minTick)
										minTick = entry.tick;
									if (hasDisabled != 0) {
										if (entry.tick < oldestDisabledTick && entry.enabled == 0) {
											oldestDisabledTick = entry.tick;
											evictOffset = curOffset;
										}
									} else if (entry.enabled == 0) {
										hasDisabled = 1;
										oldestDisabledTick = entry.tick;
										evictOffset = curOffset;
									}
								}
								curOffset += sizeof(entry);
							}

							if (!readFailed) {
								paf::rtc::Tick nowTick = 0;
								err = paf::rtc::GetCurrentTick(&nowTick);
								if (err == 0) {
									sce_paf_memset(&entry, 0, sizeof(entry));
									sce_paf_strncpy(entry.titleId, titleId, 15);
									entry.enabled = (SceUInt8)enabled;
									entry.tick = nowTick;

									if (found != 0) {
										SceInt64 seekRet = file->Seek(curOffset, 0);
										if (seekRet < 0) {
											err = (SceInt32)seekRet;
											corrupted = 1;
										} else {
											SceInt32 wr = file->Write(&entry, sizeof(entry));
											if (wr < 0) {
												err = wr;
												corrupted = 1;
											} else if (wr != (SceInt32)sizeof(entry)) {
												err = PLUS_ERR_IO_SHORT;
												corrupted = 1;
											}
										}
									} else if (header.entryCount < 100) {
										SceInt32 wr = file->Write(&entry, sizeof(entry));
										if (wr < 0) {
											err = wr;
											corrupted = 1;
										} else if (wr != (SceInt32)sizeof(entry)) {
											err = PLUS_ERR_IO_SHORT;
											corrupted = 1;
										} else {
											SceInt64 seekRet = file->Seek(0, 0);
											if (seekRet < 0) {
												err = (SceInt32)seekRet;
												corrupted = 1;
											} else {
												++header.entryCount;
												wr = file->Write(&header, sizeof(header));
												if (wr < 0) {
													err = wr;
													corrupted = 1;
												} else if (wr != (SceInt32)sizeof(header)) {
													err = PLUS_ERR_IO_SHORT;
													corrupted = 1;
												}
											}
										}
									} else if (hasDisabled != 0) {
										SceInt64 seekRet = file->Seek(evictOffset, 0);
										if (seekRet < 0) {
											err = (SceInt32)seekRet;
											corrupted = 1;
										} else {
											SceInt32 wr = file->Write(&entry, sizeof(entry));
											if (wr < 0) {
												err = wr;
												corrupted = 1;
											} else if (wr != (SceInt32)sizeof(entry)) {
												err = PLUS_ERR_IO_SHORT;
												corrupted = 1;
											}
										}
									}
								}
							}
						}
					} else {
						err = plusInitSdutHeader(&header);
						if (err == 0) {
							header.entryCount = 1;
							SceInt32 wr = file->Write(&header, sizeof(header));
							if (wr < 0) {
								err = wr;
								corrupted = 1;
							} else if (wr != (SceInt32)sizeof(header)) {
								err = PLUS_ERR_IO_SHORT;
								corrupted = 1;
							} else {
								paf::rtc::Tick nowTick = 0;
								err = paf::rtc::GetCurrentTick(&nowTick);
								if (err == 0) {
									sce_paf_memset(&entry, 0, sizeof(entry));
									sce_paf_strncpy(entry.titleId, titleId, 15);
									entry.enabled = (SceUInt8)enabled;
									entry.tick = nowTick;
									wr = file->Write(&entry, sizeof(entry));
									if (wr < 0) {
										err = wr;
										corrupted = 1;
									} else if (wr != (SceInt32)sizeof(entry)) {
										err = PLUS_ERR_IO_SHORT;
										corrupted = 1;
									}
								}
							}
						}
					}
				} else {
					corrupted = 1;
				}

				if (file.get() != NULL)
					file->Close();
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

extern "C" SceInt32 plusGetAutoUploadAppSetting(const char *titleId, SceUInt8 *outEnabled, SceUInt8 *outCorrupted)
{
	SceInt32 err = 0;
	paf::LocalFileStat stat;
	paf::common::SharedPtr<paf::File> file;
	SceUInt8 corrupted = 0;

	err = validateShortId(titleId);
	if (err == 0) {
		char path[256];
		sce_paf_memset(path, 0, sizeof(path));
		err = buildSavedataPlusRoot(path);
		if (err == 0) {
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "up_app_list.dat", sce_paf_strlen("up_app_list.dat"));

			err = paf::LocalFile::Getstat(path, &stat);
			if (err != PLUS_ERR_PAF_NOENT) {
				file = paf::LocalFile::Open(path, 0x203, 6, &err);
				if (err != 0) {
					corrupted = 1;
				} else {
					PlusSdutHeader header;
					sce_paf_memset(&header, 0, sizeof(header));
					SceInt32 rd = file->Read(&header, sizeof(header));
					if (rd < 0) {
						err = rd;
						corrupted = 1;
					} else if (rd != (SceInt32)sizeof(header)) {
						err = PLUS_ERR_IO_SHORT;
						corrupted = 1;
					} else if (sce_paf_strncmp(header.magic, "SDUT", 4) != 0) {
						err = PLUS_ERR_BAD_MAGIC;
						corrupted = 0;
					} else {
						PlusSdutEntry entry;
						sce_paf_memset(&entry, 0, sizeof(entry));
						SceInt32 found = 0;
						bool readFailed = false;
						for (SceUInt32 i = 0; i < header.entryCount; ++i) {
							sce_paf_memset(&entry, 0, sizeof(entry));
							rd = file->Read(&entry, sizeof(entry));
							if (rd < 0) {
								err = rd;
								corrupted = 1;
								readFailed = true;
								break;
							}
							if (rd != (SceInt32)sizeof(entry)) {
								err = PLUS_ERR_IO_SHORT;
								corrupted = 1;
								readFailed = true;
								break;
							}
							if (sce_paf_strncmp(entry.titleId, titleId, 16) == 0) {
								found = 1;
								*outEnabled = entry.enabled;
								break;
							}
						}
						if (!readFailed && found == 0) {
							err = PLUS_ERR_NOT_FOUND;
							corrupted = 0;
						}
					}
				}
				if (file.get() != NULL)
					file->Close();
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

extern "C" SceInt32 plusResetAutoUploadAppList(SceUInt8 *outCorrupted)
{
	char trashPath[288];
	char srcPath[256];
	sce_paf_memset(trashPath, 0, 256);
	sce_paf_memset(srcPath, 0, sizeof(srcPath));

	paf::LocalFileStat stat;
	paf::common::SharedPtr<paf::File> file;
	SceInt32 err = buildSavedataPlusRoot(srcPath);
	SceUInt8 corrupted = 0;

	if (err == 0) {
		SceInt32 dirRet = paf::Dir::CreateRecursive(srcPath, 6);
		err = (dirRet == 0 || dirRet == PLUS_ERR_EXIST) ? 0 : dirRet;
		if (err == 0) {
			sce_paf_strncat(trashPath, srcPath, 256);
			trashPath[sce_paf_strlen(trashPath)] = '/';
			sce_paf_strncat(trashPath, "trash", sce_paf_strlen("trash"));
			dirRet = paf::Dir::CreateRecursive(trashPath, 6);
			err = (dirRet == 0 || dirRet == PLUS_ERR_EXIST) ? 0 : dirRet;
			if (err == 0) {
				srcPath[sce_paf_strlen(srcPath)] = '/';
				sce_paf_strncat(srcPath, "auto_upload", sce_paf_strlen("auto_upload"));
				srcPath[sce_paf_strlen(srcPath)] = '/';
				sce_paf_strncat(srcPath, "up_app_list.dat", sce_paf_strlen("up_app_list.dat"));

				err = paf::LocalFile::Getstat(srcPath, &stat);
				bool canRecreate = true;
				if (err == 0) {
					char trashName[32];
					err = generateUniqueAppTrashName(trashPath, "_SDUT_", trashName, sizeof(trashName));
					if (err == 0) {
						trashPath[sce_paf_strlen(trashPath)] = '/';
						sce_paf_strncat(trashPath, trashName, sizeof(trashName));
						err = paf::LocalFile::RenameFile(srcPath, trashPath);
						if (err != 0)
							canRecreate = false;
					} else {
						canRecreate = false;
					}
				}

				if (canRecreate) {
					file = paf::LocalFile::Open(srcPath, 0x203, 6, &err);
					if (err == 0 || err == PLUS_ERR_EXIST) {
						PlusSdutHeader header;
						err = plusInitSdutHeader(&header);
						if (err == 0) {
							SceInt32 wr = file->Write(&header, sizeof(header));
							if (wr < 0) {
								err = wr;
								corrupted = 1;
							} else if (wr != (SceInt32)sizeof(header)) {
								err = PLUS_ERR_IO_SHORT;
								corrupted = 1;
							}
						}
					} else {
						corrupted = 1;
					}
					if (file.get() != NULL)
						file->Close();
				}
			}
		}
	}

	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

#ifdef PLUS_GAMEDATA_EXTRA
/* 0x8109e8d4 in gamedata_plugin */
static SceInt32 updateAutoUploadAppInFile(const char *titleId, SceUInt8 flag,
					  const char *filePath, SceUInt8 *outCorrupted)
{
	SceUInt8 corrupted = 0;
	paf::LocalFileStat st;
	SceInt32 err = paf::LocalFile::Getstat(filePath, &st);
	paf::common::SharedPtr<paf::File> file;

	if (err == 0) {
		file = paf::LocalFile::Open(filePath, 0x203, 6, &err);
		if (err != 0) {
			corrupted = 1;
		} else {
			PlusSdutHeader header;
			PlusSdutEntry entry;
			sce_paf_memset(&header, 0, sizeof(header));
			sce_paf_memset(&entry, 0, sizeof(entry));
			SceInt32 r = file->Read(&header, sizeof(header));
			if (r < 0) {
				err = r;
				corrupted = 1;
			} else if (r != (SceInt32)sizeof(header)) {
				err = PLUS_ERR_IO_SHORT;
				corrupted = 1;
			} else if (sce_paf_strncmp(header.magic, "SDUT", 4) != 0) {
				err = PLUS_ERR_BAD_MAGIC;
			} else if (header.entryCount == 0) {
				err = PLUS_ERR_NOT_FOUND;
			} else {
				SceOff pos = (SceOff)sizeof(header);
				bool found = false;
				for (SceUInt32 i = 0; i < header.entryCount; ++i) {
					sce_paf_memset(&entry, 0, sizeof(entry));
					SceInt32 er = file->Read(&entry, sizeof(entry));
					if (er < 0) {
						err = er;
						corrupted = 1;
						break;
					}
					if (er != (SceInt32)sizeof(entry)) {
						err = PLUS_ERR_IO_SHORT;
						corrupted = 1;
						break;
					}
					if (sce_paf_strncmp(entry.titleId, titleId, 15) == 0) {
						found = true;
						break;
					}
					pos += (SceOff)sizeof(entry);
				}
				if (err == 0 && found) {
					SceUInt64 tick = 0;
					err = paf::rtc::GetCurrentTick(&tick);
					if (err == 0) {
						sce_paf_memset(&entry, 0, sizeof(entry));
						sce_paf_strncpy(entry.titleId, titleId, 15);
						entry.enabled = flag;
						entry.tick = tick;
						SceOff sr = file->Seek(pos, 0);
						if (sr < 0) {
							err = (SceInt32)sr;
							corrupted = 1;
						} else {
							SceInt32 wr = file->Write(&entry, sizeof(entry));
							if (wr < 0) {
								err = wr;
								corrupted = 1;
							} else if (wr != (SceInt32)sizeof(entry)) {
								err = PLUS_ERR_IO_SHORT;
								corrupted = 1;
							}
						}
					}
				} else if (err == 0) {
					err = PLUS_ERR_NOT_FOUND;
				}
			}
		}
		if (file.get() != NULL)
			file->Close();
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	return err;
}

/* 0x8109ebe2 in gamedata_plugin */
extern "C" SceInt32 plusRemoveAutoUploadAppEntry(const char *titleId, SceUInt8 flag,
						 SceUInt8 *outCorrupted)
{
	s_appListMutex.Lock();
	SceUInt8 corrupted = 0;
	SceInt32 err = validateShortId(titleId);
	if (err == 0) {
		char path[256];
		char userDir[32];
		sce_paf_memset(path, 0, sizeof(path));
		sce_paf_memset(userDir, 0, sizeof(userDir));
		err = sceAppMgrGetUserDirPath(2, userDir, sizeof(userDir));
		if (err >= 0) {
			sce_paf_strncat(path, userDir, sce_paf_strlen(userDir));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "savedata_plus", sce_paf_strlen("savedata_plus"));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "auto_upload", sce_paf_strlen("auto_upload"));
			path[sce_paf_strlen(path)] = '/';
			sce_paf_strncat(path, "up_app_list.dat", sce_paf_strlen("up_app_list.dat"));
			err = updateAutoUploadAppInFile(titleId, flag, path, &corrupted);
		}
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	s_appListMutex.Unlock();
	return err;
}

/* 0x8109ed44 in gamedata_plugin */
extern "C" SceInt32 plusRemoveAutoUploadAppEntryForUser(const char *titleId, SceUInt8 flag,
							SceUInt8 *outCorrupted)
{
	s_appListMutex.Lock();
	SceUInt8 corrupted = 0;
	SceInt32 err = validateShortId(titleId);
	if (err != 0) {
		s_appListMutex.Unlock();
		return err;
	}
	for (int i = 0; i < 64; ++i) {
		char path[128];
		sce_paf_memset(path, 0, sizeof(path));
		sce_paf_snprintf(path, sizeof(path), "%suser/%02d/%s/%s/%s",
				 "ux0:", i, "savedata_plus", "auto_upload", "up_app_list.dat");
		err = updateAutoUploadAppInFile(titleId, flag, path, &corrupted);
	}
	if (outCorrupted != NULL)
		*outCorrupted = corrupted;
	s_appListMutex.Unlock();
	return err;
}
#endif
