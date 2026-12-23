/*
 * SceSettings App Launch List Version Info reader (0x81173ea8..0x81176336, 0x81176b3c CEX):
 * Reads ur0:/ux0: version_launch.dat, verifies Vita/Emu/Teleport list headers,
 * and formats a 3-line version summary for System Information's hidden debug gesture.
 */
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include "white_list.h"
#include "white_list_info.h"

using namespace paf;

#define WHITE_LIST_UR0_VERSION		"ur0:game/launch/version_launch.dat"
#define WHITE_LIST_UR0_VITA		"ur0:game/launch/list_launch_vita.dat"
#define WHITE_LIST_UR0_EMU		"ur0:game/launch/list_launch_emu.dat"
#define WHITE_LIST_UR0_TELEPORT		"ur0:game/launch/list_launch_teleport.dat"
#define WHITE_LIST_UX0_VERSION		"ux0:game/launch/version_launch.dat"
#define WHITE_LIST_UX0_VITA		"ux0:game/launch/list_launch_vita.dat"
#define WHITE_LIST_UX0_EMU		"ux0:game/launch/list_launch_emu.dat"
#define WHITE_LIST_UX0_TELEPORT		"ux0:game/launch/list_launch_teleport.dat"
#define WHITE_LIST_UX0_TEMP_DIR		"ux0:temp/game/launch"
#define WHITE_LIST_UX0_TEMP_VERSION	"ux0:temp/game/launch/version_launch.dat"
#define WHITE_LIST_TM0_TELEPORT		"tm0:teleport/list_launch_teleport.dat"

#define WHITE_LIST_VERSION_MAX_SIZE	1791
#define WHITE_LIST_LIST_MAX_SIZE	101311
#define WHITE_LIST_TELEPORT_MAX_SIZE	4096
#define WHITE_LIST_URL_LIMIT		129
#define WHITE_LIST_ERROR_VERSION_INFO	-2146430603	/* 0x80101175 */

static thread::RMutex s_whiteListListHeaderMutex("SceGameUpdateWhiteListInfo", 0);

static int parseWhiteListHeader(const char *buf, SceSize size, GameWhiteListTeleportHeader *header);

/* 0x81176b3c */
static int parseWhiteListHeader(const char *buf, SceSize size, GameWhiteListTeleportHeader *header)
{
	(void)size;
	s_whiteListListHeaderMutex.Lock();
	sce_paf_memset(header, 0, sizeof(*header));
	if (buf == NULL || header == NULL) {
		s_whiteListListHeaderMutex.Unlock();
		return GAME_WHITE_LIST_ERROR_BAD_FILE;
	}

	char formatBuf[4];
	sce_paf_memset(formatBuf, 0, sizeof(formatBuf));

	const char *p = sce_paf_strchr(buf, ':');
	if (p == NULL) {
		s_whiteListListHeaderMutex.Unlock();
		return GAME_WHITE_LIST_ERROR_BAD_FORMAT;
	}

	p++;
	sce_paf_strncpy(formatBuf, p, 3);
	formatBuf[3] = '\0';
	header->format = sce_paf_atoi(formatBuf);

	p = sce_paf_strchr(p, ':');
	if (p == NULL) {
		s_whiteListListHeaderMutex.Unlock();
		return GAME_WHITE_LIST_ERROR_BAD_FORMAT;
	}

	if (p[1] == 'w') {
		header->type = GAME_WHITE_LIST_TYPE_WHITE;
	} else if (p[1] == 'b') {
		header->type = GAME_WHITE_LIST_TYPE_BLACK;
	} else {
		s_whiteListListHeaderMutex.Unlock();
		return GAME_WHITE_LIST_ERROR_BAD_FORMAT;
	}

	s_whiteListListHeaderMutex.Unlock();
	return 0;
}

/* 0x81173ea8 */
static int readVersionLaunchFile(const string &path, GameWhiteListVersion *version)
{
	int ret = 0;
	LocalFileStat stat;

	sce_paf_memset(version, 0, sizeof(*version));
	if (!LocalFile::Exists(path.c_str()))
		return 0;

	ret = LocalFile::Getstat(path.c_str(), &stat);
	if (ret < 0)
		return ret;

	char *buf = (char *)sce_paf_malloc((size_t)stat.st_size);
	if (buf == NULL)
		return GAME_WHITE_LIST_ERROR_NO_MEMORY;

	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), SCE_O_RDONLY, 0, &ret);
	if (file.get() != NULL) {
		int n = file->Read(buf, (size_t)stat.st_size);
		if (n < 0) {
			ret = n;
		} else if (n != stat.st_size) {
			ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
		} else {
			char format[4];
			char vitaVersion[11];
			char emuVersion[11];
			char teleportVersion[11];
			sce_paf_memset(format, 0, sizeof(format));
			sce_paf_memset(vitaVersion, 0, sizeof(vitaVersion));
			sce_paf_memset(emuVersion, 0, sizeof(emuVersion));
			sce_paf_memset(teleportVersion, 0, sizeof(teleportVersion));

			const char *p = sce_paf_strchr(buf, ':');
			if (p == NULL) {
				ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
			} else {
				p++;
				sce_paf_strncpy(format, p, 3);
				format[3] = '\0';
				version->format = sce_paf_atoi(format);

				p = sce_paf_strchr(p, ':');
				if (p == NULL) {
					ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
				} else {
					p++;
					sce_paf_strncpy(vitaVersion, p, 10);
					vitaVersion[10] = '\0';
					version->vita.version = (SceUInt32)sce_paf_atoi(vitaVersion);

					p = sce_paf_strchr(p, ':');
					if (p == NULL) {
						ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
					} else {
						const char *start = p + 1;
						const char *end = sce_paf_strchr(start, '\n');
						if (end == NULL) {
							ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
						} else {
							int len = (int)(end - start);
							if (end[-1] == '\r')
								len--;
							if (len <= 0 || len >= WHITE_LIST_URL_LIMIT) {
								ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
							} else {
								sce_paf_strncpy(version->vita.url, start, (size_t)len);
								version->vita.url[len] = '\0';

								p = sce_paf_strchr(end, ':');
								if (p == NULL) {
									ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
								} else {
									p++;
									sce_paf_strncpy(emuVersion, p, 10);
									emuVersion[10] = '\0';
									version->emu.version = (SceUInt32)sce_paf_atoi(emuVersion);

									p = sce_paf_strchr(p, ':');
									if (p == NULL) {
										ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
									} else {
										start = p + 1;
										end = sce_paf_strchr(start, '\n');
										if (end == NULL) {
											ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
										} else {
											len = (int)(end - start);
											if (end[-1] == '\r')
												len--;
											if (len <= 0 || len >= WHITE_LIST_URL_LIMIT) {
												ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
											} else {
												sce_paf_strncpy(version->emu.url, start, (size_t)len);
												version->emu.url[len] = '\0';

												p = sce_paf_strchr(end, ':');
												if (p == NULL) {
													ret = 0;
												} else {
													p++;
													sce_paf_strncpy(teleportVersion, p, 10);
													teleportVersion[10] = '\0';
													version->teleport.version = (SceUInt32)sce_paf_atoi(teleportVersion);

													p = sce_paf_strchr(p, ':');
													if (p == NULL) {
														ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
													} else {
														start = p + 1;
														end = sce_paf_strchr(start, '\n');
														if (end == NULL) {
															ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
														} else {
															len = (int)(end - start);
															if (end[-1] == '\r')
																len--;
															if (len <= 0 || len >= WHITE_LIST_URL_LIMIT) {
																ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
															} else {
																sce_paf_strncpy(version->teleport.url, start, (size_t)len);
																version->teleport.url[len] = '\0';
															}
														}
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (ret < 0) {
		version->vita.version = 0;
		version->emu.version = 0;
		version->teleport.version = 0;
	}
	if (file.get() != NULL)
		file->Close();
	sce_paf_free(buf);
	return ret;
}

/* 0x8117431c */
static string formatHexError(int err)
{
	char buf[32];
	sce_paf_snprintf(buf, sizeof(buf), "%x", err);
	return string(buf);
}

/* 0x81174372 */
static int checkListFileHeader(const string &path)
{
	int ret = 0;
	LocalFileStat stat;

	if (!LocalFile::Exists(path.c_str()))
		return GAME_WHITE_LIST_ERROR_NOT_FOUND;

	ret = LocalFile::Getstat(path.c_str(), &stat);
	if (ret < 0)
		return ret;

	char *buf = (char *)sce_paf_malloc((size_t)stat.st_size);
	if (buf == NULL)
		return GAME_WHITE_LIST_ERROR_NO_MEMORY;

	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), SCE_O_RDONLY, 0, &ret);
	if (file.get() != NULL) {
		int n = file->Read(buf, (size_t)stat.st_size);
		if (n < 0) {
			ret = n;
		} else if (n != stat.st_size) {
			ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
		} else {
			if (file.get() != NULL)
				file->Close();
			char formatBuf[4];
			sce_paf_memset(formatBuf, 0, sizeof(formatBuf));
			const char *p = sce_paf_strchr(buf, ':');
			if (p != NULL) {
				p++;
				sce_paf_strncpy(formatBuf, p, 3);
				formatBuf[3] = '\0';
				p = sce_paf_strchr(p, ':');
				if (p != NULL) {
					if (p[1] != 'w' && p[1] != 'b')
						ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
				} else {
					ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
				}
			} else {
				ret = GAME_WHITE_LIST_ERROR_BAD_FORMAT;
			}
		}
	}
	sce_paf_free(buf);
	return ret;
}

/* 0x8117456e */
static int readTeleportListVersion(const string &path, SceUInt32 *outVersion)
{
	int ret = 0;
	*outVersion = 0;
	SceSize size = 0;

	if (!LocalFile::Exists(path.c_str()))
		return GAME_WHITE_LIST_ERROR_NOT_FOUND;

	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), SCE_O_RDONLY, 0, &ret);
	char *buf = NULL;
	if (file.get() != NULL) {
		size = WHITE_LIST_TELEPORT_MAX_SIZE;
		buf = new char[WHITE_LIST_TELEPORT_MAX_SIZE];
		if (buf != NULL) {
			ret = gameWhiteListFileRead(file, buf, &size);
			if (ret >= 0) {
				file->Close();
				GameWhiteListTeleportHeader header;
				sce_paf_memset(&header, 0, sizeof(header));
				ret = gameWhiteListTeleportHeaderRead(buf, size, &header);
				if (ret >= 0) {
					*outVersion = header.version;
					delete[] buf;
					buf = NULL;
				}
			}
		} else {
			ret = GAME_WHITE_LIST_ERROR_NO_MEMORY;
		}
		if (file->IsOpened())
			file->Close();
	}
	if (buf != NULL)
		delete[] buf;
	return ret;
}

/* 0x8117477e */
static int readUx0VersionLaunch(GameWhiteListVersion *version)
{
	sce_paf_memset(version, 0, sizeof(*version));
	int ret = gameWhiteListDirRecreate(WHITE_LIST_UX0_TEMP_DIR);
	if (ret >= 0) {
		SceSize maxSize = WHITE_LIST_VERSION_MAX_SIZE;
		ret = gameWhiteListFileUnwrap(WHITE_LIST_UX0_VERSION, WHITE_LIST_UX0_TEMP_VERSION,
					      &maxSize, false);
		if (ret >= 0)
			ret = readVersionLaunchFile(string(WHITE_LIST_UX0_TEMP_VERSION), version);
	}
	gameWhiteListDirRemove(WHITE_LIST_UX0_TEMP_DIR);
	return ret;
}

/* 0x8117483e */
static int checkUx0ListFile(const string &path)
{
	int ret = 0;
	SceSize size = 0;

	if (!LocalFile::Exists(path.c_str()))
		return GAME_WHITE_LIST_ERROR_NOT_FOUND;

	common::SharedPtr<File> file = LocalFile::Open(path.c_str(), SCE_O_RDONLY, 0, &ret);
	char *buf = NULL;
	if (file.get() != NULL) {
		size = WHITE_LIST_LIST_MAX_SIZE;
		buf = new char[WHITE_LIST_LIST_MAX_SIZE];
		if (buf != NULL) {
			ret = gameWhiteListFileRead(file, buf, &size);
			if (ret >= 0) {
				file->Close();
				GameWhiteListTeleportHeader header;
				sce_paf_memset(&header, 0, sizeof(header));
				ret = parseWhiteListHeader(buf, size, &header);
				if (ret >= 0) {
					delete[] buf;
					buf = NULL;
				}
			}
		} else {
			ret = GAME_WHITE_LIST_ERROR_NO_MEMORY;
		}
		if (file->IsOpened())
			file->Close();
	}
	if (buf != NULL)
		delete[] buf;
	return ret;
}

static string formatInt64(SceInt64 value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	return string(buf);
}

/* 0x81174a4c */
SceInt32 gameWhiteListGetVersionInfo(string *outInfo)
{
	*outInfo = "";
	bool hasError = false;
	SceUInt32 teleportVer = 0;
	GameWhiteListVersion ur0Ver;
	sce_paf_memset(&ur0Ver, 0, sizeof(ur0Ver));

	int ret = readVersionLaunchFile(string(WHITE_LIST_UR0_VERSION), &ur0Ver);
	if (ret != 0) {
		*outInfo += "ver:";
		outInfo->append(formatHexError(ret));
	} else if (LocalFile::Exists(WHITE_LIST_UR0_VERSION)) {
		*outInfo += "vt:";
		int vitaRet = checkListFileHeader(string(WHITE_LIST_UR0_VITA));
		if (vitaRet != 0) {
			hasError = true;
			outInfo->append(formatHexError(vitaRet));
		} else {
			string url(ur0Ver.vita.url);
			*outInfo += (url.find(".ww.") != string::npos) ? "ww" : "xx";
			outInfo->append(formatInt64((SceInt64)ur0Ver.vita.version));
		}

		*outInfo += "/";
		*outInfo += "em:";
		int emuRet = checkListFileHeader(string(WHITE_LIST_UR0_EMU));
		if (emuRet != 0) {
			hasError = true;
			outInfo->append(formatHexError(emuRet));
		} else {
			string url(ur0Ver.emu.url);
			*outInfo += (url.find(".ww.") != string::npos) ? "ww" : "xx";
			outInfo->append(formatInt64((SceInt64)ur0Ver.emu.version));
		}

		*outInfo += "/";
		*outInfo += "tv:";
		int tvRet = readTeleportListVersion(string(WHITE_LIST_UR0_TELEPORT), &teleportVer);
		if (tvRet != 0) {
			hasError = true;
			outInfo->append(formatHexError(tvRet));
		} else {
			string url(ur0Ver.teleport.url);
			*outInfo += (url.find(".ww.") != string::npos) ? "ww" : "xx";
			outInfo->append(formatInt64((SceInt64)ur0Ver.teleport.version));
		}
	} else {
		*outInfo += "ver:";
		outInfo->append(formatHexError(GAME_WHITE_LIST_ERROR_NOT_FOUND));
	}

	*outInfo += "\n";

	bool hasUx0 = gameWhiteListUx0Exists();
	bool ux0VerExists = LocalFile::Exists(WHITE_LIST_UX0_VERSION);
	if (hasUx0) {
		if (ux0VerExists) {
			GameWhiteListVersion ux0Ver;
			sce_paf_memset(&ux0Ver, 0, sizeof(ux0Ver));
			int ux0Ret = readUx0VersionLaunch(&ux0Ver);
			if (ux0Ret >= 0) {
				*outInfo += "vt:";
				int vitaRet = checkUx0ListFile(string(WHITE_LIST_UX0_VITA));
				if (vitaRet != 0) {
					hasError = true;
					outInfo->append(formatHexError(vitaRet));
				} else {
					string url(ux0Ver.vita.url);
					*outInfo += (url.find(".ww.") != string::npos) ? "ww" : "xx";
					outInfo->append(formatInt64((SceInt64)ux0Ver.vita.version));
				}

				*outInfo += "/";
				*outInfo += "em:";
				int emuRet = checkUx0ListFile(string(WHITE_LIST_UX0_EMU));
				if (emuRet != 0) {
					hasError = true;
					outInfo->append(formatHexError(emuRet));
				} else {
					string url(ux0Ver.emu.url);
					*outInfo += (url.find(".ww.") != string::npos) ? "ww" : "xx";
					outInfo->append(formatInt64((SceInt64)ux0Ver.emu.version));
				}

				*outInfo += "/";
				*outInfo += "tv:";
				int tvRet = readTeleportListVersion(string(WHITE_LIST_UX0_TELEPORT),
								    &teleportVer);
				if (tvRet != 0) {
					hasError = true;
					outInfo->append(formatHexError(tvRet));
				} else {
					string url(ux0Ver.teleport.url);
					*outInfo += (url.find(".ww.") != string::npos) ? "ww" : "xx";
					outInfo->append(formatInt64((SceInt64)ux0Ver.teleport.version));
				}
			} else {
				*outInfo += "ver:";
				outInfo->append(formatHexError(ux0Ret));
			}
		} else {
			*outInfo += "ver:";
			outInfo->append(formatHexError(GAME_WHITE_LIST_ERROR_NOT_FOUND));
		}
	} else {
		*outInfo += "ux0:";
		outInfo->append(formatHexError(GAME_WHITE_LIST_ERROR_NOT_FOUND));
	}

	*outInfo += "\n";

	if (LocalFile::Exists(WHITE_LIST_TM0_TELEPORT)) {
		*outInfo += "tv:";
		int tm0Ret = readTeleportListVersion(string(WHITE_LIST_TM0_TELEPORT), &teleportVer);
		if (tm0Ret != 0) {
			outInfo->append(formatHexError(tm0Ret));
			return WHITE_LIST_ERROR_VERSION_INFO;
		}
		outInfo->append(formatInt64((SceInt64)(SceInt32)teleportVer));
	} else {
		*outInfo += "list:";
		outInfo->append(formatHexError(GAME_WHITE_LIST_ERROR_NOT_FOUND));
	}

	return hasError ? WHITE_LIST_ERROR_VERSION_INFO : 0;
}
