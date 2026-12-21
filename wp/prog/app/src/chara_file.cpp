#include "chara.h"
#include "sh_heap.h"

#include <stdint.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

struct SceIoStat {
	int st_mode;
	unsigned int st_attr;
	int64_t st_size;
	unsigned char st_private[72];
};

struct SceIoDirent {
	SceIoStat d_stat;
	char d_name[256];
	void *d_private;
	int d_reserved;
};

extern "C" {
int sceIoGetstat(const char *path, SceIoStat *stat);
int sceIoOpen(const char *path, int flags, int mode);
int sceIoRead(int fd, void *buffer, unsigned int size);
int sceIoClose(int fd);
int sceIoDopen(const char *dirname);
int sceIoDread(int fd, SceIoDirent *dir);
int sceIoDclose(int fd);
int sceGzipIsValid(const void *pSrc);
const char *sceGzipGetName(const void *pSrcGzip);
int sceGzipDecompress(void *dst, unsigned int size, const void *src,
		      unsigned int *info);
int printf(const char *format, ...);
}

extern int *wpCharaStoreInt(int *out, int value);
extern int wpCharaTextIsEmpty(const char *const *text);
extern int wpCharaStringOffset512(int *value);
extern int wpCharaLoadInt(const int *value);
extern int wpCharaParseOctalField(const char **base);
extern char *wpCharaAdvanceAlignedBuffer(char **base);

std::string g_charaResourceBasePathStorage("host0:");
std::string g_charaSoundBasePathStorage("");
std::string g_charaMainBasePathStorage("");
WpModelTextureManager *g_charaTextureManager;
std::vector<WpResourceLookup *> *g_charaResourceLookups;

std::string wpCharaResourceDirname(const std::string &path)
{
	std::string::size_type pos = path.rfind("/");
	if (pos != std::string::npos)
		return path.substr(0, pos);
	return "";
}

WpResourceLookup::WpResourceLookup(const std::string &name, const std::string &basePath,
				   void *file)
	: m_name(name), m_basePath(basePath), m_file(file)
{
	char *cursor;
	wpCharaStoreInt((int *)&cursor, (int)(uintptr_t)file);
	while (wpCharaTextIsEmpty((const char *const *)&cursor) == 0) {
		if (sceGzipIsValid((const void *)(uintptr_t)wpCharaStringOffset512((int *)&cursor))) {
			const char *gzipName = (const char *)sceGzipGetName(
				(const void *)(uintptr_t)wpCharaStringOffset512((int *)&cursor));
			if (gzipName != NULL) {
				std::string dir = wpCharaResourceDirname(
					std::string((const char *)(uintptr_t)wpCharaLoadInt(
						(const int *)&cursor)));
				std::string path = basePath + dir + std::string("/") +
						   std::string(gzipName);
				m_records[path] = (unsigned int)(uintptr_t)cursor;
			}
		}
		wpCharaAdvanceAlignedBuffer((char **)&cursor);
	}
}

__attribute__((noinline)) unsigned int wpFindResourceRecord(WpResourceLookup *lookup,
							   const std::string *key)
{
	std::map<std::string, unsigned int>::iterator it = lookup->m_records.find(*key);
	return it == lookup->m_records.end() ? 0 : it->second;
}

void wpCharaRegisterResourceArchive(std::vector<WpResourceLookup *> *lookups,
				    const std::string *name, const std::string *base,
				    void *file)
{
	for (std::vector<WpResourceLookup *>::iterator it = lookups->begin();
	     it != lookups->end(); ++it) {
		if ((*it)->m_name == *name)
			return;
	}
	WpResourceLookup *lookup = new WpResourceLookup(*name, *base, file);
	lookups->push_back(lookup);
}

__attribute__((noinline)) void *wpCharaReadResourceFile(const std::string *str, int mode)
{
	const char *file = str->c_str();
	SceIoStat stat;
	if (sceIoGetstat(file, &stat) != 0)
		return NULL;
	unsigned int size = (unsigned int)stat.st_size;
	void *data;
	if (mode > 0) {
		if (mode <= 1)
			data = g_wpHeaps[3].mHeap.allocateAligned(0x80, size);
		else if (mode <= 2)
			data = g_wpHeaps[4].mHeap.allocateAligned(0x80, size);
		else
			data = NULL;
	} else if (mode >= 0) {
		data = g_wpHeaps[1].mHeap.allocateAligned(0x80, size);
	} else {
		data = NULL;
	}
	if (data == NULL) {
		printf("can't allocate memory\n");
		return NULL;
	}
	int fd = sceIoOpen(str->c_str(), 1, 0x100);
	if (fd >= 0) {
		sceIoRead(fd, data, size);
		sceIoClose(fd);
		return data;
	}
	printf("cannot open file %s %x\n", str->c_str(), fd);
	void *owned = data;
	ShHeap::getMyHeap(data)->free(owned);
	return NULL;
}

void wpCharaSetupResourceDir(const char *name)
{
	if (g_charaResourceLookups == NULL)
		return;
	std::string packagePath = g_charaMainBasePathStorage +
		std::string("package/") + std::string(name) + std::string(".tar");
	void *resourceFile = wpCharaReadResourceFile(&packagePath, 2);
	if (resourceFile == NULL)
		return;
	std::string graphicsPath =
		g_charaMainBasePathStorage + std::string("graphics/");
	std::vector<WpResourceLookup *> *lookups = g_charaResourceLookups;
	const std::string &archiveName = std::string(name);
	wpCharaRegisterResourceArchive(lookups, &archiveName,
				       &graphicsPath, resourceFile);
}

void wpCharaUnregisterResourceArchive(std::vector<WpResourceLookup *> *lookups,
				      const std::string &name)
{
	std::vector<WpResourceLookup *>::iterator it = lookups->begin();
	while (it != lookups->end()) {
		if ((*it)->m_name == name) {
			WpResourceLookup *entry = *it;
			if (entry != NULL) {
				delete entry->m_file;
				entry->m_file = NULL;
				delete entry;
			}
			it = lookups->erase(it);
		} else {
			++it;
		}
	}
}

void wpCharaReleaseResourceDir(const char *name)
{
	if (g_charaResourceLookups == NULL)
		return;
	std::string archiveName(name);
	wpCharaUnregisterResourceArchive(g_charaResourceLookups, archiveName);
}

__attribute__((noinline)) void wpCharaSetupResourceRoots(const char *arg)
{
	SceIoStat stat;
	std::string root =
		sceIoGetstat("sd0:/app/load_from_sd.txt", &stat) != 0
			? std::string(arg)
			: std::string("sd0:");
	if (root == "sd0:") {
		std::string temp = "sd0:app/";
		g_charaMainBasePathStorage = temp;
	} else {
		g_charaMainBasePathStorage = root;
	}
	g_charaResourceLookups = new std::vector<WpResourceLookup *>();
	wpCharaSetupResourceDir("gamestart");
	wpCharaSetupResourceDir("ui");
	const char *dir = wpCharaInputStateGetDir(&g_charaInputStateStorage);
	std::string name = std::string("gamestart_locale_") + std::string(dir);
	wpCharaSetupResourceDir(name.c_str());
}

__attribute__((noinline)) int wpCharaMainServiceEntry()
{
	return (int)(uintptr_t)g_charaMainBasePathStorage.c_str();
}

int wpCharaInvokeMainService()
{
	return wpCharaMainServiceEntry();
}

void wpCharaSetBasePathStorages(const char *soundBasePath, const char *resourceBasePath)
{
	g_charaSoundBasePathStorage = std::string(soundBasePath);
	g_charaResourceBasePathStorage = std::string(resourceBasePath);
}

const char *wpCharaDisplayAuxGetBasePath()
{
	return g_charaSoundBasePathStorage.c_str();
}

__attribute__((noinline)) void *wpCharaLoadResource(const char *name, int mode)
{
	std::vector<std::string> paths;
	if (name[0] == '/') {
		paths.push_back(g_charaMainBasePathStorage + std::string(name + 1));
	} else {
		if (g_charaResourceBasePathStorage != "") {
			paths.push_back(g_charaMainBasePathStorage + g_charaResourceBasePathStorage +
					std::string(name));
		}
		paths.push_back(g_charaMainBasePathStorage + g_charaSoundBasePathStorage +
				 std::string(name));
	}
	for (std::vector<std::string>::iterator it = paths.begin(); it != paths.end(); ++it) {
		std::vector<WpResourceLookup *> *lookups = g_charaResourceLookups;
		unsigned int record = 0;
		if (lookups != NULL) {
			for (std::vector<WpResourceLookup *>::iterator lookup = lookups->begin();
			     lookup != lookups->end(); ++lookup) {
				record = wpFindResourceRecord(*lookup, &*it);
				if (record != 0)
					break;
			}
		}
		if (record != 0) {
			const char *header;
			wpCharaStoreInt((int *)&header, (int)record);
			const unsigned char *base =
				reinterpret_cast<const unsigned char *>(
					static_cast<uintptr_t>(
						wpCharaStringOffset512((int *)&header)));
			const unsigned char *data = base + wpCharaParseOctalField(&header);
			unsigned int size = ((data[-1] << 24) | (data[-2] << 16) |
					     (data[-3] << 8)) + data[-4];
			void *result = NULL;
			if (mode > 0) {
				if (mode <= 1)
					result = g_wpHeaps[3].mHeap.allocateAligned(0x80, size);
				else if (mode <= 2)
					result = g_wpHeaps[4].mHeap.allocateAligned(0x80, size);
			} else if (mode >= 0) {
				result = g_wpHeaps[1].mHeap.allocateAligned(0x80, size);
			}
			if (result == NULL) {
				printf("can't allocate memory\n");
				return NULL;
			}
			unsigned int info;
			sceGzipDecompress(
				result, size,
				reinterpret_cast<const void *>(static_cast<uintptr_t>(
					wpCharaStringOffset512((int *)&header))),
				&info);
			return result;
		}
		void *fileData = wpCharaReadResourceFile(&*it, mode);
		if (fileData != NULL)
			return fileData;
	}
	return NULL;
}

std::string wpCharaPathBasename(const std::string &path)
{
	std::string::size_type pos = path.rfind("/");
	if (pos == std::string::npos)
		return path;
	return path.substr(pos + 1);
}

std::string wpCharaPathStem(const std::string &path)
{
	std::string name = wpCharaPathBasename(path);
	std::string::size_type pos = name.find(".");
	if (pos == std::string::npos)
		return name;
	return name.substr(0, pos);
}

std::string wpCharaPathExtension(const std::string &path)
{
	std::string name = wpCharaPathBasename(path);
	std::string::size_type pos = name.find(".");
	if (pos == std::string::npos)
		return std::string("");
	return name.substr(pos);
}

/* 0x8105d502 */
__attribute__((noinline)) int wpCharaPakArchiveListDir(
	WpResourceLookup *archive,
	std::vector<std::string> *outFiles,
	std::vector<std::string> *outDirs,
	const std::string &path)
{
	(void)outDirs;
	int found = 0;
	std::string::size_type prefixLen = path.size();
	for (std::map<std::string, unsigned int>::iterator it = archive->m_records.begin();
	     it != archive->m_records.end(); ++it) {
		if (it->first.compare(0, prefixLen, path) == 0) {
			if (it->first.find('/', prefixLen) == std::string::npos) {
				outFiles->push_back(it->first.substr(prefixLen));
				found = 1;
			}
		}
	}
	return found;
}

/* 0x8105db16 */
__attribute__((noinline)) int wpCharaPakListDir(
	std::vector<WpResourceLookup *> *lookups,
	std::vector<std::string> *outFiles,
	std::vector<std::string> *outDirs,
	std::string path)
{
	std::string::size_type slash = path.rfind("/");
	if (slash == std::string::npos || slash != path.size() - 1)
		path += "/";
	for (std::vector<WpResourceLookup *>::iterator it = lookups->begin();
	     it != lookups->end(); ++it) {
		if (wpCharaPakArchiveListDir(*it, outFiles, outDirs, path) != 0)
			return 1;
	}
	return 0;
}

/* 0x81060a50 */
__attribute__((noinline)) void wpCharaFsListDir(
	std::vector<std::string> *outFiles,
	std::vector<std::string> *outDirs,
	std::string path)
{
	std::string::size_type slash = path.rfind("/");
	if (slash != std::string::npos && slash == path.size() - 1)
		path.erase(slash, 1);

	int dfd = sceIoDopen(path.c_str());
	if (dfd < 0) {
		printf("readDir(%s) sceIoDopen error %x\n", path.c_str(), dfd);
		return;
	}

	for (;;) {
		SceIoDirent dir;
		dir.d_private = NULL;
		int res = sceIoDread(dfd, &dir);
		if (res <= 0) {
			if (res < 0) {
				printf("readDir(%s) sceIoDread error %x\n", path.c_str(), res);
				continue;
			}
			break;
		}
		unsigned int mode = static_cast<unsigned int>(dir.d_stat.st_mode) & 0xF000u;
		if (mode == 0x2000u)
			outFiles->push_back(std::string(dir.d_name));
		else if (mode == 0x1000u)
			outDirs->push_back(std::string(dir.d_name));
	}
	sceIoDclose(dfd);
}

/* 0x81060ea2 */
__attribute__((noinline)) void wpCharaListDirFiles(
	std::vector<std::string> *outFiles,
	std::vector<std::string> *outDirs,
	const char *path)
{
	if (path == NULL)
		return;

	std::vector<std::string> roots;
	if (path[0] == '/') {
		roots.push_back(g_charaMainBasePathStorage + std::string(path + 1));
	} else {
		if (g_charaResourceBasePathStorage != "") {
			roots.push_back(g_charaMainBasePathStorage +
					g_charaResourceBasePathStorage +
					std::string(path));
		}
		roots.push_back(g_charaMainBasePathStorage +
				g_charaSoundBasePathStorage +
				std::string(path));
	}

	for (std::vector<std::string>::iterator it = roots.begin();
	     it != roots.end(); ++it) {
		if (g_charaResourceLookups == NULL ||
		    wpCharaPakListDir(g_charaResourceLookups, outFiles, outDirs, *it) == 0) {
			wpCharaFsListDir(outFiles, outDirs, *it);
		}
	}

	std::sort(outFiles->begin(), outFiles->end());
	outFiles->erase(std::unique(outFiles->begin(), outFiles->end()), outFiles->end());
	std::sort(outDirs->begin(), outDirs->end());
	outDirs->erase(std::unique(outDirs->begin(), outDirs->end()), outDirs->end());
}

/* 0x8105d6ae */
void wpCharaResetResourceList(uint32_t *list)
{
	list[1] = 0u;
	list[2] = 0u;
	list[3] = 0u;
}
