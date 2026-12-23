#include "pub_content_checker.h"
#include "pub_theme_xml.h"

#define CAPACITY_TEXT_SIZE	400
#define CAPACITY_LINE_SIZE	128
#define CAPACITY_PATH_SIZE	201
#define CAPACITY_PATH_MAX	200
#define CAPACITY_DEPTH_NUM	9
/* the entries of a directory that may slow the console down */
#define CAPACITY_ENTRY_MAX	101

#define BLOCK_SIZE		0x8000
#define ALIGN_BLOCK(size)	((size) != 0 ? ((size) + BLOCK_SIZE - 1) / BLOCK_SIZE * BLOCK_SIZE : \
					       BLOCK_SIZE)

#define KIB			1024
/* the size of sce_sys/livearea */
#define LIVEAREA_SIZE_MAX	0x500000
/* what a memory card's file system takes for a file, and an application and its patches */
#define INSTALL_SIZE_MAX	0x1b0000000LL
#define PATCH_KIB_MAX		0x6c0000
#define PATCH_KIB_MAX_LARGE	0x1000000
#define TOOL_FLAG_LARGE_PATCH	0x1000

/* what the system adds: to an application or a patch, to additional contents, and to a card */
#define INSTALL_EXTRA_SIZE		0x100000
#define INSTALL_EXTRA_ADDITIONAL_SIZE	0x40000
#define CARD_UPDATER_SIZE		150000000
#define CARD_UPDATER_BLOCK_SIZE		0x8f10000
#define CARD_WRITABLE_FS_SIZE		0xc00000

/* a package's header, big endian */
struct PackageHeader {
	uint8_t magic[4];
	uint8_t revision[2];
	uint8_t type[2];
	uint8_t infoOffset[4];
	uint8_t infoNum[4];
	uint8_t headerSize[4];
	uint8_t itemNum[4];
	uint8_t totalSize[8];
	uint8_t dataOffset[8];
	uint8_t dataSize[8];
};

/* package.bin's header and its items, little endian */
struct PackageFileHeader {
	uint8_t magic[4];
	uint8_t version[4];
	uint8_t itemNum[4];
	uint8_t reserved[4];
};

struct PackageFileItem {
	uint8_t reserved[12];
	uint8_t size[4];
};

void CCapacity::add(CLog *log, CFsEntry *entry, const char *path, int depth)
{
	if (entry->isFile()) {
		int64_t size = static_cast<CFile *>(entry)->getSize();
		int64_t blockSize = ALIGN_BLOCK(size);
		bool isLiveArea = false;
		bool isRetail = false;
		bool isPackage = false;
		bool isPfs = false;

		if (PubStrncmp(path, "/sce_sys/livearea/", PubStrlen("/sce_sys/livearea/")) == 0)
			isLiveArea = true;
		if (PubStrncmp(path, "/sce_sys/retail/livearea/",
			       PubStrlen("/sce_sys/retail/livearea/")) == 0)
			isRetail = true;
		if (PubStrncmp(path, "/sce_sys/package/", PubStrlen("/sce_sys/package/")) == 0)
			isPackage = true;
		if (PubStrcmp(path, "/sce_sys/package.bin") == 0) {
			isPackage = true;
			m_hasPackageFile = true;
		}
		if (PubStrncmp(path, "/sce_pfs/", PubStrlen("/sce_pfs/")) == 0)
			isPfs = true;

		if (isPackage) {
			m_packageFileNum++;
			m_packageSize += size;
			m_packageBlockSize += blockSize;
		} else if (isPfs) {
			m_pfsFileNum++;
			m_pfsSize += size;
			m_pfsBlockSize += blockSize;
			m_headerSize += (uint64_t)((PubStrlen(path) + 48) / 16) * 16;
		} else {
			m_fileNum++;
			m_fileSize += size;
			m_fileBlockSize += blockSize;
			m_hashSize += (size + 0x18ffff) / 1600 / 1024 * 1024;
			m_headerSize += (uint64_t)((PubStrlen(path) + 48) / 16) * 16;
			if (isLiveArea)
				m_liveAreaSize += blockSize;
			if (isRetail)
				m_retailLiveAreaSize += blockSize;
		}
	} else {
		int64_t size = 0;
		CDirectory *directory = static_cast<CDirectory *>(entry->clone());

		for (CFsEntry *child = directory->getFirst(); child != NULL;
		     child = directory->getNext()) {
			size += ((int)PubStrlen(child->getName()) + 14) / 15 * 32 + 64;
			delete child;
		}
		delete directory;

		int64_t blockSize = ALIGN_BLOCK(size);
		if (PubStrcmp(path, "/sce_sys/package") == 0)
			m_hasPackageDirectory = true;
		if (PubStrcmp(path, "/sce_pfs") == 0)
			m_hasPfs = true;
		m_directoryNum++;
		m_directoryBlockSize += blockSize;
	}
}

void CCapacity::addPfs(CLog *log)
{
	if (m_hasPfs)
		return;

	int num = m_fileNum + m_directoryNum;
	int64_t listSize = num / 3 * 1024 + 1024;
	int64_t hashSize = num * 1024 + m_hashSize;

	m_directoryBlockSize += BLOCK_SIZE;
	m_pfsFileNum += 2;
	m_pfsSize += listSize + hashSize;
	m_pfsBlockSize += ALIGN_BLOCK(listSize) + ALIGN_BLOCK(hashSize);
	m_directoryNum++;
}

/* adds a file of the package's directory, or what it would be */
static inline void AddPackageFile(CDirectory *directory, const char *name, uint64_t size,
				  int64_t &total, int64_t &blockTotal)
{
	CFile *file = static_cast<CFile *>(directory->find(name, false));

	if (file != NULL && file->isFile())
		size = file->getSize();
	total += size;
	blockTotal += ALIGN_BLOCK(size);
	delete file;
}

void CCapacity::addPackage(CLog *log, CDirectory *root, int flags)
{
	bool isApp = (flags & PUB_CONTENT_MASK) == PUB_CONTENT_APP;
	bool isPatch = (flags & PUB_CONTENT_MASK) == PUB_CONTENT_PATCH;
	bool isAdditional = (flags & PUB_CONTENT_MASK) == PUB_CONTENT_ADDITIONAL;

	if (m_hasPackageDirectory) {
		CDirectory *system = static_cast<CDirectory *>(root->find("sce_sys", false));

		if (system != NULL) {
			if (!system->isFile()) {
				CDirectory *directory =
					static_cast<CDirectory *>(system->find("package", false));

				if (directory != NULL) {
					if (!directory->isFile()) {
						int num = 1;
						int64_t size = 0;
						int64_t blockSize = 0;
						uint64_t bodySize = 0;
						uint64_t tailSize = 0;
						CFile *file = static_cast<CFile *>(
							directory->find("head.bin", false));

						if (file != NULL) {
							if (file->isFile()) {
								PackageHeader header;

								if (file->open(true, true) == 0 &&
								    file->read(&header,
									       sizeof(header)) ==
									    sizeof(header) &&
								    file->close() == 0 &&
								    PubMemcmp(header.magic,
									      "\x7fPKG",
									      sizeof(header.magic)) ==
									    0) {
									bodySize =
										(uint64_t)PubGetBigU32(
											header.itemNum) *
										32;
									tailSize =
										PubGetBigU64(
											header.totalSize) -
										PubGetBigU64(
											header.dataOffset) -
										PubGetBigU64(
											header.dataSize);
								}
								if (file->isOpen())
									file->close();
								size = file->getSize();
								blockSize = ALIGN_BLOCK(
									file->getSize());
								num = 2;
							}
							delete file;
						}
						AddPackageFile(directory, "body.bin", bodySize, size,
							       blockSize);
						AddPackageFile(directory, "tail.bin", tailSize, size,
							       blockSize);
						AddPackageFile(directory, "stat.bin", BLOCK_SIZE,
							       size, blockSize);
						num += 2;
						if (isAdditional) {
							AddPackageFile(directory, "inst.bin", 256,
								       size, blockSize);
							num++;
						}
						if (isApp || isAdditional) {
							AddPackageFile(directory, "temp.bin", 512,
								       size, blockSize);
							num++;
							AddPackageFile(directory, "work.bin", 512,
								       size, blockSize);
							num++;
						}
						if (num != m_packageFileNum ||
						    size != m_packageSize ||
						    blockSize != m_packageBlockSize) {
							m_packageFileNum = num;
							m_packageSize = size;
							m_packageBlockSize = blockSize;
						}
					}
					delete directory;
				}
			}
			delete system;
		}
	} else if (m_hasPackageFile) {
		CDirectory *system = static_cast<CDirectory *>(root->find("sce_sys", false));

		if (system != NULL && !system->isFile()) {
			CFile *file = static_cast<CFile *>(system->find("package.bin", false));

			if (file != NULL && file->isFile()) {
				PackageFileHeader header;
				PackageFileItem item;
				int num = 0;
				int64_t size = 0;
				int64_t blockSize = 0;

				m_directoryBlockSize += BLOCK_SIZE;
				if (file->open(true, true) == 0 &&
				    file->read(&header, sizeof(header)) == sizeof(header) &&
				    PubMemcmp(header.magic, "\x7fpkg", sizeof(header.magic)) == 0) {
					int itemNum = PubGetU32(header.itemNum);

					for (int i = 0; i < itemNum; i++) {
						if (file->read(&item, sizeof(item)) != sizeof(item))
							break;

						int64_t itemSize = PubGetU32(item.size);
						size += itemSize;
						num++;
						blockSize += ALIGN_BLOCK(itemSize);
					}
				}
				if (file->isOpen())
					file->close();
				m_packageFileNum = num;
				m_packageSize = size;
				m_packageBlockSize = blockSize;
			}
			delete file;
		}
		delete system;
	} else {
		int64_t itemSize = (m_fileNum + m_pfsFileNum + m_directoryNum) * 32 + 512;
		int64_t headSize = m_headerSize + 0x20000;
		int num;

		m_directoryBlockSize += BLOCK_SIZE;
		if (isAdditional)
			num = 5;
		else if (isPatch)
			num = 2;
		else
			num = 4;
		m_packageFileNum += num + 2;
		m_packageSize += itemSize + headSize + (int64_t)num * BLOCK_SIZE;
		m_packageBlockSize += ALIGN_BLOCK(itemSize) + ALIGN_BLOCK(headSize) +
				      (int64_t)num * BLOCK_SIZE;
	}
}

uint32_t CCapacity::checkLiveArea(CLog *log)
{
	uint32_t ret = 0;

	if (m_liveAreaSize > 0) {
		PubSnprintf(m_text, CAPACITY_LINE_SIZE, "livearea size : %lldbytes",
			    m_liveAreaSize);
		log->put(PUB_MSG_CHECK, m_text, 0, 0);
	}
	if (m_liveAreaSize > LIVEAREA_SIZE_MAX)
		ret = log->put(PUB_ERROR_CAPACITY, "livearea size (Max 5MiB)", 0, 0);
	if (m_retailLiveAreaSize > 0) {
		PubSnprintf(m_text, CAPACITY_LINE_SIZE, "livearea size (retail) : %lldbytes",
			    m_retailLiveAreaSize);
		log->put(PUB_MSG_CHECK, m_text, 0, 0);
	}
	if (m_retailLiveAreaSize > LIVEAREA_SIZE_MAX)
		ret = log->put(PUB_ERROR_CAPACITY, "livearea size (retail) (Max 5MiB)", 0, 0);
	return ret;
}

uint32_t CContentChecker::checkCapacity(CDirectory *root, int flags)
{
	int kind = flags & PUB_CONTENT_MASK;
	bool isApp = kind == PUB_CONTENT_APP;
	bool isPatch = kind == PUB_CONTENT_PATCH;
	bool isAdditional = kind == PUB_CONTENT_ADDITIONAL;
	uint32_t ret = 0;
	char *text = new char[CAPACITY_TEXT_SIZE];
	char *path = new char[CAPACITY_PATH_SIZE];
	CFsWalker walker(root, false);
	CCapacity capacity;
	int64_t readOnlySize = 0;
	int64_t readWriteSize = 0;
	int64_t saveDataSize = 0;

	PubMemset(&capacity, 0, sizeof(capacity));
	capacity.m_text = new char[CAPACITY_TEXT_SIZE];

	do {
		int64_t number;

		if (isApp) {
			if (getNumber("gd_gc_ro_size", &number) != 0) {
				m_log->put(PUB_ERROR_INTERNAL, "GC_RO_SIZE error(checkCapacity).",
					   0, 0);
				break;
			}
			readOnlySize = number << 10;
			if (getNumber("gd_gc_rw_size", &number) != 0) {
				m_log->put(PUB_ERROR_INTERNAL, "GC_RW_SIZE error(checkCapacity).",
					   0, 0);
				break;
			}
			readWriteSize = number << 10;
			if (getNumber("gd_sd_max_size", &number) != 0) {
				m_log->put(PUB_ERROR_INTERNAL,
					   "SAVEDATA_MAX_SIZE error(checkCapacity).", 0, 0);
				break;
			}
			saveDataSize = number << 10;
		}

		/* where the application and what it saves are: a card or the memory card */
		bool isCard = isApp && readOnlySize != 0 && readWriteSize != 0;
		bool isCardWithMemory = isApp && readOnlySize != 0 && readWriteSize == 0;
		bool isMemory = isApp && readOnlySize == 0 && readWriteSize == 0;
		bool isSmallCard = false;
		if (isApp && readOnlySize != 0 && readOnlySize + readWriteSize < 0x80000000LL)
			isSmallCard = true;
		int64_t cardFsSize = isSmallCard ? 0x80000 : 0x100000;
		int64_t cardSystemSize = isSmallCard ? 0x180000 : 0x200000;
		int64_t cardWritableSystemSize = isSmallCard ? 0x600000 : 0xa00000;

		const char *type = "unknown";
		if (isCard)
			type = "VC-VC (VC-VC/MC-MC or VC-VC/No MC)";
		if (isCardWithMemory)
			type = "VC-MC (VC-MC/MC-MC or VC-MC/No MC)";
		if (isMemory)
			type = "No VC/MC-MC";
		PubSnprintf(text, CAPACITY_LINE_SIZE, "Storage Type = %s.", type);
		m_log->put(PUB_MSG_CHECK, text, 0, 0);

		/* down through all of the directories */
		uint8_t entryNum[CAPACITY_DEPTH_NUM];
		bool hasFailed = false;
		int depth = 0;
		for (int i = 0; i < CAPACITY_DEPTH_NUM; i++)
			entryNum[i] = 0;
		path[0] = 0;
		do {
			CFsEntry *entry = walker.m_current;
			bool moved = false;

			if (entry == NULL) {
				m_log->put(PUB_ERROR_INTERNAL, "Parse error(checkCapacity).", 0, 0);
				hasFailed = true;
				break;
			}
			if (depth != 0) {
				if (PubStrlen(path) + PubStrlen(entry->getName()) + 1 >
				    CAPACITY_PATH_MAX) {
					m_log->put(PUB_ERROR_INTERNAL,
						   "Path too long(checkCapacity).", 0, 0);
					hasFailed = true;
					break;
				}
				PubStrncat(path, "/", CAPACITY_PATH_MAX);
				PubStrncat(path, entry->getName(), CAPACITY_PATH_MAX);
				if (depth < CAPACITY_DEPTH_NUM) {
					if (entryNum[depth] < 0xff)
						entryNum[depth]++;
					if (entryNum[depth] == CAPACITY_ENTRY_MAX) {
						char *separator = PubStrrchr(path, '/');

						if (separator != NULL)
							*separator = 0;
						m_log->put(PUB_WARNING_TOO_MANY_ENTRIES, path, 0,
							   0);
						if (separator != NULL)
							*separator = '/';
					}
				}
			}
			capacity.add(m_log, entry, path, depth);
			if (!entry->isFile()) {
				if (walker.down(&moved, false, NULL) != 0) {
					m_log->put(PUB_ERROR_INTERNAL,
						   "Parse error(checkCapacity:moveDown).", 0, 0);
					hasFailed = true;
					break;
				}
				if (moved)
					depth++;
			}
			while (!moved && depth != 0) {
				char *separator = PubStrrchr(path, '/');

				if (separator != NULL)
					*separator = 0;
				else
					path[0] = 0;
				if (walker.next(&moved) != 0) {
					m_log->put(PUB_ERROR_INTERNAL,
						   "Parse error(checkCapacity:moveSibling).", 0, 0);
					hasFailed = true;
					break;
				}
				if (!moved) {
					if (depth < CAPACITY_DEPTH_NUM)
						entryNum[depth] = 0;
					depth--;
				}
			}
		} while (!hasFailed && depth != 0);
		if (hasFailed)
			break;

		capacity.addPfs(m_log);
		capacity.addPackage(m_log, root, flags);
		bool isInstalled = isPatch || isApp || isAdditional;
		if (kind == PUB_CONTENT_APP || kind == PUB_CONTENT_ADDITIONAL) {
			capacity.m_systemDirectoryNum++;
			capacity.m_systemFileNum++;
			capacity.m_systemSize += 512;
			capacity.m_systemDirectoryBlockSize += BLOCK_SIZE;
			capacity.m_systemBlockSize += BLOCK_SIZE;
		}
		if (kind == PUB_CONTENT_ADDITIONAL) {
			capacity.m_systemFileNum++;
			capacity.m_systemSize += 24;
			capacity.m_systemBlockSize += BLOCK_SIZE;
		}
		KeepWorst(ret, capacity.checkLiveArea(m_log));

		int64_t size = capacity.m_fileSize + capacity.m_pfsSize + capacity.m_packageSize +
			       capacity.m_systemSize + capacity.m_directoryBlockSize +
			       capacity.m_systemDirectoryBlockSize;
		int64_t blockSize = capacity.m_fileBlockSize + capacity.m_pfsBlockSize +
				    capacity.m_packageBlockSize + capacity.m_systemBlockSize +
				    capacity.m_directoryBlockSize +
				    capacity.m_systemDirectoryBlockSize;
		int64_t appSize = 0;
		int64_t appBlockSize = 0;
		int64_t patchSize = 0;
		int64_t patchBlockSize = 0;
		int64_t additionalSize = 0;
		int64_t additionalBlockSize = 0;
		if (isApp) {
			appSize = size;
			appBlockSize = blockSize;
		}
		if (isPatch) {
			patchSize = size;
			patchBlockSize = blockSize;
		}
		if (isAdditional) {
			additionalSize = size;
			additionalBlockSize = blockSize;
		}

		int64_t saveDataBlockSize = (saveDataSize + BLOCK_SIZE - 1) / BLOCK_SIZE *
					    BLOCK_SIZE;
		if (isApp) {
			appSize += INSTALL_EXTRA_SIZE;
			appBlockSize += INSTALL_EXTRA_SIZE;
		}
		if (isPatch) {
			patchSize += INSTALL_EXTRA_SIZE;
			patchBlockSize += INSTALL_EXTRA_SIZE;
		}
		if (isAdditional) {
			additionalSize += INSTALL_EXTRA_ADDITIONAL_SIZE;
			additionalBlockSize += INSTALL_EXTRA_ADDITIONAL_SIZE;
		}

		/* a patch needs its size twice, once while it is installed */
		int64_t cardUsed = appBlockSize + cardSystemSize + cardFsSize +
				   CARD_UPDATER_BLOCK_SIZE;
		int64_t memoryUsed = patchBlockSize * 2 + additionalBlockSize + saveDataBlockSize;
		int64_t cardWritableUsed = memoryUsed + cardWritableSystemSize +
					   CARD_WRITABLE_FS_SIZE;
		int64_t allMemoryUsed = appBlockSize + patchBlockSize * 2 + additionalBlockSize +
					saveDataBlockSize;

		if (isInstalled) {
			if (isApp)
				setNumber("used_app_size", appBlockSize);
			if (isPatch)
				setNumber("used_patch_size", patchBlockSize);
			if (getNumber("used_ac_size", &number) != 0) {
				m_log->put(PUB_ERROR_INTERNAL, "used_ac_size error(checkCapacity).",
					   0, 0);
				break;
			}
			if (isAdditional)
				number += additionalBlockSize;
			setNumber("used_ac_size", number);
			if (getNumber("used_inst_size", &number) != 0) {
				m_log->put(PUB_ERROR_INTERNAL,
					   "used_inst_size error(checkCapacity).", 0, 0);
				break;
			}
			if (isPatch && patchBlockSize > number)
				number = patchBlockSize;
			if (isAdditional && additionalBlockSize > number)
				number = additionalBlockSize;
			setNumber("used_inst_size", number);
			if (isApp) {
				setNumber("used_gc_ro_fs_sys_size",
					  cardSystemSize + cardFsSize + CARD_UPDATER_BLOCK_SIZE);
				setNumber("used_gc_rw_fs_sys_size",
					  cardWritableSystemSize + CARD_WRITABLE_FS_SIZE);
			}
		}

		if (isCard || isCardWithMemory || isMemory) {
			m_log->put(PUB_MSG_CHECK, "[Capacity summary]", 0, 0);
			if (isCard)
				m_log->put(PUB_MSG_CHECK, "(VC-VC)", 0, 0);
			if (isCardWithMemory)
				m_log->put(PUB_MSG_CHECK, "(VC-MC)", 0, 0);
			if (isCard || isCardWithMemory) {
				m_log->put(PUB_MSG_CHECK,
					   "Storage                    Total     Used Capacity", 0,
					   0);
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "PS Vita card R/O Area : %5ldMiB %5ldMiB     %3d%%",
					    (int)(readOnlySize / KIB / KIB),
					    (int)(cardUsed / KIB / KIB),
					    (int)(cardUsed * 100 / readOnlySize));
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
			}
			if (isCard) {
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "PS Vita card R/W Area : %5ldMiB %5ldMiB     %3d%%",
					    (int)(readWriteSize / KIB / KIB),
					    (int)(cardWritableUsed / KIB / KIB),
					    (int)(cardWritableUsed * 100 / readWriteSize));
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
			}
			if (isCardWithMemory) {
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "Memory card           :   ---MiB %5ldMiB     ---%%",
					    (int)(memoryUsed / KIB / KIB));
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
			}
			m_log->put(PUB_MSG_CHECK, "(MC-MC)", 0, 0);
			if (isMemory)
				m_log->put(PUB_MSG_CHECK,
					   "Storage                    Total     Used Capacity", 0,
					   0);
			PubSnprintf(text, CAPACITY_LINE_SIZE,
				    "Memory card           :   ---MiB %5ldMiB     ---%%",
				    (int)(allMemoryUsed / KIB / KIB));
			m_log->put(PUB_MSG_CHECK, text, 0, 0);
		}

		if (isInstalled) {
			m_log->put(PUB_MSG_CHECK, "[Capacity details]", 0, 0);
			PubSnprintf(text, CAPACITY_LINE_SIZE,
				    "%11lldbytes(%8ldKiB) : Application (%s)", appSize,
				    (int)(appBlockSize >> 10), isMemory ? "MC" : "VC R/O or MC");
			m_log->put(PUB_MSG_CHECK, text, 0, 0);
			if (isCard || isCardWithMemory) {
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "%11lldbytes(%8ldKiB) : Updater file (VC R/O)",
					    (int64_t)CARD_UPDATER_SIZE,
					    CARD_UPDATER_BLOCK_SIZE >> 10);
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "%11lldbytes(%8ldKiB) : System files (VC R/O)",
					    cardSystemSize, (int)(cardSystemSize >> 10));
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "%11lldbytes(%8ldKiB) : Filesystem (VC R/O)",
					    cardFsSize, (int)(cardFsSize >> 10));
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
			}
			PubSnprintf(text, CAPACITY_LINE_SIZE, "%11lldbytes(%8ldKiB) : Patch (%s)",
				    patchSize, (int)(patchBlockSize >> 10),
				    isCardWithMemory || isMemory ? "MC" : "VC R/W or MC");
			m_log->put(PUB_MSG_CHECK, text, 0, 0);
			PubSnprintf(text, CAPACITY_LINE_SIZE,
				    "%11lldbytes(%8ldKiB) : Reserved for Patch (%s)", patchSize,
				    (int)(patchBlockSize >> 10),
				    isCardWithMemory || isMemory ? "MC" : "VC R/W or MC");
			m_log->put(PUB_MSG_CHECK, text, 0, 0);
			PubSnprintf(text, CAPACITY_LINE_SIZE,
				    "%11lldbytes(%8ldKiB) : Additional Content (%s)",
				    additionalSize, (int)(additionalBlockSize >> 10),
				    isCardWithMemory || isMemory ? "MC" : "VC R/W or MC");
			m_log->put(PUB_MSG_CHECK, text, 0, 0);
			PubSnprintf(text, CAPACITY_LINE_SIZE,
				    "%11lldbytes(%8ldKiB) : Save Data Quota (%s)", saveDataSize,
				    (int)(saveDataBlockSize >> 10),
				    isCardWithMemory || isMemory ? "MC" : "VC R/W or MC");
			m_log->put(PUB_MSG_CHECK, text, 0, 0);
			if (isCard) {
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "%11lldbytes(%8ldKiB) : System files (VC R/W)",
					    cardWritableSystemSize,
					    (int)(cardWritableSystemSize >> 10));
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "%11lldbytes(%8ldKiB) : Filesystem (VC R/W)",
					    (int64_t)CARD_WRITABLE_FS_SIZE,
					    CARD_WRITABLE_FS_SIZE >> 10);
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
			}
		}

		uint64_t toolTime = 0;
		if (isInstalled) {
			int found = -1;

			if (root != NULL) {
				CDirectory *system =
					static_cast<CDirectory *>(root->find("sce_sys", false));

				toolTime = 0;
				if (system != NULL) {
					if (!system->isFile()) {
						CFile *file = static_cast<CFile *>(
							system->find("param.sfo", false));

						if (file != NULL) {
							if (file->isFile()) {
								CStream *stream =
									PubOpenStream(file, true);

								if (stream != NULL) {
									CParamSfo param(stream,
											true);

									found = param.getToolTime(
										&toolTime);
								}
								delete stream;
							}
							delete file;
						}
					}
					delete system;
				}
			}
			if (found != 0)
				toolTime = 0;
		}

		if ((isCard || isCardWithMemory) && readOnlySize <= cardUsed)
			KeepWorst(ret, m_log->put(PUB_ERROR_CAPACITY, "PS Vita card R/O Area", 0,
						  0));
		if (isCard && readWriteSize <= cardWritableUsed)
			KeepWorst(ret, m_log->put(PUB_ERROR_CAPACITY, "PS Vita card R/W Area", 0,
						  0));
		if (isMemory && appBlockSize + CARD_WRITABLE_FS_SIZE >= INSTALL_SIZE_MAX)
			KeepWorst(ret, m_log->put(PUB_ERROR_CAPACITY,
						  "upper size limit of application", 0, 0));
		if (isPatch) {
			bool isLargeAllowed = false;

			if ((toolTime & TOOL_FLAG_LARGE_PATCH) != 0)
				isLargeAllowed = true;
			if (patchBlockSize >= INSTALL_SIZE_MAX) {
				int64_t patchKib = patchBlockSize / KIB;
				int64_t usualKib = PATCH_KIB_MAX;
				int64_t limitKib = PATCH_KIB_MAX;

				if (isLargeAllowed)
					limitKib = PATCH_KIB_MAX_LARGE;
				if (patchBlockSize >= limitKib << 10) {
					PubSnprintf(
						text, CAPACITY_LINE_SIZE,
						"upper size limit of patch (%lldKiB >= %lldKiB)",
						patchKib, limitKib);
					KeepWorst(ret, m_log->put(PUB_ERROR_CAPACITY, text, 0, 0));
				} else {
					PubSnprintf(
						text, CAPACITY_LINE_SIZE,
						"upper size limit of patch (%lldKiB >= %lldKiB)",
						patchKib, usualKib);
					KeepWorst(ret,
						  m_log->put(PUB_WARNING_CAPACITY, text, 0, 0));
				}
			}
		}
		if (isAdditional && additionalBlockSize >= INSTALL_SIZE_MAX)
			KeepWorst(ret, m_log->put(PUB_ERROR_CAPACITY,
						  "upper size limit of additional content", 0, 0));
	} while (false);

	delete[] path;
	delete[] text;
	delete[] capacity.m_text;
	return ret;
}

const char *FormatVersion(char *text, int size, uint32_t version)
{
	if (text == NULL || size <= 0)
		return NULL;
	text[0] = 0;
	if (size >= 7) {
		text[0] = (version >> 28) + '0';
		text[1] = ((version >> 24) & 0xf) + '0';
		text[2] = '.';
		text[3] = ((version >> 20) & 0xf) + '0';
		text[4] = ((version >> 16) & 0xf) + '0';
		text[5] = ((version >> 12) & 0xf) + '0';
		text[6] = 0;
	}
	return text;
}

/* versions are compared without their patch numbers */
#define VERSION(version)	((uint32_t)(version) & 0xfffff000)
#define VERSION_2_10		0x2100000
#define VERSION_3_50		0x3500000

uint32_t CContentChecker::checkConsistency(CDirectory *root, int flags)
{
	int kind = flags & PUB_CONTENT_MASK;
	bool isApp = kind == PUB_CONTENT_APP;
	bool isPatch = kind == PUB_CONTENT_PATCH;
	bool isTheme = kind == PUB_CONTENT_THEME;
	char *text = new char[CAPACITY_LINE_SIZE];
	char version[VERSION_TEXT_SIZE];
	uint32_t ret = 0;

	PubSnprintf(text, CAPACITY_LINE_SIZE, "SDK version = %s.",
		    FormatVersion(version, sizeof(version),
				  m_context->m_info->programSdkVersion));
	m_log->put(PUB_MSG_CHECK, text, 0, 0);
	if (VERSION(m_context->m_info->programSdkVersion) !=
	    VERSION(m_context->m_info->programSystemVersion)) {
		PubSnprintf(text, CAPACITY_LINE_SIZE, "Required SDK version = %s.",
			    FormatVersion(version, sizeof(version),
					  m_context->m_info->programSystemVersion));
		m_log->put(PUB_MSG_CHECK, text, 0, 0);
	}
	PubSnprintf(text, CAPACITY_LINE_SIZE, "Required System Software version = %s.",
		    FormatVersion(version, sizeof(version),
				  m_context->m_info->paramSystemVersion));
	m_log->put(PUB_MSG_CHECK, text, 0, 0);

	if (isApp) {
		if (VERSION(m_context->m_info->programSdkVersion) == 0) {
			PubSnprintf(text, CAPACITY_LINE_SIZE, "SDK version must not be %s.",
				    FormatVersion(version, sizeof(version), 0));
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
		}
		if (VERSION(m_context->m_info->programSystemVersion) <
		    VERSION(m_context->m_info->programSdkVersion)) {
			PubSnprintf(text, CAPACITY_LINE_SIZE,
				    "Required SDK version (%s) < SDK version.",
				    FormatVersion(version, sizeof(version),
						  m_context->m_info->programSystemVersion));
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
		}
		if (VERSION(m_context->m_info->paramSystemVersion) <
		    VERSION(m_context->m_info->programSystemVersion))
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
						  "Required System Software version < Required SDK "
						  "version.",
						  0, 0));
	}
	if (isPatch) {
		if (VERSION(m_context->m_info->programSdkVersion) != 0) {
			if (VERSION(m_context->m_info->programSystemVersion) <
			    VERSION(m_context->m_info->programSdkVersion)) {
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "Required SDK version (%s) < SDK version.",
					    FormatVersion(version, sizeof(version),
							  m_context->m_info->programSystemVersion));
				KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
			}
			if (VERSION(m_context->m_info->paramSystemVersion) <
			    VERSION(m_context->m_info->programSystemVersion))
				KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
							  "Required System Software version < "
							  "Required SDK version.",
							  0, 0));
			if (VERSION(m_context->m_info->programSdkVersion) <
			    VERSION(m_context->m_info->highestSdkVersion))
				KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
							  "SDK version of this patch < SDK version "
							  "of app or previous patch.",
							  0, 0));
		} else if (VERSION(m_context->m_info->programSystemVersion) != 0) {
			PubSnprintf(text, CAPACITY_LINE_SIZE, "Required SDK version must be %s.",
				    FormatVersion(version, sizeof(version), 0));
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
		}
		if (VERSION(m_context->m_info->paramSystemVersion) <
		    VERSION(m_context->m_info->highestSystemVersion))
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
						  "Required System Software version of this patch "
						  "< Required System Software version of app or "
						  "previous patch.",
						  0, 0));
		if (VERSION(m_context->m_info->programSdkVersion) >
			    VERSION(m_context->m_info->highestSdkVersion) &&
		    VERSION(m_context->m_info->highestSdkVersion) != 0) {
			CFsEntry *directory = root->find("sce_module", false);
			uint32_t code = CheckDirectoryRequired(m_log, true, directory,
							       "sce_module");

			delete directory;
			KeepWorst(ret, code);
		}
	}
	if (isApp || isPatch) {
		if (VERSION(m_context->m_info->paramSystemVersion) <
		    VERSION(m_context->m_info->trophySystemVersion)) {
			PubSnprintf(text, CAPACITY_LINE_SIZE,
				    "Required System Software version < %s. (Trophy Pack File "
				    "requirement)",
				    FormatVersion(version, sizeof(version),
						  m_context->m_info->trophySystemVersion));
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
		}
	}

	if (isApp) {
		if (getText("tmp_self_ver_list") != NULL)
			setText("gd_self_ver_list", getText("tmp_self_ver_list"));
	} else if (isPatch) {
		/* a patch of a newer SDK brings all of the application's programs again */
		if (VERSION(m_context->m_info->programSdkVersion) >
			    VERSION(m_context->m_info->highestSdkVersion) &&
		    VERSION(m_context->m_info->highestSdkVersion) != 0 &&
		    getText("gd_self_ver_list") != NULL && getText("tmp_self_ver_list") != NULL) {
			const char *item = getText("gd_self_ver_list");
			bool isBroken = false;

			do {
				const char *colon = PubStrchr(item, ':');
				const char *end = PubStrchr(item, '|');
				if (colon != item + 8 || end == NULL || end <= colon) {
					isBroken = true;
					break;
				}

				const char *path = colon + 1;
				int length = end - path;
				const char *own = getText("tmp_self_ver_list");
				bool isFound = false;
				while (*own != 0) {
					const char *ownColon = PubStrchr(own, ':');
					const char *ownEnd = PubStrchr(own, '|');
					if (ownColon != own + 8 || ownEnd == NULL ||
					    ownEnd <= ownColon) {
						isBroken = true;
						break;
					}
					if (ownEnd - (ownColon + 1) == length &&
					    PubStrncmp(path, ownColon + 1, length) == 0) {
						isFound = true;
						break;
					}
					own = ownEnd + 1;
				}
				if (isBroken)
					break;
				if (!isFound) {
					PubSnprintf(text, CAPACITY_LINE_SIZE,
						    "Patch created by newer SDK must overwrite all "
						    "original self files. (missing %.*s)",
						    length, path);
					KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
				}
				item = end + 1;
			} while (*item != 0);
			if (isBroken)
				KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
							  "Self version list format error.", 0,
							  0));
		}
	}

	if (isApp || isPatch) {
		char titleId[12] = "";
		uint32_t minor = 0;
		uint32_t second = 0;
		CDirectory *system = static_cast<CDirectory *>(root->find("sce_sys", false));

		if (system != NULL) {
			if (!system->isFile()) {
				CFile *file =
					static_cast<CFile *>(system->find("param.sfo", false));

				if (file != NULL) {
					if (file->isFile()) {
						CParamLoader loader(file, true);

						if (loader.m_param != NULL) {
							CParamSfo param(loader.m_param, true);

							if (param.m_valid) {
								if (param.find("TITLE_ID") >= 0) {
									param.read(
										param.find(
											"TITLE_ID"),
										titleId,
										sizeof(titleId), 0);
									titleId[sizeof(titleId) -
										1] = 0;
								}
								if (param.find("ATTRIBUTE_MINOR") >=
								    0)
									param.readNumber(
										param.find(
											"ATTRIBUTE_MINOR"),
										&minor);
								if (param.find("ATTRIBUTE2") >= 0)
									param.readNumber(
										param.find(
											"ATTRIBUTE2"),
										&second);
							}
						}
					}
					delete file;
				}
			}
			delete system;
		}

		/* since SDK 2.10 a program is to say which button is enter */
		bool isExempt = false;
		if (PubStrncmp(titleId, "PCSI00012", sizeof(titleId)) == 0 ||
		    PubStrncmp(titleId, "PCSI00013", sizeof(titleId)) == 0)
			isExempt = true;
		bool isUnassigned = false;
		if ((minor & 3) == 0)
			isUnassigned = true;
		if (!isExempt) {
			CheckInfo *info = m_context->m_info;
			bool isRight;

			if (info->programSdkVersion == 0 && isPatch) {
				isRight = true;
				if (VERSION(info->highestSdkVersion) >= VERSION_2_10)
					isRight = !isUnassigned;
			} else if (VERSION(info->programSdkVersion) < VERSION_2_10) {
				isRight = isUnassigned;
			} else if (isApp) {
				isRight = !isUnassigned;
			} else {
				isRight = true;
				if (VERSION(info->highestSdkVersion) >= VERSION_2_10)
					isRight = !isUnassigned;
			}
			if (!isRight)
				KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
							  "Mismatch between SDK version and param "
							  "file. (Enter Button Assignment)",
							  0, 0));
		}
		switch (second & 0x1c) {
		case 0xc:
		case 8:
		case 4:
			if (VERSION(m_context->m_info->paramSystemVersion) < VERSION_3_50) {
				PubSnprintf(text, CAPACITY_LINE_SIZE,
					    "Required System Software version < %s. (Large Memory "
					    "Mode requirement)",
					    FormatVersion(version, sizeof(version), VERSION_3_50));
				KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
			}
			break;
		}

		bool needsTitleData = false;
		bool hasTitleData = false;
		system = static_cast<CDirectory *>(root->find("sce_sys", false));
		if (system != NULL) {
			if (!system->isFile()) {
				CFsEntry *file = system->find("nptitle.dat", false);

				if (file != NULL) {
					if (file->isFile())
						hasTitleData = true;
					delete file;
				}
			}
			delete system;
		}
		if (getText("use_lib_nptitledat") != NULL &&
		    PubStrncmp(getText("use_lib_nptitledat"), "true", 10) == 0)
			needsTitleData = true;
		if (hasTitleData && !needsTitleData)
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
						  "nptitle.dat must not be included because it is "
						  "not required by any libraries.",
						  0, 0));
		else if (!hasTitleData && needsTitleData)
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
						  "nptitle.dat must be included because it is "
						  "required by one or more libraries.",
						  0, 0));
	}

	if (isTheme) {
		CFile *file = static_cast<CFile *>(root->find("theme.xml", false));

		if (file != NULL) {
			if (file->isFile()) {
				CThemeXml theme;
				uint32_t needed;

				if (theme.load(file) == 0 && theme.getSystemVersion(&needed) == 0 &&
				    VERSION(m_context->m_info->paramSystemVersion) <
					    VERSION(needed)) {
					PubSnprintf(text, CAPACITY_LINE_SIZE,
						    "Required System Software version < %s. (Theme "
						    "Xml File requirement)",
						    FormatVersion(version, sizeof(version),
								  needed));
					KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
				}
			}
			delete file;
		}
	}
	delete[] text;
	return ret;
}

uint32_t CContentChecker::printCapacity()
{
	int64_t readOnlySize;
	int64_t readWriteSize;
	int64_t saveDataSize;
	int64_t appSize;
	int64_t patchSize;
	int64_t additionalSize;
	int64_t installSize;
	int64_t cardSystemSize;
	int64_t cardWritableSystemSize;
	char text[CAPACITY_LINE_SIZE];
	uint32_t ret = 0;

	if (getNumber("used_app_size", &appSize) != 0 ||
	    getNumber("used_patch_size", &patchSize) != 0 ||
	    getNumber("used_ac_size", &additionalSize) != 0 ||
	    getNumber("used_inst_size", &installSize) != 0 ||
	    getNumber("used_gc_ro_fs_sys_size", &cardSystemSize) != 0 ||
	    getNumber("used_gc_rw_fs_sys_size", &cardWritableSystemSize) != 0)
		return m_log->put(PUB_ERROR_INTERNAL, "SIZE error(printCapacity).", 0, 0);
	if (appSize <= 0)
		return 0;
	if (getNumber("gd_gc_ro_size", &readOnlySize) != 0 ||
	    getNumber("gd_gc_rw_size", &readWriteSize) != 0 ||
	    getNumber("gd_sd_max_size", &saveDataSize) != 0)
		return m_log->put(PUB_ERROR_INTERNAL, "GC_Rx_SIZE error(printCapacity).", 0, 0);

	readOnlySize <<= 10;
	readWriteSize <<= 10;
	saveDataSize <<= 10;
	bool isCard = readOnlySize != 0 && readWriteSize != 0;
	bool isCardWithMemory = readOnlySize != 0 && readWriteSize == 0;
	bool isMemory = readOnlySize == 0 && readWriteSize == 0;
	int64_t memoryUsed = installSize + patchSize + additionalSize + saveDataSize;
	int64_t cardUsed = appSize + cardSystemSize;
	int64_t cardWritableUsed = memoryUsed + cardWritableSystemSize;
	int64_t allMemoryUsed = appSize + patchSize + installSize + additionalSize + saveDataSize;

	m_log->put(PUB_MSG_CAPACITY_START, 0, 0);
	if (isCard) {
		m_log->put(PUB_MSG_CONTENT, "(VC-VC)", 0, 0);
		PubSnprintf(text, sizeof(text),
			    "PS Vita card R/O Area : %ldMiB / %ldMiB (%d%% used)",
			    (int)(cardUsed / KIB / KIB), (int)(readOnlySize / KIB / KIB),
			    (int)(cardUsed * 100 / readOnlySize));
		m_log->put(PUB_INFO_CONTENT, text, 0, 0);
		PubSnprintf(text, sizeof(text),
			    "PS Vita card R/W Area : %ldMiB / %ldMiB (%d%% used)",
			    (int)(cardWritableUsed / KIB / KIB), (int)(readWriteSize / KIB / KIB),
			    (int)(cardWritableUsed * 100 / readWriteSize));
		m_log->put(PUB_INFO_CONTENT, text, 0, 0);
		m_log->put(PUB_MSG_CONTENT, "(MC-MC)", 0, 0);
		PubSnprintf(text, sizeof(text), "Memory card : %ldMiB used",
			    (int)(allMemoryUsed / KIB / KIB));
		m_log->put(PUB_INFO_CONTENT, text, 0, 0);
	} else if (isCardWithMemory) {
		m_log->put(PUB_MSG_CONTENT, "(VC-MC)", 0, 0);
		PubSnprintf(text, sizeof(text),
			    "PS Vita card R/O Area : %ldMiB / %ldMiB (%d%% used)",
			    (int)(cardUsed / KIB / KIB), (int)(readOnlySize / KIB / KIB),
			    (int)(cardUsed * 100 / readOnlySize));
		m_log->put(PUB_INFO_CONTENT, text, 0, 0);
		PubSnprintf(text, sizeof(text), "Memory card : %ldMiB used",
			    (int)(memoryUsed / KIB / KIB));
		m_log->put(PUB_INFO_CONTENT, text, 0, 0);
		m_log->put(PUB_MSG_CONTENT, "(MC-MC)", 0, 0);
		PubSnprintf(text, sizeof(text), "Memory card : %ldMiB used",
			    (int)(allMemoryUsed / KIB / KIB));
		m_log->put(PUB_INFO_CONTENT, text, 0, 0);
	} else if (isMemory) {
		m_log->put(PUB_MSG_CONTENT, "(MC-MC)", 0, 0);
		PubSnprintf(text, sizeof(text), "Memory card : %ldMiB used",
			    (int)(allMemoryUsed / KIB / KIB));
		m_log->put(PUB_INFO_CONTENT, text, 0, 0);
	}

	if ((isCard || isCardWithMemory) && readOnlySize <= cardUsed)
		KeepWorst(ret, m_log->put(PUB_ERROR_CAPACITY, "PS Vita card R/O Area", 0, 0));
	if (isCard && readWriteSize <= cardWritableUsed)
		KeepWorst(ret, m_log->put(PUB_ERROR_CAPACITY, "PS Vita card R/W Area", 0, 0));
	if (IsFailed(ret)) {
		PubSnprintf(text, sizeof(text), "gc_ro:%lldKiB app:%lldKiB", cardSystemSize / KIB,
			    appSize / KIB);
		m_log->put(PUB_MSG_CONTENT, text, 0, 0);
		PubSnprintf(text, sizeof(text), "gc_rw:%lldKiB patch:%lldKiB ac:%lldKiB",
			    cardWritableSystemSize / KIB, patchSize / KIB, additionalSize / KIB);
		m_log->put(PUB_MSG_CONTENT, text, 0, 0);
		PubSnprintf(text, sizeof(text), "sd:%lldKiB inst:%lldKiB", saveDataSize / KIB,
			    installSize / KIB);
		m_log->put(PUB_MSG_CONTENT, text, 0, 0);
	}
	m_log->put(PUB_MSG_CAPACITY_END, 0, 0);
	return ret;
}
