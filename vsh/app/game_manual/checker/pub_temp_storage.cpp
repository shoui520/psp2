#include <stddef.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_dirent.h>
#include <kernel/iofilemgr_stat.h>
#include <rtc.h>
#include <std/stdio.h>
#include <std/string.h>
#include "pub_fs.h"
#include "pub_temp_storage.h"

#define TEMP_PATH_MAX		256
#define TEMP_ITEM_MAX		99999
#define TEMP_FILE_NONE		(-1)
#define TEMP_DIRECTORY_MODE	6
#define TEMP_FILE_MODE		0x186
/* the separator, the number and the end */
#define TEMP_NAME_SIZE		7

int CTempStorage::removeFiles(char *path, bool force)
{
	SceIoDirent entry;

	if (!force && !m_created)
		return 0;

	int length = sce_paf_strlen(path);
	int directory = sceIoDopen(path);
	if (directory < 0)
		return -1;

	int ret = 0;
	for (;;) {
		int got = sceIoDread(directory, &entry);
		if (got == 0)
			break;
		if (got < 0) {
			ret = -2;
			break;
		}

		int nameLength = sce_paf_strlen(entry.d_name);
		if (nameLength + length + 1 >= TEMP_PATH_MAX) {
			ret = -3;
			break;
		}
		if ((entry.d_stat.st_mode & PUB_MODE_TYPE) == PUB_MODE_DIRECTORY) {
			if (sce_paf_strcmp(entry.d_name, ".") == 0 ||
			    sce_paf_strcmp(entry.d_name, "..") == 0)
				continue;
			sce_paf_strncat(path, "/", 1);
			sce_paf_strncat(path, entry.d_name, nameLength);
			ret = removeFiles(path, force);
			if (ret == 0)
				ret = sceIoRmdir(path) != 0 ? -4 : 0;
			path[length] = 0;
			if (ret != 0)
				break;
		} else {
			sce_paf_strncat(path, "/", 1);
			sce_paf_strncat(path, entry.d_name, nameLength);
			ret = sceIoRemove(path) != 0 ? -5 : 0;
			path[length] = 0;
			if (ret != 0)
				break;
		}
	}
	sceIoDclose(directory);
	if (ret != 0)
		return ret;
	return 0;
}

CTempStorage::CTempStorage(bool disabled) : m_created(false), m_path(NULL), m_parentLength(-1)
{
	if (disabled)
		return;

	m_path = new char[TEMP_PATH_MAX];
	sce_paf_strncpy(m_path, "ux0:temp", TEMP_PATH_MAX);

	SceIoStat stat;
	if (sceIoGetstat(m_path, &stat) != 0 || (stat.st_mode & PUB_MODE_FILE) ||
	    !(stat.st_mode & PUB_MODE_DIRECTORY))
		return;

	sce_paf_strncat(m_path, "/", 1);
	sce_paf_strncat(m_path, "check", 10);

	SceIoStat checkStat;
	if (sceIoGetstat(m_path, &checkStat) == 0) {
		if ((checkStat.st_mode & PUB_MODE_FILE))
			return;
		if (!(checkStat.st_mode & PUB_MODE_DIRECTORY)) {
			if (sceIoMkdir(m_path, TEMP_DIRECTORY_MODE) != 0)
				return;
		}
	} else if (sceIoMkdir(m_path, TEMP_DIRECTORY_MODE) != 0) {
		return;
	}

	sce_paf_strncat(m_path, "/", 1);
	sce_paf_strncat(m_path, "chk0", 10);

	SceIoStat parentStat;
	if (sceIoGetstat(m_path, &parentStat) == 0) {
		if ((parentStat.st_mode & PUB_MODE_FILE))
			return;
		if (!(parentStat.st_mode & PUB_MODE_DIRECTORY)) {
			if (sceIoMkdir(m_path, TEMP_DIRECTORY_MODE) != 0)
				return;
		}
	} else if (sceIoMkdir(m_path, TEMP_DIRECTORY_MODE) != 0) {
		return;
	}

	removeFiles(m_path, true);
	m_parentLength = sce_paf_strlen(m_path);

	SceRtcTick tick;
	char name[12];
	sceRtcGetCurrentTick(&tick);
	sce_paf_snprintf(name, 9, "%08lX", (unsigned long)tick.tick);
	sce_paf_strncat(m_path, "/", 1);
	sce_paf_strncat(m_path, name, 10);

	SceIoStat ownStat;
	if (sceIoGetstat(m_path, &ownStat) == 0 && !(ownStat.st_mode & PUB_MODE_FILE) &&
	    (ownStat.st_mode & PUB_MODE_DIRECTORY))
		return;
	if (sceIoMkdir(m_path, TEMP_DIRECTORY_MODE) != 0)
		return;
	m_created = true;
}

int CTempStorage::close(int index)
{
	if (!m_created)
		return -1;
	if (index < 0 || index >= (int)m_items.size())
		return -1;
	if (m_items[index].m_file == TEMP_FILE_NONE)
		return -1;
	sceIoClose(m_items[index].m_file);
	m_items[index].m_file = TEMP_FILE_NONE;
	return 0;
}

void CTempStorage::clear()
{
	for (int i = 0; i < (int)m_items.size(); i++) {
		if (m_items[i].m_file != TEMP_FILE_NONE)
			close(i);
		delete[] m_items[i].m_name;
		m_items[i].m_name = NULL;
	}
	m_items.clear();
	if (m_path != NULL)
		removeFiles(m_path, false);
}

CTempStorage::~CTempStorage()
{
	clear();
	if (m_parentLength > 0 && m_path != NULL) {
		m_path[m_parentLength] = 0;
		removeFiles(m_path, false);
	}
	delete[] m_path;
	m_path = NULL;
}

int CTempStorage::add(const char *name)
{
	if (!m_created)
		return -1;
	if (name == NULL)
		return -1;

	int length = sce_paf_strlen(name);
	if (length <= 0)
		return -2;
	if ((int)m_items.size() >= TEMP_ITEM_MAX)
		return -3;
	for (int i = 0; i < (int)m_items.size(); i++) {
		if (sce_paf_strcmp(m_items[i].m_name, name) == 0)
			return -4;
	}

	char *copy = new char[length + 1];
	sce_paf_strncpy(copy, name, length + 1);
	m_items.push_back(Item(TEMP_FILE_NONE, copy));
	return 0;
}

int CTempStorage::find(const char *name, int *index)
{
	*index = -1;
	for (int i = 0; i < (int)m_items.size(); i++) {
		if (sce_paf_strcmp(m_items[i].m_name, name) == 0) {
			*index = i;
			return 0;
		}
	}
	return -1;
}

int CTempStorage::getPath(const char *name, char *path, int size)
{
	int index;

	for (index = 0; index < (int)m_items.size(); index++) {
		if (sce_paf_strcmp(m_items[index].m_name, name) == 0)
			break;
	}
	if (index >= (int)m_items.size())
		return -1;
	if (!m_created)
		return -1;
	if (size < (int)(sce_paf_strlen(m_path) + TEMP_NAME_SIZE))
		return -1;
	sce_paf_snprintf(path, size, "%s%s%05d", m_path, "/", index);
	return 0;
}

int CTempStorage::open(int index)
{
	if (!m_created)
		return -1;
	if (index < 0 || index >= (int)m_items.size())
		return -1;
	if (m_items[index].m_file != TEMP_FILE_NONE)
		return -1;

	int length = sce_paf_strlen(m_path);
	int ret = 0;
	sce_paf_snprintf(&m_path[length], TEMP_NAME_SIZE, "%s%05d", "/", index);
	int file = sceIoOpen(m_path, SCE_O_WRONLY | SCE_O_CREAT, TEMP_FILE_MODE);
	if (file >= 0)
		m_items[index].m_file = file;
	else
		ret = -1;
	m_path[length] = 0;
	return ret;
}

int CTempStorage::write(int index, const void *data, int size)
{
	if (!m_created)
		return -1;
	if (index < 0 || index >= (int)m_items.size())
		return -1;
	if (m_items[index].m_file == TEMP_FILE_NONE)
		return -1;

	int written = sceIoWrite(m_items[index].m_file, data, size);
	if (written < 0)
		return -1;
	return written;
}

int CTempStorage::seek(int index, int64_t offset)
{
	if (!m_created)
		return -1;
	if (index < 0 || index >= (int)m_items.size())
		return -1;
	if (m_items[index].m_file == TEMP_FILE_NONE)
		return -1;
	if (sceIoLseek(m_items[index].m_file, offset, SCE_SEEK_SET) < 0)
		return -1;
	return 0;
}
