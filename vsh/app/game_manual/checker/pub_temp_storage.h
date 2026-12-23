/* Files the checks put aside: a directory of numbered files, each with the name it stands for. */
#ifndef CHECKER_PUB_TEMP_STORAGE_H
#define CHECKER_PUB_TEMP_STORAGE_H

#include <stdint.h>
#include <std/vector>

class CTempStorage {
public:
	/* a disabled one keeps nothing */
	CTempStorage(bool disabled);
	virtual ~CTempStorage();

	int close(int index);
	/* closes and removes the files */
	void clear();
	/* adds a name */
	int add(const char *name);
	int find(const char *name, int *index);
	int getPath(const char *name, char *path, int size);
	int open(int index);
	int write(int index, const void *data, int size);
	int seek(int index, int64_t offset);

	struct Item {
		Item(int file, char *name) : m_file(file), m_name(name)
		{
		}
		Item(const Item &item) : m_file(item.m_file), m_name(item.m_name)
		{
		}

		int m_file;
		char *m_name;
	};

	bool m_created;
	char *m_path;
	int m_parentLength;
	paf::vector<Item> m_items;

private:
	int removeFiles(char *path, bool force);
};

#endif
